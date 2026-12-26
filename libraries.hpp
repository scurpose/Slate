#pragma once
// Native runtime bundles share catalog IDs with individual program cards.
struct RuntimeGroup {
    S title, description;
    bool on = true;
};
vector<RuntimeGroup> groups = {{L"DirectX", L"June 2010 · D3DX, XAudio 2.7, XInput 1.3"},
                               {L"Visual C++", L"2005, 2008, 2010, 2012, 2013, 2015–2026 · x86 and x64"},
                               {L".NET Framework", L"4.8.1 · For classic Windows apps"},
                               {L".NET Desktop", L"Versions 8, 9, 10 and 11 · x86 and x64"},
                               {L".NET Desktop · legacy", L"Versions 3.1, 5, 6 and 7 · x86 and x64"},
                               {L"ASP.NET Core", L"Versions 8–11 · For web apps · x86 and x64"}};
int groupOf(const S &id) {
    if (id == L"Microsoft.DirectX")
        return 0;
    if (id.starts_with(L"Microsoft.VCRedist."))
        return 1;
    if (id == L"Microsoft.DotNet.Framework.Runtime")
        return 2;
    if (id.starts_with(L"Microsoft.DotNet.DesktopRuntime.")) {
        auto v = id.substr(id.rfind(L'.') + 1);
        return _wtoi(v.c_str()) >= 8 ? 3 : 4;
    }
    if (id.starts_with(L"Microsoft.DotNet.AspNetCore."))
        return 5;
    return -1;
}
vector<int> bundleItems() {
    vector<int> ids;
    for (int i = 0; i < int(items.size()); ++i) {
        int group = groupOf(items[i].id);
        if (group >= 0 && groups[group].on && selectable(i))
            ids.push_back(i);
    }
    return ids;
}
void drawLibrary(Graphics &g, int x, int w) {
    maxY = scrollY = 0;
    auto ids = bundleItems();
    auto n = ids.size();
    int size = 0;
    for (int i : ids)
        size += mb(i);
    int bottom = H - 100, top = 73;
    txt(g, tr(L"Runtimes"), x, 9, w - 126, 35, 22, white, 1);
    txt(g, tr(L"Components for games and Windows apps"), x, 43, w - 110, 21, 14, muted);
    button(g, Back, tr(L"Back"), W - 133, 17, 108, 36, false, 0xe72b);
    int rowH = clamp((bottom - top - 49) / int(groups.size()), 43, 85);
    int y = top;
    for (int j = 0; j < int(groups.size()); j++) {
        auto &entry = groups[j];
        bool on = entry.on;
        int id = Group + j;
        auto first = find_if(items.begin(), items.end(), [&](auto &a) { return groupOf(a.id) == j; });
        int h = rowH - (rowH < 59 ? 4 : 9), cy = y + h / 2;
        box(g, x, y, w, h, 10, hover == id ? 0x212427 : card, on ? 0x314139 : line);
        if (first != items.end())
            appIcon(g, *first, x + 15, cy - 16);
        txt(g, localized(entry.title), x + 62, cy - 21, w - 125, 23, 15, white, 1);
        txt(g, localized(entry.description), x + 62, cy, w - 107, 21, 12, muted);
        int cx = x + w - 47;
        box(g, cx, cy - 9, 33, 18, 9, on ? mint : 0x383b42);
        box(g, cx + (on ? 18 : 3), cy - 6, 12, 12, 6, on ? ink : white);
        hit(id, x, y, w, h);
        y += rowH;
    }
    txt(g, tr(L"Some legacy versions no longer receive security updates."), x, y, w, 22, 12, muted);
    txt(g, tr(L"Enable .NET Framework 3.5 separately in Windows."), x, y + 21, w, 22, 12, muted);
    box(g, bar, bottom, W - bar, 100, 0, side);
    box(g, bar, bottom, W - bar, 1, 0, line);
    txt(g,
        n ? tr(L"Packages: ") + to_wstring(n) + L"    ·    ≈ " + spaceText(size) : tr(L"Nothing to install"),
        x, bottom + 14, w - 190, 32, 16, white, 1);
    button(g, n ? BundleInstall : 0, tr(L"Install"), W - 190, bottom + 23, 165, 44, n != 0, 0xe896);
    txt(g, tr(L"Installed components are skipped."), x, bottom + 48, w - 177, 21, 13, muted);
    txt(g, tr(L"Review individual packages in Selected."), x, bottom + 68, w - 177, 21, 12, muted);
}
