#pragma once

// The packaged program defaults to English. Translations have static lifetimes,
// including the embedded separators used by the Windows file dialog.
atomic_bool russian = false;
const auto &dictionary() {
    static const map<wstring_view, const wchar_t *, less<>> messages = {
#include "locales/ru.inc"
    };
    return messages;
}
const wchar_t *translation(const wchar_t *english) {
    const auto &messages = dictionary();
    auto it = messages.find(english);
    return it == messages.end() ? english : it->second;
}
const wchar_t *tr(const wchar_t *english) {
    return russian ? translation(english) : english;
}
S localized(const S &value) {
    return tr(value.c_str());
}
void readLanguage() {
#ifndef UI_TEST
    auto value = trim(readText(logdir.parent_path() / L"language.txt"));
    russian = value == L"ru" || (value.empty() && !resource(17).empty());
#endif
}
void switchLanguage() {
    russian = !russian;
#ifndef UI_TEST
    auto root = logdir.parent_path();
    if (root.empty() || !root.is_absolute())
        return;
    error_code ec;
    fs::create_directories(root, ec);
    if (!ec) {
        ofstream preferences(root / L"language.txt", ios::binary);
        preferences << (russian ? "ru" : "en");
    }
#endif
}

// Keep the outcome and the WinGet code when the user changes languages.
S translatedStatus(const S &status) {
    if (status.empty())
        return {};
    auto end = status.find(L" · 0x");
    auto key = status.substr(0, end);
    auto suffix = end == S::npos ? L"" : status.substr(end);
    if (russian)
        return localized(key) + suffix;
    for (const auto &[english, other] : dictionary()) {
        if (key == other)
            return S(english) + suffix;
    }
    return status;
}
