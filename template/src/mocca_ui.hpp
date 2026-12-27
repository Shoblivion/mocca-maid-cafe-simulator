// mocca_ui.hpp -- MOCCA trainer UI kit
// -----------------------------------------------------------------------------
// A Win32/GDI + GDI+ look for MOCCA cheat panels:
// black glass surfaces, rose-gold accent, title bar, sidebar navigation with
// vector icons, option row cards, switches, inputs, buttons, status pill and
// an optional branding image (avatar + art panel).
//
// Dependencies: user32, gdi32, gdiplus, ole32 (all ship with Windows).
// Usage: call gdiplusStart() once, create Fonts, embed a JPEG via
// mocca::Image::loadFromMemory(...), then paint with the helpers below.
// See template/src/main.cpp for a complete working panel.
// -----------------------------------------------------------------------------
#pragma once
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <string>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <algorithm>

namespace mocca {

// ---------------------------------------------------------------- palette
namespace color {
constexpr COLORREF rgb(unsigned char r, unsigned char g, unsigned char b) {
    return (COLORREF)((unsigned char)r | ((unsigned char)g << 8) | ((unsigned char)b << 16));
}
constexpr COLORREF bgTop       = rgb(18, 15, 21);
constexpr COLORREF bgBottom    = rgb(7, 6, 9);
constexpr COLORREF panelTop    = rgb(20, 17, 25);
constexpr COLORREF panelBottom = rgb(12, 10, 16);
constexpr COLORREF panel       = rgb(15, 13, 19);
constexpr COLORREF border      = rgb(40, 33, 44);
constexpr COLORREF borderSoft  = rgb(27, 22, 31);
constexpr COLORREF divider     = rgb(30, 25, 34);
constexpr COLORREF accent      = rgb(236, 176, 167);   // rose gold
constexpr COLORREF accentBright= rgb(247, 201, 193);
constexpr COLORREF accentDeep  = rgb(196, 118, 128);   // rose
constexpr COLORREF accentDim   = rgb(112, 76, 82);
constexpr COLORREF accentSoft  = rgb(52, 34, 40);
constexpr COLORREF text        = rgb(245, 239, 240);
constexpr COLORREF textDim     = rgb(163, 148, 153);
constexpr COLORREF textFaint   = rgb(102, 89, 95);
constexpr COLORREF surface     = rgb(22, 18, 27);
constexpr COLORREF surfaceHover= rgb(30, 25, 36);
constexpr COLORREF inputBg     = rgb(8, 7, 10);
constexpr COLORREF inputBorder = rgb(48, 40, 50);
constexpr COLORREF btn         = rgb(27, 22, 32);
constexpr COLORREF btnHover    = rgb(46, 34, 41);
constexpr COLORREF ok          = rgb(152, 216, 172);
constexpr COLORREF err         = rgb(234, 126, 126);
constexpr COLORREF knobOn      = rgb(22, 15, 18);
constexpr COLORREF knobOff     = rgb(128, 116, 122);
} // namespace color

// ---------------------------------------------------------------- GDI+ lifecycle
inline ULONG_PTR gdiplusStart() {
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR tok = 0;
    Gdiplus::GdiplusStartup(&tok, &in, nullptr);
    return tok;
}
inline void gdiplusStop(ULONG_PTR tok) {
    if (tok) Gdiplus::GdiplusShutdown(tok);
}
inline Gdiplus::Color gp(COLORREF c, BYTE a = 255) {
    return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}
inline Gdiplus::RectF gpr(const RECT& r) {
    return Gdiplus::RectF((float)r.left, (float)r.top, (float)(r.right - r.left), (float)(r.bottom - r.top));
}

// ---------------------------------------------------------------- image helper
// Holds an embedded image together with the stream it was decoded from.
struct Image {
    IStream* stream = nullptr;
    Gdiplus::Bitmap* bmp = nullptr;

    Image() = default;
    Image(const Image&) = delete;
    Image& operator=(const Image&) = delete;
    ~Image() { reset(); }

    void reset() {
        if (bmp) { delete bmp; bmp = nullptr; }
        if (stream) { stream->Release(); stream = nullptr; }
    }
    bool loadFromMemory(const void* data, size_t size) {
        reset();
        if (!data || !size) return false;
        HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, size);
        if (!h) return false;
        void* p = GlobalLock(h);
        if (!p) { GlobalFree(h); return false; }
        memcpy(p, data, size);
        GlobalUnlock(h);
        if (FAILED(CreateStreamOnHGlobal(h, TRUE, &stream))) { GlobalFree(h); return false; }
        bmp = Gdiplus::Bitmap::FromStream(stream, FALSE);
        if (!bmp || bmp->GetLastStatus() != Gdiplus::Ok) { reset(); return false; }
        return true;
    }
    bool ok() const { return bmp != nullptr; }
};

// ---------------------------------------------------------------- paths & shapes
inline void roundPath(Gdiplus::GraphicsPath& path, const RECT& r, float rad) {
    float w = (float)(r.right - r.left), h = (float)(r.bottom - r.top);
    if (w <= 0 || h <= 0) return;
    if (rad > w / 2) rad = w / 2;
    if (rad > h / 2) rad = h / 2;
    float d = rad * 2.0f;
    if (d <= 0.0f) { path.AddRectangle(Gdiplus::RectF((float)r.left, (float)r.top, w, h)); return; }
    path.AddArc((float)r.left, (float)r.top, d, d, 180, 90);
    path.AddArc((float)r.right - d, (float)r.top, d, d, 270, 90);
    path.AddArc((float)r.right - d, (float)r.bottom - d, d, d, 0, 90);
    path.AddArc((float)r.left, (float)r.bottom - d, d, d, 90, 90);
    path.CloseFigure();
}

inline void fillRound(HDC dc, const RECT& r, COLORREF c, float rad, BYTE a = 255) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath p;
    roundPath(p, r, rad);
    Gdiplus::SolidBrush br(gp(c, a));
    g.FillPath(&br, &p);
}

inline void strokeRound(HDC dc, const RECT& r, COLORREF c, float rad, float width = 1.0f, BYTE a = 255) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath p;
    roundPath(p, r, rad);
    Gdiplus::Pen pen(gp(c, a), width);
    g.DrawPath(&pen, &p);
}

inline void fillRoundVGrad(HDC dc, const RECT& r, COLORREF top, COLORREF bottom, float rad, BYTE a = 255) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath p;
    roundPath(p, r, rad);
    Gdiplus::LinearGradientBrush br(gpr(r), gp(top, a), gp(bottom, a), Gdiplus::LinearGradientModeVertical);
    g.FillPath(&br, &p);
}

inline void fillRectVGrad(HDC dc, const RECT& r, COLORREF top, COLORREF bottom) {
    Gdiplus::Graphics g(dc);
    Gdiplus::LinearGradientBrush br(gpr(r), gp(top), gp(bottom), Gdiplus::LinearGradientModeVertical);
    g.FillRectangle(&br, gpr(r));
}

inline void fillCircle(HDC dc, int cx, int cy, int radius, COLORREF c, BYTE a = 255) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush br(gp(c, a));
    g.FillEllipse(&br, (float)(cx - radius), (float)(cy - radius), (float)(radius * 2), (float)(radius * 2));
}

// soft radial glow: draw a few translucent circles, cheap and smooth enough
inline void glow(HDC dc, int cx, int cy, int radius, COLORREF c, BYTE maxAlpha) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    for (int i = 0; i < 6; i++) {
        float t = (float)(6 - i) / 6.0f;
        int rr = (int)(radius * (0.35f + 0.65f * t));
        BYTE a = (BYTE)(maxAlpha * (0.12f + 0.10f * i));
        Gdiplus::SolidBrush br(gp(c, a));
        g.FillEllipse(&br, (float)(cx - rr), (float)(cy - rr), (float)(rr * 2), (float)(rr * 2));
    }
}

// draws bmp cropped to cover dst, rounded (or circular) clip, optional opacity
inline void drawImageCover(HDC dc, Gdiplus::Bitmap* bmp, const RECT& dst, float rad, bool circle,
                           float opacity = 1.0f, COLORREF fadeColor = color::panel, bool fadeBottom = false) {
    if (!bmp) return;
    int dw = dst.right - dst.left, dh = dst.bottom - dst.top;
    if (dw <= 0 || dh <= 0) return;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    Gdiplus::GraphicsPath clip;
    if (circle) clip.AddEllipse((float)dst.left, (float)dst.top, (float)dw, (float)dh);
    else roundPath(clip, dst, rad);
    g.SetClip(&clip);

    float iw = (float)bmp->GetWidth(), ih = (float)bmp->GetHeight();
    float scale = std::max((float)dw / iw, (float)dh / ih);
    float sw = (float)dw / scale, sh = (float)dh / scale;
    float sx = (iw - sw) / 2.0f, sy = (ih - sh) / 2.0f;

    Gdiplus::ImageAttributes attrs;
    Gdiplus::ColorMatrix cm{};
    cm.m[0][0] = cm.m[1][1] = cm.m[2][2] = 1.0f;
    cm.m[3][3] = opacity;
    attrs.SetColorMatrix(&cm);
    g.DrawImage(bmp, Gdiplus::Rect(dst.left, dst.top, dw, dh), sx, sy, sw, sh, Gdiplus::UnitPixel, &attrs);

    if (fadeBottom) {
        float fh = dh * 0.55f;
        Gdiplus::RectF fr((float)dst.left, (float)dst.bottom - fh, (float)dw, fh);
        Gdiplus::LinearGradientBrush br(fr, gp(fadeColor, 0), gp(fadeColor, 235), Gdiplus::LinearGradientModeVertical);
        g.FillRectangle(&br, fr);
    }
    g.ResetClip();
}

// ---------------------------------------------------------------- lines & text
inline bool ptIn(const RECT& r, int x, int y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}
inline bool ptIn(const RECT& r, POINT p) { return ptIn(r, p.x, p.y); }
inline RECT inset(RECT r, int dx, int dy) { r.left += dx; r.top += dy; r.right -= dx; r.bottom -= dy; return r; }

inline void text(HDC dc, const std::wstring& s, const RECT& r, HFONT f, COLORREF c,
                 UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX) {
    HGDIOBJ of = SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    RECT rr = r;
    DrawTextW(dc, s.c_str(), (int)s.size(), &rr, flags);
    SelectObject(dc, of);
}

inline int textWidth(HDC dc, const std::wstring& s, HFONT f) {
    HGDIOBJ of = SelectObject(dc, f);
    SIZE sz{};
    GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &sz);
    SelectObject(dc, of);
    return sz.cx;
}

// ---------------------------------------------------------------- fonts
struct Fonts {
    HFONT brand = nullptr;     // wordmark
    HFONT mark = nullptr;      // letter inside a tile
    HFONT title = nullptr;     // page heading
    HFONT body = nullptr;      // labels
    HFONT bodyBold = nullptr;
    HFONT money = nullptr;     // live status value
    HFONT small = nullptr;     // captions, hints, subtitle
    HFONT smallBold = nullptr;
    HFONT badge = nullptr;     // hotkey chip
    HFONT button = nullptr;    // button labels
    HFONT nav = nullptr;       // sidebar items
    HFONT navActive = nullptr;

    static HFONT make(int pt, int weight, const wchar_t* face) {
        return CreateFontW(-MulDiv(pt, 96, 72), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
    }
    void init() {
        brand     = make(14, FW_BOLD,     L"Segoe UI");
        mark      = make(13, FW_BOLD,     L"Segoe UI");
        title     = make(13, FW_BOLD,     L"Segoe UI");
        body      = make(10, FW_NORMAL,   L"Segoe UI");
        bodyBold  = make(10, FW_SEMIBOLD, L"Segoe UI");
        money     = make(11, FW_SEMIBOLD, L"Segoe UI");
        small     = make(8,  FW_NORMAL,   L"Segoe UI");
        smallBold = make(8,  FW_SEMIBOLD, L"Segoe UI");
        badge     = make(8,  FW_BOLD,     L"Consolas");
        button    = make(9,  FW_SEMIBOLD, L"Segoe UI");
        nav       = make(10, FW_NORMAL,   L"Segoe UI");
        navActive = make(10, FW_SEMIBOLD, L"Segoe UI");
    }
    void destroy() {
        HFONT all[] = { brand, mark, title, body, bodyBold, money, small, smallBold, badge, button, nav, navActive };
        for (HFONT f : all) if (f) DeleteObject(f);
        brand = mark = title = body = bodyBold = money = small = smallBold = badge = button = nav = navActive = nullptr;
    }
};

// ---------------------------------------------------------------- widgets
inline void badge(HDC dc, const RECT& r, const std::wstring& label, HFONT f) {
    fillRound(dc, r, color::accentSoft, 5);
    strokeRound(dc, r, color::accentDim, 5);
    text(dc, label, r, f, color::accent, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

// 36x22 pill switch
inline void toggle(HDC dc, const RECT& r, bool on, bool hover) {
    float rad = (float)(r.bottom - r.top) / 2.0f;
    int cy = (r.top + r.bottom) / 2;
    if (on) {
        fillRound(dc, r, hover ? color::accentBright : color::accent, rad);
        fillCircle(dc, r.right - 11, cy, 7, color::knobOn);
    } else {
        fillRound(dc, r, hover ? color::surfaceHover : color::inputBg, rad);
        strokeRound(dc, r, hover ? color::accentDim : color::inputBorder, rad);
        fillCircle(dc, r.left + 11, cy, 6, hover ? color::accent : color::knobOff);
    }
}

inline void button(HDC dc, const RECT& r, const std::wstring& label, HFONT f, bool hover, bool disabled = false) {
    fillRound(dc, r, disabled ? color::surface : (hover ? color::btnHover : color::btn), 7);
    strokeRound(dc, r, disabled ? color::borderSoft : (hover ? color::accentDeep : color::border), 7);
    text(dc, label, r, f, disabled ? color::textFaint : (hover ? color::accent : color::text),
         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

inline void input(HDC dc, const RECT& r, const std::wstring& value, HFONT f, bool focused, bool caretOn) {
    fillRound(dc, r, color::inputBg, 6);
    strokeRound(dc, r, focused ? color::accent : color::inputBorder, 6);
    RECT tr = r; tr.left += 8; tr.right -= 8;
    std::wstring s = value;
    if (focused && caretOn) s += L"|";
    text(dc, s, tr, f, focused ? color::text : color::rgb(224, 216, 219),
         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

inline void statusPill(HDC dc, const RECT& r, const std::wstring& label, HFONT f, bool active, COLORREF dot) {
    float rad = (float)(r.bottom - r.top) / 2.0f;
    fillRound(dc, r, color::surface, rad, 200);
    strokeRound(dc, r, active ? color::accentDim : color::border, rad);
    fillCircle(dc, r.left + 14, (r.top + r.bottom) / 2, 3, dot);
    RECT tr = r; tr.left += 25; tr.right -= 8;
    text(dc, label, tr, f, active ? color::text : color::textDim, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

inline void rowCard(HDC dc, const RECT& r, bool hover, bool active = false) {
    fillRound(dc, r, hover ? color::surfaceHover : color::surface, 8, 235);
    strokeRound(dc, r, hover ? color::accentDim : (active ? color::accentDim : color::borderSoft), 8);
}

// ---------------------------------------------------------------- vector icons
enum NavIcon { ICON_PLAYER = 0, ICON_CAFE = 1, ICON_MAIDS = 2, ICON_STATUS = 3, ICON_STEAM = 4 };

inline void drawNavIcon(HDC dc, int icon, const RECT& box, COLORREF c) {
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    float cx = (box.left + box.right) / 2.0f;
    float cy = (box.top + box.bottom) / 2.0f;
    Gdiplus::Pen pen(gp(c), 1.5f);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    switch (icon) {
    case ICON_PLAYER: {
        g.DrawEllipse(&pen, cx - 2.8f, cy - 6.0f, 5.6f, 5.6f);
        Gdiplus::GraphicsPath p;
        p.AddArc(cx - 5.6f, cy - 0.8f, 11.2f, 10.0f, 195, 150);
        g.DrawPath(&pen, &p);
        break;
    }
    case ICON_CAFE: {
        Gdiplus::GraphicsPath cup;
        cup.AddLine(cx - 4.6f, cy - 1.8f, cx + 2.2f, cy - 1.8f);
        cup.AddLine(cx + 2.2f, cy - 1.8f, cx + 2.2f, cy + 3.0f);
        cup.AddArc(cx - 1.2f, cy + 2.0f, 3.4f, 3.4f, 0, 90);
        cup.AddLine(cx + 0.4f, cy + 5.4f, cx - 3.2f, cy + 5.4f);
        cup.AddArc(cx - 4.6f, cy + 2.2f, 3.6f, 3.6f, 90, 90);
        cup.AddLine(cx - 4.6f, cy + 2.4f, cx - 4.6f, cy - 1.8f);
        g.DrawPath(&pen, &cup);
        Gdiplus::GraphicsPath handle;
        handle.AddArc(cx + 1.6f, cy - 0.6f, 3.6f, 4.4f, -90, 180);
        g.DrawPath(&pen, &handle);
        Gdiplus::Pen thin(gp(c), 1.2f);
        thin.SetStartCap(Gdiplus::LineCapRound);
        thin.SetEndCap(Gdiplus::LineCapRound);
        g.DrawLine(&thin, cx - 2.4f, cy - 3.2f, cx - 1.6f, cy - 5.0f);
        g.DrawLine(&thin, cx - 0.2f, cy - 3.2f, cx + 0.6f, cy - 5.0f);
        break;
    }
    case ICON_MAIDS: {
        Gdiplus::GraphicsPath p;
        p.AddBezier(cx, cy + 5.2f, cx - 8.0f, cy + 0.4f, cx - 5.6f, cy - 6.4f, cx, cy - 2.2f);
        p.AddBezier(cx, cy - 2.2f, cx + 5.6f, cy - 6.4f, cx + 8.0f, cy + 0.4f, cx, cy + 5.2f);
        p.CloseFigure();
        g.DrawPath(&pen, &p);
        break;
    }
    case ICON_STATUS: {
        Gdiplus::PointF pts[] = {
            { cx - 6.2f, cy }, { cx - 3.0f, cy }, { cx - 1.4f, cy - 4.2f },
            { cx + 1.2f, cy + 4.2f }, { cx + 2.8f, cy }, { cx + 6.2f, cy }
        };
        g.DrawLines(&pen, pts, 6);
        break;
    }
    case ICON_STEAM: {
        g.DrawEllipse(&pen, cx - 5.4f, cy - 5.4f, 10.8f, 10.8f);
        g.DrawEllipse(&pen, cx - 2.6f, cy - 5.4f, 5.2f, 10.8f);
        g.DrawLine(&pen, cx - 5.4f, cy, cx + 5.4f, cy);
        break;
    }
    default: break;
    }
}

// ---------------------------------------------------------------- sidebar item
inline void navItem(HDC dc, const RECT& r, int icon, const std::wstring& label, const Fonts& f,
                    bool active, bool hover) {
    if (active) {
        fillRound(dc, r, color::accentSoft, 8, 235);
        strokeRound(dc, r, color::accentDim, 8, 1.0f, 170);
        RECT bar{ r.left, r.top + 8, r.left + 3, r.bottom - 8 };
        fillRound(dc, bar, color::accent, 2);
    } else if (hover) {
        fillRound(dc, r, color::surfaceHover, 8, 210);
    }
    RECT ib{ r.left + 14, (r.top + r.bottom) / 2 - 8, r.left + 30, (r.top + r.bottom) / 2 + 8 };
    drawNavIcon(dc, icon, ib, active ? color::accent : (hover ? color::text : color::textDim));
    RECT tr = r;
    tr.left += 40;
    text(dc, label, tr, active ? f.navActive : f.nav, active ? color::text : (hover ? color::text : color::textDim));
}

// ---------------------------------------------------------------- custom title bar
enum { CHROME_NONE = 0, CHROME_CLOSE = 1, CHROME_MIN = 2 };

struct Chrome {
    RECT rcClose{}, rcMin{};
    void layout(int clientW) {
        rcClose = { clientW - 40, 9, clientW - 14, 35 };
        rcMin   = { clientW - 72, 9, clientW - 46, 35 };
    }
    int hit(int x, int y) const {
        if (ptIn(rcClose, x, y)) return CHROME_CLOSE;
        if (ptIn(rcMin, x, y)) return CHROME_MIN;
        return CHROME_NONE;
    }
};

inline void chromeButton(HDC dc, const RECT& r, bool isClose, bool hover) {
    if (hover) fillRound(dc, r, isClose ? color::accentDeep : color::surfaceHover, 7);
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    COLORREF c = hover ? (isClose ? color::knobOn : color::text) : color::textDim;
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::Pen pen(gp(c), 1.7f);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    if (isClose) {
        g.DrawLine(&pen, (float)cx - 4.0f, (float)cy - 4.0f, (float)cx + 4.0f, (float)cy + 4.0f);
        g.DrawLine(&pen, (float)cx + 4.0f, (float)cy - 4.0f, (float)cx - 4.0f, (float)cy + 4.0f);
    } else {
        g.DrawLine(&pen, (float)cx - 5.0f, (float)cy, (float)cx + 5.0f, (float)cy);
    }
}

// clips the window to a rounded rectangle
inline void roundWindow(HWND hwnd, int w, int h, int radius = 16) {
    HRGN rgn = CreateRoundRectRgn(0, 0, w + 1, h + 1, radius, radius);
    if (rgn) SetWindowRgn(hwnd, rgn, TRUE);
}

// header strip acts as title bar; controls stay clickable
inline LRESULT titlebarHitTest(const Chrome& c, HWND hwnd, LPARAM lp, int headerHeight) {
    POINT p{ (short)LOWORD(lp), (short)HIWORD(lp) };
    ScreenToClient(hwnd, &p);
    if (c.hit(p.x, p.y) != CHROME_NONE) return HTCLIENT;
    if (p.y >= 0 && p.y < headerHeight) return HTCAPTION;
    return HTCLIENT;
}

} // namespace mocca
