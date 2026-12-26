#pragma once
#include "engine.hpp"
struct Presence {
    bool installed = false;
    fs::path location, file;
    S display, code, appx, matched;
    bool portableFolder = false;
    DWORD kb = 0;
    bool available() const { return installed || !file.empty(); }
};
struct Rule {
    V paths, names;
    S package;
};
struct Record {
    S title, key, version, folder, icon, uninstaller;
    DWORD size;
};
struct Inventory {
    vector<Record> programs;
    map<S, fs::path> packages;
    map<S, fs::path> portable;
};
map<S, Rule> rules;
map<S, int> estimates;
map<wchar_t, fs::path> roots;
vector<Presence> state;
set<S> exported;
S regString(HKEY h, const wchar_t *name) {
    wchar_t text[4096]{};
    DWORD bytes = sizeof(text);
    if (RegGetValueW(h, nullptr, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, text, &bytes) !=
        ERROR_SUCCESS)
        return {};
    return trim(text);
}
DWORD regNumber(HKEY h, const wchar_t *sub, const wchar_t *name) {
    DWORD val = 0, sz = sizeof(val);
    RegGetValueW(h, sub, name, RRF_RT_REG_DWORD, nullptr, &val, &sz);
    return val;
}
template <class F> void enumKeys(HKEY baseKey, const wchar_t *key, REGSAM view, F fn) {
    HKEY h;
    if (RegOpenKeyExW(baseKey, key, 0, KEY_READ | view, &h) != ERROR_SUCCESS)
        return;
    wchar_t buf[512];
    for (DWORD n = 0; RegEnumKeyW(h, n, buf, 512) == ERROR_SUCCESS; n++) {
        HKEY child;
        if (RegOpenKeyExW(h, buf, 0, KEY_READ | view, &child) == ERROR_SUCCESS) {
            fn(child, S(buf));
            RegCloseKey(child);
        }
    }
    RegCloseKey(h);
}
bool isFile(const fs::path &path) {
    error_code ec;
    return !path.empty() && fs::is_regular_file(path, ec);
}
bool isFolder(const fs::path &path) {
    error_code ec;
    return !path.empty() && fs::is_directory(path, ec);
}
void initDetection() {
    roots = {{L'W', known(FOLDERID_Windows)},
             {L'P', known(FOLDERID_ProgramFiles)},
             {L'X', known(FOLDERID_ProgramFilesX86)},
             {L'L', known(FOLDERID_LocalAppData)},
             {L'A', known(FOLDERID_RoamingAppData)},
             {L'U', known(FOLDERID_Profile)},
             {L'S', softwareRoot},
             {L'C', L"C:/"}};
    for (auto row : split(wide(string(resource(15))), L'\n')) {
        auto fields = split(trim(row), '|');
        if (fields.size() != 2)
            continue;
        estimates[fields[0]] = _wtoi(fields[1].c_str());
    }
    for (auto row : split(wide(string(resource(16))), L'\n')) {
        auto fields = split(trim(row), '|');
        if (fields.empty() || fields[0].starts_with(L"#"))
            continue;
        fields.resize(4);
        auto &rule = rules[fields[0]];
        rule.paths = split(fields[1], ';');
        rule.names = split(lower(fields[2]), ';');
        rule.package = lower(fields[3]);
    }
    state.resize(items.size());
}
Inventory snapshot() {
    Inventory data;
#ifdef UI_TEST
    // Deterministic test registrations. Never read the host's app list for screenshots.
    for (auto name : {L"Google Chrome", L"Brave", L"Microsoft Edge", L"Zoom", L"VLC media player",
                      L"Microsoft Visual C++ v14 Redistributable (x64) - 14.52.37025",
                      L"Microsoft Visual C++ v14 Redistributable (x86) - 14.52.37025",
                      L"Microsoft Windows Desktop Runtime - 8.0.21 (x64)"})
        data.programs.push_back({name, name, {}, base.wstring(), {}, {}, 0});
    return data;
#endif
    for (auto baseKey : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER})
        for (auto view : {KEY_WOW64_64KEY, KEY_WOW64_32KEY})
            enumKeys(baseKey, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall", view,
                     [&](HKEY h, const S &key) {
                         S t = regString(h, L"DisplayName");
                         if (t.empty())
                             return;
                         data.programs.push_back(
                             {t, key, regString(h, L"DisplayVersion"), regString(h, L"InstallLocation"),
                              regString(h, L"DisplayIcon"), regString(h, L"UninstallString"),
                              regNumber(h, nullptr, L"EstimatedSize")});
                     });
    // Prefer the whole product over an internal MSI belonging to its installer.
    stable_partition(data.programs.begin(), data.programs.end(),
                     [](const Record &r) { return lower(r.title).find(L"minimum runtime") == S::npos; });
    enumKeys(HKEY_CURRENT_USER,
             L"Software\\Classes\\Local "
             L"Settings\\Software\\Microsoft\\Windows\\CurrentVersion\\AppModel\\Repository\\Packages",
             0, [&](HKEY h, S name) {
                 data.packages[lower(name.substr(0, name.find('_')))] = regString(h, L"PackageRootFolder");
             });
    error_code ec;
    for (auto &entry : fs::directory_iterator(roots.at(L'L') / L"Microsoft/WinGet/Packages", ec)) {
        auto name = lower(entry.path().filename().wstring());
        auto k = name.find(L"_microsoft.winget.source");
        if (k != S::npos)
            data.portable[name.substr(0, k)] = entry.path();
    }
    return data;
}
bool sameProduct(const S &title, const S &prefix) {
    if (prefix.empty() || !title.starts_with(prefix))
        return false;
    if (title.size() == prefix.size())
        return true;
    auto rest = trim(title.substr(prefix.size()));
    return !rest.empty() && (iswdigit(rest[0]) || rest[0] == '(' || rest.starts_with(L"version ") ||
                             (rest[0] == 'v' && rest.size() > 1 && iswdigit(rest[1])));
}
bool isRuntimeArch(const S &id) {
    return id.starts_with(L"Microsoft.DotNet.DesktopRuntime.") ||
           id.starts_with(L"Microsoft.DotNet.AspNetCore.");
}
bool matches(const Item &a, const Rule &rule, const Record &r) {
    const S &id = a.id;
    S title = lower(r.title);
    if (lower(r.key) == lower(id) && a.kind == Package && !isRuntimeArch(id))
        return true;
    if (id.starts_with(L"Microsoft.VCRedist.")) {
        S ver = split(id, '.')[2];
        if (ver == L"2015+")
            ver = L"v14";
        bool arch = title.find(L"x64") != S::npos;
        if (arch != id.ends_with(L"x64") || title.find(L"arm") != S::npos)
            return false;
        return (title.starts_with(L"microsoft visual c++ " + ver + L" ") ||
                (ver == L"v14" && title.starts_with(L"microsoft visual c++ 2015-"))) &&
               (title.find(L"redistributable") != S::npos || title.find(L"minimum runtime") != S::npos);
    }
    if (isRuntimeArch(id)) {
        S ver = id.substr(id.rfind('.') + 1);
        ver = ver.substr(0, ver.find('@'));
        if (ver == L"3_1")
            ver = L"3.1";
        if (title.find(id.ends_with(L"@x86") ? L"(x86)" : L"(x64)") == S::npos)
            return false;
        if (id.starts_with(L"Microsoft.DotNet.AspNetCore."))
            return title.starts_with(L"microsoft asp.net core " + ver + L".") &&
                   title.find(L"shared framework") != S::npos;
        return title.starts_with(L"microsoft windows desktop runtime - " + ver + L".");
    }
    if (id.starts_with(L"OpenJS.NodeJS.")) {
        auto ver = id.substr(id.rfind('.') + 1);
        return title == L"node.js" &&
               (ver == L"LTS" ? r.version.starts_with(L"26.") : r.version.starts_with(ver + L"."));
    }
    if (id.starts_with(L"Python.Python.")) {
        auto start = L"python " + a.name.substr(7, 4) + L".";
        if (!title.starts_with(start))
            return false;
        auto tail = title.substr(start.size());
        auto end = tail.find_first_not_of(L"0123456789");
        if (end == 0)
            return false;
        S arch = end == S::npos ? L"" : trim(tail.substr(end));
        return id.ends_with(L"@x86") ? arch == L"(32-bit)" : (arch.empty() || arch == L"(64-bit)");
    }
    if (id.starts_with(L"Amazon.") || id.starts_with(L"EclipseAdoptium.")) {
        auto v = split(id, '.');
        S kind = id.find(L".JDK") != S::npos ? L"jdk" : L"jre";
        bool is32 = title.find(L"x86") != S::npos || title.find(L"32-bit") != S::npos;
        return title.find(id.starts_with(L"Amazon.") ? L"corretto" : L"temurin") != S::npos &&
               title.find(kind) != S::npos && is32 == id.ends_with(L"@x86") &&
               r.version.starts_with(v[2] + L".");
    }
    if (a.name == L"XNA 4")
        return title.starts_with(L"microsoft xna framework redistributable 4.0");
    if (a.name == L"R")
        return title.starts_with(L"r for windows ");
    if (a.name == L"Roblox")
        return title == L"roblox" || title.starts_with(L"roblox player");
    if (a.name == L"Office LTSC")
        return title.starts_with(L"microsoft office ltsc");
    if (a.name == L"Visio LTSC")
        return title.starts_with(L"microsoft visio ltsc");
    if (a.name == L".NET SDK 8")
        return title.starts_with(L"microsoft .net sdk 8.");
    if (a.name == L"Java 8")
        return title.starts_with(L"java 8 update ");
    if (sameProduct(title, lower(a.name)))
        return true;
    for (auto &n : rule.names)
        if (sameProduct(title, n))
            return true;
    return false;
}
fs::path installDir(S command, bool plain = false) {
    if (command.empty())
        return {};
    if (command.front() == '"')
        command = command.substr(1, command.find('"', 1) - 1);
    else if (!plain) {
        auto pos = lower(command).find(L".exe");
        if (pos == S::npos)
            return {};
        command.resize(pos + 4);
    }
    fs::path p = command;
    if (!p.is_absolute() || command.starts_with(L"\\\\"))
        return {};
    if (!plain)
        p = p.parent_path();
    auto s = lower(p.wstring());
    if (s.find(L"package cache") != S::npos || s.find(L"windows\\system") != S::npos ||
        s.find(L"windows\\syswow64") != S::npos || s.find(L"installer2\\") != S::npos ||
        s.find(L"windows\\installer") != S::npos)
        return {};
    return isFolder(p) ? p : fs::path{};
}
// A missing folder on a fixed local volume is different from an unplugged drive
// or a WindowsApps directory with restricted permissions.
bool missingLocal(const S &value, bool icon = false) {
    if (value.empty())
        return false;
    S raw = value.front() == L'"' ? value.substr(1, value.find('"', 1) - 1) : value;
    if (icon) {
        auto end = lower(raw).find(L".exe");
        if (end == S::npos)
            return false;
        raw.resize(end + 4);
    }
    fs::path path = raw;
    if (!path.is_absolute() || raw.starts_with(L"\\") ||
        GetDriveTypeW(path.root_path().c_str()) != DRIVE_FIXED)
        return false;
    if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES)
        return false;
    auto err = GetLastError();
    return err == ERROR_PATH_NOT_FOUND || err == ERROR_FILE_NOT_FOUND;
}
S filePattern(const Item &a) {
    if (a.id.starts_with(L"gh:crmne/spotifast/"))
        return L"spotifast-*-x86_64-pc-windows-msvc.msi";
    if (a.id.starts_with(L"gh:aliumutidiz/frame-rust/"))
        return L"frame-rust-*-win64-portable.zip";
    if (a.kind == GitHub)
        return a.id.substr(a.id.rfind('/') + 1);
    if (a.kind != Direct)
        return {};
    if (a.id.starts_with(L"url:https://api.adoptium.net/"))
        return a.id.find(L"/jre/") != S::npos ? L"Temurin8-JRE-x86.zip" : L"Temurin8-JDK-x86.zip";
    return a.id.substr(a.id.rfind('/') + 1);
}
fs::path foundDownload(const Item &a) {
    S pattern = filePattern(a);
    if (pattern.empty() || downloads.empty())
        return {};
    error_code ec;
    fs::path found;
    for (auto &e : fs::directory_iterator(downloads, ec)) {
        if (PathMatchSpecW(e.path().filename().c_str(), pattern.c_str()) && isFile(e.path()) &&
            e.file_size(ec) > 0 && !ec)
            found = e.path();
    }
    return found;
}
Presence detect(const Item &a, const Inventory &inv, const set<S> &ids) {
    Presence p;
    static const Rule empty;
    const auto &rule = rules.contains(a.name) ? rules.at(a.name) : empty;
    p.file = foundDownload(a);
    if (!rule.package.empty() && inv.packages.contains(rule.package)) {
        p.installed = true;
        p.appx = rule.package;
        p.location = inv.packages.at(rule.package);
    }
    bool stale = false;
    for (auto &r : inv.programs)
        if (matches(a, rule, r)) {
            if ((missingLocal(r.folder) && (r.icon.empty() || missingLocal(r.icon, true))) ||
                (r.folder.empty() && missingLocal(r.icon, true) && missingLocal(r.uninstaller, true))) {
                stale = true;
                continue;
            }
            p.installed = true;
            p.display = r.title;
            p.kb = r.size;
            if (!r.uninstaller.empty())
                p.code = r.key;
            auto dir = installDir(r.folder, true);
            if (dir.empty())
                dir = installDir(r.icon);
            if (dir.empty())
                dir = installDir(r.uninstaller);
            if (!dir.empty())
                p.location = dir;
            break;
        }
    if (!stale && !isRuntimeArch(a.id) && !a.id.starts_with(L"Python.Python.") &&
        !a.id.starts_with(L"EclipseAdoptium.") && !a.id.starts_with(L"Amazon.") &&
        a.id != L"Microsoft.DirectX") {
        S id = lower(a.id);
        if (id == L"google.chrome" && ids.contains(L"google.chrome.exe"))
            p.matched = L"Google.Chrome.EXE";
        else if ((id == L"mozilla.firefox" || id == L"mozilla.thunderbird") && ids.contains(id + L".ru"))
            p.matched = a.id + L".ru";
        else if (ids.contains(id))
            p.matched = a.id;
        if (!p.matched.empty())
            p.installed = true;
    }
    if (inv.portable.contains(lower(a.id)) && p.location.empty()) {
        p.location = inv.portable.at(lower(a.id));
        p.installed = true;
    }
    if (a.id == L"OpenAI.ChatGPT" && p.installed && p.location.empty() &&
        inv.packages.contains(L"openai.codex")) {
        p.location = inv.packages.at(L"openai.codex");
        p.appx = L"openai.codex";
    }
    for (auto &entry : rule.paths) {
        if (entry.size() < 3)
            continue;
        for (auto key :
             {entry.front(), entry.front() == L'P' && !a.id.starts_with(L"Python.Python.") ? L'X' : L'-'}) {
            if (key == '-' || !roots.contains(key) || roots.at(key).empty())
                continue;
            auto path = roots.at(key) / entry.substr(2);
            if (key == L'S' && isFile(base / L"software" / entry.substr(2)))
                path = base / L"software" / entry.substr(2);
            if (isFile(path)) {
                p.installed = true;
                if (p.location.empty()) {
                    p.location = path.parent_path();
                    p.portableFolder =
                        key == L'S' && p.display.empty() && p.appx.empty() && p.matched.empty();
                }
                break;
            }
        }
    }
    if (a.id == L"Microsoft.DotNet.Framework.Runtime" &&
        regNumber(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\NET Framework Setup\\NDP\\v4\\Full",
                  L"Release") >= 533320) {
        p.installed = true;
        p.location = known(FOLDERID_Windows) / L"Microsoft.NET/Framework64/v4.0.30319";
    }
    if (isRuntimeArch(a.id)) {
        auto prefix = a.id.starts_with(L"Microsoft.DotNet.AspNetCore.") ? L"Microsoft.AspNetCore.App"
                                                                        : L"Microsoft.WindowsDesktop.App";
        auto dir = roots.at(a.id.ends_with(L"@x86") ? L'X' : L'P') / L"dotnet/shared" / prefix;
        S ver = a.id.substr(a.id.rfind('.') + 1);
        ver = ver.substr(0, ver.find('@'));
        if (ver == L"3_1")
            ver = L"3.1";
        error_code ec;
        for (auto &sub : fs::directory_iterator(dir, ec))
            if (sub.path().filename().wstring().starts_with(ver + L".") &&
                isFile(sub.path() / (S(prefix) + L".deps.json"))) {
                p.installed = true;
                if (p.location.empty() || p.display.find(sub.path().filename().wstring()) != S::npos)
                    p.location = sub.path();
                if (p.display.find(sub.path().filename().wstring()) != S::npos)
                    break;
            }
    }
    if (a.id == L"Microsoft.DirectX") {
        auto lib = known(FOLDERID_System);
        p.installed =
            isFile(lib / L"D3DX9_43.dll") && isFile(lib / L"XINPUT1_3.dll") && isFile(lib / L"XAudio2_7.dll");
        if (p.installed)
            p.location = lib;
    }
    if (p.installed && p.location.empty()) {
        auto folder = [&](fs::path path) {
            if (isFolder(path))
                p.location = path;
        };
        if (a.id.starts_with(L"Microsoft.VCRedist.")) {
            if (a.id.starts_with(L"Microsoft.VCRedist.200"))
                folder(known(FOLDERID_Windows) / L"WinSxS");
            else
                folder(known(FOLDERID_Windows) / (a.id.ends_with(L"x86") ? L"SysWOW64" : L"System32"));
        }
        if (a.id.starts_with(L"OpenJS.NodeJS."))
            folder(roots.at(L'P') / L"nodejs");
        if (a.id == L"Microsoft.XNARedist")
            folder(roots.at(L'X') / L"Microsoft XNA");
        if (a.id == L"Microsoft.GameInput")
            folder(roots.at(L'P') / L"Microsoft GameInput");
        if (a.id == L"Microsoft.VSTOR")
            folder(roots.at(L'P') / L"Common Files/Microsoft Shared/VSTO");
        if (a.id == L"Microsoft.DotNet.SDK.8") {
            auto sdk = roots.at(L'P') / L"dotnet/sdk";
            folder(sdk);
            error_code ec;
            for (auto &d : fs::directory_iterator(sdk, ec))
                if (d.path().filename().wstring().starts_with(L"8.") && isFile(d.path() / L"dotnet.dll")) {
                    folder(d.path());
                    break;
                }
        }
    }
    p.location.make_preferred();
    p.file.make_preferred();
    return p;
}
