#pragma once
#include "inventory.hpp"
#include <shobjidl.h>
constexpr UINT PREPARED = WM_APP + 4, SCANNED = WM_APP + 5;
bool managerReady = false, discovering = false;
thread discovery;
atomic_bool closing = false;
set<S> removedDuringScan;
S quote(const S &value) {
    if (value.find_first_of(L"\"\n\r") != S::npos || value.ends_with(L"\\"))
        throw S(tr(L"Invalid argument"));
    return L"\"" + value + L"\"";
}
DWORD managerCommand(const S &args, const S &logName, DWORD timeout = INFINITE) {
    return launch(winget, quote(winget.wstring()) + L" " + args, logName, timeout);
}
bool managerCheck() {
    return GetFileAttributesW(winget.c_str()) != INVALID_FILE_ATTRIBUTES &&
           managerCommand(L"--version", L"winget-version", 9000) == 0;
}
bool ensureManager() {
    if (managerCheck())
        return true;
    auto ps = known(FOLDERID_System) / L"WindowsPowerShell/v1.0/powershell.exe";
    auto body = wide(string(resource(14)));
    if (body.empty() || body.find('"') != S::npos)
        return false;
#ifndef UI_TEST
    launch(ps, quote(ps.wstring()) + L" -NoProfile -NonInteractive -Command \"" + body + L"\"",
           L"winget-setup");
#endif
    return managerCheck();
}
set<S> packageIDs(const S &data) {
    set<S> ids;
    for (auto &line : split(data, L'\n')) {
        auto key = line.find(L"\"PackageIdentifier\"");
        if (key == S::npos)
            continue;
        auto start = line.find(L'"', key + 19);
        if (start == S::npos)
            continue;
        auto end = line.find(L'"', start + 1);
        if (end == S::npos)
            continue;
        ids.insert(lower(line.substr(start + 1, end - start - 1)));
    }
    return ids;
}
void startDiscovery(HWND target) {
    if (discovering)
        return;
    discovering = true;
    removedDuringScan.clear();
    discovery = thread([target] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        bool ok = false;
        set<S> ids;
        try {
            ok = ensureManager();
            PostMessageW(target, PREPARED, ok, 0);
            if (ok && !closing) {
                auto tag = L"inventory-" + to_wstring(GetCurrentProcessId());
                auto path = logdir / (tag + L".json");
                auto rc = managerCommand(L"export --output " + quote(path.wstring()) +
                                             L" --source winget --disable-interactivity",
                                         tag, 60000);
                if (rc == 0)
                    ids = packageIDs(readText(path));
                DeleteFileW(path.c_str());
                DeleteFileW((logdir / (tag + L".log")).c_str());
            }
        } catch (...) {
        }
        CoUninitialize();
        auto result = new set<S>(move(ids));
        if (!PostMessageW(target, SCANNED, ok, LPARAM(result)))
            delete result;
    });
}
bool isUnmanaged(const Presence &p) {
    return p.installed && p.portableFolder && p.display.empty() && p.appx.empty() && p.matched.empty();
}
bool windowsFeature(const Item &a) {
    return a.id == L"Microsoft.DotNet.Framework.Runtime" || a.name == L".NET Framework 3.5";
}
S uninstallArgs(const Item &a, const Presence &p) {
    if (!p.installed)
        throw S(tr(L"App not found"));
    S args = L"uninstall ";
    if (!p.code.empty() && p.code.front() == L'{' && p.code.back() == L'}' && p.code.size() == 38)
        args += L"--product-code " + quote(p.code);
    else if (!p.display.empty())
        args += L"--name " + quote(p.display) + L" --exact";
    else if (!p.matched.empty() && token(p.matched, L"+"))
        args += L"--id " + quote(p.matched) + L" --exact";
    else if (a.kind == Store)
        args += L"--id " + quote(a.id.substr(6)) + L" --source msstore --exact";
    else if (a.kind == Package && token(a.id, L"+") && !isRuntimeArch(a.id))
        args += L"--id " + quote(a.id) + L" --exact";
    else
        throw S(tr(L"No exact package ID"));
    if (!p.matched.empty() && p.location.parent_path() == roots.at(L'L') / L"Microsoft/WinGet/Packages")
        args += L" --purge";
    return args + L" --disable-interactivity --accept-source-agreements";
}
bool plainPath(const fs::path &root, const fs::path &path) {
    if (root.empty() || !root.is_absolute() || !path.is_absolute())
        return false;
    auto rootAttrs = GetFileAttributesW(root.c_str());
    if (rootAttrs == INVALID_FILE_ATTRIBUTES || !(rootAttrs & FILE_ATTRIBUTE_DIRECTORY) ||
        (rootAttrs & FILE_ATTRIBUTE_REPARSE_POINT))
        return false;
    auto rel = path.lexically_relative(root);
    if (rel.empty() || rel.is_absolute())
        return false;
    fs::path parent = root;
    for (const auto &piece : rel) {
        if (piece == L"." || piece == L"..")
            return false;
        parent /= piece;
        DWORD at = GetFileAttributesW(parent.c_str());
        if (at == INVALID_FILE_ATTRIBUTES || (at & FILE_ATTRIBUTE_REPARSE_POINT))
            return false;
    }
    return true;
}
// Only explicitly confirmed app-owned cache directories, never profile roots.
vector<fs::path> leftoverCaches(const Item &a) {
    static const map<S, V> cache = {
        {L"Google.Chrome",
         {L"L/Google/Chrome/User Data/Default/Cache", L"L/Google/Chrome/User Data/Default/Code Cache",
          L"L/Google/Chrome/User Data/ShaderCache"}},
        {L"Brave.Brave",
         {L"L/BraveSoftware/Brave-Browser/User Data/Default/Cache",
          L"L/BraveSoftware/Brave-Browser/User Data/Default/Code Cache",
          L"L/BraveSoftware/Brave-Browser/User Data/ShaderCache"}},
        {L"Yandex.Browser",
         {L"L/Yandex/YandexBrowser/User Data/Default/Cache",
          L"L/Yandex/YandexBrowser/User Data/Default/Code Cache"}},
        {L"Valve.Steam", {L"L/Steam/htmlcache"}},
        {L"Spotify.Spotify", {L"L/Spotify/Browser/Cache", L"L/Spotify/Browser/Code Cache"}},
        {L"Telegram.TelegramDesktop", {L"A/Telegram Desktop/tdata/user_data/cache"}}};
    V paths;
    if (cache.contains(a.id))
        paths = cache.at(a.id);
    static const map<S, S> electron = {
        {L"Discord.Discord", L"discord"},    {L"Microsoft.VisualStudioCode", L"Code"},
        {L"Anysphere.Cursor", L"Cursor"},    {L"SlackTechnologies.Slack", L"Slack"},
        {L"Obsidian.Obsidian", L"obsidian"}, {L"Figma.Figma", L"Figma"},
        {L"Notion.Notion", L"Notion"},       {L"Anthropic.Claude", L"Claude"}};
    if (electron.contains(a.id))
        for (auto name : {L"Cache", L"Code Cache", L"GPUCache", L"CachedData"})
            paths.push_back(L"A/" + electron.at(a.id) + L"/" + name);
    vector<fs::path> found;
    for (auto &entry : paths) {
        auto root = roots.at(entry[0]);
        auto dir = root / entry.substr(2);
        if (isFolder(dir) && plainPath(root, dir))
            found.push_back(dir);
    }
    return found;
}
// Only application-specific folders. Never target a publisher, game library,
// cloud sync root or a location supplied by an uninstall registry entry.
vector<fs::path> leftoverSettings(const Item &a) {
    static const map<S, V> programs = {
        {L"Google.Chrome", {L"L/Google/Chrome", L"P/Google/Chrome", L"X/Google/Chrome"}},
        {L"Brave.Brave",
         {L"L/BraveSoftware/Brave-Browser", L"P/BraveSoftware/Brave-Browser",
          L"X/BraveSoftware/Brave-Browser"}},
        {L"Mozilla.Firefox",
         {L"L/Mozilla/Firefox", L"A/Mozilla/Firefox", L"P/Mozilla Firefox", L"X/Mozilla Firefox"}},
        {L"Opera.Opera",
         {L"L/Opera Software/Opera Stable", L"A/Opera Software/Opera Stable", L"L/Programs/Opera"}},
        {L"Vivaldi.Vivaldi", {L"L/Vivaldi"}},
        {L"Yandex.Browser", {L"L/Yandex/YandexBrowser", L"P/Yandex/YandexBrowser"}},
        {L"Discord.Discord", {L"L/Discord", L"A/discord"}},
        {L"Telegram.TelegramDesktop", {L"A/Telegram Desktop"}},
        {L"RadolynLabs.AyuGramDesktop", {L"A/AyuGram Desktop"}},
        {L"Zoom.Zoom", {L"A/Zoom", L"L/Zoom"}},
        {L"SlackTechnologies.Slack", {L"L/slack", L"A/Slack"}},
        {L"OpenWhisperSystems.Signal", {L"L/Programs/signal-desktop", L"A/Signal"}},
        {L"7zip.7zip", {L"P/7-Zip", L"X/7-Zip"}},
        {L"RARLab.WinRAR", {L"A/WinRAR", L"P/WinRAR", L"X/WinRAR"}},
        {L"voidtools.Everything", {L"A/Everything", L"L/Everything", L"P/Everything"}},
        {L"Microsoft.PowerToys", {L"L/Microsoft/PowerToys", L"L/PowerToys", L"P/PowerToys"}},
        {L"VideoLAN.VLC", {L"A/vlc", L"L/vlc", L"P/VideoLAN/VLC", L"X/VideoLAN/VLC"}},
        {L"Spotify.Spotify", {L"L/Spotify", L"A/Spotify"}},
        {L"AIMP.AIMP", {L"A/AIMP", L"P/AIMP", L"X/AIMP"}},
        {L"Figma.Figma", {L"L/Figma", L"A/Figma"}},
        {L"OBSProject.OBSStudio", {L"A/obs-studio", L"P/obs-studio"}},
        {L"SumatraPDF.SumatraPDF", {L"L/SumatraPDF", L"P/SumatraPDF"}},
        {L"Obsidian.Obsidian", {L"L/Programs/Obsidian", L"A/obsidian"}},
        {L"Notion.Notion", {L"L/Programs/Notion", L"A/Notion"}},
        {L"qBittorrent.qBittorrent", {L"L/qBittorrent", L"A/qBittorrent", L"P/qBittorrent"}},
        {L"Microsoft.VisualStudioCode", {L"L/Programs/Microsoft VS Code", L"A/Code", L"P/Microsoft VS Code"}},
        {L"Anysphere.Cursor", {L"L/Programs/cursor", L"A/Cursor"}},
        {L"Notepad++.Notepad++", {L"P/Notepad++", L"X/Notepad++", L"A/Notepad++"}},
        {L"GitHub.GitHubDesktop", {L"L/GitHubDesktop", L"A/GitHub Desktop"}},
        {L"Anthropic.Claude", {L"L/Claude", L"A/Claude"}},
        {L"Bandisoft.Bandizip", {L"L/Bandizip", L"P/Bandizip"}},
        {L"WinMerge.WinMerge", {L"A/WinMerge", L"P/WinMerge", L"X/WinMerge"}},
        {L"GIMP.GIMP.3", {L"A/GIMP/3.0", L"P/GIMP 3"}},
        {L"Inkscape.Inkscape", {L"A/inkscape", L"P/Inkscape"}},
        {L"Audacity.Audacity", {L"A/audacity", L"L/Audacity", L"P/Audacity"}},
        {L"HandBrake.HandBrake", {L"A/HandBrake", L"P/HandBrake"}},
        {L"KDE.Krita", {L"A/krita", L"L/krita", L"P/Krita (x64)"}},
        {L"Greenshot.Greenshot", {L"A/Greenshot", L"P/Greenshot", L"X/Greenshot"}},
        {L"ShareX.ShareX", {L"P/ShareX"}},
        {L"TeamViewer.TeamViewer", {L"A/TeamViewer", L"L/TeamViewer", L"P/TeamViewer", L"X/TeamViewer"}},
        {L"AnyDesk.AnyDesk", {L"A/AnyDesk", L"X/AnyDesk"}},
        {L"WiresharkFoundation.Wireshark", {L"A/Wireshark", L"P/Wireshark"}},
        {L"Transmission.Transmission", {L"L/transmission", L"P/Transmission"}}};
    vector<fs::path> found;
    if (!programs.contains(a.id))
        return found;
    for (const auto &spec : programs.at(a.id)) {
        const fs::path &root = roots.at(spec[0]);
        auto path = root / spec.substr(2);
        if (isFolder(path) && plainPath(root, path))
            found.push_back(path.make_preferred());
    }
    return found;
}
// User settings only. Do not treat a registry match as a path to executables.
S settingsKey(const Item &a) {
    static const map<S, S> keys = {{L"7zip.7zip", L"7-Zip"},
                                   {L"RARLab.WinRAR", L"WinRAR"},
                                   {L"VideoLAN.VLC", L"VideoLAN\\VLC"},
                                   {L"Google.Chrome", L"Google\\Chrome"},
                                   {L"Brave.Brave", L"BraveSoftware\\Brave-Browser"},
                                   {L"Yandex.Browser", L"Yandex\\YandexBrowser"},
                                   {L"Mozilla.Firefox", L"Mozilla\\Firefox"},
                                   {L"Opera.Opera", L"Opera Software\\Opera Stable"},
                                   {L"SumatraPDF.SumatraPDF", L"SumatraPDF"},
                                   {L"voidtools.Everything", L"voidtools\\Everything"},
                                   {L"Notepad++.Notepad++", L"Notepad++"}};
    if (!keys.contains(a.id))
        return {};
    auto key = L"Software\\" + keys.at(a.id);
    HKEY result = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, key.c_str(), REG_OPTION_OPEN_LINK, KEY_READ, &result) !=
        ERROR_SUCCESS)
        return {};
    DWORD type = 0;
    RegQueryValueExW(result, L"SymbolicLinkValue", nullptr, &type, nullptr, nullptr);
    RegCloseKey(result);
    return type == REG_LINK ? L"" : key;
}
bool recyclePath(HWND owner, const fs::path &path) {
    // IFileOperation requests the Recycle Bin. Windows can prompt on unsupported volumes.
    IFileOperation *operation = nullptr;
    IShellItem *entry = nullptr;
    if (FAILED(
            CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&operation))))
        return false;
    auto hr = SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&entry));
    BOOL aborted = TRUE;
    if (SUCCEEDED(hr)) {
        operation->SetOwnerWindow(owner);
        hr = operation->SetOperationFlags(FOFX_RECYCLEONDELETE | FOF_ALLOWUNDO | FOF_NORECURSEREPARSE);
        if (SUCCEEDED(hr))
            hr = operation->DeleteItem(entry, nullptr);
        if (SUCCEEDED(hr))
            hr = operation->PerformOperations();
        if (SUCCEEDED(hr))
            hr = operation->GetAnyOperationsAborted(&aborted);
        entry->Release();
    }
    operation->Release();
    return SUCCEEDED(hr) && !aborted;
}
