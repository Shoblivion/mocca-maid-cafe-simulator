// MOCCA -- Maid Cafe Simulator trainer panel
// Win32 / GDI+ front-end built on template/src/mocca_ui.hpp.
// Talks to Mocca.dll through shared memory and injects it automatically.
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cmath>
#include <string>
#include <algorithm>
#include "mocca_ui.hpp"
#include "brand_img.h"
#include "trainer_shm.h"

using namespace mocca;

static const wchar_t* kSteamUrl = L"https://store.steampowered.com/app/3232690/Maid_Cafe_Simulator/";

// ------------------------------------------------------------------ geometry
static const int CW = 880;
static const int CH = 560;
static const int HEADER_H = 46;

static const int NAV_X = 14, NAV_W = 166, NAV_Y0 = 58, NAV_H = 38, NAV_STEP = 44;
static const RECT PANEL = { 190, 56, 866, 504 };
static const int ROW_X = 206, ROW_Y0 = 98, ROW_W = 396, ROW_H = 52, ROW_STEP = 62;
static const RECT ART = { 610, 186, 854, 488 };
static const int FOOT_DIV = 509;
static const int FOOT_Y1 = 512, FOOT_Y2 = 534;

enum Page { PAGE_PLAYER = 0, PAGE_CAFE = 1, PAGE_MAIDS = 2, PAGE_STATUS = 3, PAGE_COUNT = 4 };
static const wchar_t* kNavLabel[PAGE_COUNT] = { L"Player", L"Cafe", L"Maids", L"Status" };
static const int kNavIcon[PAGE_COUNT] = { ICON_PLAYER, ICON_CAFE, ICON_MAIDS, ICON_STATUS };

// ------------------------------------------------------------------ state
static HWND g_hwnd = nullptr;
static HANDLE g_map = nullptr;
static TrainerShm* shm = nullptr;
static Fonts fonts;
static Chrome chrome;
static HICON g_hand = nullptr;
static ULONG_PTR g_gdiplus = 0;
static Image g_brand;

struct Ui {
    bool attached = false;
    DWORD pid = 0;
    uint32_t lastTick = 0;
    DWORD lastInject = 0;
    bool injectTried = false;
    int page = PAGE_CAFE;
    bool togglePanel = false;
    bool toggleFreeze = false;
    bool toggleWill = false;
    bool toggleSpeed = false;
    int activeField = -1;
    wchar_t msg[160] = L"Start MaidCafeSimulator - MOCCA attaches automatically.";
    DWORD msgUntil = 0;
    bool msgErr = false;
    uint32_t lastSeqSent = 0;
    bool pendingAck = false;
} g;

enum HitId {
    H_NONE = 0,
    H_CLOSE = 1, H_MIN = 2, H_PILL = 3,
    H_TOG_PANEL = 10, H_TOG_FREEZE = 11, H_TOG_WILL = 12, H_TOG_SPEED = 13,
    H_BTN_SET = 20, H_BTN_ADD = 21, H_BTN_LEVEL = 22,
    H_BTN_MAXSTATS = 23, H_BTN_UNLOCK = 24, H_BTN_SLOTS = 25, H_BTN_GSPEED = 26, H_BTN_REATTACH = 27,
    H_FIELD_BASE = 40,
    H_NAV_BASE = 60,
    H_STEAM = 65
};

static const int NFIELDS = 5;
struct Field {
    wchar_t buf[32];
    int maxlen;
    bool decimal;
};
static Field g_fields[NFIELDS] = {
    { L"9999999", 12, true  },  // 0 money
    { L"10",      4,  false },  // 1 cafe level
    { L"0",       5,  false },  // 2 cafe exp
    { L"2.0",     5,  true  },  // 3 player speed multiplier
    { L"2.0",     5,  true  },  // 4 game speed multiplier
};

static RECT rcNav[PAGE_COUNT];
static RECT rcSteam;
static RECT rcPill;
static RECT rcSwitch[4];   // 0 panel, 1 freeze, 2 will, 3 speed
static RECT rcField[NFIELDS];
static RECT rcSet, rcAdd, rcLevel, rcMax, rcUnlock, rcSlots, rcGSpeed, rcReattach;

static RECT rowRect(int i) {
    int top = ROW_Y0 + i * ROW_STEP;
    return { ROW_X, top, ROW_X + ROW_W, top + ROW_H };
}
static RECT statusRowRect(int i) {
    int top = ROW_Y0 + i * 52;
    return { ROW_X, top, ROW_X + ROW_W, top + 44 };
}
static RECT swRect(const RECT& row) {
    return { row.right - 48, row.top + 15, row.right - 12, row.top + 37 };
}
static RECT fldRect(const RECT& row, int left, int width) {
    return { left, row.top + 13, left + width, row.top + 39 };
}
static RECT btnRect(const RECT& row, int right, int width) {
    return { right - width, row.top + 13, right, row.top + 39 };
}
static RECT chipRect(HDC dc, const RECT& row, int rightEdge, const wchar_t* s) {
    int w = std::max(30, textWidth(dc, s, fonts.badge) + 14);
    return { rightEdge - w, row.top + 15, rightEdge, row.top + 37 };
}

static void Layout() {
    chrome.layout(CW);
    rcPill = { CW - 216, 11, CW - 98, 35 };
    for (int i = 0; i < PAGE_COUNT; i++)
        rcNav[i] = { NAV_X, NAV_Y0 + i * NAV_STEP, NAV_X + NAV_W, NAV_Y0 + i * NAV_STEP + NAV_H };
    rcSteam = { NAV_X, 444, NAV_X + NAV_W, 444 + NAV_H };

    rcSwitch[0] = rcSwitch[1] = rcSwitch[2] = rcSwitch[3] = {};
    for (int i = 0; i < NFIELDS; i++) rcField[i] = {};
    rcSet = rcAdd = rcLevel = rcMax = rcUnlock = rcSlots = rcGSpeed = rcReattach = {};

    if (g.page == PAGE_PLAYER) {
        rcSwitch[0] = swRect(rowRect(0));
        rcSwitch[2] = swRect(rowRect(1));
        RECT r2 = rowRect(2);
        rcSwitch[3] = swRect(r2);
        rcField[3] = fldRect(r2, rcSwitch[3].left - 8 - 56, 56);
    } else if (g.page == PAGE_CAFE) {
        RECT r0 = rowRect(0), r1 = rowRect(1), r2 = rowRect(2), r3 = rowRect(3);
        rcSwitch[1] = swRect(r0);
        rcAdd = btnRect(r1, r1.right - 12, 50);
        rcSet = btnRect(r1, rcAdd.left - 6, 46);
        rcField[0] = fldRect(r1, rcSet.left - 6 - 100, 100);
        rcLevel = btnRect(r2, r2.right - 12, 52);
        rcField[2] = fldRect(r2, rcLevel.left - 6 - 44, 44);
        rcField[1] = fldRect(r2, rcField[2].left - 8 - 26 - 6 - 44, 44);
        rcGSpeed = btnRect(r3, r3.right - 12, 52);
        rcField[4] = fldRect(r3, rcGSpeed.left - 6 - 56, 56);
    } else if (g.page == PAGE_MAIDS) {
        rcMax    = btnRect(rowRect(0), rowRect(0).right - 12, 52);
        rcUnlock = btnRect(rowRect(1), rowRect(1).right - 12, 52);
        rcSlots  = btnRect(rowRect(2), rowRect(2).right - 12, 52);
    } else if (g.page == PAGE_STATUS) {
        RECT r6 = statusRowRect(6);
        rcReattach = btnRect(r6, r6.right - 12, 84);
    }
}

static int HitTest(int x, int y) {
    int ch = chrome.hit(x, y);
    if (ch == CHROME_CLOSE) return H_CLOSE;
    if (ch == CHROME_MIN) return H_MIN;
    if (ptIn(rcPill, x, y)) return H_PILL;
    for (int i = 0; i < PAGE_COUNT; i++)
        if (ptIn(rcNav[i], x, y)) return H_NAV_BASE + i;
    if (ptIn(rcSteam, x, y)) return H_STEAM;

    if (g.page == PAGE_PLAYER) {
        if (ptIn(rcSwitch[0], x, y)) return H_TOG_PANEL;
        if (ptIn(rcSwitch[2], x, y)) return H_TOG_WILL;
        if (ptIn(rcSwitch[3], x, y)) return H_TOG_SPEED;
        if (ptIn(rcField[3], x, y)) return H_FIELD_BASE + 3;
    } else if (g.page == PAGE_CAFE) {
        if (ptIn(rcSwitch[1], x, y)) return H_TOG_FREEZE;
        if (ptIn(rcField[0], x, y)) return H_FIELD_BASE + 0;
        if (ptIn(rcSet, x, y)) return H_BTN_SET;
        if (ptIn(rcAdd, x, y)) return H_BTN_ADD;
        if (ptIn(rcField[1], x, y)) return H_FIELD_BASE + 1;
        if (ptIn(rcField[2], x, y)) return H_FIELD_BASE + 2;
        if (ptIn(rcLevel, x, y)) return H_BTN_LEVEL;
        if (ptIn(rcField[4], x, y)) return H_FIELD_BASE + 4;
        if (ptIn(rcGSpeed, x, y)) return H_BTN_GSPEED;
    } else if (g.page == PAGE_MAIDS) {
        if (ptIn(rcMax, x, y)) return H_BTN_MAXSTATS;
        if (ptIn(rcUnlock, x, y)) return H_BTN_UNLOCK;
        if (ptIn(rcSlots, x, y)) return H_BTN_SLOTS;
    } else if (g.page == PAGE_STATUS) {
        if (ptIn(rcReattach, x, y)) return H_BTN_REATTACH;
    }
    return H_NONE;
}

// ------------------------------------------------------------------ helpers
static void SetMsg(const wchar_t* text, bool err = false) {
    wcsncpy_s(g.msg, text, _TRUNCATE);
    g.msgErr = err;
    g.msgUntil = GetTickCount() + 4500;
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

static int64_t ParseMoneyRaw(const wchar_t* s) {
    double d = _wtof(s);
    if (d < 0) d = 0;
    if (d > 20000000.0) d = 20000000.0;
    return (int64_t)llround(d * 100.0);
}

static int32_t FloatBits(double v) {
    float f = (float)v;
    int32_t b;
    memcpy(&b, &f, 4);
    return b;
}

static int32_t InputBits(const wchar_t* s, double lo, double hi, double def) {
    double v = _wtof(s);
    if (!(v >= lo && v <= hi)) v = def;
    return FloatBits(v);
}

static std::wstring FmtMoney(int32_t raw) {
    wchar_t tmp[64];
    bool neg = raw < 0;
    int64_t v = neg ? -(int64_t)raw : raw;
    swprintf(tmp, 64, L"%s$%lld.%02lld", neg ? L"-" : L"", (long long)(v / 100), (long long)(v % 100));
    return tmp;
}

static std::wstring FmtDollars(const wchar_t* dollars) {
    double d = _wtof(dollars);
    wchar_t buf[64];
    swprintf(buf, 64, L"$%.2f", d);
    return buf;
}

static bool Attached() { return g.attached && shm && shm->dllReady && shm->pid == g.pid; }

static void SendCmd(uint32_t id, int64_t a1 = 0, int64_t a2 = 0, int64_t a3 = 0) {
    if (!Attached()) { SetMsg(L"Not attached to the game yet.", true); return; }
    shm->cmdId = id;
    shm->a1 = a1; shm->a2 = a2; shm->a3 = a3;
    shm->cmdStatus = CMD_ST_PENDING;
    uint32_t seq = shm->cmdSeq + 1;
    shm->cmdSeq = seq;
    g.lastSeqSent = seq;
    g.pendingAck = true;
}

static void SyncFlags() {
    if (!shm) return;
    uint32_t f = 0;
    int64_t f1 = 0, f2 = 0, f3 = 0;
    if (g.toggleFreeze) { f |= FLAG_FREEZE_MONEY; f1 = ParseMoneyRaw(g_fields[0].buf); }
    if (g.toggleWill) f |= FLAG_INF_WILLPOWER;
    if (g.toggleSpeed) {
        int32_t b = InputBits(g_fields[3].buf, 0.1, 25.0, 2.0);
        f |= FLAG_SPEED;
        f2 = (uint32_t)b; f3 = (uint32_t)b;
    }
    shm->f1 = f1; shm->f2 = f2; shm->f3 = f3;
    shm->flags = f;
}

static void ResetToggles() {
    g.togglePanel = g.toggleFreeze = g.toggleWill = g.toggleSpeed = false;
    g.activeField = -1;
    g.pendingAck = false;
    if (shm) { shm->flags = 0; shm->f1 = 0; shm->f2 = 0; shm->f3 = 0; }
}

// ------------------------------------------------------------------ process / inject
static DWORD FindGamePid() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD pid = 0;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"MaidCafeSimulator.exe") == 0) { pid = pe.th32ProcessID; break; }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pid;
}

static bool IsDllLoaded(DWORD pid) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return false;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    bool found = false;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, L"Mocca.dll") == 0) { found = true; break; }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

static std::wstring DllPath() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    wchar_t* slash = wcsrchr(path, L'\\');
    if (slash) slash[1] = 0; else path[0] = 0;
    std::wstring s = path;
    s += L"Mocca.dll";
    return s;
}

static bool InjectDll(DWORD pid) {
    std::wstring dll = DllPath();
    if (GetFileAttributesW(dll.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    HANDLE h = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!h) return false;
    size_t bytes = (dll.size() + 1) * sizeof(wchar_t);
    void* mem = VirtualAllocEx(h, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    bool ok = false;
    if (mem) {
        if (WriteProcessMemory(h, mem, dll.c_str(), bytes, nullptr)) {
            HMODULE k32 = GetModuleHandleW(L"kernel32.dll");
            LPTHREAD_START_ROUTINE ll = (LPTHREAD_START_ROUTINE)GetProcAddress(k32, "LoadLibraryW");
            HANDLE th = CreateRemoteThread(h, nullptr, 0, ll, mem, 0, nullptr);
            if (th) {
                WaitForSingleObject(th, 4000);
                CloseHandle(th);
                ok = true;
            }
        }
    }
    CloseHandle(h);
    return ok;
}

// ------------------------------------------------------------------ attach loop
static void TickAttach() {
    DWORD pid = FindGamePid();
    if (!pid) {
        if (g.attached || g.pid) {
            g.attached = false; g.pid = 0;
            ResetToggles();
            if (g.msgUntil == 0) SetMsg(L"Waiting for MaidCafeSimulator...");
        }
        return;
    }
    if (g.attached && g.pid == pid && shm && shm->dllReady && shm->pid == pid) return;

    if (shm && shm->pid != pid) {
        shm->flags = 0; shm->f1 = 0; shm->f2 = 0; shm->f3 = 0;
        shm->cmdDone = shm->cmdSeq; shm->cmdId = 0; shm->cmdStatus = 0;
    }
    if (shm && shm->dllReady && shm->pid == pid) {
        g.attached = true; g.pid = pid;
        ResetToggles();
        SetMsg(L"Attached to MaidCafeSimulator.");
        return;
    }
    DWORD now = GetTickCount();
    if (!g.injectTried || now - g.lastInject > 2000) {
        g.lastInject = now; g.injectTried = true;
        if (!IsDllLoaded(pid)) InjectDll(pid);
    }
}

// ------------------------------------------------------------------ paint helpers
static void drawLabel(HDC dc, const RECT& row, int rightLimit, const wchar_t* label) {
    RECT lr{ row.left + 14, row.top, rightLimit, row.bottom };
    text(dc, label, lr, fonts.body, color::text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static void drawChip(HDC dc, const RECT& row, int rightEdge, const wchar_t* hk) {
    RECT cr = chipRect(dc, row, rightEdge, hk);
    badge(dc, cr, hk, fonts.badge);
}

// ------------------------------------------------------------------ paint
static void Paint(HDC dc) {
    // background
    RECT all{ 0, 0, CW, CH };
    fillRectVGrad(dc, all, color::bgTop, color::bgBottom);
    glow(dc, 90, 130, 240, color::accentDeep, 26);
    glow(dc, 740, 380, 260, color::accentDeep, 30);

    POINT cur{ -1, -1 };
    GetCursorPos(&cur);
    ScreenToClient(g_hwnd, &cur);
    int hov = HitTest(cur.x, cur.y);
    bool at = Attached();
    bool blink = (GetTickCount() / 500) % 2 == 0;

    // ---------------- header
    if (g_brand.ok()) {
        drawImageCover(dc, g_brand.bmp, { 16, 9, 40, 33 }, 0, true, 1.0f);
        strokeRound(dc, { 15, 8, 41, 34 }, color::accentDim, 13, 1.2f, 190);
    } else {
        fillRound(dc, { 16, 9, 40, 33 }, color::accent, 8);
        text(dc, L"M", { 16, 8, 40, 33 }, fonts.mark, color::knobOn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    text(dc, L"MOCCA", { 50, 8, 140, 38 }, fonts.brand, color::text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    int bw = textWidth(dc, L"MOCCA", fonts.brand);
    {
        RECT sep{ 50 + bw + 14, 14, 50 + bw + 15, 32 };
        fillRound(dc, sep, color::border, 0);
    }
    text(dc, L"Maid Cafe Simulator  \u00B7  v1.19.20", { 50 + bw + 26, 8, 520, 38 }, fonts.small,
         color::textDim, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    chromeButton(dc, chrome.rcMin, false, hov == H_MIN);
    chromeButton(dc, chrome.rcClose, true, hov == H_CLOSE);

    {
        std::wstring pl; bool pact = false; COLORREF dot = color::textFaint;
        if (!g.pid) { pl = L"NO GAME"; }
        else if (!at) { pl = L"INJECTING"; dot = color::accent; }
        else { pl = L"ATTACHED"; pact = true; dot = color::ok; }
        statusPill(dc, rcPill, pl, fonts.smallBold, pact, dot);
    }
    {
        RECT d{ 0, HEADER_H - 1, CW, HEADER_H };
        fillRound(dc, d, color::divider, 0);
    }

    // ---------------- sidebar
    for (int i = 0; i < PAGE_COUNT; i++) {
        navItem(dc, rcNav[i], kNavIcon[i], kNavLabel[i], fonts, g.page == i, hov == H_NAV_BASE + i);
    }
    navItem(dc, rcSteam, ICON_STEAM, L"Steam", fonts, false, hov == H_STEAM);

    // ---------------- main panel
    fillRoundVGrad(dc, PANEL, color::panelTop, color::panelBottom, 12);
    strokeRound(dc, PANEL, color::border, 12);

    // art
    if (g_brand.ok()) {
        glow(dc, (ART.left + ART.right) / 2, (ART.top + ART.bottom) / 2 + 30, 190, color::accentDeep, 24);
        drawImageCover(dc, g_brand.bmp, ART, 12, false, 0.96f, color::panelBottom, true);
        strokeRound(dc, ART, color::accentDim, 12, 1.0f, 120);
    }

    // page heading
    {
        static const wchar_t* titles[PAGE_COUNT] = { L"Player", L"Cafe", L"Maids", L"Status" };
        text(dc, titles[g.page], { ROW_X, PANEL.top + 14, ROW_X + 340, PANEL.top + 40 }, fonts.title, color::text);
    }

    // ---------------- pages
    if (g.page == PAGE_PLAYER) {
        RECT r0 = rowRect(0), r1 = rowRect(1), r2 = rowRect(2);
        rowCard(dc, r0, hov == H_TOG_PANEL);
        drawLabel(dc, r0, rcSwitch[0].left - 12, L"In-Game Debug Panel");
        drawChip(dc, r0, rcSwitch[0].left - 8, L"F1");
        toggle(dc, rcSwitch[0], g.togglePanel, hov == H_TOG_PANEL);

        rowCard(dc, r1, hov == H_TOG_WILL);
        drawLabel(dc, r1, rcSwitch[2].left - 12, L"Infinite Willpower");
        drawChip(dc, r1, rcSwitch[2].left - 8, L"F6");
        toggle(dc, rcSwitch[2], g.toggleWill, hov == H_TOG_WILL);

        rowCard(dc, r2, hov == H_TOG_SPEED || hov == H_FIELD_BASE + 3);
        drawLabel(dc, r2, rcField[3].left - 28, L"Player Speed");
        drawChip(dc, r2, rcField[3].left - 24, L"F10");
        text(dc, L"x", { rcField[3].left - 16, r2.top, rcField[3].left - 4, r2.bottom }, fonts.small,
             color::textDim, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        input(dc, rcField[3], g_fields[3].buf, fonts.body, g.activeField == 3, blink);
        toggle(dc, rcSwitch[3], g.toggleSpeed, hov == H_TOG_SPEED);
    } else if (g.page == PAGE_CAFE) {
        RECT r0 = rowRect(0), r1 = rowRect(1), r2 = rowRect(2), r3 = rowRect(3);
        rowCard(dc, r0, hov == H_TOG_FREEZE);
        drawLabel(dc, r0, rcSwitch[1].left - 12, L"Freeze Money");
        drawChip(dc, r0, rcSwitch[1].left - 8, L"F2");
        toggle(dc, rcSwitch[1], g.toggleFreeze, hov == H_TOG_FREEZE);

        rowCard(dc, r1, hov == H_BTN_SET || hov == H_BTN_ADD || hov == H_FIELD_BASE + 0);
        drawLabel(dc, r1, rcField[0].left - 12, L"Money");
        drawChip(dc, r1, rcField[0].left - 8, L"F3/F4");
        input(dc, rcField[0], g_fields[0].buf, fonts.body, g.activeField == 0, blink);
        button(dc, rcSet, L"Set", fonts.button, hov == H_BTN_SET);
        button(dc, rcAdd, L"Add", fonts.button, hov == H_BTN_ADD);

        rowCard(dc, r2, hov == H_BTN_LEVEL || hov == H_FIELD_BASE + 1 || hov == H_FIELD_BASE + 2);
        drawLabel(dc, r2, rcField[1].left - 30, L"Cafe Level");
        drawChip(dc, r2, rcField[1].left - 28, L"F5");
        text(dc, L"LV", { rcField[1].left - 28, r2.top, rcField[1].left - 4, r2.bottom }, fonts.small,
             color::textDim, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        input(dc, rcField[1], g_fields[1].buf, fonts.body, g.activeField == 1, blink);
        text(dc, L"EXP", { rcField[2].left - 28, r2.top, rcField[2].left - 4, r2.bottom }, fonts.small,
             color::textDim, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        input(dc, rcField[2], g_fields[2].buf, fonts.body, g.activeField == 2, blink);
        button(dc, rcLevel, L"Apply", fonts.button, hov == H_BTN_LEVEL);

        rowCard(dc, r3, hov == H_BTN_GSPEED || hov == H_FIELD_BASE + 4);
        drawLabel(dc, r3, rcField[4].left - 30, L"Game Speed");
        drawChip(dc, r3, rcField[4].left - 24, L"F11");
        text(dc, L"x", { rcField[4].left - 16, r3.top, rcField[4].left - 4, r3.bottom }, fonts.small,
             color::textDim, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        input(dc, rcField[4], g_fields[4].buf, fonts.body, g.activeField == 4, blink);
        button(dc, rcGSpeed, L"Apply", fonts.button, hov == H_BTN_GSPEED);
    } else if (g.page == PAGE_MAIDS) {
        RECT r0 = rowRect(0), r1 = rowRect(1), r2 = rowRect(2);
        struct { RECT row; const wchar_t* label; const wchar_t* hk; RECT btn; int hit; } rows[3] = {
            { r0, L"Max Maid Stats",  L"F7", rcMax,    H_BTN_MAXSTATS },
            { r1, L"Unlock All Maids", L"F8", rcUnlock, H_BTN_UNLOCK },
            { r2, L"Max Work Slots",  L"F9", rcSlots,  H_BTN_SLOTS },
        };
        for (auto& x : rows) {
            rowCard(dc, x.row, hov == x.hit);
            drawLabel(dc, x.row, x.btn.left - 44, x.label);
            drawChip(dc, x.row, x.btn.left - 8, x.hk);
            button(dc, x.btn, L"Apply", fonts.button, hov == x.hit);
        }
    } else if (g.page == PAGE_STATUS) {
        std::wstring vStatus, vProc = L"\u2014", vState = L"\u2014", vMoney = L"\u2014", vCafe = L"\u2014", vMaids = L"\u2014";
        if (!g.pid) vStatus = L"No game";
        else if (!at) { vStatus = L"Injecting..."; vProc = L"MaidCafeSimulator.exe"; }
        else {
            vStatus = L"Attached";
            wchar_t tmp[64];
            swprintf(tmp, 64, L"MaidCafeSimulator.exe  (PID %lu)", (unsigned long)g.pid);
            vProc = tmp;
            vState = shm->gameState >= 2 ? L"In game" : (shm->gameState == 1 ? L"Main menu" : L"Not loaded");
            if (shm->gameState >= 1) {
                vMoney = FmtMoney(shm->curMoneyRaw);
                swprintf(tmp, 64, L"Lv.%d  \u00B7  EXP %d / %d", (int)shm->curLevel, (int)shm->curExp, (int)shm->curMaxExp);
                vCafe = tmp;
                swprintf(tmp, 64, L"%d / %d unlocked", (int)shm->unlockedCount, (int)shm->maidCount);
                vMaids = tmp;
            }
        }
        struct Info { const wchar_t* label; std::wstring value; };
        Info infos[6] = {
            { L"Status", vStatus }, { L"Process", vProc }, { L"Game state", vState },
            { L"Money", vMoney }, { L"Cafe", vCafe }, { L"Maids", vMaids }
        };
        for (int i = 0; i < 6; i++) {
            RECT rr = statusRowRect(i);
            rowCard(dc, rr, false);
            text(dc, infos[i].label, { rr.left + 14, rr.top, rr.left + 150, rr.bottom }, fonts.body, color::textDim);
            text(dc, infos[i].value, { rr.left + 150, rr.top, rr.right - 14, rr.bottom }, fonts.body, color::text,
                 DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
        RECT r6 = statusRowRect(6);
        rowCard(dc, r6, hov == H_BTN_REATTACH);
        text(dc, L"Connection", { r6.left + 14, r6.top, r6.left + 200, r6.bottom }, fonts.body, color::text);
        button(dc, rcReattach, L"Re-attach", fonts.button, hov == H_BTN_REATTACH);
    }

    // ---------------- footer
    {
        RECT d{ 14, FOOT_DIV, CW - 14, FOOT_DIV + 1 };
        fillRound(dc, d, color::divider, 0);
    }
    {
        RECT lr{ 16, FOOT_Y1, CW - 16, FOOT_Y2 };
        if (at && shm && shm->gameState >= 1) {
            std::wstring mon = FmtMoney(shm->curMoneyRaw);
            text(dc, mon, { 16, FOOT_Y1, 200, FOOT_Y2 }, fonts.money, color::text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            int w = textWidth(dc, mon, fonts.money);
            wchar_t tmp[128];
            swprintf(tmp, 128, L"Cafe Lv.%d  \u00B7  EXP %d/%d  \u00B7  Maids %d/%d",
                     (int)shm->curLevel, (int)shm->curExp, (int)shm->curMaxExp,
                     (int)shm->unlockedCount, (int)shm->maidCount);
            text(dc, tmp, { 16 + w + 14, FOOT_Y1, CW - 16, FOOT_Y2 }, fonts.small, color::textDim);
        } else if (at) {
            text(dc, L"Attached - waiting for game data...", lr, fonts.small, color::textDim);
        } else {
            text(dc, g.pid ? L"Game found - injecting..." : L"Waiting for MaidCafeSimulator.exe", lr, fonts.small, color::textDim);
        }
    }
    {
        bool fresh = GetTickCount() < g.msgUntil;
        COLORREF col = g.msgErr ? color::err : (fresh ? color::accent : color::textFaint);
        text(dc, g.msg, { 16, FOOT_Y2, CW - 300, CH - 4 }, fonts.small, col,
             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        text(dc, L"Ctrl+A clears a field  \u00B7  F1\u2013F11 hotkeys work in game", { CW - 300, FOOT_Y2, CW - 16, CH - 4 },
             fonts.small, color::textFaint, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

static void OnPaint() {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(g_hwnd, &ps);
    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, CW, CH);
    HGDIOBJ ob = SelectObject(mem, bmp);
    Paint(mem);
    BitBlt(hdc, 0, 0, CW, CH, mem, 0, 0, SRCCOPY);
    SelectObject(mem, ob);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(g_hwnd, &ps);
}

// ------------------------------------------------------------------ actions
static void DoAction(int hit) {
    switch (hit) {
    case H_PILL:
    case H_BTN_REATTACH: {
        DWORD pid = FindGamePid();
        if (!pid) SetMsg(L"Game is not running.", true);
        else { g.lastInject = 0; g.injectTried = false; TickAttach(); SetMsg(L"Attach requested."); }
        return;
    }
    case H_STEAM:
        ShellExecuteW(nullptr, L"open", kSteamUrl, nullptr, nullptr, SW_SHOWNORMAL);
        SetMsg(L"Opening Steam page...");
        return;
    default: break;
    }
    if (!Attached()) { SetMsg(L"Not attached to the game yet.", true); return; }
    switch (hit) {
    case H_TOG_PANEL:
        g.togglePanel = !g.togglePanel;
        SendCmd(CMD_SET_PANEL, g.togglePanel ? 1 : 0);
        SetMsg(g.togglePanel ? L"Debug panel: ON" : L"Debug panel: OFF");
        break;
    case H_TOG_FREEZE:
        g.toggleFreeze = !g.toggleFreeze;
        SyncFlags();
        SetMsg(g.toggleFreeze ? L"Money freeze: ON" : L"Money freeze: OFF");
        break;
    case H_TOG_WILL:
        g.toggleWill = !g.toggleWill;
        SyncFlags();
        SetMsg(g.toggleWill ? L"Infinite willpower: ON" : L"Infinite willpower: OFF");
        break;
    case H_TOG_SPEED:
        g.toggleSpeed = !g.toggleSpeed;
        SyncFlags();
        SetMsg(g.toggleSpeed ? L"Player speed boost: ON" : L"Player speed boost: OFF");
        break;
    case H_BTN_SET: {
        int64_t raw = ParseMoneyRaw(g_fields[0].buf);
        SendCmd(CMD_SET_MONEY, raw);
        std::wstring m = L"Set money -> " + FmtDollars(g_fields[0].buf);
        SetMsg(m.c_str());
        if (g.toggleFreeze) SyncFlags();
        break;
    }
    case H_BTN_ADD: {
        int64_t raw = ParseMoneyRaw(g_fields[0].buf);
        SendCmd(CMD_ADD_MONEY, raw);
        std::wstring m = L"Add money +" + FmtDollars(g_fields[0].buf);
        SetMsg(m.c_str());
        break;
    }
    case H_BTN_LEVEL: {
        long lv = wcstol(g_fields[1].buf, nullptr, 10);
        long ex = wcstol(g_fields[2].buf, nullptr, 10);
        if (lv < 1) lv = 1;
        if (ex < 0) ex = 0;
        SendCmd(CMD_SET_LEVEL, lv, ex);
        wchar_t m[96]; swprintf(m, 96, L"Set cafe level -> Lv.%ld (EXP %ld)", lv, ex);
        SetMsg(m);
        break;
    }
    case H_BTN_MAXSTATS:
        SendCmd(CMD_MAX_MAID_STATS);
        SetMsg(L"Maxing all maid stats...");
        break;
    case H_BTN_UNLOCK:
        SendCmd(CMD_UNLOCK_MAIDS);
        SetMsg(L"Unlocking all maids...");
        break;
    case H_BTN_SLOTS:
        SendCmd(CMD_MAX_WORK_SLOTS);
        SetMsg(L"Maxing work slots...");
        break;
    case H_BTN_GSPEED: {
        double v = _wtof(g_fields[4].buf);
        if (!(v >= 0.1 && v <= 20.0)) v = 1.0;
        SendCmd(CMD_SET_GAME_SPEED, (int64_t)(uint32_t)FloatBits(v));
        wchar_t m[96]; swprintf(m, 96, L"Game speed -> x%.2f", v);
        SetMsg(m);
        break;
    }
    default: break;
    }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

// ------------------------------------------------------------------ input
static void CommitField() {
    if (g.activeField < 0) return;
    if (g.activeField == 3 || g.activeField == 0) SyncFlags();
    g.activeField = -1;
}

static void OnClick(int x, int y) {
    int hit = HitTest(x, y);
    if (hit == H_CLOSE) { DestroyWindow(g_hwnd); return; }
    if (hit == H_MIN) { ShowWindow(g_hwnd, SW_MINIMIZE); return; }
    if (hit >= H_FIELD_BASE && hit < H_FIELD_BASE + NFIELDS) {
        if (g.activeField != hit - H_FIELD_BASE) CommitField();
        g.activeField = hit - H_FIELD_BASE;
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    CommitField();
    if (hit >= H_NAV_BASE && hit < H_NAV_BASE + PAGE_COUNT) {
        g.page = hit - H_NAV_BASE;
        Layout();
        InvalidateRect(g_hwnd, nullptr, FALSE);
        return;
    }
    if (hit != H_NONE) DoAction(hit);
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void OnChar(wchar_t ch) {
    if (g.activeField < 0) return;
    Field& f = g_fields[g.activeField];
    size_t len = wcslen(f.buf);
    if (ch == 8) { if (len > 0) f.buf[len - 1] = 0; }
    else if (ch == 1) { f.buf[0] = 0; len = 0; }   // Ctrl+A clears the field
    else if (ch == 13 || ch == 27) { CommitField(); }
    else if (ch >= 32) {
        bool ok = false;
        if (ch >= L'0' && ch <= L'9') ok = true;
        else if (ch == L'.' && f.decimal) ok = true;
        else if (ch == L'-' && (g.activeField == 1 || g.activeField == 2)) ok = true;
        if (ok && (int)len < f.maxlen - 1) { f.buf[len] = ch; f.buf[len + 1] = 0; }
    }
    InvalidateRect(g_hwnd, nullptr, FALSE);
}

static void OnHotkey(int id) {
    switch (id) {
    case 1: DoAction(H_TOG_PANEL); break;
    case 2: DoAction(H_TOG_FREEZE); break;
    case 3: DoAction(H_BTN_SET); break;
    case 4: DoAction(H_BTN_ADD); break;
    case 5: DoAction(H_BTN_LEVEL); break;
    case 6: DoAction(H_TOG_WILL); break;
    case 7: DoAction(H_BTN_MAXSTATS); break;
    case 8: DoAction(H_BTN_UNLOCK); break;
    case 9: DoAction(H_BTN_SLOTS); break;
    case 10: DoAction(H_TOG_SPEED); break;
    case 11: DoAction(H_BTN_GSPEED); break;
    default: break;
    }
}

// ------------------------------------------------------------------ window proc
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
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }
    case WM_MOUSELEAVE: InvalidateRect(hwnd, nullptr, FALSE); return 0;
    case WM_SETCURSOR: {
        if (LOWORD(lp) == HTCLIENT) {
            POINT p; GetCursorPos(&p); ScreenToClient(hwnd, &p);
            if (HitTest(p.x, p.y) != H_NONE) { SetCursor(g_hand); return TRUE; }
        }
        break;
    }
    case WM_LBUTTONDOWN: {
        SetFocus(hwnd);
        OnClick((short)LOWORD(lp), (short)HIWORD(lp));
        return 0;
    }
    case WM_CHAR: OnChar((wchar_t)wp); return 0;
    case WM_HOTKEY: OnHotkey((int)wp); return 0;
    case WM_TIMER: {
        if (wp == 1) {
            TickAttach();
            if (shm && g.pendingAck) {
                if (shm->cmdDone == g.lastSeqSent && shm->cmdStatus != CMD_ST_PENDING) {
                    g.pendingAck = false;
                    if (shm->cmdStatus == CMD_ST_ERR) {
                        const char* e = (const char*)shm->lastError;
                        wchar_t w[120] = L"Command failed (game busy?)";
                        if (e && e[0]) MultiByteToWideChar(CP_UTF8, 0, e, -1, w, 120);
                        SetMsg(w, true);
                    }
                }
            }
            uint32_t t = shm ? shm->tickCount : 0;
            if (t != g.lastTick) { g.lastTick = t; InvalidateRect(hwnd, nullptr, FALSE); }
            else if (g.activeField >= 0 || GetTickCount() < g.msgUntil) InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    }
    case WM_DESTROY: {
        if (shm) { shm->flags = 0; shm->f1 = 0; shm->f2 = 0; shm->f3 = 0; }
        PostQuitMessage(0);
        return 0;
    }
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
    wc.lpszClassName = L"MoccaTrainerWnd";
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);

    // shared memory (create before the window so a running DLL maps the same view)
    g_map = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(TrainerShm), MCT_SHM_NAME);
    if (g_map) {
        shm = (TrainerShm*)MapViewOfFile(g_map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(TrainerShm));
        if (shm && shm->magic != MCT_MAGIC) {
            memset((void*)shm, 0, sizeof(TrainerShm));
            shm->magic = MCT_MAGIC;
            shm->version = 1;
        }
    }

    DWORD style = WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX;
    g_hwnd = CreateWindowExW(WS_EX_APPWINDOW, wc.lpszClassName, L"MOCCA - Maid Cafe Simulator Trainer", style,
                             CW_USEDEFAULT, CW_USEDEFAULT, CW, CH, nullptr, nullptr, hInst, nullptr);
    if (!g_hwnd) return 1;
    Layout();
    roundWindow(g_hwnd, CW, CH, 16);

    for (int i = 0; i < 11; i++) RegisterHotKey(g_hwnd, i + 1, MOD_NOREPEAT, VK_F1 + i);

    ShowWindow(g_hwnd, SW_SHOWNORMAL);
    UpdateWindow(g_hwnd);
    SetTimer(g_hwnd, 1, 120, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_brand.reset();
    fonts.destroy();
    gdiplusStop(g_gdiplus);
    return 0;
}
