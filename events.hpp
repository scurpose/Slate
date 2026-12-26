case PREPARED:
managerReady = bool(a);
if (!managerReady)
    flash(tr(L"WinGet is unavailable · Press F5 to retry"));
refresh();
return 0;
case SCANNED: {
    if (discovery.joinable())
        discovery.join();
    discovering = false;
    managerReady = bool(a);
    unique_ptr<set<S>> ids(reinterpret_cast<set<S> *>(b));
    if (closing) {
        DestroyWindow(h);
        return 0;
    }
    exported = move(*ids);
    for (auto &id : removedDuringScan)
        exported.erase(id);
    rescan();
    if (!managerReady)
        flash(tr(L"WinGet is unavailable · Press F5 to retry"));
    return 0;
}
case START:
current = int(a);
items[current].status = removing                        ? tr(L"Removing…")
                        : items[current].kind <= Store  ? tr(L"Installing…")
                        : items[current].kind <= Direct ? tr(L"Downloading…")
                                                        : tr(L"Opening…");
refresh();
return 0;
case FINISHED: {
    unique_ptr<Result> result(reinterpret_cast<Result *>(b));
    int i = result->i;
    auto &item = items[i];
    pending.erase(i);
    item.status = result->text;
    item.failed = result->fail;
    done++;
    errors += result->fail;
    if (!removing) {
        if (result->fail)
            item.checked = true;
        else if (item.kind <= Store) {
            try {
                state[i] = detect(item, snapshot(), exported);
            } catch (...) {
            }
            state[i].installed = true;
            knownSuccess.insert(i);
        } else if (item.kind <= Direct)
            state[i].file = result->saved;
        receipts.insert(i);
    }
    filter();
    refresh();
    return 0;
}
case COMPLETE: {
    worker.join();
    busy = false;
    current = -1;
    if (removing) {
        removing = false;
        int i = queueIds.front();
        if (!errors) {
            knownSuccess.erase(i);
            for (auto key : {lower(items[i].id), lower(state[i].matched)}) {
                exported.erase(key);
                if (discovering)
                    removedDuringScan.insert(key);
            }
            if (!state[i].appx.empty())
                for (int j = 0; j < int(state.size()); ++j) {
                    if (i != j && state[i].appx == state[j].appx) {
                        exported.erase(lower(state[j].matched));
                        knownSuccess.erase(j);
                        if (discovering)
                            removedDuringScan.insert(lower(state[j].matched));
                    }
                }
            state[i] = {};
            receipts.erase(i);
            rescan();
            if (!state[i].installed) {
                cleanResidue(i);
                flash(localized(items[i].name) + tr(L" · removed"));
            } else
                flash(tr(L"App still detected · Press F5 to check"));
        } else {
            flash(tr(L"Could not remove · ") + items[i].status);
            if (confirm(tr(L"Removal did not finish. Open Windows Settings?")))
                openLink(L"ms-settings:appsfeatures");
            items[i].failed = false;
            items[i].status.clear();
            rescan();
        }
    } else {
        for (int i : pending) {
            items[i].checked = true;
            items[i].status.clear();
        }
        pending.clear();
        rescan();
        if (active != 2 || libraryPage || errors)
            flash(tr(L"Processed: ") + to_wstring(done) + tr(L"   ·   Errors: ") + to_wstring(errors));
    }
    filter();
    refresh();
    return 0;
}
