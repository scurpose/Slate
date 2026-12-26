#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <objidl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <string>
#include <vector>
#include <algorithm>
#include <set>
#include <map>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <atomic>
#include <memory>
using namespace std;
namespace fs = std::filesystem;
using S = wstring;
using V = vector<S>;
S wide(const string &s) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
    S w(n, 0);
    if (n)
        MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}
string utf(const S &w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr);
    string s(n, 0);
    if (n)
        WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}
S lower(S s) {
    CharLowerBuffW(s.data(), DWORD(s.size()));
    return s;
}
V split(S s, wchar_t c) {
    wistringstream f(s);
    S t;
    V v;
    while (getline(f, t, c))
        v.push_back(t);
    return v;
}
S trim(S s) {
    auto a = s.find_first_not_of(L" \r\t\n\ufeff");
    return a == S::npos ? L"" : s.substr(a, s.find_last_not_of(L" \r\t\n") - a + 1);
}
string_view resource(int id) {
    auto r = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!r)
        return {};
    return {(const char *)LockResource(LoadResource(nullptr, r)), SizeofResource(nullptr, r)};
}
S readText(fs::path p) {
    ifstream f(p, ios::binary | ios::ate);
    if (!f || f.tellg() > 1024 * 1024 || f.tellg() < 0)
        return {};
    string s(size_t(f.tellg()), 0);
    f.seekg(0);
    f.read(s.data(), s.size());
    return wide(s);
}
fs::path known(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &p)))
        return {};
    fs::path d(p);
    CoTaskMemFree(p);
    return d;
}
fs::path base, downloads, logdir, winget, softwareRoot;
#include "language.hpp"
enum Kind { Package, Store, GitHub, Direct, Site, Local };
struct Item {
    S name, id, desc, domain, search, status;
    int cat;
    Kind kind;
    bool mine, checked = false, failed = false;
};
vector<Item> items;
V cats = {L"All apps", L"Essentials", L"Selected"};
bool token(const S &s, S extra = L"") {
    return !s.empty() && s != L"." && s != L".." && s.size() < 180 &&
           s.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-" +
                               extra) == S::npos;
}
bool valid(S id, Kind &k) {
    if (id.starts_with(L"gh:")) {
        auto v = split(id.substr(3), L'/');
        k = GitHub;
        return v.size() == 3 && token(v[0]) && token(v[1]) && token(v[2], L"*") &&
               count(v[2].begin(), v[2].end(), L'*') <= 1;
    }
    if (id.starts_with(L"store:")) {
        k = Store;
        return token(id.substr(6));
    }
    if (id.starts_with(L"local:")) {
        k = Local;
        return token(id.substr(6), L" ");
    }
    if (id.starts_with(L"web:https://") || id.starts_with(L"url:https://")) {
        k = id.starts_with(L"web:") ? Site : Direct;
        return id.size() > 12 && id.find_first_of(L" \"\\\r\n\t@") == S::npos;
    }
    k = Package;
    if (id.ends_with(L"@x86"))
        id.resize(id.size() - 4);
    return token(id, L"+") && iswalnum(id[0]);
}
int parse(const S &text) {
    int cat = -1, bad = 0;
    for (auto line : split(text, L'\n')) {
        line = trim(line);
        if (line.empty() || line[0] == L'#')
            continue;
        if (line.front() == L'[' && line.back() == L']') {
            S c = trim(line.substr(1, line.size() - 2));
            if (c.empty()) {
                cat = -1;
                bad++;
                continue;
            }
            cat = int(find(cats.begin() + 3, cats.end(), c) - cats.begin());
            if (cat == int(cats.size()))
                cats.push_back(c);
            continue;
        }
        bool mine = line[0] == L'*';
        auto v = split(line.substr(mine), L'|');
        for (auto &s : v)
            s = trim(s);
        Kind k;
        if (cat < 3 || v.size() < 3 || v.size() > 4 || v[0].empty() || !valid(v[1], k) ||
            any_of(items.begin(), items.end(), [&](const Item &a) { return lower(a.id) == lower(v[1]); })) {
            bad++;
            continue;
        }
        v.resize(4);
        items.push_back({v[0],
                         v[1],
                         v[2],
                         v[3],
                         lower(v[0] + L" " + v[1] + L" " + v[2] + L" " + cats[cat]),
                         {},
                         cat,
                         k,
                         mine});
    }
    return bad;
}
// Old saved selections used the Russian-specific Mozilla package names.
S canonicalID(S id) {
    id = lower(id);
    if (id == L"mozilla.firefox.ru" || id == L"mozilla.thunderbird.ru")
        id.resize(id.size() - 3);
    return id;
}
void loadProfile() {
    softwareRoot = base / L"software";
    auto profile = split(wide(string(resource(17))), L'\n');
    if (profile.empty())
        return;
    fs::path root = trim(profile.front());
    if (root.is_absolute() && root.has_root_name() && !root.wstring().starts_with(L"\\\\"))
        softwareRoot = root;
    set<S> myApps;
    for (size_t n = 1; n < profile.size(); ++n)
        myApps.insert(canonicalID(trim(profile[n])));
    if (!myApps.empty()) {
        cats[1] = L"My apps";
        for (auto &app : items)
            app.mine = myApps.contains(canonicalID(app.id));
    }
}
S label(Kind k) {
    return V{L"WinGet", L"Store", L"GitHub", tr(L"File"), tr(L"Website"), tr(L"Folder")}[k];
}
fs::path localPath(const Item &a) {
    fs::path d = a.id.substr(6);
    auto p = base / L"software" / d;
    error_code ec;
    return fs::is_directory(p, ec) ? p : softwareRoot / d;
}
bool listed(const Item &a) {
    if (a.kind != Local)
        return true;
    error_code ec;
    return fs::is_directory(localPath(a), ec);
}
size_t catalogCount() {
    return count_if(items.begin(), items.end(), listed);
}
S packageId(const Item &a) {
    if (russian && (a.id == L"Mozilla.Firefox" || a.id == L"Mozilla.Thunderbird"))
        return a.id + L".ru";
    return a.id;
}
S source(const Item &a) {
    switch (a.kind) {
    case Site:
    case Direct:
        return a.id.substr(4);
    case Local:
        return localPath(a).wstring();
    case GitHub:
        return L"https://github.com/" + a.id.substr(3, a.id.rfind(L'/') - 3) + L"/releases/latest";
    case Store:
        return L"https://apps.microsoft.com/detail/" + a.id.substr(6);
    default:
        return L"WinGet   /   " + packageId(a);
    }
}
// IDs are validated by valid(). Run WinGet directly, without a shell.
fs::path bundleDir;
S command(const Item &a, bool check = false) {
    S id = a.kind == Store ? a.id.substr(6) : packageId(a), opts;
    if (id.ends_with(L"@x86")) {
        id.resize(id.size() - 4);
        opts = L" --architecture x86";
    } else if (id.starts_with(L"Microsoft.DotNet.DesktopRuntime.") ||
               id.starts_with(L"Microsoft.DotNet.AspNetCore.") || id.starts_with(L"Amazon.Corretto.") ||
               id.starts_with(L"EclipseAdoptium.Temurin.") || id.starts_with(L"Python.Python."))
        opts = L" --architecture x64";
    if (id == L"Microsoft.DirectX")
        opts += L" --installer-type exe";
    S cmd = L"\"" + winget.wstring() + L"\" " + (check ? L"show" : L"install") + L" --id \"" + id +
            L"\" --exact --source " + (a.kind == Store ? L"msstore" : L"winget") + opts +
            L" --disable-interactivity";
    if (!check) {
        cmd += L" --silent --no-upgrade";
        cmd += L" --accept-source-agreements --accept-package-agreements";
    }
    return cmd;
}
S hexCode(DWORD code) {
    wchar_t b[16];
    swprintf(b, 16, L"0x%08lX", code);
    return b;
}
DWORD launch(const fs::path &binary, S cmd, const S &safe, DWORD timeout = INFINITE) {
    error_code ec;
    fs::create_directories(logdir, ec);
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};

    HANDLE file = CreateFileW((logdir / (safe + L".log")).c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return GetLastError();
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = si.hStdError = file;
    si.hStdInput =
        CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    PROCESS_INFORMATION pi{};

    BOOL ok = CreateProcessW(binary.c_str(), cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                             logdir.c_str(), &si, &pi);
    DWORD code = GetLastError();
    CloseHandle(file);
    if (si.hStdInput != INVALID_HANDLE_VALUE)
        CloseHandle(si.hStdInput);
    if (ok) {
        if (WaitForSingleObject(pi.hProcess, timeout) == WAIT_OBJECT_0)
            GetExitCodeProcess(pi.hProcess, &code);
        else
            code = ERROR_TIMEOUT;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    return code;
}
DWORD run(const Item &a, bool check = false) {
    return launch(winget, command(a, check), a.kind == Store ? a.id.substr(6) : a.id);
}
struct Net {
    HINTERNET h;
    operator HINTERNET() const { return h; }
    ~Net() {
        if (h)
            WinHttpCloseHandle(h);
    }
};
struct Sha {
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    ~Sha() {
        if (hash)
            BCryptDestroyHash(hash);
        if (alg)
            BCryptCloseAlgorithmProvider(alg, 0);
    }
    void init() {
        if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) ||
            BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0))
            throw S(tr(L"SHA-256 error"));
    }
    S finish() {
        BYTE b[32];
        if (BCryptFinishHash(hash, b, 32, 0))
            throw S(tr(L"SHA-256 error"));
        S s;
        for (auto v : b) {
            wchar_t t[3];
            swprintf(t, 3, L"%02x", v);
            s += t;
        }
        return s;
    }
};
struct Response {
    S url, body, sha;
};
Response fetch(S url, ofstream *out = nullptr) {
    URL_COMPONENTS u{};
    u.dwStructSize = sizeof(u);
    u.dwHostNameLength = u.dwUrlPathLength = u.dwExtraInfoLength = DWORD(-1);
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS)
        throw S(tr(L"Invalid URL"));
    Net session{WinHttpOpen(L"SlateSetup/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0)};
    if (!session.h)
        throw S(tr(L"WinHTTP error"));
    WinHttpSetTimeouts(session, 12000, 15000, 30000, 60000);
    Net conn{WinHttpConnect(session, S(u.lpszHostName, u.dwHostNameLength).c_str(), u.nPort, 0)};
    S path(u.lpszUrlPath, u.dwUrlPathLength);
    if (u.dwExtraInfoLength)
        path.append(u.lpszExtraInfo, u.dwExtraInfoLength);
    Net req{WinHttpOpenRequest(conn, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                               WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE)};
    if (!req.h || !WinHttpSendRequest(req, nullptr, 0, nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(req, nullptr))
        throw tr(L"Network error ") + to_wstring(GetLastError());
    DWORD status = 0, n = sizeof(status);
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &status, &n,
                        nullptr);
    if (status != 200)
        throw L"HTTP " + to_wstring(status);
    wchar_t finalUrl[8192]{};
    n = sizeof(finalUrl);
    if (!WinHttpQueryOption(req, WINHTTP_OPTION_URL, finalUrl, &n) || !S(finalUrl).starts_with(L"https://"))
        throw S(tr(L"Redirect error"));
    DWORD len = 0;
    n = sizeof(len);
    WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &len, &n,
                        nullptr);
    Sha hash;
    if (out)
        hash.init();
    BYTE buf[65536];
    string body;
    size_t total = 0;
    while (true) {
        DWORD got = 0;
        if (!WinHttpReadData(req, buf, sizeof(buf), &got))
            throw S(tr(L"Download interrupted"));
        if (!got)
            break;
        if (!total && out && buf[0] == '<')
            throw S(tr(L"Server returned a web page"));
        total += got;
        if (total > (out ? 2048ull : 8ull) * 1024 * 1024)
            throw S(tr(L"File too large"));
        if (out) {
            out->write((char *)buf, got);
            if (!*out || BCryptHashData(hash.hash, buf, got, 0))
                throw S(tr(L"Write failed"));
        } else
            body.append((char *)buf, got);
    }
    if (!total || (len && len != total))
        throw S(tr(L"Incomplete download"));
    return {finalUrl, wide(body), out ? hash.finish() : S()};
}
struct Asset {
    S url, name, sha;
};
// Use the release page and asset list, which do not require API credentials.
Asset resolve(const Item &a) {
    if (a.kind == Direct) {
        S url = source(a), path = url.substr(0, url.find_first_of(L"?#"));
        return {url, path.substr(path.rfind('/') + 1), {}};
    }
    auto v = split(a.id.substr(3), '/');
    S repo = L"/" + v[0] + L"/" + v[1], root = L"https://github.com" + repo + L"/releases/";
    auto url = fetch(root + L"latest").url;
    if (!url.starts_with(root + L"tag/"))
        throw S(tr(L"Check the repository"));
    auto tag = url.substr(root.size() + 4);
    if (!token(tag, L"+"))
        throw S(tr(L"Unknown release tag"));
    auto html = fetch(root + L"expanded_assets/" + tag).body;
    S prefix = L"href=\"" + repo + L"/releases/download/" + tag + L"/";
    Asset found;
    size_t i = 0;
    while ((i = html.find(prefix, i)) != S::npos) {
        i += prefix.size();
        S name = html.substr(i, html.find('"', i) - i);
        if (!token(name, L"+") || !PathMatchSpecW(name.c_str(), v[2].c_str()))
            continue;
        if (!found.url.empty())
            throw S(tr(L"Multiple matching files"));
        found = {root + L"download/" + tag + L"/" + name, name, {}};
        auto j = html.find(L"sha256:", i);
        if (j != S::npos && j < html.find(L"href=", i)) {
            found.sha = lower(html.substr(j + 7, 64));
            if (found.sha.size() != 64 || found.sha.find_first_not_of(L"0123456789abcdef") != S::npos)
                throw S(tr(L"Invalid checksum"));
        }
    }
    if (found.url.empty())
        throw S(tr(L"No file in this release"));
    return found;
}
bool microsoftEndpoint(const S &url) {
    return url.starts_with(L"https://download.microsoft.com/") ||
           url.starts_with(L"https://download.visualstudio.microsoft.com/") ||
           url.starts_with(L"https://builds.dotnet.microsoft.com/");
}
bool isHash(const S &digest) {
    return digest.size() == 64 && digest.find_first_not_of(L"0123456789abcdef") == S::npos;
}
// Resolve the current installer when WinGet is ready. Fresh Windows installations
// can also use the embedded list of individually verified Microsoft downloads.
Asset runtimeAsset(const Item &a, bool lookup = true) {
    if (a.id == L"Microsoft.DirectX")
        return {L"https://download.microsoft.com/download/8/4/a/84a35bf1-dafe-4ae8-82af-ad2ae20b6b14/"
                L"directx_Jun2010_redist.exe",
                L"directx_Jun2010_redist.exe",
                L"053f76dcbb28802e23341b6a787e3b0791c0fa5c8d4d011b1044172dbf89c73b"};
    S name = a.id.substr(10);
    if (name.ends_with(L"@x86"))
        name.replace(name.size() - 4, 4, L"-x86");
    else if (name.starts_with(L"DotNet.") && name.find(L"Framework") == S::npos)
        name += L"-x64";
    name += L".exe";
    error_code ec;
    if (lookup && fs::exists(winget, ec) && run(a, true) == 0) {
        S url, hash;
        for (auto line : split(readText(logdir / (a.id + L".log")), L'\n')) {
            line = trim(line);
            auto pos = line.find(L"https://");
            if (pos != S::npos && microsoftEndpoint(line.substr(pos)) && lower(line).ends_with(L".exe")) {
                url = line.substr(pos);
                hash.clear();
            }
            if (!url.empty() && line.size() >= 64 && line.find(L"SHA256") != S::npos) {
                hash = lower(line.substr(line.size() - 64));
                if (isHash(hash))
                    return {url, name, hash};
            }
        }
    }
    for (auto line : split(wide(string(resource(13))), L'\n')) {
        auto row = split(trim(line), '|');
        if (row.size() == 3 && row[0] == a.id && microsoftEndpoint(row[1]) && isHash(row[2]))
            return {row[1], name, row[2]};
    }
    throw S(tr(L"Package not found"));
}
S download(const Item &a, bool bundle = false, fs::path *saved = nullptr) {
    const fs::path &destination = bundle ? bundleDir : downloads;
    Asset asset = bundle ? runtimeAsset(a) : resolve(a);
    if (asset.url.starts_with(L"https://api.adoptium.net/"))
        asset.name = asset.url.find(L"/jre/") != S::npos ? L"Temurin8-JRE-x86.zip" : L"Temurin8-JDK-x86.zip";
    if (!token(asset.name, L"+") || asset.name.ends_with(L"."))
        throw S(tr(L"Invalid file name"));
    if (destination.empty())
        throw S(tr(L"Downloads folder not found"));
    fs::create_directories(destination);
    wchar_t tmp[MAX_PATH];
    if (!GetTempFileNameW(destination.c_str(), L"slt", 0, tmp))
        throw S(tr(L"Folder access denied"));
    try {
        ofstream out(fs::path(tmp), ios::binary);
        if (!out)
            throw S(tr(L"Write failed"));
        auto result = fetch(asset.url, &out);
        out.close();
        if (!out)
            throw S(tr(L"Disk full"));
        if (!asset.sha.empty() && asset.sha != result.sha)
            throw S(tr(L"SHA-256 mismatch"));
        // Reject error pages from mirrors even when they return HTTP 200.
        {
            ifstream input(fs::path(tmp), ios::binary);
            char head[8] = {};
            input.read(head, 8);
            string_view bytes(head, size_t(input.gcount()));
            S n = lower(asset.name);
            if ((n.ends_with(L".exe") && !bytes.starts_with("MZ")) ||
                (n.ends_with(L".zip") && !bytes.starts_with("PK")) ||
                (n.ends_with(L".7z") && !bytes.starts_with("7z\xbc\xaf\x27\x1c")) ||
                (n.ends_with(L".msi") && !bytes.starts_with("\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1")))
                throw S(tr(L"Unexpected file format"));
        }
        ofstream zone(fs::path(S(tmp) + L":Zone.Identifier"));
        zone << "[ZoneTransfer]\r\nZoneId=3\r\nHostUrl=" << utf(asset.url) << "\r\n";
        zone.close();
        fs::path dest = destination / asset.name;
        for (int i = 1; !MoveFileW(tmp, dest.c_str()); ++i) {
            if (GetLastError() != ERROR_ALREADY_EXISTS && GetLastError() != ERROR_FILE_EXISTS)
                throw S(tr(L"Could not save file"));
            if (i > 999)
                throw S(tr(L"Too many copies"));
            auto name = fs::path(asset.name);
            dest = destination /
                   (name.stem().wstring() + L" (" + to_wstring(i) + L")" + name.extension().wstring());
        }
        if (saved)
            *saved = dest;
        return asset.sha.empty() ? tr(L"Downloaded") : tr(L"Downloaded · SHA-256");
    } catch (...) {
        DeleteFileW(tmp);
        throw;
    }
}
