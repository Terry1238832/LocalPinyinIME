#include "settings_store.h"

#include "../common/utf_utils.h"
#include "../common/win32_utils.h"

#include <windows.h>

#include <algorithm>
#include <cerrno>
#include <cwchar>
#include <fstream>
#include <sstream>
#include <utility>

namespace localpinyin {
namespace {

std::wstring read_utf8_file(const std::wstring& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return L"";
    }
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return utf8_to_wide(content);
}

std::wstring setting_value(const std::wstring& text, const std::wstring& key) {
    const std::wstring quoted_key = L"\"" + key + L"\"";
    const size_t key_pos = text.find(quoted_key);
    if (key_pos == std::wstring::npos) {
        return L"";
    }
    const size_t colon = text.find(L':', key_pos + quoted_key.size());
    if (colon == std::wstring::npos) {
        return L"";
    }
    size_t value_start = text.find_first_not_of(L" \t\r\n", colon + 1);
    if (value_start == std::wstring::npos) {
        return L"";
    }
    if (text[value_start] == L'"') {
        const size_t value_end = text.find(L'"', value_start + 1);
        if (value_end == std::wstring::npos) {
            return L"";
        }
        return text.substr(value_start + 1, value_end - value_start - 1);
    }
    const size_t value_end = text.find_first_of(L",}\r\n", value_start);
    return text.substr(value_start, value_end == std::wstring::npos ? std::wstring::npos : value_end - value_start);
}

bool parse_bool(const std::wstring& text, bool fallback) {
    if (text == L"true") {
        return true;
    }
    if (text == L"false") {
        return false;
    }
    return fallback;
}

std::wstring input_mode_to_string(InputMode mode) {
    return mode == InputMode::Chinese ? L"Chinese" : mode == InputMode::Assisted ? L"Assisted" : L"English";
}

bool parse_input_mode_strict(const std::wstring& text, InputMode* mode) {
    if (!mode) {
        return false;
    }
    if (text == L"Chinese") {
        *mode = InputMode::Chinese;
        return true;
    }
    if (text == L"English") {
        *mode = InputMode::English;
        return true;
    }
    if (text == L"Assisted") {
        *mode = InputMode::Assisted;
        return true;
    }
    return false;
}

unsigned long parse_ulong(const std::wstring& text, unsigned long fallback) {
    if (text.empty()) {
        return fallback;
    }
    wchar_t* end = nullptr;
    const unsigned long value = std::wcstoul(text.c_str(), &end, 10);
    return end && *end == L'\0' ? value : fallback;
}

unsigned long long parse_ullong(const std::wstring& text, unsigned long long fallback) {
    if (text.empty()) {
        return fallback;
    }
    wchar_t* end = nullptr;
    const unsigned long long value = std::wcstoull(text.c_str(), &end, 10);
    return end && *end == L'\0' ? value : fallback;
}

bool process_is_running(unsigned long process_id) {
    if (process_id == 0) {
        return false;
    }
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, process_id);
    if (!process) {
        return false;
    }
    const DWORD wait = WaitForSingleObject(process, 0);
    CloseHandle(process);
    return wait == WAIT_TIMEOUT;
}

bool write_utf8_file_atomic(const std::wstring& path, const std::wstring& text) {
    const std::wstring temp_path = path + L".tmp";
    {
        std::ofstream file;
        for (int attempt = 0; attempt < 20 && !file.is_open(); ++attempt) {
            if (attempt) Sleep(25);
            file.open(temp_path, std::ios::binary | std::ios::trunc);
        }
        if (!file) {
            return false;
        }
        file << wide_to_utf8(text);
        if (!file) {
            DeleteFileW(temp_path.c_str());
            return false;
        }
    }
    // A virus scanner or the search indexer may hold the file just written
    // for a moment; replacing it then fails with a sharing error, so retry
    // briefly before giving up.
    for (int attempt = 0; attempt < 20; ++attempt) {
        if (MoveFileExW(temp_path.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            return true;
        }
        const DWORD error = GetLastError();
        if (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION) break;
        Sleep(25);
    }
    DeleteFileW(temp_path.c_str());
    return false;
}

}  // namespace

unsigned long long runtime_status_current_utc_ms() {
    FILETIME file_time{};
    GetSystemTimeAsFileTime(&file_time);
    ULARGE_INTEGER value{};
    value.LowPart = file_time.dwLowDateTime;
    value.HighPart = file_time.dwHighDateTime;
    constexpr unsigned long long kUnixEpochFiletime = 116444736000000000ULL;
    if (value.QuadPart < kUnixEpochFiletime) {
        return 0;
    }
    return (value.QuadPart - kUnixEpochFiletime) / 10000ULL;
}

unsigned long long runtime_status_stale_after_ms() {
    return 15ULL * 60ULL * 1000ULL;
}

SettingsStore::SettingsStore(std::wstring data_dir_override)
    : data_dir_override_(std::move(data_dir_override)) {}

std::wstring SettingsStore::data_dir() const {
    if (!data_dir_override_.empty()) {
        return data_dir_override_;
    }
    return local_app_data_path() + L"\\LocalPinyinIME";
}

std::wstring SettingsStore::settings_path() const {
    return data_dir() + L"\\settings.json";
}

std::wstring SettingsStore::learning_data_path() const {
    return data_dir() + L"\\user_learning.tsv";
}

std::wstring SettingsStore::runtime_status_path() const {
    return data_dir() + L"\\runtime_status.json";
}

bool SettingsStore::ensure_data_dir() const {
    return ensure_directory(data_dir());
}

CandidateWindowOptions SettingsStore::load_candidate_options() const {
    CandidateWindowOptions options;
    const std::wstring text = read_utf8_file(settings_path());
    if (text.empty()) {
        return options;
    }

    const std::wstring theme = setting_value(text, L"theme");
    const std::wstring text_size = setting_value(text, L"textSize");
    const std::wstring show_key_hints = setting_value(text, L"showKeyHints");
    // Settings saved before 0.12 have no style: those users get the default,
    // and an unknown value (from a newer version) falls back to it as well.
    options.style = parse_candidate_style(setting_value(text, L"style"));
    options.shuffle = parse_candidate_shuffle(setting_value(text, L"shuffle"));
    options.shuffle_pool = parse_candidate_style_list(setting_value(text, L"shufflePool"));
    if (!theme.empty()) {
        options.theme_mode = parse_candidate_theme_mode(theme);
    }
    if (!text_size.empty()) {
        options.text_size = parse_candidate_text_size(text_size);
    }
    if (!show_key_hints.empty()) {
        options.show_key_hints = parse_bool(show_key_hints, options.show_key_hints);
    }
    return options;
}

InputModeOptions SettingsStore::load_input_mode_options() const {
    const auto path = settings_path();
    WIN32_FILE_ATTRIBUTE_DATA data{};
    const bool exists = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) != FALSE;
    const auto write_time = exists ? (static_cast<unsigned long long>(data.ftLastWriteTime.dwHighDateTime) << 32) |
                                         data.ftLastWriteTime.dwLowDateTime : 0ULL;
    const auto size = exists ? (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) | data.nFileSizeLow : 0ULL;
    auto& cache = input_mode_cache_;
    if (cache.valid && cache.path == path && cache.exists == exists && cache.write_time == write_time && cache.size == size)
        return cache.options;
    cache = InputModeCache{path, write_time, size, exists, true, read_input_mode_options()};
    return cache.options;
}

InputModeOptions SettingsStore::read_input_mode_options() const {
    InputModeOptions options;
    const std::wstring text = read_utf8_file(settings_path());
    if (text.empty()) {
        return options;
    }

    const std::wstring shift_toggle_enabled = setting_value(text, L"shiftToggleEnabled");
    if (!shift_toggle_enabled.empty()) {
        options.shift_toggle_enabled = parse_bool(shift_toggle_enabled, options.shift_toggle_enabled);
    }
    // 0.8 renamed the persisted key: 0.7 always saved predictionEnabled=true,
    // and that old automatic default must not keep suggestions enabled.
    options.prediction_enabled = parse_bool(setting_value(text, L"nextWordPrediction"), false);
    // Added in 0.13; missing keys keep the defaults (correction and mixed
    // input on, no fuzzy pairs, full pinyin).
    options.engine.typo_correction = parse_bool(setting_value(text, L"typoCorrection"), options.engine.typo_correction);
    options.engine.mixed_english = parse_bool(setting_value(text, L"mixedEnglish"), options.engine.mixed_english);
    options.engine.fuzzy = parse_fuzzy_pinyin(setting_value(text, L"fuzzyPinyin"));
    options.engine.double_pinyin = parse_double_pinyin(setting_value(text, L"doublePinyin"));
    // Added in 0.14.2; missing keys keep both helpers on.
    options.digit_period = parse_bool(setting_value(text, L"digitPeriod"), options.digit_period);
    options.code_punctuation = parse_bool(setting_value(text, L"codePunctuation"), options.code_punctuation);
    // Split from digitPeriod in 0.17: until saved on its own, , / : after a
    // digit follow the old combined switch.
    options.digit_punctuation = parse_bool(setting_value(text, L"digitPunctuation"), options.digit_period);
    options.letter_punctuation = parse_bool(setting_value(text, L"letterPunctuation"), options.letter_punctuation);
    // Added in 0.18; off until the user turns it on.
    options.tab_translate = parse_bool(setting_value(text, L"tabTranslate"), false);
    // Added in 0.19.
    options.panel_double_tab = parse_bool(setting_value(text, L"panelDoubleTab"), true);
    // Added in 1.14: CapsLock twice switches Chinese and English, on until
    // turned off.
    options.caps_double_toggle = parse_bool(setting_value(text, L"capsDoubleToggle"), true);
    options.panel_resident = parse_bool(setting_value(text, L"panelResident"), false);
    const std::wstring clipboard = setting_value(text, L"clipboardHistory");
    options.clipboard_history = clipboard == L"on" ? InputModeOptions::ClipboardHistory::On
                              : clipboard == L"off" ? InputModeOptions::ClipboardHistory::Off
                                                    : InputModeOptions::ClipboardHistory::Ask;
    options.clipboard_retention_days = std::min<unsigned long>(
        parse_ulong(setting_value(text, L"clipboardRetentionDays"), 7), 3650);
    // Added in 0.14: no usage scene until the user chooses some.
    options.engine.domains = parse_usage_domains(setting_value(text, L"usageDomains"));
    // Added in 0.19.
    options.engine.emoji_candidates = parse_bool(setting_value(text, L"emojiCandidates"), true);
    // Added in 0.21 (本地英文).
    options.english_autocorrect = parse_bool(setting_value(text, L"englishAutocorrect"), true);
    // Added in 0.22.
    options.english_sentence = parse_bool(setting_value(text, L"englishSentence"), true);
    // Added in 0.22.1.
    options.english_ime = parse_bool(setting_value(text, L"englishIme"), true);
    const std::wstring switch_key = setting_value(text, L"imeSwitchKey");
    if (switch_key == L"alt+capslock" || switch_key == L"ctrl+capslock" || switch_key == L"ctrl+alt+space" || switch_key == L"off")
        options.ime_switch_key = switch_key;
    return options;
}

RuntimeInputModeStatus SettingsStore::load_runtime_input_mode_status() const {
    RuntimeInputModeStatus status;
    const std::wstring text = read_utf8_file(runtime_status_path());
    if (text.empty()) {
        return status;
    }
    status.schema_version = static_cast<unsigned int>(parse_ulong(setting_value(text, L"schemaVersion"), 0));
    if (status.schema_version != 1) {
        return RuntimeInputModeStatus{};
    }
    status.active = parse_bool(setting_value(text, L"active"), false);
    if (!parse_input_mode_strict(setting_value(text, L"mode"), &status.mode)) {
        return RuntimeInputModeStatus{};
    }
    status.source = setting_value(text, L"source");
    status.process_id = parse_ulong(setting_value(text, L"processId"), 0);
    status.thread_id = parse_ulong(setting_value(text, L"threadId"), 0);
    status.sequence = parse_ullong(setting_value(text, L"sequence"), 0);
    status.updated_at_utc_ms = parse_ullong(setting_value(text, L"updatedAtUtcMs"), 0);
    if (!status.active || status.updated_at_utc_ms == 0) {
        status.available = false;
        return status;
    }
    const unsigned long long now = runtime_status_current_utc_ms();
    const bool stale = now == 0 ||
                       status.updated_at_utc_ms > now + 5000ULL ||
                       now - status.updated_at_utc_ms > runtime_status_stale_after_ms();
    status.available = !stale && process_is_running(status.process_id);
    return status;
}

bool SettingsStore::save_options(const CandidateWindowOptions& candidate_options,
                                 const InputModeOptions& input_mode_options) const {
    if (!ensure_data_dir()) {
        return false;
    }

    std::wstring text;
    text += L"{\n";
    text += L"  \"candidateWindow\": {\n";
    text += L"    \"theme\": \"" + candidate_theme_mode_to_string(candidate_options.theme_mode) + L"\",\n";
    text += L"    \"showKeyHints\": ";
    text += candidate_options.show_key_hints ? L"true" : L"false";
    text += L",\n";
    text += L"    \"textSize\": \"" + candidate_text_size_to_string(candidate_options.text_size) + L"\",\n";
    text += L"    \"style\": \"" + candidate_style_to_string(candidate_options.style) + L"\",\n";
    text += L"    \"shuffle\": \"" + candidate_shuffle_to_string(candidate_options.shuffle) + L"\",\n";
    text += L"    \"shufflePool\": \"" + candidate_style_list_to_string(candidate_options.shuffle_pool) + L"\"\n";
    text += L"  },\n";
    text += L"  \"inputMode\": {\n";
    text += L"    \"shiftToggleEnabled\": ";
    text += input_mode_options.shift_toggle_enabled ? L"true" : L"false";
    text += L",\n    \"nextWordPrediction\": ";
    text += input_mode_options.prediction_enabled ? L"true" : L"false";
    text += L",\n    \"typoCorrection\": ";
    text += input_mode_options.engine.typo_correction ? L"true" : L"false";
    text += L",\n    \"mixedEnglish\": ";
    text += input_mode_options.engine.mixed_english ? L"true" : L"false";
    text += L",\n    \"fuzzyPinyin\": \"" + fuzzy_pinyin_to_string(input_mode_options.engine.fuzzy) + L"\"";
    text += L",\n    \"doublePinyin\": \"" + double_pinyin_to_string(input_mode_options.engine.double_pinyin) + L"\"";
    text += L",\n    \"usageDomains\": \"" + usage_domains_to_string(input_mode_options.engine.domains) + L"\"";
    text += L",\n    \"emojiCandidates\": ";
    text += input_mode_options.engine.emoji_candidates ? L"true" : L"false";
    text += L",\n    \"digitPeriod\": ";
    text += input_mode_options.digit_period ? L"true" : L"false";
    text += L",\n    \"digitPunctuation\": ";
    text += input_mode_options.digit_punctuation ? L"true" : L"false";
    text += L",\n    \"letterPunctuation\": ";
    text += input_mode_options.letter_punctuation ? L"true" : L"false";
    text += L",\n    \"codePunctuation\": ";
    text += input_mode_options.code_punctuation ? L"true" : L"false";
    text += L",\n    \"tabTranslate\": ";
    text += input_mode_options.tab_translate ? L"true" : L"false";
    text += L",\n    \"panelDoubleTab\": ";
    text += input_mode_options.panel_double_tab ? L"true" : L"false";
    text += L",\n    \"capsDoubleToggle\": ";
    text += input_mode_options.caps_double_toggle ? L"true" : L"false";
    text += L",\n    \"panelResident\": ";
    text += input_mode_options.panel_resident ? L"true" : L"false";
    text += L",\n    \"englishAutocorrect\": ";
    text += input_mode_options.english_autocorrect ? L"true" : L"false";
    text += L",\n    \"englishSentence\": ";
    text += input_mode_options.english_sentence ? L"true" : L"false";
    text += L",\n    \"englishIme\": ";
    text += input_mode_options.english_ime ? L"true" : L"false";
    text += L",\n    \"imeSwitchKey\": \"";
    text += input_mode_options.ime_switch_key;
    text += L"\"";
    text += L",\n    \"clipboardHistory\": \"";
    text += input_mode_options.clipboard_history == InputModeOptions::ClipboardHistory::On ? L"on"
          : input_mode_options.clipboard_history == InputModeOptions::ClipboardHistory::Off ? L"off" : L"ask";
    text += L"\",\n    \"clipboardRetentionDays\": " + std::to_wstring(input_mode_options.clipboard_retention_days);
    text += L"\n";
    text += L"  }\n";
    text += L"}\n";
    return write_utf8_file_atomic(settings_path(), text);
}

bool SettingsStore::save_candidate_options(const CandidateWindowOptions& options) const {
    return save_options(options, load_input_mode_options());
}

bool SettingsStore::save_input_mode_options(const InputModeOptions& options) const {
    return save_options(load_candidate_options(), options);
}

bool SettingsStore::save_runtime_input_mode_status(const RuntimeInputModeStatus& status) const {
    if (!ensure_data_dir()) {
        return false;
    }

    std::wstring text;
    text += L"{\n";
    text += L"  \"schemaVersion\": 1,\n";
    text += L"  \"active\": ";
    text += status.active ? L"true" : L"false";
    text += L",\n";
    text += L"  \"mode\": \"" + input_mode_to_string(status.mode) + L"\",\n";
    text += L"  \"source\": \"" + status.source + L"\",\n";
    text += L"  \"processId\": ";
    text += std::to_wstring(status.process_id);
    text += L",\n";
    text += L"  \"threadId\": ";
    text += std::to_wstring(status.thread_id);
    text += L",\n";
    text += L"  \"sequence\": ";
    text += std::to_wstring(status.sequence);
    text += L",\n";
    text += L"  \"updatedAtUtcMs\": ";
    text += std::to_wstring(status.updated_at_utc_ms);
    text += L"\n";
    text += L"}\n";

    return write_utf8_file_atomic(runtime_status_path(), text);
}

bool SettingsStore::clear_learning_data() const {
    const std::wstring path = learning_data_path();
    if (DeleteFileW(path.c_str())) {
        return true;
    }
    const DWORD error = GetLastError();
    return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND;
}

}  // namespace localpinyin
