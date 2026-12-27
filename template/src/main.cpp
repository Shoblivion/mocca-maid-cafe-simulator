// MOCCA trainer template -- starter panel.
// Copy this folder for a new game, then:
//   1. Change the window title + subtitle text in Paint().
//   2. Replace the demo pages/rows in Layout(), HitTest() and Paint().
//   3. Add your attach + bridge code (see trainers/maid-cafe-simulator for a full example).
// The UI kit lives in mocca_ui.hpp; branding JPEG is embedded via brand_img.h.
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <string>
#include <cstdio>
#include <cwchar>
#include "mocca_ui.hpp"
#include "brand_img.h"

using namespace mocca;

static const int CW = 880;
static const int CH = 560;
static const int HEADER_H = 46;
static const int NAV_X = 14, NAV_W = 166, NAV_Y0 = 58, NAV_H = 38, NAV_STEP = 44;
static const RECT PANEL = { 190, 56, 866, 504 };
static const int ROW_X = 206, ROW_Y0 = 98, ROW_W = 396, ROW_H = 52, ROW_STEP = 62;
static const RECT ART = { 610, 186, 854, 488 };
static const int FOOT_DIV = 509;
static const int FOOT_Y1 = 512, FOOT_Y2 = 534;

enum Page { PG_PLAYER = 0, PG_WORLD = 1, PG_MISC = 2, PG_COUNT = 3 };
static const wchar_t* kNavLabel[PG_COUNT] = { L"Player", L"World", L"Misc" };
static const int kNavIcon[PG_COUNT] = { ICON_PLAYER, ICON_CAFE, ICON_STATUS };

static HWND g_hwnd = nullptr;
static Fonts fonts;
static Chrome chrome;
static HICON g_hand = nullptr;
static ULONG_PTR g_gdiplus = 0;
static Image g_brand;

struct State {
    int page = PG_PLAYER;
    bool optA = false;
    bool optB = false;
    bool optC = false;
    int activeField = -1;
    wchar_t value[32] = L"100";
    wchar_t msg[160] = L"Template ready.";
    DWORD msgUntil = 0;
    bool msgErr = false;
} g;

enum Hit {
    H_NONE = 0, H_CLOSE = 1, H_MIN = 2,
    H_TOG_A = 10, H_TOG_B = 11, H_TOG_C = 12,
    H_BTN = 20, H_FIELD = 40,
    H_NAV_BASE = 60
};

static RECT rcNav[PG_COUNT];
static RECT rcPill;
static RECT rcSwitchA, rcSwitchB, rcSwitchC, rcBtn, rcField;

static RECT rowRect(int i) {
    int top = ROW_Y0 + i * ROW_STEP;
    return { ROW_X, top, ROW_X + ROW_W, top + ROW_H };
}
static RECT swRect(const RECT& row) { return { row.right - 48, row.top + 15, row.right - 12, row.top + 37 }; }
static RECT btnRect(const RECT& row, int right, int width) { return { right - width, row.top + 13, right, row.top + 39 }; }
static RECT fldRect(const RECT& row, int left, int width) { return { left, row.top + 13, left + width, row.top + 39 }; }
static RECT chipRect(HDC dc, const RECT& row, int rightEdge, const wchar_t* s) {
    int w = (textWidth(dc, s, fonts.badge) + 14 < 30) ? 30 : textWidth(dc, s, fonts.badge) + 14;
    return { rightEdge - w, row.top + 15, rightEdge, row.top + 37 };
}

static void Layout() {
    chrome.layout(CW);
    rcPill = { CW - 216, 11, CW - 98, 35 };
    for (int i = 0; i < PG_COUNT; i++)
        rcNav[i] = { NAV_X, NAV_Y0 + i * NAV_STEP, NAV_X + NAV_W, NAV_Y0 + i * NAV_STEP + NAV_H };
    rcSwitchA = rcSwitchB = rcSwitchC = rcBtn = rcField = {};
    if (g.page == PG_PLAYER) {
        rcSwitchA = swRect(rowRect(0));
        rcSwitchB = swRect(rowRect(1));
        RECT r2 = rowRect(2);
        rcBtn = btnRect(r2, r2.right - 12, 52);
        rcField = fldRect(r2, rcBtn.left - 6 - 90, 90);
    } else if (g.page == PG_WORLD) {
        rcSwitchC = swRect(rowRect(0));
    } else if (g.page == PG_MISC) {
        rcBtn = btnRect(rowRect(0), rowRect(0).right - 12, 60);
    }
}

static int HitTest(int x, int y) {
    int ch = chrome.hit(x, y);
    if (ch == CHROME_CLOSE) return H_CLOSE;
    if (ch == CHROME_MIN) return H_MIN;
    for (int i = 0; i < PG_COUNT; i++)
        if (ptIn(rcNav[i], x, y)) return H_NAV_BASE + i;
    if (g.page == PG_PLAYER) {
        if (ptIn(rcSwitchA, x, y)) return H_TOG_A;
        if (ptIn(rcSwitchB, x, y)) return H_TOG_B;
        if (ptIn(rcField, x, y)) return H_FIELD;
        if (ptIn(rcBtn, x, y)) return H_BTN;
    } else if (g.page == PG_WORLD) {
        if (ptIn(rcSwitchC, x, y)) return H_TOG_C;
    } else if (g.page == PG_MISC) {
        if (ptIn(rcBtn, x, y)) return H_BTN;
    }
    return H_NONE;
}

static void SetMsg(const wchar_t* s, bool err = false) {
    wcsncpy_s(g.msg, s, _TRUNCATE);
    g.msgErr = err;
    g.msgUntil = GetTickCount() + 4500;
    if (g_hwnd) InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void drawChip(HDC dc, const RECT& row, int rightEdge, const wchar_t* hk) {
    badge(dc, chipRect(dc, row, rightEdge, hk), hk, fonts.badge);
}
static void drawLabel(HDC dc, const RECT& row, int rightLimit, const wchar_t* label) {
    RECT lr{ row.left + 14, row.top, rightLimit, row.bottom };
    text(dc, label, lr, fonts.body, color::text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static void Paint(HDC dc) {
    RECT all{ 0, 0, CW, CH };
    fillRectVGrad(dc, all, color::bgTop, color::bgBottom);
    glow(dc, 90, 130, 240, color::accentDeep, 26);
    glow(dc, 740, 380, 260, color::accentDeep, 30);

    POINT cur{ -1, -1 }; GetCursorPos(&cur); ScreenToClient(g_hwnd, &cur);
    int hov = HitTest(cur.x, cur.y);
    bool blink = (GetTickCount() / 500) % 2 == 0;

    // header
    if (g_brand.ok()) {
        drawImageCover(dc, g_brand.bmp, { 16, 9, 40, 33 }, 0, true, 1.0f);
        strokeRound(dc, { 15, 8, 41, 34 }, color::accentDim, 13, 1.2f, 190);
    } else {
        fillRound(dc, { 16, 9, 40, 33 }, color::accent, 8);
        text(dc, L"M", { 16, 8, 40, 33 }, fonts.mark, color::knobOn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    text(dc, L"MOCCA", { 50, 8, 140, 38 }, fonts.brand, color::text);
    int bw = textWidth(dc, L"MOCCA", fonts.brand);
    { RECT sep{ 50 + bw + 14, 14, 50 + bw + 15, 32 }; fillRound(dc, sep, color::border, 0); }
    text(dc, L"GAME TITLE  \u00B7  v1.0.0", { 50 + bw + 26, 8, 520, 38 }, fonts.small, color::textDim);
    chromeButton(dc, chrome.rcMin, false, hov == H_MIN);
    chromeButton(dc, chrome.rcClose, true, hov == H_CLOSE);
    statusPill(dc, rcPill, L"ATTACHED", fonts.smallBold, true, color::ok);
    { RECT d{ 0, HEADER_H - 1, CW, HEADER_H }; fillRound(dc, d, color::divider, 0); }

    // sidebar
    for (int i = 0; i < PG_COUNT; i++)
        navItem(dc, rcNav[i], kNavIcon[i], kNavLabel[i], fonts, g.page == i, hov == H_NAV_BASE + i);

    // panel + art
    fillRoundVGrad(dc, PANEL, color::panelTop, color::panelBottom, 12);
    strokeRound(dc, PANEL, color::border, 12);
    if (g_brand.ok()) {
        glow(dc, (ART.left + ART.right) / 2, (ART.top + ART.bottom) / 2 + 30, 190, color::accentDeep, 24);
        drawImageCover(dc, g_brand.bmp, ART, 12, false, 0.96f, color::panelBottom, true);
        strokeRound(dc, ART, color::accentDim, 12, 1.0f, 120);
    }

    // page heading
    {
        static const wchar_t* titles[PG_COUNT] = { L"Player", L"World", L"Misc" };
        text(dc, titles[g.page], { ROW_X, PANEL.top + 14, ROW_X + 340, PANEL.top + 40 }, fonts.title, color::text);
    }

    // pages
    if (g.page == PG_PLAYER) {
        RECT r0 = rowRect(0), r1 = rowRect(1), r2 = rowRect(2);
        rowCard(dc, r0, hov == H_TOG_A);
        drawLabel(dc, r0, rcSwitchA.left - 12, L"Example Toggle A");
        drawChip(dc, r0, rcSwitchA.left - 8, L"F1");
        toggle(dc, rcSwitchA, g.optA, hov == H_TOG_A);
        rowCard(dc, r1, hov == H_TOG_B);
        drawLabel(dc, r1, rcSwitchB.left - 12, L"Example Toggle B");
        drawChip(dc, r1, rcSwitchB.left - 8, L"F2");
        toggle(dc, rcSwitchB, g.optB, hov == H_TOG_B);
        rowCard(dc, r2, hov == H_BTN || hov == H_FIELD);
        drawLabel(dc, r2, rcField.left - 12, L"Example Value");
        drawChip(dc, r2, rcField.left - 8, L"F3");
        input(dc, rcField, g.value, fonts.body, g.activeField == 0, blink);
        button(dc, rcBtn, L"Apply", fonts.button, hov == H_BTN);
    } else if (g.page == PG_WORLD) {
        RECT r0 = rowRect(0);
        rowCard(dc, r0, hov == H_TOG_C);
        drawLabel(dc, r0, rcSwitchC.left - 12, L"Example World Toggle");
        drawChip(dc, r0, rcSwitchC.left - 8, L"F4");
        toggle(dc, rcSwitchC, g.optC, hov == H_TOG_C);
    } else if (g.page == PG_MISC) {
        RECT r0 = rowRect(0);
        rowCard(dc, r0, hov == H_BTN);
        drawLabel(dc, r0, rcBtn.left - 44, L"Example Action");
        drawChip(dc, r0, rcBtn.left - 8, L"F5");
        button(dc, rcBtn, L"Apply", fonts.button, hov == H_BTN);
    }

    // footer
    { RECT d{ 14, FOOT_DIV, CW - 14, FOOT_DIV + 1 }; fillRound(dc, d, color::divider, 0); }
    text(dc, L"Live status line goes here", { 16, FOOT_Y1, CW - 16, FOOT_Y2 }, fonts.money, color::text);
    bool fresh = GetTickCount() < g.msgUntil;
    COLORREF col = g.msgErr ? color::err : (fresh ? color::accent : color::textFaint);
    text(dc, g.msg, { 16, FOOT_Y2, CW - 300, CH - 4 }, fonts.small, col, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    text(dc, L"Ctrl+A clears a field  \u00B7  F1\u2013F11 hotkeys work in game", { CW - 300, FOOT_Y2, CW - 16, CH - 4 },
         fonts.small, color::textFaint, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
}

static void OnPaint() {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(g_hwnd, &ps);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, CW, CH);
    HGDIOBJ ob = SelectObject(mem, bmp);
    Paint(mem);
    BitBlt(hdc, 0, 0, CW, CH, mem, 0, 0, SRCCOPY);
    SelectObject(mem, ob); DeleteObject(bmp); DeleteDC(mem);
    EndPaint(g_hwnd, &ps);
}

static void OnClick(int x, int y) {
    int hit = HitTest(x, y);
    if (hit == H_CLOSE) { DestroyWindow(g_hwnd); return; }
    if (hit == H_MIN) { ShowWindow(g_hwnd, SW_MINIMIZE); return; }
    if (hit == H_FIELD) {
        if (g.activeField != 0) g.activeField = 0;
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    if (g.activeField >= 0) g.activeField = -1;
    if (hit >= H_NAV_BASE && hit < H_NAV_BASE + PG_COUNT) {
        g.page = hit - H_NAV_BASE;
        Layout();
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    if (hit == H_TOG_A) { g.optA = !g.optA; SetMsg(g.optA ? L"Toggle A: ON" : L"Toggle A: OFF"); }
    else if (hit == H_TOG_B) { g.optB = !g.optB; SetMsg(g.optB ? L"Toggle B: ON" : L"Toggle B: OFF"); }
    else if (hit == H_TOG_C) { g.optC = !g.optC; SetMsg(g.optC ? L"Toggle C: ON" : L"Toggle C: OFF"); }
    else if (hit == H_BTN) { wchar_t m[96]; swprintf(m, 96, L"Apply clicked (value %s)", g.value); SetMsg(m); }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void OnChar(wchar_t ch) {
    if (g.activeField < 0) return;
    size_t len = wcslen(g.value);
    if (ch == 8) { if (len) g.value[len - 1] = 0; }
    else if (ch == 1) { g.value[0] = 0; len = 0; }
    else if (ch == 13 || ch == 27) g.activeField = -1;
    else if (ch >= L'0' && ch <= L'9' && len < 11) { g.value[len] = ch; g.value[len + 1] = 0; }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: OnPaint(); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_NCHITTEST: {
        POINT p{ (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(hwnd, &p);
        if (HitTest(p.x, p.y) != H_NONE) return HTCLIENT;
        if (p.y >= 0 && p.y < HEADER_H) return HTCAPTION;
        return HTCLIENT;
    }
    case WM_MOUSEMOVE: { TRACKMOUSEEVENT t{ sizeof(t), TME_LEAVE, hwnd, 0 }; TrackMouseEvent(&t); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
    case WM_MOUSELEAVE: InvalidateRect(hwnd, nullptr, FALSE); return 0;
    case WM_SETCURSOR: {
        if (LOWORD(lp) == HTCLIENT) {
            POINT p; GetCursorPos(&p); ScreenToClient(hwnd, &p);
            if (HitTest(p.x, p.y) != H_NONE) { SetCursor(g_hand); return TRUE; }
        }
        break;
    }
    case WM_LBUTTONDOWN: { SetFocus(hwnd); OnClick((short)LOWORD(lp), (short)HIWORD(lp)); return 0; }
    case WM_CHAR: OnChar((wchar_t)wp); return 0;
    case WM_HOTKEY:
        if (wp == 1) { g.optA = !g.optA; SetMsg(g.optA ? L"Toggle A: ON" : L"Toggle A: OFF"); }
        else if (wp == 2) { g.optB = !g.optB; SetMsg(g.optB ? L"Toggle B: ON" : L"Toggle B: OFF"); }
        else if (wp == 3) { wchar_t m[96]; swprintf(m, 96, L"Apply clicked (value %s)", g.value); SetMsg(m); }
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_TIMER: if (wp == 1) InvalidateRect(hwnd, nullptr, FALSE); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    SetProcessDPIAware();
    g_gdiplus = gdiplusStart();
    fonts.init();
    g_hand = LoadCursorW(nullptr, IDC_HAND);
    g_brand.loadFromMemory(kBrandJpg, kBrandJpgLen);

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(color::bgBottom);
    wc.lpszClassName = L"MoccaTemplateWnd";
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);

    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"MOCCA - Trainer Template", WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX,
                             CW_USEDEFAULT, CW_USEDEFAULT, CW, CH, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) return 1;
    Layout();
    roundWindow(g_hwnd, CW, CH, 16);
    RegisterHotKey(g_hwnd, 1, MOD_NOREPEAT, VK_F1);
    RegisterHotKey(g_hwnd, 2, MOD_NOREPEAT, VK_F2);
    RegisterHotKey(g_hwnd, 3, MOD_NOREPEAT, VK_F3);
    ShowWindow(g_hwnd, SW_SHOWNORMAL);
    UpdateWindow(g_hwnd);
    SetTimer(g_hwnd, 1, 250, nullptr);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    g_brand.reset();
    fonts.destroy();
    gdiplusStop(g_gdiplus);
    return 0;
}
