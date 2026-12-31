{
    auto screenshot = [&](S name) {
        RECT r;
        GetClientRect(win, &r);
        Bitmap b(int(r.right), int(r.bottom), PixelFormat32bppRGB);
        {
            Graphics graph(&b);
            auto dc = graph.GetHDC();
            draw(dc);
            if (!libraryPage) {
                POINT p{0, 0};
                MapWindowPoints(edit, win, &p, 1);
                SetViewportOrgEx(dc, p.x, p.y, nullptr);
                SendMessageW(edit, WM_PRINTCLIENT, WPARAM(dc), PRF_CLIENT | PRF_ERASEBKGND);
            }
            graph.ReleaseHDC(dc);
        }
        CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
        return b.Save((base / (name + L".png")).c_str(), &png, nullptr) == Ok;
    };

    if (bad || items.size() != 322 || estimates.size() != 322 || cats.size() != 23)
        return 2;
    if (appVersion.empty() || count(appVersion.begin(), appVersion.end(), L'.') != 2)
        return 50;
    auto index = [](S name) {
        for (int i = 0; i < int(items.size()); i++)
            if (items[i].name == name)
                return i;
        return -1;
    };
    auto pump = []() {
        MSG msg;
        while (busy && GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    };
    auto chrome = index(L"Google Chrome"), brave = index(L"Brave"), firefox = index(L"Firefox"),
         vlc = index(L"VLC"), test = index(L"TestMem5");
    logdir = base / L"ui-logs";
    downloads = base / L"ui-output";
    winget = base / L"mock.exe";
    for (auto &[key, path] : roots)
        path = base / L"ui-fixtures" / S(1, key);
    softwareRoot = roots.at(L'S');
    RECT frame{}, client{};
    GetWindowRect(win, &frame);
    GetClientRect(win, &client);
    SetWindowPos(win, nullptr, 0, 0, px(1180) + frame.right - frame.left - client.right,
                 px(808) + frame.bottom - frame.top - client.bottom, SWP_NOACTIVATE | SWP_NOMOVE);
    if (!isFile(winget) || !managerCheck() || !ensureManager())
        return 3;
    managerReady = true;
    rescan();
    if (!screenshot(L"empty"))
        return 4;
    if (!available(chrome) || !available(brave) || !isFolder(state[chrome].location) ||
        !isFolder(state[brave].location))
        return 5;
    activate(Card + chrome);
    if (selected() || cardStatus(chrome) != L"Installed")
        return 6;
    if (!at(270, 145))
        return 7;
    activate(OnDisk);
    if (active != localView || visible.empty() || !screenshot(L"installed"))
        return 42;
    for (int i : visible)
        if (!available(i))
            return 43;
    if (at(W - 25 - 55, 142) != Reveal + chrome || at(W - 25 - 22, 142) != Trash + chrome)
        return 44;
    SetWindowTextW(edit, L"Google Chrome");
    if (visible.size() != 1 || visible[0] != chrome)
        return 45;
    activate(Nav);
    for (int i = 0; i < int(items.size()); ++i)
        if (available(i) && items[i].checked)
            return 8;
    if (!uninstallArgs(items[brave], state[brave]).starts_with(L"uninstall --name \"Brave\" --exact"))
        return 9;
    if (!state[index(L"VC++ 2015+ x86")].installed || !state[index(L"VC++ 2015+ x64")].installed)
        return 10;
    // Use actual controls and sample selections for the public screenshots.
    if (russian || catalogCount() != 319 || index(L"Klakk") < 0 || !resource(17).empty())
        return 53;
    for (const auto &a : items) {
        if (a.desc.empty() || a.name.empty())
            return 54;
        if (a.desc.find_first_of(L"АБВГДЕЖЗИКЛМНОПРСТУФХЦЧШЩЭЮЯабвгдежзиклмнопрстуфхцчшщэюя") != S::npos)
            return 55;
    }
    for (auto name : {L"Firefox", L"Telegram", L"Discord", L"7-Zip", L"Everything", L"Spotify", L"OBS Studio",
                      L"Steam", L"VS Code"}) {
        int i = index(name);
        if (i < 0 || !selectable(i))
            return 56;
        activate(Card + i);
    }
    if (selected() != 9 || !screenshot(L"catalog-en"))
        return 57;
    auto savedSelection = selected();
    activate(Language);
    if (!russian || selected() != savedSelection || S(tr(L"Install")) != L"Установить" ||
        localized(cats[3]) != L"Браузеры" || cardStatus(chrome) != L"Установлено" ||
        command(items[firefox]).find(L"Mozilla.Firefox.ru") == S::npos || !screenshot(L"catalog-ru"))
        return 58;
    activate(Language);
    if (russian || selected() != savedSelection ||
        command(items[firefox]).find(L"Mozilla.Firefox.ru") != S::npos)
        return 59;
    activate(Primary);
    if (active != 2 || busy || !screenshot(L"selection-en"))
        return 60;
    activate(Libraries);
    if (!screenshot(L"runtimes-en"))
        return 61;
    activate(Back);
    activate(Clear);
    activate(OnDisk);
    for (auto &p : state)
        p = {};
    const map<S, S> examples = {{L"Google Chrome", LR"(C:\Program Files\Google\Chrome\Application)"},
                                {L"Brave", LR"(C:\Program Files\BraveSoftware\Brave-Browser\Application)"},
                                {L"Microsoft Edge", LR"(C:\Program Files (x86)\Microsoft\Edge\Application)"},
                                {L"Telegram", LR"(C:\Users\Alex\AppData\Roaming\Telegram Desktop)"},
                                {L"Discord", LR"(C:\Users\Alex\AppData\Local\Discord)"},
                                {L"7-Zip", LR"(C:\Program Files\7-Zip)"},
                                {L"Everything", LR"(C:\Program Files\Everything)"},
                                {L"VLC", LR"(C:\Program Files\VideoLAN\VLC)"},
                                {L"VS Code", LR"(C:\Users\Alex\AppData\Local\Programs\Microsoft VS Code)"}};
    for (auto &[name, path] : examples) {
        auto &p = state.at(index(name));
        p.installed = true;
        p.location = path;
    }
    filter();
    if (visible.size() != 9 || !screenshot(L"on-pc-en"))
        return 62;
    rescan();
    activate(Nav);
    activate(Card + firefox);
    activate(Card + index(L"Opera"));
    activate(Card + index(L"Vivaldi"));
    if (selected() != 3 || !screenshot(L"preview"))
        return 11;
    popupId = hover = Load;
    screenshot(L"tip");
    popupId = hover = 0;
    activate(Primary);
    if (active != 2 || busy || visible.size() != 3 || totalText().empty() || !screenshot(L"selected"))
        return 12;
    activate(Card + firefox);
    if (selected() != 2 || visible.size() != 2)
        return 13;
    activate(Nav + 5);
    if (active != 5 || selected() != 2 || items[visible.front()].name != L"Quattro App")
        return 14;
    activate(Clear);
    activate(Libraries);
    if (bundleItems().empty() || bundleItems().size() >= 38 || !screenshot(L"libraries"))
        return 15;
    auto ids = bundleItems();
    activate(BundleInstall);
    if (active != 2 || busy || visible.size() != ids.size() || !screenshot(L"bundle-review"))
        return 16;
    for (int i : visible)
        if (available(i))
            return 17;
    activate(Clear);
    {
        ofstream f(base / L"ui-preset.txt");
        f << "Google.Chrome\nBrave.Brave\nMozilla.Firefox.ru\n";
    }
    presetFile(false, base / L"ui-preset.txt");
    if (selected() != 1 || !items[firefox].checked || items[brave].checked)
        return 18;
    activate(Clear);
    activate(Nav);
    SetWindowTextW(edit, L"BrOwSeRs");
    if (visible.size() != 10)
        return 63;
    SetWindowTextW(edit, L"БРаУЗЕРЫ");
    if (visible.size() != 10)
        return 19;
    activate(Reset);
    winget = base / L"mock.exe";
    if (!isFile(winget))
        return 20;
    for (auto &p : state)
        p = {};
    if (!state.empty() && selected())
        return 21;
    // Mock an installed and failed program without invoking a real installer.
    activate(Card + chrome);
    activate(Card + firefox);
    activate(Card + index(L"WhatsApp"));
    activate(Primary);
    auto chosen = visible;
    beginBatch(chosen);
    if (!busy || pending.size() != 3)
        return 22;
    activate(Nav + 5);
    if (active != 5 || visible.empty() || !busy)
        return 23;
    activate(Card + index(L"WireGuard"));
    if (!items[index(L"WireGuard")].checked)
        return 24;
    activate(Nav + 2);
    pump();
    if (errors != 1 || done != 3 || !state[chrome].installed || !items[firefox].failed ||
        !items[firefox].checked)
        return 25;
    screenshot(L"results");
    auto errorBefore = items[firefox].status;
    activate(Language);
    if (!items[firefox].failed || items[firefox].status == errorBefore || !items[firefox].checked)
        return 64;
    activate(Language);
    if (items[firefox].status != errorBefore)
        return 65;
    activate(Clear);
    activate(Nav);
    // A local archive must survive rescans and selection toggles.
    fs::create_directories(downloads);
    {
        ofstream f(downloads / L"TestMem5.7z", ios::binary);
        f << "test fixture";
    }
    auto realRule = rules[L"TestMem5"];
    rules[L"TestMem5"] = {};
    rescan();
    if (state[test].installed || !isFile(state[test].file))
        return 26;
    activate(Card + test);
    activate(Card + test);
    if (items[test].checked || cardStatus(test) != L"Downloaded")
        return 27;
    if (!plainPath(downloads, state[test].file) || plainPath(downloads, base / L"mock.exe"))
        return 28;
    DeleteFileW((downloads / L"TestMem5.7z").c_str());
    rescan();
    if (!selectable(test))
        return 29;
    rules[L"TestMem5"] = realRule;
    SetWindowPos(win, nullptr, 0, 0, px(760), px(540), SWP_NOACTIVATE | SWP_NOMOVE);
    activate(Nav + 3);
    screenshot(L"small");
    moveScroll(maxNav, true);
    if (!screenshot(L"sidebar-end") || navY != maxNav ||
        at(60, categoryTop + categoryHeight() - 16) != Nav + int(cats.size()) - 1)
        return 51;
    for (const auto &target : hits)
        if ((target.id == NavTrack || (target.id >= Nav && target.id < Nav + int(cats.size()))) &&
            target.r.GetBottom() > H - versionHeight)
            return 52;
    moveScroll(-maxNav, true);
    activate(Libraries);
    screenshot(L"libraries-small");
    activate(Back);
    activate(Card + firefox);
    activate(Nav + 2);
    screenshot(L"selected-small");
    if (!isHash(runtimeAsset(items[index(L"VC++ 2005 x86")], false).sha))
        return 30;
    activate(Clear);
    activate(Nav);
    // Click both primary actions with the actual inventory enabled.
    if (winget != base / L"mock.exe")
        return 31;
    state[index(L"WhatsApp")] = {};
    knownSuccess.erase(index(L"WhatsApp"));
    activate(Card + firefox);
    activate(Card + index(L"WhatsApp"));
    activate(Primary);
    if (active != 2 || selected() != 2 || busy)
        return 32;
    activate(Card + firefox);
    activate(Primary);
    if (!busy || jobs.size() != 1 || jobs[0].item.name != L"WhatsApp")
        return 33;
    pump();
    if (done != 1 || errors || !available(index(L"WhatsApp")))
        return 34;
    activate(Clear);
    // Mock removal of an entry which has no cleanup rules or real program.
    auto fake = index(L"Vivaldi");
    auto old = items[fake];
    items[fake].id = L"Slate.TestFixture";
    items[fake].name = L"Slate Mock Fixture";
    state[fake].installed = true;
    state[fake].display = items[fake].name;
    beginBatch({fake}, true);
    pump();
    if (available(fake) || busy || removing || errors || done != 1)
        return 35;
    items[fake] = old;
    if (!readText(logdir / (L"remove-" + to_wstring(fake) + L".log"))
             .starts_with(L"uninstall --name Slate Mock Fixture --exact"))
        return 36;
    auto net = index(L".NET Desktop 8 x86");
    if (!state[net].installed && state[index(L".NET Desktop 8 x64")].installed) {
        // A successful mock process cannot create the runtime. The UI must
        // reject this result instead of claiming both architectures exist.
        beginBatch({net});
        pump();
        if (available(net) || !items[net].failed || errors != 1)
            return 37;
        auto args = readText(logdir / (items[net].id + L".log"));
        if (args.find(L" --architecture x86") == S::npos || args.find(L" --force") == S::npos)
            return 38;
    }
    if (matches(items[index(L"Python 3.12")], {}, Record{L"Python 3.12.10 Executables (64-bit)"}))
        return 39;
    if (!matches(items[index(L"Python 3.12")], {}, Record{L"Python 3.12.10 (64-bit)"}))
        return 40;
    if (plainPath(downloads, downloads / L".." / L"mock.exe") || plainPath(base, base))
        return 41;
    if (!windowsFeature(items[index(L".NET Framework 3.5")]) ||
        !windowsFeature(items[index(L".NET Framework 4.8.1")]) ||
        windowsFeature(items[index(L".NET Desktop 8 x86")]))
        return 46;
    Presence stored;
    stored.installed = true;
    if (isUnmanaged(stored))
        return 47;
    stored.portableFolder = true;
    if (!isUnmanaged(stored))
        return 48;
    stored.display = L"Registered application";
    if (isUnmanaged(stored))
        return 49;
    DestroyWindow(win);
    icons.clear();
    fonts.clear();
    GdiplusShutdown(cookie);
    CoUninitialize();
    return 0;
}
