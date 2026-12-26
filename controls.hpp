#pragma once
set<int> receipts, pending;
int popupId = 0;
bool removing = false;
bool available(int i) {
    return state[i].available();
}
bool selectable(int i) {
    return listed(items[i]) && !available(i) && !pending.contains(i);
}
int mb(int i) {
    auto it = estimates.find(items[i].id);
    return it == estimates.end() ? 0 : it->second;
}
S spaceText(int amount) {
    if (amount < 1024)
        return to_wstring(amount) + tr(L" MB");
    wchar_t s[40];
    swprintf(s, 40, tr(L"%.2f GB"), amount / 1024.0);
    S text = s;
    if (russian)
        replace(text.begin(), text.end(), L'.', L',');
    return text;
}
S totalText() {
    int size = 0, unknown = 0;
    for (int i = 0; i < int(items.size()); ++i)
        if ((items[i].checked && selectable(i)) || (busy && !removing && pending.contains(i))) {
            if (mb(i))
                size += mb(i);
            else
                ++unknown;
        }
    if (!size)
        return unknown ? tr(L"Opens a website or folder") : L"";
    return L"≈ " + spaceText(size) + (unknown ? tr(L"  ·  excluding manual steps") : tr(L" on disk"));
}
S cardStatus(int i) {
    const auto &a = items[i];
    auto &p = state[i];
    if (pending.contains(i))
        return a.status;
    if (p.installed)
        return a.status == tr(L"Restart required") ? a.status : tr(L"Installed");
    if (!p.file.empty())
        return tr(L"Downloaded");
    if (!a.status.empty())
        return a.status;
    if (a.kind == Site)
        return tr(L"Website · ") + localized(a.desc);
    if (a.kind == Local)
        return tr(L"Folder · ") + localized(a.desc);
    if (a.kind == GitHub || a.kind == Direct)
        return tr(L"File · ") + localized(a.desc);
    return localized(a.desc);
}
void square(Graphics &g, int id, int x, int y, int size, int symbol, bool warn = false) {
    bool over = hover == id;
    box(g, x, y, size, size, 8, over ? (warn ? 0x412629 : 0x292c32) : 0x1b1d21, over ? 0x44484f : line);
    auto iconColor = over ? (warn ? red : white) : 0xc4cad0;
    if (symbol == 0xe8b7 || id == Load) {
        auto st = g.Save();
        float u = size > 30 ? 1.05f : .79f;
        g.TranslateTransform(x + size / 2.f, y + size / 2.f);
        g.ScaleTransform(u, u);
        Pen pen(col(iconColor), 1.5f);
        pen.SetLineJoin(LineJoinRound);
        PointF path[] = {{-8, 6}, {-8, -6}, {-2, -6}, {0, -4}, {8, -4}, {8, 6}, {-8, 6}};
        g.DrawLines(&pen, path, 7);
        g.DrawLine(&pen, -8, -1, 8, -1);
        g.Restore(st);
    } else
        glyph(g, symbol, x, y, size, size, size > 30 ? 17 : 14, iconColor);
}
void cardControls(Graphics &g, int i, int x, int y, int w, int h, int top, int end) {
    int cy = y + h / 2;
    if (available(i) && !pending.contains(i)) {
        for (int j = 0; j < 2; j++) {
            int id = (j ? Trash : Reveal) + i, xx = x + w - (j ? 36 : 68);
            square(g, id, xx, cy - 14, 28, j ? 0xe74d : 0xe8b7, j);
            int t = max(cy - 14, top), b = min(cy + 14, end);
            if (b > t)
                hit(id, xx, t, 28, b - t);
        }
    } else if (!pending.contains(i)) {
        int cx = x + w - 33;
        bool on = items[i].checked;
        box(g, cx, cy - 9, 18, 18, 4, on ? mint : 0x121316, on ? mint : hover == Card + i ? muted : 0x555860);
        if (on) {
            Pen p(col(ink), 2);
            p.SetLineJoin(LineJoinRound);
            Point pts[] = {{cx + 4, cy}, {cx + 8, cy + 3}, {cx + 14, cy - 4}};
            g.DrawLines(&p, pts, 3);
        }
    } else
        glyph(g, 0xe895, x + w - 42, y, 34, h, 16, mint);
}
void drawCard(Graphics &g, int i, int x, int y, int w, int h, int top, int end) {
    auto &a = items[i];
    bool on = a.checked && selectable(i), over = hover == Card + i && selectable(i);
    box(g, x, y, w, h, 11, on ? (over ? 0x20372e : 0x192a24) : (over ? 0x202125 : card),
        focusCard == i ? mint
        : on           ? 0x487a66
        : over         ? 0x43464e
                       : line);
    appIcon(g, a, x + 14, y + (h - 32) / 2);
    int left = x + 56, tw = w - (available(i) ? 129 : 97);
    txt(g, localized(a.name), left, y + 11, tw, 24, 15, white, 1);
    txt(g, cardStatus(i), left, y + 36, tw, 20, 12,
        a.failed                              ? red
        : available(i) || pending.contains(i) ? mint
                                              : muted);
    hit(Card + i, x, max(y, top), w, min(y + h, end) - max(y, top));
    cardControls(g, i, x, y, w, h, top, end);
}
void selectedList(Graphics &g, int x, int w, int top, int end) {
    bool local = active == localView;
    txt(g, local ? tr(L"On this PC") : tr(L"Selected"), x, top, w - 200, 39, 20, white, 1);
    txt(g, local ? tr(L"Found: ") + to_wstring(visible.size()) : totalText(), x + 135, top, w - 135, 39, 14,
        mint, 1, 2);
    top += 44;
    int row = 68;
    maxY = max(0, int(visible.size()) * row - (end - top) + 4);
    scrollY = clamp(scrollY, 0, maxY);
    auto saved = g.Save();
    g.SetClip(Rect(bar, top, W - bar, end - top));
    int y = top - scrollY;
    for (int i : visible) {
        if (y + 61 > top && y < end) {
            auto &a = items[i];
            int id = Card + i;
            bool ready = available(i) || pending.contains(i);
            box(g, x, y, w, 60, 10, hover == id && selectable(i) ? 0x202525 : card,
                focusCard == i ? mint : line);
            appIcon(g, a, x + 15, y + 14);
            txt(g, localized(a.name), x + 60, y + 6, w - 202, 25, 15, white, 1);
            S detail = (ready || a.failed || !a.status.empty())
                           ? cardStatus(i)
                           : label(a.kind) + L"  ·  " + localized(a.desc);
            if (!ready && !a.failed && a.status.empty() && (a.kind == GitHub || a.kind == Direct))
                detail = label(a.kind) + tr(L"  ·  Saved to Downloads › Slate");
            if (ready && !state[i].location.empty())
                detail += L"  ·  " + state[i].location.wstring();
            else if (ready && !state[i].file.empty())
                detail += L"  ·  " + state[i].file.parent_path().wstring();
            txt(g, detail, x + 60, y + 31, w - (ready ? 145 : 215), 22, 12,
                a.failed ? red
                : ready  ? mint
                         : muted);
            if (!ready)
                txt(g, mb(i) ? L"≈ " + spaceText(mb(i)) : tr(L"Manual"), x + w - 146, y, 96, 60, 13, muted, 0,
                    2);
            hit(id, x, max(y, top), w, min(end, y + 60) - max(y, top));
            cardControls(g, i, x, y, w, 60, top, end);
        }
        y += row;
    }
    if (visible.empty()) {
        txt(g,
            query.empty() ? (local ? tr(L"No apps found") : tr(L"No apps selected yet")) : tr(L"No matches"),
            x, top + (end - top) / 2 - 40, w, 34, 19, white, 1, 1);
        button(g, Reset, tr(L"All apps"), x + w / 2 - 80, top + (end - top) / 2 + 10, 160, 38);
    }
    g.Restore(saved);
    scrollbar(g, W - 10, top + 5, end - top - 10, maxY, scrollY, Track, thumb);
}
void header(Graphics &g, int x, int w) {
    box(g, x, 17, w - 101, 39, 10, 0x17181c, GetFocus() == edit ? 0x557768 : line);
    glyph(g, 0xe721, x + 6, 17, 30, 39, 16, muted);
    if (GetWindowTextLengthW(edit)) {
        glyph(g, 0xe711, x + w - 135, 17, 32, 39, 13, hover == ClearSearch ? white : muted);
        hit(ClearSearch, x + w - 135, 17, 32, 39);
    }
    square(g, Load, x + w - 87, 17, 39, 0xe8e5);
    hit(Load, x + w - 87, 17, 39, 39);
    square(g, Save, x + w - 39, 17, 39, 0xe74e);
    hit(Save, x + w - 39, 17, 39, 39);
}
void footer(Graphics &g) {
    int y = H - 84, x = bar + 25, w = W - x - 25;
    box(g, bar, y, W - bar, 84, 0, 0x101114);
    box(g, bar, y, W - bar, 1, 0, line);
    if (busy) {
        S name = current < 0 ? tr(L"Getting ready…") : localized(items[current].name);
        txt(g, (removing ? tr(L"Removing · ") : L"") + name, x, y + 11, w - 170, 28, 16, white, 1);
        txt(g,
            stopFlag ? tr(L"Stopping after the current step")
                     : to_wstring(done) + tr(L" of ") + to_wstring(queueIds.size()),
            x, y + 40, w - 170, 23, 13, muted);
        if (!queueIds.empty())
            box(g, bar, y, float(W - bar) * done / queueIds.size(), 2, 0, mint);
        if (!removing)
            button(g, stopFlag ? 0 : Stop, tr(L"Stop"), W - 176, y + 20, 151, 42);
        return;
    }
    int avail = w - 180;
    bool inCart = active == 2;
    if (!notice.empty()) {
        txt(g, notice, x, y + 10, avail, 60, 14, white, 1);
    } else if (inCart && !managerReady &&
               any_of(items.begin(), items.end(), [](auto &a) { return a.checked && a.kind <= Store; })) {
        txt(g, discovering ? tr(L"Setting up WinGet…") : tr(L"WinGet setup failed"), x, y + 10, avail, 27, 14,
            white, 1);
        txt(g, discovering ? tr(L"You can keep choosing apps.") : tr(L"Check your connection and try again."),
            x, y + 40, avail, 22, 12, muted);
    } else if (inCart && countSelected) {
        int links = 0, assets = 0, packages = 0;
        for (auto &a : items)
            if (a.checked) {
                links += a.kind >= Site;
                assets += a.kind == GitHub || a.kind == Direct;
                packages += a.kind <= Store;
            }
        S msg = tr(L"Ready to install: ") + to_wstring(packages);
        if (assets || links)
            msg = tr(L"Selected: ") + to_wstring(countSelected) + tr(L"   ·   Manual steps: ") +
                  to_wstring(assets + links);
        txt(g, msg, x, y + 4, avail, 25, 14, white, 1);
        txt(g,
            packages ? tr(L"Installing means you accept the package licenses")
            : assets ? tr(L"Files are saved to Downloads › Slate.")
                     : tr(L"The selected websites or folders will open."),
            x, y + 28, avail, 20, 12, muted);
        txt(g,
            packages ? tr(L"and the terms of each source.")
            : assets ? tr(L"Open the folder to launch the file.")
                     : tr(L"Finish the installation manually."),
            x, y + 47, avail, 21, 12, muted);
    } else if (countSelected) {
        txt(g, tr(L"Selected: ") + to_wstring(countSelected) + L"   ·   " + totalText(), x, y + 11, avail, 29,
            15, white, 1);
        txt(g, tr(L"Clear selection"), x, y + 41, 100, 26, 13, hover == Clear ? white : muted);
        hit(Clear, x, y + 39, 96, 30);
    } else if (!receipts.empty() && inCart) {
        txt(g, tr(L"Processed: ") + to_wstring(done) + tr(L"    ·    Errors: ") + to_wstring(errors), x,
            y + 11, avail - 48, 28, 14, white, 1);
        txt(g, tr(L"App statuses updated"), x, y + 40, avail - 43, 24, 13, muted);
        square(g, ShowLog, x + avail - 39, y + 23, 37, 0xe8a5);
        hit(ShowLog, x + avail - 39, y + 23, 37, 37);
    } else if (active == localView) {
        txt(g, discovering ? tr(L"Checking installed apps…") : tr(L"Apps found in the catalog"), x, y + 11, w,
            28, 15, white, 1);
        txt(g, tr(L"F5  ·  Refresh list"), x, y + 39, w, 24, 13, muted);
        return;
    } else {
        txt(g, tr(L"Choose apps to install"), x, y + 11, avail, 28, 15, white, 1);
        txt(g,
            to_wstring(catalogCount()) + tr(L" entries  ·  ") + to_wstring(cats.size() - 3) +
                tr(L" categories"),
            x, y + 39, avail, 24, 13, muted);
    }
    if (inCart && !countSelected && !receipts.empty())
        button(g, Finish, tr(L"Done"), W - 190, y + 20, 165, 44, true);
    else {
        bool needs = any_of(items.begin(), items.end(), [](auto &a) { return a.checked && a.kind <= Store; });
        bool wait = inCart && needs && !managerReady;
        button(g,
               !countSelected ? 0
               : wait         ? (discovering ? 0 : GetWinget)
                              : Primary,
               wait ? (discovering ? tr(L"Getting ready…") : tr(L"Retry")) : tr(L"Install"), W - 190, y + 20,
               165, 44, countSelected && (!wait || !discovering), wait ? 0 : 0xe896);
    }
}
void tooltip(Graphics &g) {
    if (!popupId || popupId != hover)
        return;
    S s;
    if (hover == Language)
        s = tr(L"Switch to Russian");
    else if (hover == Load)
        s = tr(L"Open app list");
    else if (hover == Save)
        s = tr(L"Save app list");
    else if (hover == ShowLog)
        s = tr(L"Logs");
    else if (hover == OnDisk)
        s = tr(L"Installed apps and downloaded files");
    else if (hover >= Trash)
        s = tr(L"Remove");
    else if (hover >= Reveal)
        s = tr(L"Open file location");
    else if (hover >= Card && hover < Card + int(items.size())) {
        int i = hover - Card;
        auto &a = items[i];
        s = localized(a.name) + L"  ·  " +
            (available(i)       ? cardStatus(i)
             : a.status.empty() ? localized(a.desc)
                                : a.status);
    }
    if (s.empty())
        return;
    for (auto &h : hits)
        if (h.id == hover) {
            int w = min(380, 20 + int(s.size()) * 8),
                x = max(hover == OnDisk || hover == Language ? 12 : bar + 4,
                        min(W - w - 12, int(h.r.GetRight()) - w));
            int y = int(h.r.GetBottom()) + 5;
            if (y + 34 > H)
                y = int(h.r.Y) - 38;
            box(g, x, y, w, 31, 7, 0x34363d, 0x474951);
            txt(g, s, x + 7, y, w - 14, 31, 13, white, 0, 1);
            return;
        }
}
