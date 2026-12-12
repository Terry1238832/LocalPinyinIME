#include "test_common.h"
#include "../src/settings/settings_store.h"

#include <windows.h>

#include <filesystem>
#include <fstream>

namespace {

std::filesystem::path make_temp_directory() {
    wchar_t temp_path[MAX_PATH]{};
    GetTempPathW(MAX_PATH, temp_path);
    wchar_t unique[MAX_PATH]{};
    GetTempFileNameW(temp_path, L"lps", 0, unique);
    DeleteFileW(unique);
    std::filesystem::create_directories(unique);
    return unique;
}

void write_text_file(const std::filesystem::path& path, const char* text) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

}  // namespace

int main() {
    using namespace localpinyin;

    const auto root = make_temp_directory();
    SettingsStore store(root.wstring());
    REQUIRE_TRUE(!store.load_input_mode_options().shift_toggle_enabled);
    REQUIRE_TRUE(!store.load_input_mode_options().prediction_enabled);
    CandidateWindowOptions options;
    options.theme_mode = CandidateThemeMode::Dark;
    options.show_key_hints = false;
    options.text_size = CandidateTextSize::Level6;
    InputModeOptions input_options;
    input_options.prediction_enabled = false;
    input_options.shift_toggle_enabled = false;
    REQUIRE_TRUE(store.save_options(options, input_options));

    const CandidateWindowOptions loaded = store.load_candidate_options();
    REQUIRE_EQ(loaded.theme_mode, CandidateThemeMode::Dark);
    REQUIRE_TRUE(!loaded.show_key_hints);
    REQUIRE_EQ(loaded.text_size, CandidateTextSize::Level6);
    REQUIRE_EQ(loaded.style, kDefaultCandidateStyle);
    REQUIRE_TRUE(!store.load_input_mode_options().shift_toggle_enabled);
    // Tab to English is off until turned on, and round-trips.
    REQUIRE_TRUE(!store.load_input_mode_options().tab_translate);
    input_options.tab_translate = true;
    REQUIRE_TRUE(store.save_options(options, input_options));
    REQUIRE_TRUE(store.load_input_mode_options().tab_translate);
    input_options.tab_translate = false;
    REQUIRE_TRUE(store.save_options(options, input_options));
    REQUIRE_TRUE(!store.load_input_mode_options().tab_translate);
    // 本地英文's corrections are on until turned off, and round-trip.
    REQUIRE_TRUE(store.load_input_mode_options().english_autocorrect);
    input_options.english_autocorrect = false;
    REQUIRE_TRUE(store.save_options(options, input_options));
    REQUIRE_TRUE(!store.load_input_mode_options().english_autocorrect);
    input_options.english_autocorrect = true;
    REQUIRE_TRUE(store.save_options(options, input_options));
    // 本地英文 itself is on until turned off; off, it takes no switch key.
    REQUIRE_TRUE(store.load_input_mode_options().english_ime);
    input_options.english_ime = false;
    REQUIRE_TRUE(store.save_options(options, input_options));
    REQUIRE_TRUE(!store.load_input_mode_options().english_ime);
    REQUIRE_EQ(switch_key_setting(store.load_input_mode_options()), std::wstring(L"off"));
    input_options.english_ime = true;
    REQUIRE_TRUE(store.save_options(options, input_options));

    // The style is saved on its own and leaves every other option alone.
    for (const auto style : kCandidateStyles) {
        options.style = style;
        REQUIRE_TRUE(store.save_candidate_options(options));
        const auto styled = store.load_candidate_options();
        REQUIRE_EQ(styled.style, style);
        REQUIRE_EQ(styled.theme_mode, CandidateThemeMode::Dark);
        REQUIRE_EQ(styled.text_size, CandidateTextSize::Level6);
        REQUIRE_TRUE(!styled.show_key_hints);
    }
    options.style = kDefaultCandidateStyle;
    // The random style is off with an empty pool until chosen, and round-trips.
    REQUIRE_EQ(store.load_candidate_options().shuffle, CandidateShuffle::Off);
    REQUIRE_TRUE(store.load_candidate_options().shuffle_pool.empty());
    options.shuffle = CandidateShuffle::Minutes5;
    options.shuffle_pool = {CandidateStyle::CursorRail, CandidateStyle::GameRing, CandidateStyle::GameHack};
    REQUIRE_TRUE(store.save_candidate_options(options));
    {
        const auto shuffled = store.load_candidate_options();
        REQUIRE_EQ(shuffled.shuffle, CandidateShuffle::Minutes5);
        REQUIRE_TRUE(shuffled.shuffle_pool == options.shuffle_pool);
        REQUIRE_EQ(shuffled.style, kDefaultCandidateStyle);
        REQUIRE_EQ(shuffled.theme_mode, CandidateThemeMode::Dark);
    }
    options.shuffle = CandidateShuffle::Off;
    REQUIRE_TRUE(store.save_candidate_options(options));
    REQUIRE_EQ(store.load_candidate_options().shuffle, CandidateShuffle::Off);
    REQUIRE_EQ(store.load_candidate_options().shuffle_pool.size(), size_t{3});
    options.shuffle_pool.clear();
    REQUIRE_TRUE(store.save_candidate_options(options));

    const auto dictionary = root / L"core_zh_pinyin.tsv";
    const auto learning = std::filesystem::path(store.learning_data_path());
    write_text_file(dictionary, "nihao\tplaceholder\t100\n");
    write_text_file(learning, "nihao\tplaceholder\t1\t1\n");

    options.theme_mode = CandidateThemeMode::Light;
    options.show_key_hints = true;
    options.text_size = CandidateTextSize::Level2;
    REQUIRE_TRUE(store.save_candidate_options(options));
    REQUIRE_TRUE(std::filesystem::exists(dictionary));
    REQUIRE_TRUE(std::filesystem::exists(learning));
    REQUIRE_TRUE(!store.load_input_mode_options().shift_toggle_enabled);

    input_options.shift_toggle_enabled = true;
    REQUIRE_TRUE(store.save_input_mode_options(input_options));
    const CandidateWindowOptions preserved = store.load_candidate_options();
    REQUIRE_EQ(preserved.theme_mode, CandidateThemeMode::Light);
    REQUIRE_TRUE(preserved.show_key_hints);
    REQUIRE_EQ(preserved.text_size, CandidateTextSize::Level2);
    REQUIRE_TRUE(store.load_input_mode_options().shift_toggle_enabled);
    REQUIRE_TRUE(!store.load_input_mode_options().prediction_enabled);
    REQUIRE_EQ(store.load_candidate_options().theme_mode, CandidateThemeMode::Light);
    REQUIRE_TRUE(store.load_input_mode_options().shift_toggle_enabled);

    RuntimeInputModeStatus status;
    status.schema_version = 1;
    status.active = true;
    status.mode = InputMode::English;
    status.source = L"ctrl_space_thread_keyboard_hook";
    status.process_id = GetCurrentProcessId();
    status.thread_id = 5678;
    status.sequence = 42;
    status.updated_at_utc_ms = runtime_status_current_utc_ms();
    status.available = true;
    REQUIRE_TRUE(store.save_runtime_input_mode_status(status));
    const RuntimeInputModeStatus loaded_status = store.load_runtime_input_mode_status();
    REQUIRE_TRUE(loaded_status.available);
    REQUIRE_TRUE(loaded_status.active);
    REQUIRE_EQ(loaded_status.schema_version, static_cast<unsigned int>(1));
    REQUIRE_EQ(loaded_status.mode, InputMode::English);
    REQUIRE_EQ(loaded_status.source, std::wstring(L"ctrl_space_thread_keyboard_hook"));
    REQUIRE_EQ(loaded_status.process_id, GetCurrentProcessId());
    REQUIRE_EQ(loaded_status.thread_id, static_cast<unsigned long>(5678));
    REQUIRE_EQ(loaded_status.sequence, static_cast<unsigned long long>(42));
    REQUIRE_TRUE(loaded_status.updated_at_utc_ms > 0);
    // 本地英文 with spelling help is a mode of its own.
    status.mode = InputMode::Assisted;
    REQUIRE_TRUE(store.save_runtime_input_mode_status(status));
    REQUIRE_EQ(store.load_runtime_input_mode_status().mode, InputMode::Assisted);

    status.active = false;
    status.source = L"deactivate";
    status.sequence = 43;
    status.updated_at_utc_ms = runtime_status_current_utc_ms();
    REQUIRE_TRUE(store.save_runtime_input_mode_status(status));
    const RuntimeInputModeStatus inactive_status = store.load_runtime_input_mode_status();
    REQUIRE_TRUE(!inactive_status.available);
    REQUIRE_TRUE(!inactive_status.active);

    status.active = true;
    status.source = L"activate";
    status.sequence = 44;
    status.process_id = 0;
    status.updated_at_utc_ms = runtime_status_current_utc_ms();
    REQUIRE_TRUE(store.save_runtime_input_mode_status(status));
    REQUIRE_TRUE(!store.load_runtime_input_mode_status().available);

    status.process_id = GetCurrentProcessId();
    status.sequence = 45;
    status.updated_at_utc_ms = runtime_status_current_utc_ms() - runtime_status_stale_after_ms() - 1;
    REQUIRE_TRUE(store.save_runtime_input_mode_status(status));
    REQUIRE_TRUE(!store.load_runtime_input_mode_status().available);

    write_text_file(root / L"runtime_status.json",
                    "{\n"
                    "  \"mode\": \"Chinese\",\n"
                    "  \"source\": \"legacy\"\n"
                    "}\n");
    REQUIRE_TRUE(!store.load_runtime_input_mode_status().available);

    write_text_file(root / L"settings.json",
                    "{\n"
                    "  \"candidateWindow\": {\"theme\": \"dark\", \"showKeyHints\": true, \"textSize\": \"large\"},\n"
                    "  \"inputMode\": {\"shiftToggleEnabled\": true}\n"
                    "}\n");
    REQUIRE_EQ(store.load_candidate_options().text_size, CandidateTextSize::Large);

    write_text_file(root / L"settings.json",
                    "{\n"
                    "  \"candidateWindow\": {\"theme\": \"dark\", \"showKeyHints\": true, \"textSize\": \"large\"},\n"
                    "  \"inputMode\": {\"shiftToggleEnabled\": true},\n"
                    "  \"updates\": {\"promptShown\": \"bad\", \"autoCheckEnabled\": 1, \"lastAutoCheckUnixSeconds\": -5, \"lastCheckUnixSeconds\": \"x\"}\n"
                    "}\n");

    const auto blocked_parent = root / L"not-a-directory";
    write_text_file(blocked_parent, "blocked");
    SettingsStore failing_store((blocked_parent / L"child").wstring());
    REQUIRE_TRUE(!failing_store.save_options(options, input_options));

    REQUIRE_TRUE(store.clear_learning_data());
    REQUIRE_TRUE(std::filesystem::exists(dictionary));
    REQUIRE_TRUE(!std::filesystem::exists(learning));

    std::filesystem::remove_all(root);
    return 0;
}
