// Mocca.dll - MOCCA in-process bridge for Maid Cafe Simulator 1.19.20 (Unity IL2CPP)
// All il2cpp calls are executed on the Unity main thread through a MinHook detour.
#include <windows.h>
#include <psapi.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <string>
#include <vector>
#include <atomic>
#include <mutex>
#include <memory>
#include <functional>
#include <algorithm>
#include <initializer_list>
#include "trainer_shm.h"
#include <MinHook.h>

// ---------------------------------------------------------------- il2cpp api
typedef void* (*t_domain_get)();
typedef void** (*t_domain_get_assemblies)(void*, size_t*);
typedef void* (*t_assembly_get_image)(void*);
typedef const char* (*t_image_get_name)(void*);
typedef void* (*t_class_from_name)(void*, const char*, const char*);
typedef void* (*t_class_get_method_from_name)(void*, const char*, int);
typedef void* (*t_class_get_parent)(void*);
typedef void* (*t_class_get_type)(void*);
typedef void* (*t_type_get_object)(void*);
typedef void* (*t_runtime_invoke)(void*, void*, void**, void**);
typedef void* (*t_thread_attach)(void*);
typedef void* (*t_string_new)(const char*);
typedef int (*t_array_length)(void*);
typedef void* (*t_object_get_class)(void*);

static HMODULE g_game = nullptr;
static void* g_domain = nullptr;
static t_domain_get p_domain_get = nullptr;
static t_domain_get_assemblies p_domain_get_assemblies = nullptr;
static t_assembly_get_image p_assembly_get_image = nullptr;
static t_image_get_name p_image_get_name = nullptr;
static t_class_from_name p_class_from_name = nullptr;
static t_class_get_method_from_name p_class_get_method_from_name = nullptr;
static t_class_get_parent p_class_get_parent = nullptr;
static t_class_get_type p_class_get_type = nullptr;
static t_type_get_object p_type_get_object = nullptr;
static t_runtime_invoke p_runtime_invoke = nullptr;
static t_thread_attach p_thread_attach = nullptr;
static t_string_new p_string_new = nullptr;
static t_array_length p_array_length = nullptr;
static t_object_get_class p_object_get_class = nullptr;

template<typename T> static T gp(const char* name) { return (T)GetProcAddress(g_game, name); }

static bool resolve() {
    if (g_domain) return true;
    if (!g_game) g_game = GetModuleHandleA("GameAssembly.dll");
    if (!g_game) return false;
    p_domain_get = gp<t_domain_get>("il2cpp_domain_get");
    p_domain_get_assemblies = gp<t_domain_get_assemblies>("il2cpp_domain_get_assemblies");
    p_assembly_get_image = gp<t_assembly_get_image>("il2cpp_assembly_get_image");
    p_image_get_name = gp<t_image_get_name>("il2cpp_image_get_name");
    p_class_from_name = gp<t_class_from_name>("il2cpp_class_from_name");
    p_class_get_method_from_name = gp<t_class_get_method_from_name>("il2cpp_class_get_method_from_name");
    p_class_get_parent = gp<t_class_get_parent>("il2cpp_class_get_parent");
    p_class_get_type = gp<t_class_get_type>("il2cpp_class_get_type");
    p_type_get_object = gp<t_type_get_object>("il2cpp_type_get_object");
    p_runtime_invoke = gp<t_runtime_invoke>("il2cpp_runtime_invoke");
    p_thread_attach = gp<t_thread_attach>("il2cpp_thread_attach");
    p_string_new = gp<t_string_new>("il2cpp_string_new");
    p_array_length = gp<t_array_length>("il2cpp_array_length");
    p_object_get_class = gp<t_object_get_class>("il2cpp_object_get_class");
    if (!p_domain_get || !p_class_from_name || !p_runtime_invoke || !p_class_get_method_from_name) return false;
    g_domain = p_domain_get();
    if (g_domain && p_thread_attach) p_thread_attach(g_domain);
    return g_domain != nullptr;
}

static void* find_image(const char* sub) {
    size_t n = 0;
    void** asms = p_domain_get_assemblies(g_domain, &n);
    for (size_t i = 0; i < n; i++) {
        void* img = p_assembly_get_image(asms[i]);
        if (!img) continue;
        const char* nm = p_image_get_name(img);
        if (nm && strstr(nm, sub)) return img;
    }
    return nullptr;
}

static bool readable(uintptr_t a, size_t sz) {
    if (!a) return false;
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery((LPCVOID)a, &mbi, sizeof(mbi))) return false;
    if (mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    return ((uintptr_t)mbi.BaseAddress + mbi.RegionSize) >= a + sz;
}

static void* find_class_any(const char* ns, const char* name) {
    size_t n = 0;
    void** asms = p_domain_get_assemblies(g_domain, &n);
    for (size_t i = 0; i < n; i++) {
        void* img = p_assembly_get_image(asms[i]);
        if (!img) continue;
        void* k = p_class_from_name(img, ns, name);
        if (k) return k;
    }
    return nullptr;
}

static void* get_class(const char* ns, const char* name) {
    static struct { std::string key; void* k; } cache[32];
    static int cnt = 0;
    std::string key = std::string(ns) + "::" + name;
    for (int i = 0; i < cnt; i++) if (cache[i].key == key) return cache[i].k;
    void* k = find_class_any(ns, name);
    if (k && cnt < 32) { cache[cnt].key = key; cache[cnt].k = k; cnt++; }
    return k;
}

static void* find_method_walk(void* cls, const char* name, int argc) {
    for (void* k = cls; k; k = p_class_get_parent ? p_class_get_parent(k) : nullptr) {
        void* m = p_class_get_method_from_name(k, name, argc);
        if (m) return m;
    }
    return nullptr;
}

static std::vector<void*> find_objects_all(void* klass) {
    std::vector<void*> res;
    if (!klass) return res;
    void* core = find_image("UnityEngine.CoreModule");
    if (!core) return res;
    void* resClass = p_class_from_name(core, "UnityEngine", "Resources");
    if (!resClass) return res;
    void* m = p_class_get_method_from_name(resClass, "FindObjectsOfTypeAll", 1);
    if (!m) return res;
    void* typeObj = p_type_get_object(p_class_get_type(klass));
    void* args[1] = { typeObj };
    void* exc = nullptr;
    void* arr = p_runtime_invoke(m, nullptr, args, &exc);
    if (exc || !arr) return res;
    uint32_t n = p_array_length ? (uint32_t)p_array_length(arr) : *(uint32_t*)((char*)arr + 0x18);
    if (n > 512) n = 512;
    void** elems = (void**)((char*)arr + 0x20);
    for (uint32_t i = 0; i < n; i++) { void* p = elems[i]; if (p && readable((uintptr_t)p, 0x10)) res.push_back(p); }
    return res;
}

// ---------------------------------------------------------------- state
static HANDLE g_shmHandle = nullptr;
static TrainerShm* shm = nullptr;

static struct Game {
    void* balance = nullptr;
    void* cafe = nullptr;
    void* panel = nullptr;
    void* fpm = nullptr;
    std::vector<void*> maids;
    uint64_t lastRefresh = 0;
    bool everResolved = false;
    bool origSaved = false;
    void* speedFpm = nullptr;
    float origCrouch = 0, origWalk = 0, origRun = 0, origJump = 0;
    bool speedApplied = false;
} g;

static void post_task(std::function<void()> fn);
static bool run_command(uint32_t id, int64_t a1, int64_t a2, int64_t a3);

// ---------------------------------------------------------------- helpers
static void invoke_event(void* evt) {
    if (!evt) return;
    void* core = find_image("UnityEngine.CoreModule");
    if (!core) return;
    void* cls = p_class_from_name(core, "UnityEngine.Events", "UnityEvent");
    if (!cls) return;
    void* m = find_method_walk(cls, "Invoke", 0);
    if (!m) return;
    void* exc = nullptr;
    p_runtime_invoke(m, evt, nullptr, &exc);
}

static void* get_runtime_data(void* so, int off) {
    if (!so) return nullptr;
    if (!readable((uintptr_t)so + off, 8)) return nullptr;
    return *(void**)((char*)so + off);
}

static int get_money_raw() {
    void* rt = get_runtime_data(g.balance, 0x20);
    if (!rt || !readable((uintptr_t)rt + 0x10, 4)) return -1;
    return *(int*)((char*)rt + 0x10);
}

static bool set_money_raw(int raw) {
    if (!g.balance) return false;
    void* cls = p_object_get_class(g.balance);
    void* m = find_method_walk(cls, "Set", 1);
    if (m) {
        int32_t v = raw;
        void* args[1] = { &v };
        void* exc = nullptr;
        p_runtime_invoke(m, g.balance, args, &exc);
        if (!exc && get_money_raw() == raw) return true;
    }
    void* rt = get_runtime_data(g.balance, 0x20);
    if (!rt) return false;
    *(int*)((char*)rt + 0x10) = raw;
    invoke_event(*(void**)((char*)g.balance + 0x28));
    return get_money_raw() == raw;
}

static bool add_money_raw(int raw) {
    // NOTE: SO_Balance.Add() crashed the game when invoked externally (analytics path);
    // emulate it with a read + Set(), which updates the runtime data and fires the HUD events.
    if (!g.balance) return false;
    int cur = get_money_raw();
    if (cur < 0) return false;
    long long t = (long long)cur + raw;
    if (t < 0) t = 0;
    if (t > 2000000000ll) t = 2000000000ll;
    return set_money_raw((int)t);
}

static bool set_level(int level, int exp) {
    if (!g.cafe) return false;
    void* cls = p_object_get_class(g.cafe);
    void* m = find_method_walk(cls, "ApplySavedLevel", 2);
    if (!m) return false;
    int32_t a = level, b = exp;
    void* args[2] = { &a, &b };
    void* exc = nullptr;
    p_runtime_invoke(m, g.cafe, args, &exc);
    return !exc;
}

static void read_level(int* level, int* exp) {
    *level = -1; *exp = -1;
    if (!g.cafe) return;
    void* rt = get_runtime_data(g.cafe, 0x30);
    if (!rt) return;
    void* ld = get_runtime_data(rt, 0x10);
    if (!ld) return;
    void* lp = get_runtime_data(ld, 0x18);
    void* ep = get_runtime_data(ld, 0x20);
    if (lp && readable((uintptr_t)lp + 0x18, 4)) *level = *(int*)((char*)lp + 0x18);
    if (ep && readable((uintptr_t)ep + 0x18, 4)) *exp = *(int*)((char*)ep + 0x18);
}

static bool call_int_method(void* obj, const char* name, int* out) {
    if (!obj) return false;
    void* cls = p_object_get_class(obj);
    void* m = find_method_walk(cls, name, 0);
    if (!m) return false;
    void* exc = nullptr;
    void* r = p_runtime_invoke(m, obj, nullptr, &exc);
    if (exc || !r) return false;
    *out = *(int*)((char*)r + 0x10);
    return true;
}

static bool set_int_prop(void* prop, int val) {
    if (!prop) return false;
    void* cls = p_object_get_class(prop);
    void* m = find_method_walk(cls, "set_Value", 1);
    if (m) {
        int32_t v = val;
        void* args[1] = { &v };
        void* exc = nullptr;
        p_runtime_invoke(m, prop, args, &exc);
        if (!exc) return true;
    }
    if (!readable((uintptr_t)prop + 0x1C, 4)) return false;
    *(int*)((char*)prop + 0x18) = val;
    void* fn = find_method_walk(cls, "ForceNotify", 0);
    if (fn) { void* exc = nullptr; p_runtime_invoke(fn, prop, nullptr, &exc); }
    return true;
}

static bool set_bool_prop(void* prop, bool val) {
    if (!prop) return false;
    void* cls = p_object_get_class(prop);
    void* m = find_method_walk(cls, "set_Value", 1);
    if (m) {
        int32_t v = val ? 1 : 0;
        void* args[1] = { &v };
        void* exc = nullptr;
        p_runtime_invoke(m, prop, args, &exc);
        if (!exc) return true;
    }
    if (!readable((uintptr_t)prop + 0x18, 1)) return false;
    *(uint8_t*)((char*)prop + 0x18) = val ? 1 : 0;
    void* fn = find_method_walk(cls, "ForceNotify", 0);
    if (fn) { void* exc = nullptr; p_runtime_invoke(fn, prop, nullptr, &exc); }
    return true;
}

// ---------------------------------------------------------------- instances
static void refresh_instances(bool force) {
    uint64_t now = GetTickCount64();
    if (!force && now - g.lastRefresh < 1500) return;
    g.lastRefresh = now;
    if (!resolve()) return;
    g.everResolved = true;
    void* cBal = get_class("Accelix.GameSystem.Module.Cafe", "SO_Balance");
    void* cCafe = get_class("Accelix.GameSystem.Module.Cafe", "SO_CafeLevel");
    void* cPanel = get_class("Accelix.GameSystem", "RuntimeCheatPanel");
    void* cMaid = get_class("Accelix.GameSystem.Module.Actor.Status", "SO_MaidProfile");
    void* cFpm = get_class("Accelix.GameSystem.Module.Handler.Player.Controller", "FirstPersonMovement");
    auto one = [](void* c) -> void* { auto v = find_objects_all(c); return v.empty() ? nullptr : v[0]; };
    g.balance = one(cBal);
    g.cafe = one(cCafe);
    g.panel = one(cPanel);
    g.fpm = one(cFpm);
    g.maids = find_objects_all(cMaid);
    if (g.fpm != g.speedFpm) {
        g.speedFpm = g.fpm;
        g.origSaved = false;
        g.speedApplied = false;
    }
}

// ---------------------------------------------------------------- features
static bool max_maid_stats() {
    refresh_instances(true);
    bool any = false;
    for (void* maid : g.maids) {
        void* st = get_runtime_data(maid, 0xF8);
        if (!st) continue;
        void* cfg = get_runtime_data(st, 0x10);
        int maxRaw = 12;
        if (cfg && readable((uintptr_t)cfg + 0x9C, 4)) {
            int v = *(int*)((char*)cfg + 0x98);
            if (v > 0 && v <= 100) maxRaw = v;
        }
        void* prop = get_runtime_data(st, 0x80);
        if (prop) {
            int32_t vals[4] = { maxRaw, maxRaw, maxRaw, maxRaw };
            void* cls = p_object_get_class(prop);
            void* m = find_method_walk(cls, "set_Value", 1);
            if (m) {
                void* args[1] = { vals };
                void* exc = nullptr;
                p_runtime_invoke(m, prop, args, &exc);
                if (!exc) any = true;
                else {
                    // fallback: write current struct directly
                    if (readable((uintptr_t)prop + 0x28, 16)) {
                        memcpy((char*)prop + 0x18, vals, 16);
                        void* fn = find_method_walk(cls, "ForceNotify", 0);
                        if (fn) { exc = nullptr; p_runtime_invoke(fn, prop, nullptr, &exc); }
                        any = true;
                    }
                }
            }
        }
        for (int off : { 0x70, 0x78 }) {
            void* ld = get_runtime_data(st, off);
            if (!ld) continue;
            void* ldp = get_runtime_data(ld, 0x18);
            void* cfgLevel = get_runtime_data(ld, 0x10);
            int lvMax = 0;
            if (cfgLevel) {
                void* list = get_runtime_data(cfgLevel, 0x18);
                if (list && readable((uintptr_t)list + 0x18, 4)) lvMax = *(int*)((char*)list + 0x18);
            }
            if (ldp) {
                int target = lvMax > 0 ? (lvMax - 1) : *(int*)((char*)ldp + 0x18);
                if (target > 0) { set_int_prop(ldp, target); any = true; }
            }
            void* expProp = get_runtime_data(ld, 0x20);
            if (expProp) set_int_prop(expProp, 0);
        }
    }
    return any;
}

static bool unlock_maids() {
    refresh_instances(true);
    bool any = false;
    for (void* maid : g.maids) {
        void* st = get_runtime_data(maid, 0xF8);
        if (!st) continue;
        void* prop = get_runtime_data(st, 0x20);
        bool unlocked = prop && *(uint8_t*)((char*)prop + 0x18) != 0;
        if (!unlocked) {
            void* cls = p_object_get_class(maid);
            void* m = find_method_walk(cls, "Unlock", 0);
            if (m) {
                void* exc = nullptr;
                p_runtime_invoke(m, maid, nullptr, &exc);
            }
            unlocked = prop && *(uint8_t*)((char*)prop + 0x18) != 0;
            if (!unlocked && prop) set_bool_prop(prop, true);
        }
        any = true;
    }
    return any;
}

static bool max_work_slots() {
    refresh_instances(true);
    bool any = false;
    for (void* maid : g.maids) {
        void* st = get_runtime_data(maid, 0xF8);
        if (!st) continue;
        void* wp = get_runtime_data(maid, 0x38);
        if (!wp) continue;
        void* cfg = get_runtime_data(wp, 0x18);
        if (!cfg) continue;
        void* arr = get_runtime_data(cfg, 0x38);
        if (!arr) continue;
        int len = p_array_length ? p_array_length(arr) : *(int*)((char*)arr + 0x18);
        if (len <= 0) continue;
        int cur = *(int*)((char*)st + 0x88);
        if (cur < len) {
            *(int*)((char*)st + 0x88) = len;
        }
        void* act = get_runtime_data(st, 0x90);
        if (act) {
            void* acls = p_object_get_class(act);
            void* inv = find_method_walk(acls, "Invoke", 0);
            if (inv) { void* exc = nullptr; p_runtime_invoke(inv, act, nullptr, &exc); }
        }
        any = true;
    }
    return any;
}

static bool set_panel(bool on) {
    if (!g.panel) refresh_instances(true);
    if (!g.panel) return false;
    void* cls = p_object_get_class(g.panel);
    void* m = find_method_walk(cls, "SetVisible", 1);
    if (m) {
        int32_t v = on ? 1 : 0;
        void* args[1] = { &v };
        void* exc = nullptr;
        p_runtime_invoke(m, g.panel, args, &exc);
    }
    uint8_t cur = *(uint8_t*)((char*)g.panel + 0x30);
    if ((cur != 0) != on) *(uint8_t*)((char*)g.panel + 0x30) = on ? 1 : 0;
    return true;
}

static bool set_time_scale(float f) {
    if (!resolve()) return false;
    void* img = find_image("UnityEngine.CoreModule");
    if (!img) return false;
    void* cls = p_class_from_name(img, "UnityEngine", "Time");
    if (!cls) return false;
    void* m = find_method_walk(cls, "set_timeScale", 1);
    if (!m) return false;
    float v = f;
    void* args[1] = { &v };
    void* exc = nullptr;
    p_runtime_invoke(m, nullptr, args, &exc);
    return !exc;
}

static float bits_to_float(uint32_t b) { float f; memcpy(&f, &b, 4); return f; }

static void apply_speed(uint32_t flags, uint32_t mulBits, uint32_t jumpBits) {
    if (!g.fpm || !readable((uintptr_t)g.fpm + 0xE0, 4)) return;
    if (!g.origSaved) {
        g.origCrouch = *(float*)((char*)g.fpm + 0x88);
        g.origWalk   = *(float*)((char*)g.fpm + 0x8C);
        g.origRun    = *(float*)((char*)g.fpm + 0x90);
        g.origJump   = *(float*)((char*)g.fpm + 0xDC);
        g.origSaved = true;
    }
    if (flags & FLAG_SPEED) {
        float mul = bits_to_float(mulBits);
        float jmul = bits_to_float(jumpBits);
        if (!(mul > 0.1f && mul < 25.0f)) mul = 1.0f;
        if (!(jmul > 0.1f && jmul < 25.0f)) jmul = 1.0f;
        *(float*)((char*)g.fpm + 0x88) = g.origCrouch * mul;
        *(float*)((char*)g.fpm + 0x8C) = g.origWalk * mul;
        *(float*)((char*)g.fpm + 0x90) = g.origRun * mul;
        *(float*)((char*)g.fpm + 0xDC) = g.origJump * jmul;
        g.speedApplied = true;
    } else if (g.speedApplied) {
        *(float*)((char*)g.fpm + 0x88) = g.origCrouch;
        *(float*)((char*)g.fpm + 0x8C) = g.origWalk;
        *(float*)((char*)g.fpm + 0x90) = g.origRun;
        *(float*)((char*)g.fpm + 0xDC) = g.origJump;
        g.speedApplied = false;
    }
}

// continuous features
static void heavy_tick() {
    if (!resolve()) return;
    refresh_instances(false);
    uint32_t flags = shm ? shm->flags : 0;
    uint32_t f1 = shm ? (uint32_t)shm->f1 : 0;
    uint32_t f2 = shm ? (uint32_t)shm->f2 : 0;
    uint32_t f3 = shm ? (uint32_t)shm->f3 : 0;

    if ((flags & FLAG_FREEZE_MONEY) && g.balance) {
        int target = (int)(int32_t)f1;
        int cur = get_money_raw();
        if (cur != target && cur >= 0) set_money_raw(target);
    }

    if (flags & FLAG_INF_WILLPOWER) {
        for (void* maid : g.maids) {
            void* st = get_runtime_data(maid, 0xF8);
            if (!st) continue;
            void* mp = get_runtime_data(st, 0x30);
            if (!mp) continue;
            int cur = *(int*)((char*)mp + 0x18);
            int target = 100;
            void* mm = get_runtime_data(st, 0x40);
            if (mm) {
                int v = *(int*)((char*)mm + 0x18);
                if (v > 0 && v < 100000) target = v;
            }
            if (cur < target) set_int_prop(mp, target);
        }
    }

    apply_speed(flags, f2, f3);  // speed multiplier in f2, jump multiplier in f3 (f1 = freeze money raw)

    // feedback
    shm->curMoneyRaw = g.balance ? get_money_raw() : 0;
    int lv = -1, ex = -1;
    read_level(&lv, &ex);
    shm->curLevel = lv;
    shm->curExp = ex;
    int mx = 0, lm = 0;
    if (g.cafe) { call_int_method(g.cafe, "get_RequiredExp", &mx); call_int_method(g.cafe, "get_LevelMax", &lm); }
    shm->curMaxExp = mx;
    shm->curLevelMax = lm;
    shm->maidCount = (int32_t)g.maids.size();
    int un = 0;
    for (void* maid : g.maids) {
        void* st = get_runtime_data(maid, 0xF8);
        if (!st) continue;
        void* p = get_runtime_data(st, 0x20);
        if (p && *(uint8_t*)((char*)p + 0x18)) un++;
    }
    shm->unlockedCount = un;
    shm->gameState = g.fpm ? 2 : (g.balance ? 1 : 0);
    shm->tickCount++;
}

// ---------------------------------------------------------------- task queue
static std::mutex g_qmtx;
static std::vector<std::function<void()>> g_q;
static std::atomic<uint32_t> g_inTick{ 0 };
static uint64_t g_lastHeavy = 0;

static void post_task(std::function<void()> fn) {
    std::lock_guard<std::mutex> lk(g_qmtx);
    g_q.push_back(std::move(fn));
}

static void drain_queue() {
    for (int n = 0; n < 32; n++) {
        std::function<void()> f;
        {
            std::lock_guard<std::mutex> lk(g_qmtx);
            if (g_q.empty()) break;
            f = std::move(g_q.front());
            g_q.erase(g_q.begin());
        }
        f();
    }
}

static void main_tick() {
    if (g_inTick.exchange(1)) return;
    drain_queue();
    uint64_t now = GetTickCount64();
    if (now - g_lastHeavy >= 120) {
        g_lastHeavy = now;
        heavy_tick();
    }
    g_inTick = 0;
}

// ---------------------------------------------------------------- commands
static bool run_command(uint32_t id, int64_t a1, int64_t a2, int64_t a3) {
    (void)a3;
    if (!resolve()) return false;
    switch (id) {
    case CMD_SET_MONEY:
        if (!g.balance) refresh_instances(true);
        return set_money_raw((int)(int32_t)a1);
    case CMD_ADD_MONEY:
        if (!g.balance) refresh_instances(true);
        return add_money_raw((int)(int32_t)a1);
    case CMD_SET_LEVEL:
        if (!g.cafe) refresh_instances(true);
        return set_level((int)(int32_t)a1, (int)(int32_t)a2);
    case CMD_MAX_MAID_STATS:
        return max_maid_stats();
    case CMD_UNLOCK_MAIDS:
        return unlock_maids();
    case CMD_MAX_WORK_SLOTS:
        return max_work_slots();
    case CMD_SET_GAME_SPEED:
        return set_time_scale(bits_to_float((uint32_t)a1));
    case CMD_SET_PANEL:
        if (a1 == 2) { if (!g.panel) refresh_instances(true); if (!g.panel) return false; return set_panel(*(uint8_t*)((char*)g.panel + 0x30) == 0); }
        return set_panel(a1 != 0);
    case CMD_REFRESH:
        refresh_instances(true);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- worker
static void open_shm() {
    g_shmHandle = CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(TrainerShm), MCT_SHM_NAME);
    if (!g_shmHandle) return;
    shm = (TrainerShm*)MapViewOfFile(g_shmHandle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(TrainerShm));
    if (shm && shm->magic != MCT_MAGIC) {
        memset((void*)shm, 0, sizeof(TrainerShm));
        shm->magic = MCT_MAGIC;
        shm->version = 1;
    }
}

struct CmdCtx {
    std::atomic<uint32_t> done{ 0 };
    std::atomic<uint32_t> status{ CMD_ST_ERR };
    uint32_t id = 0;
    int64_t a1 = 0, a2 = 0, a3 = 0;
};

static DWORD WINAPI worker_thread(LPVOID) {
    open_shm();
    while (true) {
        if (shm) {
            shm->dllReady = 1;
            shm->pid = GetCurrentProcessId();
            uint32_t seq = shm->cmdSeq;
            if (seq != shm->cmdDone) {
                auto ctx = std::make_shared<CmdCtx>();
                ctx->id = shm->cmdId;
                ctx->a1 = shm->a1; ctx->a2 = shm->a2; ctx->a3 = shm->a3;
                std::shared_ptr<CmdCtx> p = ctx;
                post_task([p]() {
                    bool ok = false;
                    ok = run_command(p->id, p->a1, p->a2, p->a3);
                    p->status = ok ? CMD_ST_OK : CMD_ST_ERR;
                    p->done = 1;
                });
                uint64_t start = GetTickCount64();
                while (!ctx->done && GetTickCount64() - start < 3000) Sleep(2);
                shm->cmdStatus = ctx->done ? ctx->status.load() : CMD_ST_ERR;
                if (!ctx->done) {
                    snprintf((char*)shm->lastError, sizeof(shm->lastError), "%s", "command timeout (main thread hook not firing?)");
                }
                shm->cmdDone = seq;
            }
        }
        Sleep(8);
    }
    return 0;
}

// ---------------------------------------------------------------- hooks
typedef void (*t_ongui)(void*, void*);
static t_ongui orig_ongui = nullptr;
static void detour_ongui(void* self, void* method) {
    orig_ongui(self, method);   // run the real IMGUI first, keep GUI state intact
    if (shm) shm->onguiCalls++;
    main_tick();
}

typedef void (*t_upd)(void*, void*);
static t_upd orig_fpm_update = nullptr;
static void detour_fpm_update(void* self, void* method) {
    if (shm) shm->updateCalls++;
    main_tick();
    orig_fpm_update(self, method);
}

static void install_hooks() {
    MH_STATUS st = MH_Initialize();
    if (st != MH_OK && st != MH_ERROR_ALREADY_INITIALIZED) { if (shm) shm->hookStatus = 900 + (uint32_t)st; return; }
    uintptr_t base = (uintptr_t)g_game;
    if (!base) return;
    LPVOID t1 = (LPVOID)(base + 0x666510); // RuntimeCheatPanel.OnGUI
    if (MH_CreateHook(t1, (LPVOID)&detour_ongui, (LPVOID*)&orig_ongui) == MH_OK) {
        if (MH_EnableHook(t1) == MH_OK) { if (shm) shm->hookStatus |= 1; }
    }
    LPVOID t2 = (LPVOID)(base + 0x5BBDB0); // FirstPersonMovement.Update (fallback tick)
    if (MH_CreateHook(t2, (LPVOID)&detour_fpm_update, (LPVOID*)&orig_fpm_update) == MH_OK) {
        if (MH_EnableHook(t2) == MH_OK) { if (shm) shm->hookStatus |= 2; }
    }
}

static DWORD WINAPI init_thread(LPVOID) {
    for (int i = 0; i < 300 && !g_game; i++) {
        g_game = GetModuleHandleA("GameAssembly.dll");
        if (!g_game) Sleep(100);
    }
    if (g_game) install_hooks();
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hMod, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hMod);
        HANDLE h = CreateThread(nullptr, 0, worker_thread, nullptr, 0, nullptr);
        if (h) CloseHandle(h);
        h = CreateThread(nullptr, 0, init_thread, nullptr, 0, nullptr);
        if (h) CloseHandle(h);
    }
    return TRUE;
}
