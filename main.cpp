#include "actions.hpp"
using namespace Gdiplus;
constexpr int START = WM_APP + 1, FINISHED = WM_APP + 2, COMPLETE = WM_APP + 3;
enum Button {
    Clear = 1,
    Primary,
    Reset,
    Save,
    Load,
    ShowLog,
    OnDisk,
    Track,
    NavTrack,
    Libraries,
    Stop,
    Finish,
    BundleInstall,
    Back,
    GetWinget,
    Language,

    ClearSearch,
    Group = 50,
    Nav = 100,
    Card = 10000,
    Reveal = 20000,
    Trash = 30000
};
constexpr DWORD bg = 0x0b0c0e, side = 0x101113, card = 0x151619, line = 0x27282c, white = 0xf5f6f8,
                muted = 0x9da0a9, dim = 0x797e88, mint = 0x81e5bd, ink = 0x0b2019, red = 0xff9287;
HWND win, edit;
HFONT editFont;
HBRUSH editBg;
WNDPROC oldEdit;
float scale = 1;
int W = 1100, H = 760, bar = 213, scrollY = 0, navY = 0, maxY = 0, maxNav = 0, hover = 0, pressed = 0,
    active = 0;
int countSelected = 0, current = -1, done = 0, errors = 0, focusCard = -1;
bool libraryPage = false, busy = false;
atomic_bool stopFlag = false;
thread worker;
vector<int> queueIds, visible;
S query, notice, appVersion;
constexpr int categoryTop = 300, versionHeight = 42;
int categorySpace() {
    return max(1, H - versionHeight - categoryTop - 8);
}
int categoryRowHeight() {
    int rows = clamp(categorySpace() / 32, 1, max(1, int(cats.size()) - 3));
    return clamp(categorySpace() / rows, 32, 41);
}
int categoryHeight() {
    int step = categoryRowHeight();
    return max(1, categorySpace() / step * step);
}
map<S, int> iconIndex;
map<S, unique_ptr<Bitmap>> icons;
struct Hit {
    int id;
    RectF r;
};
vector<Hit> hits;
RectF thumb, navThumb;
int drag = 0, grab = 0;
void refresh() {
    InvalidateRect(win, nullptr, FALSE);
}
int px(float n) {
    return int(n * scale + .5f);
}
Color col(DWORD c) {
    return Color(0xff000000u | c);
}
map<pair<int, int>, unique_ptr<Font>> fonts;
Font *font(int size, int type) {
    auto &f = fonts[{size, type}];
    if (!f)
        f = make_unique<Font>(type == 2   ? L"Segoe MDL2 Assets"
                              : type == 1 ? L"Segoe UI Semibold"
                                          : L"Segoe UI",
                              float(size), FontStyleRegular, UnitPixel);
    return f.get();
}
void txt(Graphics &g, const S &s, int x, int y, int w, int h, int size, DWORD c, int type = 0,
         int align = 0) {
    if (w < 1 || s.empty())
        return;
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetAlignment(StringAlignment(align));
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    SolidBrush b(col(c));
    g.DrawString(s.c_str(), -1, font(size, type), RectF(float(x), float(y), float(w), float(h)), &fmt, &b);
}
void glyph(Graphics &g, wchar_t c, int x, int y, int w, int h, int size, DWORD color) {
    txt(g, S(1, c), x, y, w, h, size, color, 2, 1);
}
void box(Graphics &g, float x, float y, float w, float h, float r, DWORD c, DWORD border = 0) {
    SolidBrush b(col(c));
    if (!r) {
        g.FillRectangle(&b, x, y, w, h);
        return;
    }
    GraphicsPath p;
    float d = r * 2;
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
    g.FillPath(&b, &p);
    if (border) {
        Pen pen(col(border), 1);
        g.DrawPath(&pen, &p);
    }
}
void hit(int id, int x, int y, int w, int h) {
    hits.push_back({id, RectF(float(x), float(y), float(w), float(h))});
}
void button(Graphics &g, int id, S s, int x, int y, int w, int h, bool bright = false, wchar_t symbol = 0) {
    bool over = hover == id && id;
    box(g, x, y, w, h, 9, bright ? (over ? 0xa0f2d1 : mint) : (over ? 0x292b30 : 0x1b1c20),
        bright ? 0 : line);
    DWORD c = bright ? ink : id ? white : dim;
    if (symbol)
        glyph(g, symbol, x + 8, y, 26, h, 15, c);
    txt(g, s, x + (symbol ? 25 : 0), y, w - (symbol ? 25 : 0), h, 14, c, 1, 1);
    if (id)
        hit(id, x, y, w, h);
}
void logo(Graphics &g) {
    SolidBrush b(col(mint));
    for (int n : {0, 9, 18}) {
        PointF p[] = {{float(23 + n), 46}, {float(31 + n), 25}, {float(37 + n), 25}, {float(29 + n), 46}};
        g.FillPolygon(&b, p, 4);
    }
    txt(g, L"Slate", 62, 14, 57, 41, 22, white, 1);
    txt(g, L"by scurpose", 119, 23, bar - 123, 30, 11, muted);
}
void appIcon(Graphics &g, const Item &a, int x, int y) {
    auto &image = icons[a.domain];
    if (!image && iconIndex.contains(a.domain)) {
        auto data = resource(iconIndex[a.domain]);
        IStream *stream = SHCreateMemStream((BYTE *)data.data(), UINT(data.size()));
        if (stream) {
            {
                Bitmap src(stream);
                if (src.GetLastStatus() == Ok) {
                    // Keep only small, independent thumbnails in the paint cache.
                    image = make_unique<Bitmap>(80, 80, PixelFormat32bppPARGB);
                    Graphics target(image.get());
                    target.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                    float ratio = 80.f / max(src.GetWidth(), src.GetHeight());
                    float w = ratio * src.GetWidth(), h = ratio * src.GetHeight();
                    target.DrawImage(&src, (80 - w) / 2, (80 - h) / 2, w, h);
                }
            }
            stream->Release();
        }
    }
    if (image) {
        if (a.domain == L"ubisoft.com" || a.domain == L"prusa3d.com")
            box(g, x - 1, y - 1, 34, 34, 9, 0xe3e5e9);
        g.DrawImage(image.get(), x, y, 32, 32);
        return;
    }
    DWORD colors[] = {0xb5a4f9, 0x90c3ff, 0xf4bd82, 0x94e6ba, 0xe7a0bf};
    DWORD c = colors[a.name.front() % 5];
    box(g, x, y, 32, 32, 9, 0x25272d);
    txt(g, a.name.substr(0, 1), x, y, 32, 32, 18, c, 1, 1);
}
void scrollbar(Graphics &, int, int, int, int, int, int, RectF &);
constexpr int localView = -1;
bool listMode() {
    return active == 2 || active == localView;
}
#include "controls.hpp"
int selected() {
    return int(count_if(items.begin(), items.end(), [](auto &a) { return a.checked; }));
}
void filter() {
    visible.clear();
    countSelected = selected();
    for (int c = 3; c < int(cats.size()); c++)
        for (int i = 0; i < int(items.size()); i++) {
            auto &a = items[i];
            if (a.cat != c)
                continue;
            if (!listed(a) && active != 2)
                continue;
            if (active == localView && !available(i))
                continue;
            if (active == 1 && !a.mine)
                continue;
            if (active == 2 && !a.checked && !receipts.contains(i) && !pending.contains(i))
                continue;
            if (active >= 3 && active != c)
                continue;
            if (!query.empty() && a.search.find(query) == S::npos)
                continue;
            visible.push_back(i);
        }
}
void scrollbar(Graphics &g, int x, int y, int height, int maximum, int offset, int id, RectF &r) {
    if (maximum <= 0) {
        r = {};
        return;
    }
    int h = max(28, height * height / (height + maximum)), top = y + (height - h) * offset / maximum;
    r = RectF(float(x), float(top), 5.f, float(h));
    box(g, x, top, 4, h, 2, hover == id || drag == id ? 0x848991 : 0x383a40);
    hit(id, x - 5, y, 13, height);
}
void sidebar(Graphics &g) {
    box(g, 0, 0, bar, H, 0, side);
    box(g, bar - 1, 0, 1, H, 0, line);
    logo(g);
    const wchar_t symbols[] = {0xe80a, 0xe77b, 0xe73a, 0xe774, 0xe8bd, 0xe72e, 0xeda2, 0xe770,
                               0xe8d6, 0xeb9f, 0xe8a5, 0xe7fc, 0xe774, 0xe753, 0xe9d9, 0xe943,
                               0xe945, 0xea18, 0xe914, 0xe713, 0xe8a7, 0xe943, 0xe8a7};
    int height = categoryHeight();
    auto row = [&](int n, int y, int h) {
        int id = Nav + n;
        bool sel = active == n && !libraryPage;
        if (sel || hover == id || n == 2)
            box(g, 12, y, bar - 24, h - 2, 8,
                n == 2 ? (sel || hover == id ? 0x234639 : 0x182e26)
                : sel  ? 0x222629
                       : 0x1c1e21);
        DWORD c = sel || n == 2 ? mint : hover == id ? white : 0xb4b7be;
        glyph(g, n < int(size(symbols)) ? symbols[n] : 0xe8b7, 19, y, 29, h - 2, 16, c);
        txt(g, localized(cats[n]), 54, y, bar - (n == 2 ? 108 : 71), h - 2, 14,
            n == 2 ? mint
            : sel  ? white
                   : c,
            sel || n == 2);
        if (n == 2) {
            box(g, bar - 52, y + (h - 23) / 2, 32, 21, 7, countSelected ? 0x233a32 : 0x26272b);
            txt(g, to_wstring(countSelected), bar - 52, y + (h - 23) / 2, 32, 21, 12,
                countSelected ? mint : muted, 1, 1);
        }

        int first = max(y, n >= 3 ? categoryTop : 0);
        int last = min(y + h - 2, categoryTop + height);
        if (last > first)
            hit(id, 12, first, bar - 24, last - first);
    };
    row(0, 65, 37);
    row(1, 103, 37);
    bool disk = active == localView && !libraryPage;
    if (disk || hover == OnDisk)
        box(g, 12, 141, bar - 24, 35, 8, disk ? 0x222629 : 0x1c1e21);
    glyph(g, 0xe7f8, 19, 141, 29, 35, 16, disk ? mint : muted);
    txt(g, tr(L"On this PC"), 54, 141, bar - 106, 35, 14, disk ? white : 0xb4b7be, disk);
    txt(g, to_wstring(count_if(state.begin(), state.end(), [](const auto &p) { return p.available(); })),
        bar - 57, 141, 41, 35, 12, muted, 0, 1);
    hit(OnDisk, 12, 141, bar - 24, 35);
    if (libraryPage || hover == Libraries)
        box(g, 12, 179, bar - 24, 35, 8, libraryPage ? 0x222629 : 0x1c1e21);
    glyph(g, 0xe8a7, 19, 179, 29, 35, 16, libraryPage ? white : muted);
    txt(g, tr(L"Runtimes"), 54, 179, bar - 64, 35, 14, libraryPage ? white : 0xb4b7be, libraryPage);
    hit(Libraries, 12, 179, bar - 24, 35);
    row(2, 219, 38);
    box(g, 20, 268, bar - 40, 1, 0, line);
    txt(g, tr(L"CATEGORIES"), 24, 272, bar - 44, 27, 11, dim, 1);
    int h = categoryRowHeight();
    maxNav = max(0, (int(cats.size()) - 3) * h - height);
    navY = clamp(navY, 0, maxNav);
    auto saved = g.Save();
    g.SetClip(Rect(0, categoryTop, bar, height));
    for (int n = 3; n < int(cats.size()); n++) {
        int y = categoryTop + (n - 3) * h - navY;
        if (y + h > categoryTop && y < categoryTop + height)
            row(n, y, h);
    }
    g.Restore(saved);
    scrollbar(g, bar - 7, categoryTop, height, maxNav, navY, NavTrack, navThumb);
    int footerTop = H - versionHeight;
    box(g, 20, footerTop, bar - 40, 1, 0, line);
    txt(g, tr(L"Version ") + appVersion, 24, footerTop, bar - 89, versionHeight, 12, muted);
    box(g, bar - 57, footerTop + 9, 36, 24, 6, hover == Language ? 0x282c32 : 0x17191c, line);
    txt(g, tr(L"RU"), bar - 57, footerTop + 9, 36, 24, 11, hover == Language ? mint : muted, 1, 1);
    hit(Language, bar - 57, footerTop + 9, 36, 24);
}
int columns() {
    return max(1, (W - bar - 42) / 250);
}
int itemPosition(int j) {
    if (listMode())
        return j * 68;
    int yy = 0, start = 0;
    for (int k = 0; k <= j; k++) {
        if (!k || items[visible[k]].cat != items[visible[k - 1]].cat) {
            yy += (k ? 86 : 0) + 49;
            start = k;
        } else if ((k - start) % columns() == 0)
            yy += 79;
    }
    return yy;
}
void drawList(Graphics &g, int left, int width, int top, int end) {
    if (listMode()) {
        selectedList(g, left, width, top, end);
        return;
    }
    int cols = columns(), gap = 10, cw = (width - gap * (cols - 1)) / cols;
    auto saved = g.Save();
    g.SetClip(Rect(bar, top, W - bar, end - top));
    int y = top - scrollY;
    for (size_t k = 0; k < visible.size();) {
        int c = items[visible[k]].cat;
        size_t first = k;
        while (k < visible.size() && items[visible[k]].cat == c)
            k++;
        if (y + 49 >= top && y < end) {
            txt(g, localized(cats[c]), left, y + 2, width - 55, 43, 19, white, 1);
            txt(g, to_wstring(k - first), left + width - 50, y + 3, 48, 43, 13, dim, 1, 2);
        }
        y += 49;
        for (size_t j = first; j < k; j++) {
            int column = int(j - first) % cols;
            if (y + 69 > top && y < end)
                drawCard(g, visible[j], left + (cw + gap) * column, y, cw, 69, top, end);
            if (column == cols - 1 || j + 1 == k)
                y += 79;
        }
        y += 7;
    }
    maxY = max(0, y + scrollY - end + 8);
    if (scrollY > maxY) {
        scrollY = maxY;
        refresh();
    }
    if (visible.empty()) {
        glyph(g, 0xe721, left, top + (end - top) / 2 - 64, width, 40, 30, dim);
        txt(g, query.empty() ? tr(L"No apps selected yet") : tr(L"No results"), left,
            top + (end - top) / 2 - 16, width, 34, 19, white, 1, 1);
        button(g, Reset, tr(L"All apps"), left + width / 2 - 78, top + (end - top) / 2 + 33, 156, 37);
    }
    g.Restore(saved);
    scrollbar(g, W - 10, top + 5, end - top - 10, maxY, scrollY, Track, thumb);
}
#include "libraries.hpp"
void draw(HDC dc) {
    hits.clear();
    Graphics g(dc);
    g.ScaleTransform(scale, scale);
    g.Clear(col(bg));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
    sidebar(g);
    int left = bar + 25, w = W - left - 25;
    if (libraryPage) {
        drawLibrary(g, left, w);
        tooltip(g);
        return;
    }
    header(g, left, w);
    drawList(g, left, w, 68, H - 84);
    footer(g);
    tooltip(g);
}
void layout() {
    RECT r;
    GetClientRect(win, &r);
    W = int(r.right / scale);
    H = int(r.bottom / scale);
    bar = W < 860 ? 190 : 213;
    if (edit) {
        MoveWindow(edit, px(bar + 63), px(26), px(max(30, W - bar - 224)), px(23), TRUE);
        ShowWindow(edit, libraryPage ? SW_HIDE : SW_SHOWNA);
    }
    refresh();
}
void setFont() {
    auto old = editFont;
    editFont = CreateFontW(-px(15), 0, 0, 0, 400, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0,
                           CLEARTYPE_QUALITY, 0, L"Segoe UI");
    SendMessageW(edit, WM_SETFONT, WPARAM(editFont), TRUE);
    if (old)
        DeleteObject(old);
}
void info(S s) {
    MessageBoxW(win, s.c_str(), L"Slate", MB_OK | MB_ICONINFORMATION);
}
bool openLink(const S &s) {
    return INT_PTR(ShellExecuteW(win, L"open", s.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}
void presetFile(bool save, const fs::path &buf) {
    if (save) {
        ofstream file(fs::path(buf), ios::binary);
        file << "# Slate 1\r\n";
        for (auto &a : items)
            if (a.checked)
                file << utf(a.id) << "\r\n";
        file.close();
        notice = file ? tr(L"App list saved") : tr(L"Could not write file");
    } else {
        set<S> ids;
        for (auto s : split(readText(buf), '\n')) {
            s = trim(s);
            if (!s.empty() && s[0] != '#')
                ids.insert(canonicalID(s));
        }
        int n = 0;
        for (auto &a : items)
            if (ids.count(lower(a.id)))
                n++;
        if (!n) {
            info(tr(L"No known apps found in this file. Your selection is unchanged."));
            return;
        }
        if (countSelected && MessageBoxW(win, tr(L"Replace the current selection with this app list?"),
                                         L"Slate", MB_YESNO | MB_DEFBUTTON2) != IDYES)
            return;
        SetWindowTextW(edit, L"");
        active = 2;
        receipts.clear();
        scrollY = 0;
        for (auto &a : items) {
            int i = int(&a - items.data());
            a.checked = selectable(i) && ids.contains(lower(a.id));
            if (!selectable(i))
                continue;
            a.status.clear();
            a.failed = false;
        }
        if (n > selected())
            notice = tr(L"Already available or queued: ") + to_wstring(n - selected());
        if (ids.size() > size_t(n))
            notice = tr(L"Not in the catalog: ") + to_wstring(ids.size() - n);
    }
    filter();
    refresh();
}
void preset(bool save) {
    wchar_t buf[MAX_PATH] = L"Slate.txt";
    OPENFILENAMEW f{};
    f.lStructSize = sizeof(f);
    f.hwndOwner = win;
    f.lpstrFilter = tr(L"App list (*.txt)\0*.txt\0\0");
    f.lpstrFile = buf;
    f.nMaxFile = MAX_PATH;
    f.lpstrDefExt = L"txt";
    f.Flags = OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    f.lpstrTitle = save ? tr(L"Save an app list") : tr(L"Open an app list");
    if (!(save ? GetSaveFileNameW(&f) : GetOpenFileNameW(&f)))
        return;
    presetFile(save, buf);
}
#include "workflow.hpp"
int at(int x, int y) {
    for (auto i = hits.rbegin(); i != hits.rend(); i++)
        if (i->r.Contains(float(x), float(y)))
            return i->id;
    return 0;
}
void moveScroll(int delta, bool nav = false) {
    int &pos = nav ? navY : scrollY;
    int old = pos;
    pos = clamp(pos + delta, 0, nav ? maxNav : maxY);
    if (old != pos) {
        hover = popupId = 0;
        refresh();
    }
}
LRESULT CALLBACK editProc(HWND h, UINT m, WPARAM a, LPARAM b) {
    if ((m == WM_PAINT || m == WM_PRINTCLIENT) && !GetWindowTextLengthW(h) && GetFocus() != h) {
        auto result = CallWindowProcW(oldEdit, h, m, a, b);
        HDC dc = m == WM_PAINT ? GetDC(h) : (HDC)a;
        RECT rect;
        GetClientRect(h, &rect);
        auto old = SelectObject(dc, editFont);
        SetTextColor(dc, RGB(143, 147, 157));
        SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, tr(L"Search apps"), -1, &rect, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, old);
        if (m == WM_PAINT)
            ReleaseDC(h, dc);
        return result;
    }
    if (m == WM_SETFOCUS || m == WM_KILLFOCUS)
        InvalidateRect(h, nullptr, TRUE);
    if (m == WM_KEYDOWN && a == VK_F5)
        return SendMessageW(win, m, a, b);
    if (m == WM_KEYDOWN && (a == VK_ESCAPE || a == VK_RETURN)) {
        if (a == VK_ESCAPE)
            SetWindowTextW(h, L"");
        else if (visible.size() == 1)
            activate(Card + visible.front());
        SetFocus(win);
        return 0;
    }
    if (m == WM_KEYDOWN && (a == 'O' || a == 'S') && GetKeyState(VK_CONTROL) < 0) {
        activate(a == 'O' ? Load : Save);
        return 0;
    }
    if (m == WM_KEYDOWN && a == 'A' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        SendMessageW(h, EM_SETSEL, 0, -1);
        return 0;
    }
    if (m == WM_MOUSEWHEEL)
        return SendMessageW(win, m, a, b);
    return CallWindowProcW(oldEdit, h, m, a, b);
}
void key(WPARAM a) {
    bool ctrl = GetKeyState(VK_CONTROL) & 0x8000;
    if (a == VK_ESCAPE) {
        activate(libraryPage ? Back : Reset);
        return;
    }
    if (a == VK_F5) {
        if (!busy && !discovering) {
            knownSuccess.clear();
            exported.clear();
            startDiscovery(win);
        }
        rescan();
        return;
    }
    if (a == VK_NEXT || a == VK_PRIOR)
        moveScroll((a == VK_NEXT ? 1 : -1) * (H - 202));
    if (a == VK_HOME || a == VK_END)
        moveScroll(a == VK_HOME ? -maxY : maxY);
    if (libraryPage)
        return;
    if (ctrl && a == 'F') {
        SetFocus(edit);
        SendMessageW(edit, EM_SETSEL, 0, -1);
    }
    if (ctrl && (a == 'S' || a == 'O'))
        activate(a == 'S' ? Save : Load);
    if (!visible.empty() && (a == VK_TAB || (a >= VK_LEFT && a <= VK_DOWN))) {
        int j = int(find(visible.begin(), visible.end(), focusCard) - visible.begin());
        int dir = a == VK_UP                                                   ? -columns()
                  : a == VK_DOWN                                               ? columns()
                  : a == VK_LEFT || (a == VK_TAB && GetKeyState(VK_SHIFT) < 0) ? -1
                                                                               : 1;
        if (listMode() && (a == VK_UP || a == VK_DOWN))
            dir = a == VK_UP ? -1 : 1;
        j = j == int(visible.size()) ? 0 : clamp(j + dir, 0, int(visible.size()) - 1);
        focusCard = visible[j];
        int yy = itemPosition(j);
        if (yy < scrollY || yy + 69 > scrollY + H - (listMode() ? 196 : 152))
            scrollY = clamp(yy - 50, 0, maxY);
        refresh();
    }
    if ((a == VK_SPACE || a == VK_RETURN) && focusCard >= 0) {
        int i = focusCard;
        activate(Card + i);
        if (active != 2)
            focusCard = i;
    }
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM a, LPARAM b) {
    int x = int(GET_X_LPARAM(b) / scale), y = int(GET_Y_LPARAM(b) / scale);
    switch (m) {
    case WM_CREATE: {
        win = h;
        scale = GetDpiForWindow(h) / 96.f;
        BOOL dark = TRUE;
        DwmSetWindowAttribute(h, 20, &dark, sizeof(dark));
        DwmSetWindowAttribute(h, 19, &dark, sizeof(dark));
        COLORREF color = RGB(16, 17, 19);
        DwmSetWindowAttribute(h, 35, &color, sizeof(color));
        editBg = CreateSolidBrush(RGB(23, 24, 28));
        edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 100, 25, h,
                               nullptr, nullptr, nullptr);
        oldEdit = (WNDPROC)SetWindowLongPtrW(edit, GWLP_WNDPROC, LONG_PTR(editProc));
        SendMessageW(edit, EM_SETLIMITTEXT, 180, 0);
        setFont();
        filter();
        layout();
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto p = (MINMAXINFO *)b;
        p->ptMinTrackSize = {px(760), px(530)};
        return 0;
    }
    case WM_SIZE:
        if (a != SIZE_MINIMIZED)
            layout();
        return 0;
    case WM_DPICHANGED: {
        scale = HIWORD(a) / 96.f;
        auto r = (RECT *)b;
        setFont();
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER);
        layout();
        return 0;
    }
    case WM_CTLCOLOREDIT: {
        auto dc = (HDC)a;
        SetBkColor(dc, RGB(23, 24, 28));
        SetTextColor(dc, RGB(245, 246, 248));
        return LRESULT(editBg);
    }
    case WM_COMMAND:
        if ((HWND)b == edit) {
            if (HIWORD(a) == EN_CHANGE) {
                wchar_t s[200];
                GetWindowTextW(edit, s, 200);
                query = lower(trim(s));
                scrollY = 0;
                focusCard = -1;
                notice.clear();
                filter();
            }
            refresh();
        }
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(a) != WA_INACTIVE && edit)
            SetTimer(h, 3, 250, nullptr);
        return 0;
    case WM_TIMER:
        KillTimer(h, a);
        if (a == 3)
            rescan();
        if (a == 1) {
            notice.clear();
            refresh();
        }
        if (a == 4) {
            popupId = hover;
            refresh();
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(h, &ps);
        RECT r;
        GetClientRect(h, &r);
        auto mem = CreateCompatibleDC(dc);
        auto bitmap = CreateCompatibleBitmap(dc, r.right, r.bottom);
        auto old = SelectObject(mem, bitmap);
        draw(mem);
        BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bitmap);
        DeleteDC(mem);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_SETCURSOR:
        if (LOWORD(b) == HTCLIENT && hover) {
            SetCursor(LoadCursor(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_MOUSELEAVE:
        hover = popupId = 0;
        refresh();
        return 0;
    case WM_MOUSEMOVE: {
        if (drag) {
            bool n = drag == NavTrack;
            int top = n ? categoryTop : listMode() ? 117 : 73;
            int height = n ? categoryHeight() : listMode() ? H - 206 : H - 162;
            auto &r = n ? navThumb : thumb;
            int maximum = n ? maxNav : maxY;
            moveScroll((y - top - grab) * maximum / max(1, height - int(r.Height)) - (n ? navY : scrollY), n);
            return 0;
        }
        int id = at(x, y);
        if (hover != id) {
            hover = id;
            popupId = 0;
            SetTimer(h, 4, 430, nullptr);
            refresh();
        }
        TRACKMOUSEEVENT e{sizeof(e), TME_LEAVE, h, 0};
        TrackMouseEvent(&e);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        SetFocus(h);
        pressed = at(x, y);
        SetCapture(h);
        if (pressed == Track || pressed == NavTrack) {
            auto &r = pressed == Track ? thumb : navThumb;
            if (y < r.Y || y > r.GetBottom())
                moveScroll((y < r.Y ? -1 : 1) * (pressed == Track ? H - 200 : categoryHeight()),
                           pressed == NavTrack);
            else {
                drag = pressed;
                grab = y - int(r.Y);
            }
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        int id = pressed;
        pressed = drag = 0;
        ReleaseCapture();
        if (id && id == at(x, y) && id != Track && id != NavTrack)
            activate(id);
        return 0;
    }
    case WM_CAPTURECHANGED:
        pressed = drag = 0;
        return 0;
    case WM_RBUTTONUP: {
        int id = at(x, y) - Card;
        if (id >= 0 && id < int(items.size())) {
            auto &t = items[id];
            S s = localized(t.name) + L"  ·  " + localized(t.desc) + L"\n\n" + source(t);
            if (!state[id].location.empty())
                s += L"\n\n" + state[id].location.wstring();
            if (!state[id].file.empty())
                s += L"\n\n" + state[id].file.wstring();
            if (!t.status.empty())
                s += L"\n\n" + t.status;
            if (t.failed && t.kind <= Store)
                s += L"\n" + (logdir / ((t.kind == Store ? t.id.substr(6) : t.id) + L".log")).wstring();
            info(s);
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        POINT pt{GET_X_LPARAM(b), GET_Y_LPARAM(b)};
        ScreenToClient(h, &pt);
        bool n = pt.x < px(bar) && maxNav;
        moveScroll(-GET_WHEEL_DELTA_WPARAM(a) * (n ? 2 * categoryRowHeight() : 133) / WHEEL_DELTA, n);
        return 0;
    }
    case WM_KEYDOWN:
        key(a);
        return 0;
#include "events.hpp"
    case WM_CLOSE:
        if (busy) {
            if (MessageBoxW(h, tr(L"Stop the queue after the current step?"), L"Slate", MB_YESNO) == IDYES)
                stopFlag = true;
            return 0;
        }
        closing = true;
        if (discovering) {
            ShowWindow(h, SW_HIDE);
            return 0;
        }
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        DeleteObject(editFont);
        DeleteObject(editBg);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, a, b);
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR, int show) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ULONG_PTR cookie;
    GdiplusStartupInput input;
    GdiplusStartup(&cookie, &input, nullptr);
    wchar_t version[64]{};
    LoadStringW(instance, 1, version, int(size(version)));
    appVersion = version;
    wchar_t path[32768];
    GetModuleFileNameW(nullptr, path, 32768);
    base = fs::path(path).parent_path();
    downloads = known(FOLDERID_Downloads);
    if (!downloads.empty())
        downloads /= L"Slate";
    auto local = known(FOLDERID_LocalAppData);
    logdir = local / L"Slate/logs";
    winget = local / L"Microsoft/WindowsApps/winget.exe";
    readLanguage();
    int bad = parse(wide(string(resource(10))));
    loadProfile();
    for (auto &app : items) {
        app.search += L" " + lower(S(translation(app.name.c_str())) + L" " + translation(app.desc.c_str()) +
                                   L" " + translation(cats[app.cat].c_str()));
    }

    for (auto &app : items)
        if (app.id == L"Discord.Discord")
            app.search += L" discord phoenix";
    if (bad)
        notice = tr(L"Skipped catalog entries: ") + to_wstring(bad);
    for (auto &row : split(wide(string(resource(11))), '\n')) {
        auto v = split(row, '|');
        if (v.size() == 2)
            iconIndex[v[0]] = _wtoi(v[1].c_str());
    }
    initDetection();
    WNDCLASSW wc{};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = proc;
    wc.hInstance = instance;
    wc.lpszClassName = L"SlateInstaller";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(2));
    RegisterClassW(&wc);
    RECT r;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
    scale = GetDpiForSystem() / 96.f;
    int w = min(px(1110), int(r.right - r.left)), h = min(px(818), int(r.bottom - r.top));
    auto hwnd = CreateWindowW(wc.lpszClassName, L"Slate", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                              (r.left + r.right - w) / 2, (r.top + r.bottom - h) / 2, w, h, nullptr, nullptr,
                              instance, nullptr);
    if (!hwnd)
        return 1;
#ifdef UI_TEST
#include "ui_test.hpp"
#endif
    rescan();
    startDiscovery(hwnd);
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (discovery.joinable())
        discovery.join();
    icons.clear();
    fonts.clear();
    GdiplusShutdown(cookie);
    CoUninitialize();
    return 0;
}
