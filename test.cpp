#include "engine.hpp"
#include <iostream>
int main() {
    SetConsoleOutputCP(CP_UTF8);
    auto bad = parse(readText(L"catalog.txt"));
    cout << "catalog " << items.size() << " invalid " << bad << endl;
    base = fs::current_path();
    logdir = base / "test" / "logs";
    downloads = base / "test" / "downloads";
    winget = known(FOLDERID_LocalAppData) / L"Microsoft/WindowsApps/winget.exe";
    int errors = bad;
    for (auto a : items) {
        if (a.kind == GitHub || a.kind == Direct) {
            try {
                auto b = resolve(a);
                cout << utf(b.name) << " hash=" << b.sha.size() << endl;
                if (a.name == L"ZenTimings" || a.name == L"TestMem5" || a.name == L"vibranceGUI")
                    cout << utf(download(a)) << endl;
            } catch (S e) {
                cout << utf(a.name) << " " << utf(e) << endl;
                errors++;
            }
        }
        if (a.id == L"Microsoft.DotNet.DesktopRuntime.8@x86" || a.id == L"Microsoft.VCRedist.2008.x64") {
            try {
                auto live = runtimeAsset(a);
                auto pinned = runtimeAsset(a, false);
                if (!live.url.ends_with(L".exe") || !isHash(live.sha) || pinned.name != live.name)
                    errors++;
                cout << utf(live.name) << " metadata OK" << endl;
            } catch (...) {
                errors++;
            }
        }
        if (a.name == L"7-Zip" || a.name == L"Wintoys") {
            auto rc = run(a, true);
            cout << utf(a.name) << " show=" << utf(hexCode(rc)) << endl;
            if (rc)
                errors++;
        }
    }
    return errors;
}
