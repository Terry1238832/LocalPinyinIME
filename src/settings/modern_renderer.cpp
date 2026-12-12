#include "modern_renderer.h"

#include "../common/win32_utils.h"

#include <dwrite_3.h>
#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <mutex>

namespace localpinyin {
namespace {
thread_local ModernRenderer* current_renderer = nullptr;

void bundled_fonts_anchor() {}

// The fonts shipped in <release>\fonts (the game styles' Latin faces, all
// under the SIL Open Font License), as one collection for the whole process.
// Families are typographic, so a variable font gives any weight and width.
// Null before Windows 10 1803 or when the folder is missing; text then uses
// the system's fonts.
IDWriteFontCollection2* bundled_font_collection() {
    static std::once_flag once;
    static Microsoft::WRL::ComPtr<IDWriteFontCollection2> collection;
    std::call_once(once, [] {
        Microsoft::WRL::ComPtr<IDWriteFactory6> factory;
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory6),
                                       reinterpret_cast<IUnknown**>(factory.GetAddressOf()))))
            return;
        HMODULE module = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCWSTR>(&bundled_fonts_anchor), &module))
            return;
        const std::wstring folder = install_file_path(module, L"fonts");
        if (folder.empty()) return;
        Microsoft::WRL::ComPtr<IDWriteFontSetBuilder1> builder;
        if (FAILED(factory->CreateFontSetBuilder(&builder))) return;
        std::error_code error;
        size_t added = 0;
        for (std::filesystem::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
            if (!it->is_regular_file(error)) continue;
            auto extension = it->path().extension().wstring();
            std::transform(extension.begin(), extension.end(), extension.begin(), ::towlower);
            if (extension != L".ttf" && extension != L".otf") continue;
            Microsoft::WRL::ComPtr<IDWriteFontFile> file;
            if (SUCCEEDED(factory->CreateFontFileReference(it->path().c_str(), nullptr, &file)) &&
                SUCCEEDED(builder->AddFontFile(file.Get())))
                ++added;
        }
        Microsoft::WRL::ComPtr<IDWriteFontSet> set;
        if (!added || FAILED(builder->CreateFontSet(&set))) return;
        factory->CreateFontCollectionFromFontSet(set.Get(), DWRITE_FONT_FAMILY_MODEL_TYPOGRAPHIC, &collection);
    });
    return collection.Get();
}

// "Family", or "Family;wdth=125;italic;track=6": a bundled family's width
// (percent) and slant, and the letter spacing (hundredths of an em) for any
// family, ride after its name.
struct FontRequest {
    std::wstring family;
    float width = 100.0f;
    bool italic = false;
    float tracking = 0.0f;
};
FontRequest parse_font_request(std::wstring_view value) {
    FontRequest request;
    const size_t split = value.find(L';');
    request.family = std::wstring(value.substr(0, split));
    for (size_t at = split; at != std::wstring_view::npos;) {
        const size_t next = value.find(L';', at + 1);
        const std::wstring_view option = value.substr(at + 1, next == std::wstring_view::npos ? next : next - at - 1);
        if (option == L"italic") request.italic = true;
        else if (option.substr(0, 5) == L"wdth=") request.width = std::wcstof(std::wstring(option.substr(5)).c_str(), nullptr);
        else if (option.substr(0, 6) == L"track=") request.tracking = std::wcstof(std::wstring(option.substr(6)).c_str(), nullptr) / 100.0f;
        at = next;
    }
    return request;
}
// Letter spacing from the family's options, `tracking` em after each character.
void apply_tracking(IDWriteTextLayout* layout, std::wstring_view family, float size, UINT32 length) {
    if (family.find(L"track=") == std::wstring_view::npos) return;
    const float tracking = parse_font_request(family).tracking;
    Microsoft::WRL::ComPtr<IDWriteTextLayout1> spaced;
    if (tracking != 0.0f && SUCCEEDED(layout->QueryInterface(IID_PPV_ARGS(&spaced))))
        spaced->SetCharacterSpacing(0.0f, tracking * size, 0.0f, DWRITE_TEXT_RANGE{0, length});
}
D2D1_RECT_F rectf(const RECT& r, float inset = 0.0f) {
    return D2D1::RectF(static_cast<float>(r.left) + inset, static_cast<float>(r.top) + inset,
                       static_cast<float>(r.right) - inset, static_cast<float>(r.bottom) - inset);
}
}

bool ModernRenderer::initialize(bool premultiplied_alpha) {
    if (!factory_ && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
            __uuidof(ID2D1Factory), nullptr, reinterpret_cast<void**>(factory_.GetAddressOf())))) return false;
    if (!write_factory_ && FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
            __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(write_factory_.GetAddressOf())))) return false;
    Target& slot = premultiplied_alpha ? alpha_ : opaque_;
    if (!slot.target) {
        const auto properties = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                              premultiplied_alpha ? D2D1_ALPHA_MODE_PREMULTIPLIED : D2D1_ALPHA_MODE_IGNORE), 96, 96);
        if (FAILED(factory_->CreateDCRenderTarget(&properties, &slot.target))) return false;
        slot.target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        slot.target->SetTextAntialiasMode(premultiplied_alpha ? D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE
                                                              : D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
        if (FAILED(slot.target->CreateSolidColorBrush(D2D1::ColorF(0.0f, 0.0f, 0.0f), &slot.brush))) {
            slot.target.Reset();
            return false;
        }
    }
    if (!stroke_style_) {
        const auto properties = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
        factory_->CreateStrokeStyle(properties, nullptr, 0, &stroke_style_);
    }
    return true;
}

bool ModernRenderer::begin(HDC dc, const RECT& bounds, bool premultiplied_alpha) {
    if (drawing_ || !dc || bounds.right <= bounds.left || bounds.bottom <= bounds.top ||
        !initialize(premultiplied_alpha)) return false;
    active_ = premultiplied_alpha ? &alpha_ : &opaque_;
    if (FAILED(active_->target->BindDC(dc, &bounds))) return false;
    active_->target->SetTransform(D2D1::Matrix3x2F::Translation(-static_cast<float>(bounds.left),
                                                               -static_cast<float>(bounds.top)));
    active_->target->BeginDraw();
    if (premultiplied_alpha) active_->target->Clear(D2D1::ColorF(0, 0, 0, 0));
    drawing_ = true;
    return true;
}

void ModernRenderer::finish() {
    if (!drawing_) return;
    while (!layers_.empty()) pop_layer();
    while (!transforms_.empty()) pop_transform();
    drawing_ = false;
    const HRESULT result = active_->target->EndDraw();
    if (result == D2DERR_RECREATE_TARGET) {
        active_->brush.Reset();
        active_->target.Reset();
        (active_ == &alpha_ ? alpha_images_ : opaque_images_).clear();
    }
}

void ModernRenderer::color(COLORREF value) {
    active_->brush->SetColor(D2D1::ColorF(GetRValue(value) / 255.0f, GetGValue(value) / 255.0f,
                                         GetBValue(value) / 255.0f));
}
void ModernRenderer::fill(const RECT& bounds, COLORREF value) {
    color(value);
    active_->target->FillRectangle(rectf(bounds), active_->brush.Get());
}
void ModernRenderer::rounded(const RECT& bounds, float radius, COLORREF fill_value,
                             COLORREF border, float stroke) {
    const auto geometry = D2D1::RoundedRect(rectf(bounds, stroke / 2), radius, radius);
    color(fill_value);
    active_->target->FillRoundedRectangle(geometry, active_->brush.Get());
    if (border != fill_value) {
        color(border);
        active_->target->DrawRoundedRectangle(geometry, active_->brush.Get(), stroke);
    }
}
void ModernRenderer::rounded_fill(const RECT& bounds, float radius, COLORREF value, float opacity) {
    color(value);
    active_->brush->SetOpacity(opacity);
    active_->target->FillRoundedRectangle(D2D1::RoundedRect(rectf(bounds, 0), radius, radius), active_->brush.Get());
    active_->brush->SetOpacity(1.0f);
}
void ModernRenderer::rounded_gradient(const RECT& bounds, float radius, COLORREF top, COLORREF bottom) {
    const auto rgba = [](COLORREF value) {
        return D2D1::ColorF(GetRValue(value) / 255.0f, GetGValue(value) / 255.0f, GetBValue(value) / 255.0f, 1.0f);
    };
    const D2D1_GRADIENT_STOP stops[] = {{0.0f, rgba(top)}, {1.0f, rgba(bottom)}};
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> collection;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> brush;
    if (FAILED(active_->target->CreateGradientStopCollection(stops, 2, &collection)) ||
        FAILED(active_->target->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, static_cast<float>(bounds.top)),
                                                D2D1::Point2F(0, static_cast<float>(bounds.bottom))),
            collection.Get(), &brush))) {
        rounded(bounds, radius, bottom, bottom);
        return;
    }
    active_->target->FillRoundedRectangle(D2D1::RoundedRect(rectf(bounds, 0), radius, radius), brush.Get());
}
void ModernRenderer::outline(const RECT& bounds, float radius, COLORREF value, float stroke) {
    color(value);
    active_->target->DrawRoundedRectangle(D2D1::RoundedRect(rectf(bounds, stroke / 2), radius, radius),
                                   active_->brush.Get(), stroke, stroke_style_.Get());
}
void ModernRenderer::ellipse(float x, float y, float rx, float ry, COLORREF value) {
    color(value);
    active_->target->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), rx, ry), active_->brush.Get());
}
Microsoft::WRL::ComPtr<ID2D1PathGeometry> ModernRenderer::path(const std::vector<D2D1_POINT_2F>& points) {
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (points.size() < 3 || FAILED(factory_->CreatePathGeometry(&geometry)) || FAILED(geometry->Open(&sink))) return {};
    sink->BeginFigure(points.front(), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLines(points.data() + 1, static_cast<UINT32>(points.size() - 1));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if (FAILED(sink->Close())) return {};
    return geometry;
}
void ModernRenderer::polygon(const std::vector<D2D1_POINT_2F>& points, COLORREF value, float opacity) {
    const auto geometry = path(points);
    if (!geometry) return;
    color(value);
    active_->brush->SetOpacity(opacity);
    active_->target->FillGeometry(geometry.Get(), active_->brush.Get());
    active_->brush->SetOpacity(1.0f);
}
void ModernRenderer::polygon_gradient(const std::vector<D2D1_POINT_2F>& points, COLORREF top, COLORREF bottom,
                                      float top_y, float bottom_y, float opacity) {
    const auto geometry = path(points);
    if (!geometry) return;
    const auto rgba = [](COLORREF value) {
        return D2D1::ColorF(GetRValue(value) / 255.0f, GetGValue(value) / 255.0f, GetBValue(value) / 255.0f, 1.0f);
    };
    const D2D1_GRADIENT_STOP stops[] = {{0.0f, rgba(top)}, {1.0f, rgba(bottom)}};
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> collection;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> brush;
    if (FAILED(active_->target->CreateGradientStopCollection(stops, 2, &collection)) ||
        FAILED(active_->target->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, top_y), D2D1::Point2F(0, bottom_y)),
            collection.Get(), &brush))) {
        polygon(points, bottom, opacity);
        return;
    }
    brush->SetOpacity(opacity);
    active_->target->FillGeometry(geometry.Get(), brush.Get());
}
void ModernRenderer::push_layer(const std::vector<D2D1_POINT_2F>& shape, float opacity) {
    Microsoft::WRL::ComPtr<ID2D1Layer> layer;
    if (FAILED(active_->target->CreateLayer(nullptr, &layer))) return;
    auto mask = shape.empty() ? Microsoft::WRL::ComPtr<ID2D1PathGeometry>{} : path(shape);
    active_->target->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), mask.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                                     D2D1::IdentityMatrix(), std::clamp(opacity, 0.0f, 1.0f)),
                               layer.Get());
    layers_.emplace_back(std::move(layer), std::move(mask));
}
void ModernRenderer::push_layer_outside(const std::vector<D2D1_POINT_2F>& hole, const RECT& area) {
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> mask;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    Microsoft::WRL::ComPtr<ID2D1Layer> layer;
    if (hole.size() < 3 || FAILED(factory_->CreatePathGeometry(&mask)) || FAILED(mask->Open(&sink)) ||
        FAILED(active_->target->CreateLayer(nullptr, &layer))) return;
    // Two figures filled alternately: the area with the hole cut out.
    sink->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
    const D2D1_POINT_2F corners[] = {{static_cast<float>(area.left), static_cast<float>(area.top)},
                                     {static_cast<float>(area.right), static_cast<float>(area.top)},
                                     {static_cast<float>(area.right), static_cast<float>(area.bottom)},
                                     {static_cast<float>(area.left), static_cast<float>(area.bottom)}};
    sink->BeginFigure(corners[0], D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLines(corners + 1, 3);
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->BeginFigure(hole.front(), D2D1_FIGURE_BEGIN_FILLED);
    sink->AddLines(hole.data() + 1, static_cast<UINT32>(hole.size() - 1));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    if (FAILED(sink->Close())) return;
    active_->target->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), mask.Get(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE),
                               layer.Get());
    layers_.emplace_back(std::move(layer), std::move(mask));
}
void ModernRenderer::pop_layer() {
    if (layers_.empty()) return;
    active_->target->PopLayer();
    layers_.pop_back();
}
void ModernRenderer::line(float x1, float y1, float x2, float y2, COLORREF value, float stroke) {
    color(value);
    active_->target->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2), active_->brush.Get(), stroke, stroke_style_.Get());
}
void ModernRenderer::polyline(const std::vector<D2D1_POINT_2F>& points, COLORREF value, float stroke, bool closed,
                              float opacity) {
    if (points.size() < 2) return;
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(factory_->CreatePathGeometry(&geometry)) || FAILED(geometry->Open(&sink))) return;
    sink->BeginFigure(points.front(), D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddLines(points.data() + 1, static_cast<UINT32>(points.size() - 1));
    sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
    if (FAILED(sink->Close())) return;
    if (!square_stroke_style_) {
        const auto properties = D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
                                                            D2D1_CAP_STYLE_FLAT, D2D1_LINE_JOIN_MITER);
        factory_->CreateStrokeStyle(properties, nullptr, 0, &square_stroke_style_);
    }
    color(value);
    active_->brush->SetOpacity(std::clamp(opacity, 0.0f, 1.0f));
    active_->target->DrawGeometry(geometry.Get(), active_->brush.Get(), stroke, square_stroke_style_.Get());
    active_->brush->SetOpacity(1.0f);
}
void ModernRenderer::ellipse_outline(float x, float y, float rx, float ry, COLORREF value, float stroke, float opacity) {
    color(value);
    active_->brush->SetOpacity(std::clamp(opacity, 0.0f, 1.0f));
    active_->target->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), rx, ry), active_->brush.Get(), stroke);
    active_->brush->SetOpacity(1.0f);
}
void ModernRenderer::polygon_linear(const std::vector<D2D1_POINT_2F>& points, COLORREF from, COLORREF to,
                                    D2D1_POINT_2F start, D2D1_POINT_2F end, float opacity) {
    const auto geometry = path(points);
    if (!geometry) return;
    const auto rgba = [](COLORREF value) {
        return D2D1::ColorF(GetRValue(value) / 255.0f, GetGValue(value) / 255.0f, GetBValue(value) / 255.0f, 1.0f);
    };
    const D2D1_GRADIENT_STOP stops[] = {{0.0f, rgba(from)}, {1.0f, rgba(to)}};
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> collection;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> brush;
    if (FAILED(active_->target->CreateGradientStopCollection(stops, 2, &collection)) ||
        FAILED(active_->target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(start, end),
                                                          collection.Get(), &brush))) {
        polygon(points, to, opacity);
        return;
    }
    brush->SetOpacity(opacity);
    active_->target->FillGeometry(geometry.Get(), brush.Get());
}
void ModernRenderer::push_transform(float degrees, float cx, float cy, float scale, float skew_degrees) {
    push_transform(degrees, cx, cy, scale, scale, skew_degrees, 0.0f, 0.0f);
}
void ModernRenderer::push_transform(float degrees, float cx, float cy, float scale_x, float scale_y, float skew_degrees,
                                    float dx, float dy) {
    D2D1_MATRIX_3X2_F current{};
    active_->target->GetTransform(&current);
    transforms_.push_back(current);
    const D2D1_POINT_2F center = D2D1::Point2F(cx, cy);
    const D2D1::Matrix3x2F local = D2D1::Matrix3x2F::Skew(skew_degrees, 0.0f, center) *
                                   D2D1::Matrix3x2F::Scale(scale_x, scale_y, center) *
                                   D2D1::Matrix3x2F::Rotation(degrees, center) *
                                   D2D1::Matrix3x2F::Translation(dx, dy);
    active_->target->SetTransform(local * D2D1::Matrix3x2F::ReinterpretBaseType(&current)[0]);
}
void ModernRenderer::pop_transform() {
    if (transforms_.empty()) return;
    active_->target->SetTransform(transforms_.back());
    transforms_.pop_back();
}

IDWriteTextFormat* ModernRenderer::format(float size, int weight, std::wstring_view family) {
    const std::wstring name = family.empty() ? std::wstring(L"Microsoft YaHei UI") : std::wstring(family);
    const std::tuple<int, int, std::wstring> key{static_cast<int>(std::lround(size * 10)), weight, name};
    auto found = formats_.find(key);
    if (found != formats_.end()) return found->second.Get();
    Microsoft::WRL::ComPtr<IDWriteTextFormat> created;
    // A bundled family: its axes set exactly (a variable font has no named
    // instance for most widths). Characters it lacks, Chinese among them,
    // fall back to the system's fonts.
    if (IDWriteFontCollection2* bundled = bundled_font_collection()) {
        const FontRequest request = parse_font_request(name);
        UINT32 index = 0;
        BOOL exists = FALSE;
        Microsoft::WRL::ComPtr<IDWriteFactory6> factory6;
        if (SUCCEEDED(bundled->FindFamilyName(request.family.c_str(), &index, &exists)) && exists &&
            SUCCEEDED(write_factory_.As(&factory6))) {
            const DWRITE_FONT_AXIS_VALUE axes[] = {
                {DWRITE_FONT_AXIS_TAG_WEIGHT, static_cast<float>(weight)},
                {DWRITE_FONT_AXIS_TAG_WIDTH, request.width},
                {DWRITE_FONT_AXIS_TAG_ITALIC, request.italic ? 1.0f : 0.0f},
            };
            Microsoft::WRL::ComPtr<IDWriteTextFormat3> variable;
            if (SUCCEEDED(factory6->CreateTextFormat(request.family.c_str(), bundled, axes, 3, size, L"zh-CN", &variable))) {
                variable->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                return formats_.emplace(key, std::move(variable)).first->second.Get();
            }
        }
    }
    const std::wstring system_family = parse_font_request(name).family;
    if (FAILED(write_factory_->CreateTextFormat(system_family.c_str(), nullptr,
        static_cast<DWRITE_FONT_WEIGHT>(weight), DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, size, L"zh-CN", &created))) return nullptr;
    created->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    return formats_.emplace(key, std::move(created)).first->second.Get();
}

void ModernRenderer::text(std::wstring_view value, const RECT& bounds, COLORREF value_color,
                          float size, int weight, UINT flags, std::wstring_view family, float opacity) {
    if (value.empty() || bounds.right <= bounds.left || bounds.bottom <= bounds.top) return;
    IDWriteTextFormat* text_format = format(size, weight, family);
    if (!text_format) return;
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(write_factory_->CreateTextLayout(value.data(), static_cast<UINT32>(value.size()), text_format,
        static_cast<float>(bounds.right - bounds.left), static_cast<float>(bounds.bottom - bounds.top), &layout))) return;
    layout->SetTextAlignment((flags & DT_CENTER) ? DWRITE_TEXT_ALIGNMENT_CENTER :
                              (flags & DT_RIGHT) ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING);
    layout->SetParagraphAlignment((flags & DT_VCENTER) ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER :
                                   (flags & DT_BOTTOM) ? DWRITE_PARAGRAPH_ALIGNMENT_FAR : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    layout->SetWordWrapping((flags & DT_SINGLELINE) ? DWRITE_WORD_WRAPPING_NO_WRAP : DWRITE_WORD_WRAPPING_WRAP);
    apply_tracking(layout.Get(), family, size, static_cast<UINT32>(value.size()));
    if (flags & DT_END_ELLIPSIS) {
        Microsoft::WRL::ComPtr<IDWriteInlineObject> sign;
        if (SUCCEEDED(write_factory_->CreateEllipsisTrimmingSign(text_format, &sign))) {
            const DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
            layout->SetTrimming(&trim, sign.Get());
        }
    }
    color(value_color);
    active_->brush->SetOpacity(std::clamp(opacity, 0.0f, 1.0f));
    // Color fonts draw emoji in color (Segoe UI Emoji) in candidates and the panel.
    active_->target->DrawTextLayout(D2D1::Point2F(static_cast<float>(bounds.left), static_cast<float>(bounds.top)),
                             layout.Get(), active_->brush.Get(),
                             D2D1_DRAW_TEXT_OPTIONS_CLIP | D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
    active_->brush->SetOpacity(1.0f);
}

float ModernRenderer::text_runs(std::wstring_view value, const RECT& bounds, COLORREF base,
                                const std::vector<ColorRun>& runs, float size, int weight, UINT flags,
                                std::wstring_view family) {
    if (value.empty() || bounds.right <= bounds.left || bounds.bottom <= bounds.top) return 0;
    IDWriteTextFormat* text_format = format(size, weight, family);
    if (!text_format) return 0;
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(write_factory_->CreateTextLayout(value.data(), static_cast<UINT32>(value.size()), text_format,
        static_cast<float>(bounds.right - bounds.left), static_cast<float>(bounds.bottom - bounds.top), &layout))) return 0;
    layout->SetParagraphAlignment((flags & DT_VCENTER) ? DWRITE_PARAGRAPH_ALIGNMENT_CENTER : DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    apply_tracking(layout.Get(), family, size, static_cast<UINT32>(value.size()));
    // Each run's brush rides on the layout as its drawing effect.
    std::vector<Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>> brushes;
    for (const auto& run : runs) {
        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
        const D2D1_COLOR_F rgba{GetRValue(run.color) / 255.0f, GetGValue(run.color) / 255.0f, GetBValue(run.color) / 255.0f, 1.0f};
        if (FAILED(active_->target->CreateSolidColorBrush(rgba, &brush))) continue;
        layout->SetDrawingEffect(brush.Get(), DWRITE_TEXT_RANGE{run.start, run.length});
        brushes.push_back(std::move(brush));
    }
    color(base);
    active_->target->DrawTextLayout(D2D1::Point2F(static_cast<float>(bounds.left), static_cast<float>(bounds.top)),
                                    layout.Get(), active_->brush.Get(), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    DWRITE_TEXT_METRICS metrics{};
    return SUCCEEDED(layout->GetMetrics(&metrics)) ? metrics.widthIncludingTrailingWhitespace : 0.0f;
}

int ModernRenderer::measure_text(std::wstring_view value, float size, int weight, std::wstring_view family) {
    if (value.empty() || !initialize(false)) return 0;
    std::tuple<int, int, std::wstring, std::wstring> key{static_cast<int>(std::lround(size * 10)), weight,
                                                         std::wstring(family), std::wstring(value)};
    const auto found = widths_.find(key);
    if (found != widths_.end()) return found->second;
    IDWriteTextFormat* text_format = format(size, weight, family);
    if (!text_format) return 0;
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(write_factory_->CreateTextLayout(value.data(), static_cast<UINT32>(value.size()),
        text_format, 100000, 100000, &layout))) return 0;
    apply_tracking(layout.Get(), family, size, static_cast<UINT32>(value.size()));
    DWRITE_TEXT_METRICS metrics{};
    if (FAILED(layout->GetMetrics(&metrics))) return 0;
    const int width = static_cast<int>(std::ceil(metrics.widthIncludingTrailingWhitespace)) + 1;
    if (widths_.size() >= 4096) widths_.clear();
    widths_.emplace(std::move(key), width);
    return width;
}

float ModernRenderer::baseline(float size, int weight, std::wstring_view family) {
    const std::wstring name = family.empty() ? std::wstring(L"Microsoft YaHei UI") : std::wstring(family);
    const std::tuple<int, int, std::wstring> key{static_cast<int>(std::lround(size * 10)), weight, name};
    const auto found = baselines_.find(key);
    if (found != baselines_.end()) return found->second;
    float result = size * 0.8f;
    IDWriteTextFormat* text_format = initialize(false) ? format(size, weight, family) : nullptr;
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (text_format && SUCCEEDED(write_factory_->CreateTextLayout(L"国Ag", 3, text_format, 100000, 100000, &layout))) {
        DWRITE_LINE_METRICS line{};
        UINT32 lines = 0;
        if (SUCCEEDED(layout->GetLineMetrics(&line, 1, &lines)) && lines) result = line.baseline;
    }
    baselines_.emplace(key, result);
    return result;
}

void ModernRenderer::icon(int kind, const RECT& bounds, COLORREF value, float stroke) {
    const float unit = static_cast<float>(std::min(bounds.right - bounds.left, bounds.bottom - bounds.top)) / 24;
    const float x = static_cast<float>(bounds.left);
    const float y = static_cast<float>(bounds.top);
    const auto seg = [&](float x1, float y1, float x2, float y2) {
        line(x + x1 * unit, y + y1 * unit, x + x2 * unit, y + y2 * unit, value, stroke);
    };
    const auto box = [&](int l, int t, int r, int b, float radius) {
        const RECT rr{static_cast<int>(x + l * unit), static_cast<int>(y + t * unit),
                      static_cast<int>(x + r * unit), static_cast<int>(y + b * unit)};
        outline(rr, radius * unit, value, stroke);
    };
    if (kind == 0) {
        box(3, 3, 21, 21, 4); seg(4, 9, 20, 9); seg(9, 10, 9, 20);
    } else if (kind == 1) {
        box(2, 4, 22, 19, 4); seg(6, 9, 18, 9); seg(6, 14, 13, 14); seg(6, 19, 6, 22);
    } else if (kind == 2) {
        box(4, 3, 21, 21, 3); seg(9, 4, 9, 20); seg(12, 9, 17, 9); seg(12, 14, 17, 14);
    } else if (kind == 3) {
        seg(12, 2, 15, 9); seg(15, 9, 22, 12); seg(22, 12, 15, 15); seg(15, 15, 12, 22);
        seg(12, 22, 9, 15); seg(9, 15, 2, 12); seg(2, 12, 9, 9); seg(9, 9, 12, 2);
    } else if (kind == 4) {
        box(3, 3, 21, 21, 9); seg(12, 11, 12, 17); ellipse(x + 12 * unit, y + 7 * unit, unit, unit, value);
    } else if (kind == 5) {
        box(3, 3, 17, 17, 7); seg(16, 16, 22, 22);
    } else if (kind == 6) {
        seg(5, 12, 10, 17); seg(10, 17, 20, 6);
    } else if (kind == 7) {
        seg(9, 5, 16, 12); seg(16, 12, 9, 19);
    } else {
        box(6, 6, 18, 18, 6); seg(12, 2, 12, 5); seg(12, 19, 12, 22);
        seg(2, 12, 5, 12); seg(19, 12, 22, 12);
    }
}

bool ModernRenderer::image(const std::wstring& file, const RECT& bounds) {
    if (!drawing_ || file.empty() || bounds.right <= bounds.left || bounds.bottom <= bounds.top) return false;
    auto& cache = active_ == &alpha_ ? alpha_images_ : opaque_images_;
    auto found = cache.find(file);
    if (found == cache.end()) {
        if (cache.size() >= 96) cache.clear();
        using Microsoft::WRL::ComPtr;
        ComPtr<IWICImagingFactory> factory;
        ComPtr<IWICBitmapDecoder> decoder;
        ComPtr<IWICBitmapFrameDecode> frame;
        ComPtr<IWICBitmapScaler> scaler;
        ComPtr<IWICFormatConverter> converter;
        ComPtr<ID2D1Bitmap> bitmap;
        UINT width = 0, height = 0;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
            SUCCEEDED(factory->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) &&
            SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(frame->GetSize(&width, &height)) && width && height) {
            // Small pictures in the panel: decode at most 320 pixels across.
            IWICBitmapSource* source = frame.Get();
            const UINT longest = std::max(width, height);
            if (longest > 320 && SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
                SUCCEEDED(scaler->Initialize(frame.Get(), std::max(1u, width * 320 / longest), std::max(1u, height * 320 / longest),
                                             WICBitmapInterpolationModeFant)))
                source = scaler.Get();
            if (SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
                SUCCEEDED(converter->Initialize(source, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                                WICBitmapPaletteTypeCustom)))
                active_->target->CreateBitmapFromWicBitmap(converter.Get(), nullptr, &bitmap);
        }
        found = cache.emplace(file, bitmap).first;
    }
    if (!found->second) return false;
    const D2D1_SIZE_F size = found->second->GetSize();
    if (size.width <= 0 || size.height <= 0) return false;
    const float box_width = static_cast<float>(bounds.right - bounds.left);
    const float box_height = static_cast<float>(bounds.bottom - bounds.top);
    const float scale = std::min(box_width / size.width, box_height / size.height);
    const float drawn_width = size.width * scale, drawn_height = size.height * scale;
    const float left = static_cast<float>(bounds.left) + (box_width - drawn_width) / 2;
    const float top = static_cast<float>(bounds.top) + (box_height - drawn_height) / 2;
    active_->target->DrawBitmap(found->second.Get(), D2D1::RectF(left, top, left + drawn_width, top + drawn_height), 1.0f,
                                D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    return true;
}

ModernRenderer* active_modern_renderer() noexcept { return current_renderer; }
ModernRenderScope::ModernRenderScope(ModernRenderer& renderer, HDC dc, const RECT& bounds, bool premultiplied_alpha)
    : renderer_(renderer), previous_(current_renderer), active_(renderer.begin(dc, bounds, premultiplied_alpha)) {
    // A failed nested bind must use the GDI fallback, never the parent's DC.
    current_renderer = active_ ? &renderer_ : nullptr;
}
ModernRenderScope::~ModernRenderScope() { finish(); }
void ModernRenderScope::finish() {
    if (finished_) return;
    if (active_) renderer_.finish();
    current_renderer = previous_;
    active_ = false;
    finished_ = true;
}

}  // namespace localpinyin
