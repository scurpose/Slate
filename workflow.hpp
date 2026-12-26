#pragma once
struct Result {
    int i;
    S text;
    bool fail = false;
    fs::path saved;
};
struct Job {
    int index;
    Item item;
    Presence found;
};
vector<Job> jobs;
set<int> knownSuccess;
void flash(const S &text) {
    notice = text;
    SetTimer(win, 1, 4100, nullptr);
    refresh();
}
void rescan() {
    if (busy)
        return;
    try {
        auto inv = snapshot();
        for (int i = 0; i < int(items.size()); i++) {
            auto detected = detect(items[i], inv, exported);
            if (knownSuccess.contains(i) && !detected.installed && state[i].installed &&
                state[i].location.empty())
                detected.installed = true;
            state[i] = move(detected);
            if (available(i))
                items[i].checked = false;
            if (available(i) && !removing)
                items[i].failed = false;
            if (!available(i) && !items[i].failed &&
                (items[i].status == tr(L"Installed") || items[i].status.starts_with(tr(L"Downloaded")) ||
                 items[i].status == tr(L"Already installed")))
                items[i].status.clear();
        }
    } catch (...) {
    }
    filter();
    refresh();
}
S userError(DWORD rc) {
    S text;
    switch (rc) {
    case ERROR_ACCESS_DENIED:
    case 0x80070005:
        text = tr(L"Access denied");
        break;
    case 0x8a150001:
        text = tr(L"Internal WinGet error");
        break;
    case 0x8a150008:
        text = tr(L"Download failed");
        break;
    case 0x8a150010:
        text = tr(L"No compatible version");
        break;
    case 0x8a150011:
        text = tr(L"Checksum mismatch");
        break;
    case 0x8a150014:
        text = tr(L"App not found");
        break;
    case 0x8a150016:
        text = tr(L"Multiple versions found");
        break;
    case 0x8a15001e:
        text = tr(L"Microsoft Store error");
        break;
    case 0x8a150101:
    case 0x8a150103:
    case 0x8a150111:
        text = tr(L"Close the app and retry");
        break;
    case 0x8a150102:
        text = tr(L"Another installation is in progress");
        break;
    case 0x8a150104:
        text = tr(L"Missing dependency");
        break;
    case 0x8a150105:
    case ERROR_DISK_FULL:
        text = tr(L"Not enough disk space");
        break;
    case 0x8a150107:
        text = tr(L"No internet connection");
        break;
    case 0x8a15010a:
        text = tr(L"Restart your PC");
        break;
    case 0x8a15010c:
    case 0x800704c7:
        text = tr(L"Canceled");
        break;
    case 0x8a15010f:
        text = tr(L"Blocked by Windows policy");
        break;
    default:
        text = tr(L"WinGet error");
        break;
    }
    return text + L" · " + hexCode(rc);
}
bool alreadyPresent(DWORD rc) {
    return rc == 0x8a150061 || rc == 0x8a15010d || rc == 0x8a15002b;
}
DWORD installPackage(const Item &a) {
    if (!isRuntimeArch(a.id))
        return run(a);
    // WinGet can assign one ID to both architectures. Request a direct install
    // only if a second, local check confirms that the other architecture exists
    // and the specifically requested one is still absent.
    auto runtimeFound = [&](const Item &target) { return detect(target, snapshot(), {}).installed; };
    if (runtimeFound(a))
        return 0x8a150061;
    auto rc = run(a);
    if (alreadyPresent(rc) && !runtimeFound(a)) {
        Item other = a;
        if (other.id.ends_with(L"@x86"))
            other.id.resize(other.id.size() - 4);
        else
            other.id += L"@x86";
        if (runtimeFound(other) && !stopFlag && !runtimeFound(a)) {
            auto line = command(a);
            auto option = line.find(L" --no-upgrade");
            if (option != S::npos) {
                line.replace(option, S(L" --no-upgrade").size(), L" --force");
                rc = launch(winget, line, a.id);
            }
        }
    }
    if ((rc == 0 || alreadyPresent(rc)) && !runtimeFound(a))
        throw S(tr(L"Could not verify .NET architecture"));
    return rc;
}
void work() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    for (const auto &job : jobs) {
        if (stopFlag)
            break;
        int i = job.index;
        const auto &a = job.item;
        PostMessageW(win, START, i, 0);
        Result r{i, L"", false, {}};
        try {
            if (removing) {
                auto rc = managerCommand(uninstallArgs(a, job.found), L"remove-" + to_wstring(i));
                if (rc && rc != 3010 && rc != 0x8a150109)
                    throw userError(rc);
                r.text = rc ? tr(L"Restart required") : tr(L"Removed");
            } else if (a.kind <= Store) {
                auto rc = installPackage(a);
                if (!rc)
                    r.text = tr(L"Installed");
                else if (alreadyPresent(rc))
                    r.text = tr(L"Already installed");
                else if (rc == 0x8a150109 || rc == 3010)
                    r.text = tr(L"Restart required");
                else
                    throw userError(rc);
            } else if (a.kind <= Direct) {
                r.saved = foundDownload(a);
                if (r.saved.empty())
                    r.text = download(a, false, &r.saved);
                else
                    r.text = tr(L"Downloaded");
            } else {
                if (a.kind == Local && !isFolder(localPath(a)))
                    throw S(tr(L"Software folder not found"));
                if (!openLink(source(a)))
                    throw S(tr(L"Could not open"));
                r.text = a.kind == Site ? tr(L"Website opened") : tr(L"Folder opened");
            }
        } catch (const S &e) {
            r.fail = true;
            r.text = e;
        } catch (...) {
            r.fail = true;
            r.text = tr(L"Access error");
        }
        PostMessageW(win, FINISHED, 0, LPARAM(new Result(r)));
    }
    CoUninitialize();
    PostMessageW(win, COMPLETE, 0, 0);
}
void beginBatch(vector<int> ids, bool erase = false) {
    if (busy || ids.empty())
        return;
    if (!managerReady &&
        (erase || any_of(ids.begin(), ids.end(), [](int i) { return items[i].kind <= Store; }))) {
        flash(discovering ? tr(L"Preparing WinGet…") : tr(L"Checking WinGet…"));
        if (!discovering)
            startDiscovery(win);
        return;
    }
    removing = erase;
    queueIds = move(ids);
    pending.clear();
    jobs.clear();
    if (!erase)
        receipts.clear();
    for (int i : queueIds) {
        jobs.push_back({i, items[i], state[i]});
        pending.insert(i);
        items[i].checked = false;
        items[i].status = tr(L"Queued");
        items[i].failed = false;
    }
    busy = true;
    stopFlag = false;
    done = errors = 0;
    current = -1;
    filter();
    refresh();
    worker = thread(work);
}
void openPosition(int i) {
    const auto &p = state[i];
    if (!p.installed && isFile(p.file)) {
        PIDLIST_ABSOLUTE pidl = ILCreateFromPathW(p.file.c_str());
        if (pidl) {
            HRESULT hr = SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
            CoTaskMemFree(pidl);
            if (SUCCEEDED(hr))
                return;
        }
        if (openLink(p.file.parent_path().wstring()))
            return;
    }
    if (!p.location.empty()) {
        auto path = p.location;
        path.make_preferred();
        if (isFolder(path) && openLink(path.wstring()))
            return;
    }
    if (!p.appx.empty() && openLink(L"shell:AppsFolder"))
        return;
    info(tr(L"Windows could not locate a folder for ") + localized(items[i].name) + L".");
}
bool confirm(const S &s) {
    return MessageBoxW(win, s.c_str(), L"Slate", MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES;
}
void cleanResidue(int i) {
    const auto &a = items[i];
    bool incomplete = false;
    auto paths = [&](bool profile) {
        if (profile)
            return leftoverSettings(a);
        auto list = leftoverCaches(a);
        auto file = foundDownload(a);
        if (!file.empty() && plainPath(downloads, file))
            list.push_back(file);
        return list;
    };
    for (bool profile : {false, true}) {
        auto candidates = paths(profile);
        if (candidates.empty())
            continue;
        S question =
            profile
                ? tr(L"Move leftover files for ") + localized(a.name) +
                      tr(L" to the Recycle Bin, including profiles and settings?\n\nThese folders can "
                         L"contain passwords, history, sessions and unsaved data. Choose No to keep them.\n")
                : tr(L"Move cached files or the downloaded file to the Recycle Bin for ") +
                      localized(a.name) + L"?\n";
        for (const auto &path : candidates)
            question += L"\n" + path.wstring();
        if (!confirm(question))
            continue;
        for (const auto &path : candidates) {
            auto check = paths(profile);
            if (find(check.begin(), check.end(), path) != check.end() && !recyclePath(win, path))
                incomplete = true;
        }
    }
    auto key = settingsKey(a);
    if (!key.empty() &&
        confirm(tr(L"Delete leftover settings for ") + localized(a.name) +
                tr(L" from your user registry?\n\nHKEY_CURRENT_USER\\") + key +
                tr(L"\n\nThis cannot be undone.")) &&
        key == settingsKey(a)) {
        if (RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str()) != ERROR_SUCCESS)
            incomplete = true;
    }
    if (incomplete)
        info(tr(L"Some files or settings could not be removed. They may still be in use."));
    rescan();
}
void eraseItem(int i) {
    if (busy) {
        flash(tr(L"Wait for the current operation to finish"));
        return;
    }
    rescan();
    auto p = state.at(i);
    auto &a = items.at(i);
    if (!p.available())
        return;
    if (!p.installed) {
        if (!plainPath(downloads, p.file) ||
            !confirm(tr(L"Move this file to the Recycle Bin?\n\n") + p.file.wstring()))
            return;
        if (foundDownload(a) == p.file && plainPath(downloads, p.file) && recyclePath(win, p.file)) {
            receipts.erase(i);
            a.status.clear();
            a.failed = false;
        }
        rescan();
        return;
    }
    if (windowsFeature(a)) {
        if (confirm(localized(a.name) + tr(L" is managed by Windows Features. Open Windows Features?"))) {
            auto system = known(FOLDERID_System);
            if (system.empty() || !openLink((system / L"OptionalFeatures.exe").wstring()))
                openLink(L"ms-settings:appsfeatures");
        }
        return;
    }
    if (isUnmanaged(p)) {
        auto path = p.location.lexically_normal();
        auto parent = path.parent_path();
        bool ownFolder = lower(path.filename().wstring()) != L"release" &&
                         (parent == roots[L'S'] || parent == base / L"software") && plainPath(parent, path);
        if (ownFolder && confirm(tr(L"The app ") + localized(a.name) +
                                 tr(L" has no registered uninstaller. Move the entire folder, including "
                                    L"settings and data, to the Recycle Bin?\n\n") +
                                 path.wstring())) {
            if (plainPath(parent, path) && recyclePath(win, path)) {
                receipts.erase(i);
                a.status.clear();
            }
            rescan();
        } else if (!ownFolder)
            openPosition(i);
        return;
    }
    bool shared = a.id.starts_with(L"Microsoft.VCRedist.") || a.id.starts_with(L"Microsoft.DotNet.") ||
                  a.id == L"Microsoft.DirectX" || a.name == L"WebView2";
    if (!managerReady || (a.kind >= GitHub && p.display.empty() && p.matched.empty()) ||
        (isRuntimeArch(a.id) && p.display.empty()) || a.id == L"Microsoft.DirectX" ||
        lower(p.display).find(L"minimum runtime") != S::npos ||
        lower(p.display).find(L"additional runtime") != S::npos) {
        if (confirm(tr(L"The application ") + localized(a.name) +
                    tr(L" is managed by Windows. Open the installed apps list?")))
            openLink(L"ms-settings:appsfeatures");
        return;
    }
    S text = tr(L"Uninstall ") + localized(a.name) + tr(L" from this PC?");
    if (!p.location.empty())
        text += L"\n\n" + p.location.wstring();
    if (shared)
        text += tr(L"\n\nOther applications may depend on this component.");
    text += tr(L"\n\nAfter removal, you can review leftover files before deleting them.");
    if (confirm(text) && !busy)
        beginBatch({i}, true);
}
void activate(int id) {
    notice.clear();
    KillTimer(win, 1);
    focusCard = -1;
    popupId = 0;
    if (id == Language) {
        if (busy) {
            flash(tr(L"You can change languages when the current operation finishes."));
            return;
        }
        switchLanguage();
        for (auto &app : items)
            app.status = translatedStatus(app.status);
        InvalidateRect(edit, nullptr, TRUE);
        filter();
        refresh();
        return;
    }
    if (id >= Trash && id < Trash + int(items.size())) {
        eraseItem(id - Trash);
        return;
    }
    if (id >= Reveal && id < Reveal + int(items.size())) {
        openPosition(id - Reveal);
        return;
    }
    if (id >= Card && id < Card + int(items.size())) {
        int i = id - Card;
        if (!selectable(i))
            return;
        auto &a = items[i];
        a.checked = !a.checked;
        a.status.clear();
        a.failed = false;
        receipts.erase(i);
    } else if (id == OnDisk) {
        active = localView;
        libraryPage = false;
        scrollY = 0;
        SetWindowTextW(edit, L"");
        layout();
        rescan();
    } else if (id == Libraries) {
        libraryPage = true;
        scrollY = 0;
        SetWindowTextW(edit, L"");
        layout();
    } else if (id == Back || id == Reset || (id >= Nav && id < Nav + int(cats.size()))) {
        if (id != Back)
            active = id == Reset ? 0 : id - Nav;
        libraryPage = false;
        scrollY = 0;
        SetWindowTextW(edit, L"");
        layout();
    } else if (libraryPage && id >= Group && id < Group + int(groups.size())) {
        groups[id - Group].on = !groups[id - Group].on;
    } else if (libraryPage && id == BundleInstall) {
        rescan();
        auto ids = bundleItems();
        if (ids.empty()) {
            flash(tr(L"Selected components are already installed"));
            return;
        }
        for (int i : ids) {
            items[i].checked = true;
            receipts.erase(i);
        }
        libraryPage = false;
        active = 2;
        scrollY = 0;
        SetWindowTextW(edit, L"");
        layout();
    } else if (id == Primary && !busy && countSelected) {
        if (active != 2 || !query.empty()) {
            active = 2;
            scrollY = 0;
            SetWindowTextW(edit, L"");
            layout();
        } else {
            rescan();
            vector<int> batch;
            for (int i = 0; i < int(items.size()); i++)
                if (items[i].checked && selectable(i))
                    batch.push_back(i);
            beginBatch(move(batch));
        }
    } else if (id == Stop && busy && !removing)
        stopFlag = true;
    else if (id == Finish) {
        receipts.clear();
        active = 0;
        scrollY = 0;
        SetWindowTextW(edit, L"");
        layout();
    } else if (id == Clear) {
        for (auto &a : items)
            a.checked = false;
        receipts.clear();
    } else if (id == ClearSearch) {
        SetWindowTextW(edit, L"");
        SetFocus(edit);
    } else if (id == Load || id == Save) {
        if (id == Save && !countSelected)
            flash(tr(L"Select apps first"));
        else
            preset(id == Save);
    } else if (id == ShowLog) {
        if (!openLink(logdir.wstring()))
            flash(tr(L"No logs yet"));
    } else if (id == GetWinget && !discovering)
        startDiscovery(win);
    if (!notice.empty())
        SetTimer(win, 1, 4100, nullptr);
    filter();
    refresh();
}
