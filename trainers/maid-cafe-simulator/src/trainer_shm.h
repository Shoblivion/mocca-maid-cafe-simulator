#pragma once
#include <cstdint>

// Shared memory contract between the MOCCA panel (Mocca.exe) and the in-process
// bridge (Mocca.dll). Keep both sides compiled from this same header.
#define MCT_SHM_NAME "MoccaTrainer_V1"
#define MCT_MAGIC    0x314D4354u

enum {
    CMD_NONE = 0,
    CMD_SET_MONEY = 1,
    CMD_ADD_MONEY = 2,
    CMD_SET_LEVEL = 3,
    CMD_MAX_MAID_STATS = 4,
    CMD_UNLOCK_MAIDS = 5,
    CMD_MAX_WORK_SLOTS = 6,
    CMD_SET_GAME_SPEED = 7,
    CMD_SET_PANEL = 9,
    CMD_REFRESH = 10,
};

enum {
    FLAG_FREEZE_MONEY = 1u << 0,
    FLAG_INF_WILLPOWER = 1u << 1,
    FLAG_SPEED = 1u << 2,
};

enum {
    CMD_ST_PENDING = 3,
    CMD_ST_OK = 1,
    CMD_ST_ERR = 2,
};

#pragma pack(push, 8)
struct TrainerShm {
    uint32_t magic;
    uint32_t version;
    volatile uint32_t dllReady;
    volatile uint32_t pid;
    volatile uint32_t gameState;
    volatile uint32_t cmdSeq;
    volatile uint32_t cmdDone;
    volatile uint32_t cmdId;
    volatile uint32_t cmdStatus;
    volatile int64_t a1, a2, a3;
    volatile uint32_t flags;
    volatile int64_t f1, f2, f3;
    volatile uint32_t tickCount;
    volatile uint32_t hookStatus;
    volatile uint32_t onguiCalls;
    volatile uint32_t updateCalls;
    volatile int32_t curMoneyRaw;
    volatile int32_t curLevel;
    volatile int32_t curExp;
    volatile int32_t curMaxExp;
    volatile int32_t curLevelMax;
    volatile int32_t maidCount;
    volatile int32_t unlockedCount;
    char status[160];
    char lastError[96];
};
#pragma pack(pop)
