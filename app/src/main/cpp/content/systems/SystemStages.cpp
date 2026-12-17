#include "content/systems/SystemStages.h"
#if defined(__aarch64__)
#include "core/Log.h"
#include "hook/HookManager.h"
#include "il2cpp/Resolver.h"
#include "il2cpp/Signature.h"

#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

extern "C" {
__attribute__((visibility("hidden"))) void* g_blSystemOriginal0 = nullptr;
__attribute__((visibility("hidden"))) void* g_blSystemOriginal1 = nullptr;
__attribute__((visibility("hidden"))) void* g_blSystemOriginal2 = nullptr;
__attribute__((visibility("hidden"))) void* g_blSystemOriginal3 = nullptr;
__attribute__((visibility("hidden"))) void* g_blSystemOriginal4 = nullptr;
__attribute__((visibility("hidden"))) void* g_blSystemOriginal5 = nullptr;
__attribute__((visibility("hidden"))) void* g_blSystemOriginal6 = nullptr;
__attribute__((visibility("hidden"))) void* g_blSystemOriginal7 = nullptr;
__attribute__((visibility("hidden"))) void* g_blSystemOriginal8 = nullptr;
}

namespace {

struct alignas(16) RegisterFrame {
    uint64_t general[31];
    uint64_t flags;
    alignas(16) uint8_t vectors[32][16];
};
static_assert(sizeof(RegisterFrame) == 768);

struct Stage {
    const char* name;
    const char* signature;
    size_t offset;
    uint32_t expected[4];
    void (*bridge)();
    void** original;
    std::atomic<bl::runtime::SystemStageFn> callback{};
};

extern Stage stages[bl::runtime::kSystemStageCount];
std::mutex g_mx;
alignas(8) double g_clockRate = 1.0;
std::atomic<bool> g_clockPublished{false};

}

extern "C" __attribute__((visibility("hidden"))) void blSystemStageDispatch(unsigned index, RegisterFrame* frame) {
    if (index >= bl::runtime::kSystemStageCount) return;
    Stage& stage = stages[index];
    const bool clock = index == bl::runtime::kStageClockAdvance;
    double value = 0;
    if (clock) std::memcpy(&value, frame->vectors[0], sizeof(value));
    const double before = value;
    if (clock && g_clockPublished.load(std::memory_order_acquire)) {
        __atomic_load(&g_clockRate, &value, __ATOMIC_RELAXED);
    } else if (bl::runtime::SystemStageFn fn = stage.callback.load(std::memory_order_acquire)) {
        fn(static_cast<int32_t>(index), clock ? &value : nullptr);
    }
    if (clock && value != before && std::isfinite(value) && value >= 0) std::memcpy(frame->vectors[0], &value, sizeof(value));
}

namespace {

#define BL_SYSTEM_SAVE_FRAME \
"sub sp, sp, #768\n" \
"stp x0, x1, [sp, #0]\n" \
"stp x2, x3, [sp, #16]\n" \
"stp x4, x5, [sp, #32]\n" \
"stp x6, x7, [sp, #48]\n" \
"stp x8, x9, [sp, #64]\n" \
"stp x10, x11, [sp, #80]\n" \
"stp x12, x13, [sp, #96]\n" \
"stp x14, x15, [sp, #112]\n" \
"stp x16, x17, [sp, #128]\n" \
"stp x18, x19, [sp, #144]\n" \
"stp x20, x21, [sp, #160]\n" \
"stp x22, x23, [sp, #176]\n" \
"stp x24, x25, [sp, #192]\n" \
"stp x26, x27, [sp, #208]\n" \
"stp x28, x29, [sp, #224]\n" \
"str x30, [sp, #240]\n" \
"mrs x9, nzcv\n" \
"str x9, [sp, #248]\n" \
"stp q0, q1, [sp, #256]\n" \
"stp q2, q3, [sp, #288]\n" \
"stp q4, q5, [sp, #320]\n" \
"stp q6, q7, [sp, #352]\n" \
"stp q8, q9, [sp, #384]\n" \
"stp q10, q11, [sp, #416]\n" \
"stp q12, q13, [sp, #448]\n" \
"stp q14, q15, [sp, #480]\n" \
"stp q16, q17, [sp, #512]\n" \
"stp q18, q19, [sp, #544]\n" \
"stp q20, q21, [sp, #576]\n" \
"stp q22, q23, [sp, #608]\n" \
"stp q24, q25, [sp, #640]\n" \
"stp q26, q27, [sp, #672]\n" \
"stp q28, q29, [sp, #704]\n" \
"stp q30, q31, [sp, #736]\n"

#define BL_SYSTEM_RESTORE_FRAME \
"ldp q0, q1, [sp, #256]\n" \
"ldp q2, q3, [sp, #288]\n" \
"ldp q4, q5, [sp, #320]\n" \
"ldp q6, q7, [sp, #352]\n" \
"ldp q8, q9, [sp, #384]\n" \
"ldp q10, q11, [sp, #416]\n" \
"ldp q12, q13, [sp, #448]\n" \
"ldp q14, q15, [sp, #480]\n" \
"ldp q16, q17, [sp, #512]\n" \
"ldp q18, q19, [sp, #544]\n" \
"ldp q20, q21, [sp, #576]\n" \
"ldp q22, q23, [sp, #608]\n" \
"ldp q24, q25, [sp, #640]\n" \
"ldp q26, q27, [sp, #672]\n" \
"ldp q28, q29, [sp, #704]\n" \
"ldp q30, q31, [sp, #736]\n" \
"ldr x9, [sp, #248]\n" \
"msr nzcv, x9\n" \
"ldp x0, x1, [sp, #0]\n" \
"ldp x2, x3, [sp, #16]\n" \
"ldp x4, x5, [sp, #32]\n" \
"ldp x6, x7, [sp, #48]\n" \
"ldp x8, x9, [sp, #64]\n" \
"ldp x10, x11, [sp, #80]\n" \
"ldp x12, x13, [sp, #96]\n" \
"ldp x14, x15, [sp, #112]\n" \
"ldp x16, x17, [sp, #128]\n" \
"ldp x18, x19, [sp, #144]\n" \
"ldp x20, x21, [sp, #160]\n" \
"ldp x22, x23, [sp, #176]\n" \
"ldp x24, x25, [sp, #192]\n" \
"ldp x26, x27, [sp, #208]\n" \
"ldp x28, x29, [sp, #224]\n" \
"ldr x30, [sp, #240]\n" \
"add sp, sp, #768\n"

#define BL_SYSTEM_BRIDGE(name, stage, target) \
__attribute__((naked)) void name() { \
    __asm__ volatile(BL_SYSTEM_SAVE_FRAME \
        "mov x1, sp\n" "mov w0, #" #stage "\n" "bl blSystemStageDispatch\n" \
        BL_SYSTEM_RESTORE_FRAME \
        "adrp x16, " #target "\n" "ldr x16, [x16, :lo12:" #target "]\n" "br x16\n"); \
}

BL_SYSTEM_BRIDGE(bridge0, 0, g_blSystemOriginal0)
BL_SYSTEM_BRIDGE(bridge1, 1, g_blSystemOriginal1)
BL_SYSTEM_BRIDGE(bridge2, 2, g_blSystemOriginal2)
BL_SYSTEM_BRIDGE(bridge3, 3, g_blSystemOriginal3)
BL_SYSTEM_BRIDGE(bridge4, 4, g_blSystemOriginal4)
BL_SYSTEM_BRIDGE(bridge5, 5, g_blSystemOriginal5)
BL_SYSTEM_BRIDGE(bridge6, 6, g_blSystemOriginal6)
BL_SYSTEM_BRIDGE(bridge7, 7, g_blSystemOriginal7)
BL_SYSTEM_BRIDGE(bridge8, 8, g_blSystemOriginal8)

#undef BL_SYSTEM_BRIDGE
#undef BL_SYSTEM_RESTORE_FRAME
#undef BL_SYSTEM_SAVE_FRAME

Stage stages[bl::runtime::kSystemStageCount] = {
    {"PlayersBegin", "void DoUpdateInWorld()", 0x1b8, {0xd00100bd, 0xd001011a, 0xf00100f9, 0xd000ffdc}, bridge0, &g_blSystemOriginal0},
    {"PlayersEnd", "void DoUpdateInWorld()", 0x57c, {0xd0010028, 0xf940b108, 0x2a1f03f5, 0xf9400108}, bridge1, &g_blSystemOriginal1},
    {"NPCsBegin", "void DoUpdateInWorld()", 0x884, {0xaa1f03e0, 0x3900811f, 0x94063b0a, 0xaa1f03e0}, bridge2, &g_blSystemOriginal2},
    {"NPCsEnd", "void DoUpdateInWorld()", 0xf40, {0xd0010028, 0xf940b108, 0x120002c9, 0xd00100f5}, bridge3, &g_blSystemOriginal3},
    {"GoresEnd", "void DoUpdateInWorld()", 0x114c, {0x2a1f03f5, 0xf94003a0, 0xb940e008, 0x35000068}, bridge4, &g_blSystemOriginal4},
    {"ItemsBegin", "void DoUpdateInWorld()", 0x1740, {0xd000feb7, 0xf000fed8, 0xd000ff99, 0x9001017c}, bridge5, &g_blSystemOriginal5},
    {"ItemsEnd", "void DoUpdateInWorld()", 0x1a14, {0x9000ffc8, 0xf9437908, 0xb0010037, 0xd00100b6}, bridge6, &g_blSystemOriginal6},
    {"Transform", "void DoDraw(GameTime gameTime)", 0x2468, {0x97fc20b9, 0x37000220, 0xf9400360, 0xb940e008}, bridge7, &g_blSystemOriginal7},
    {"ClockAdvance", "void UpdateTime()", 0xb8c, {0x1e602960, 0xfd024500, 0x97efb85d, 0xf94002e0}, bridge8, &g_blSystemOriginal8},
};

}

namespace bl::runtime {

bool installSystemStage(int32_t index, SystemStageFn fn) {
    if (index < 0 || index >= kSystemStageCount || !fn) return false;
    {
        std::lock_guard<std::mutex> lock(g_mx);
        Stage& stage = stages[index];
        if (!*stage.original) {
            auto* main = il2cpp::findClass({"Terraria", "Main", ""});
            const MethodInfo* method = main ? il2cpp::findMethodBySignature(main, il2cpp::parseSignature(stage.signature)) : nullptr;
            const auto* entry = method ? static_cast<const uint8_t*>(il2cpp::methodPointer(method)) : nullptr;
            if (!entry || std::memcmp(entry + stage.offset, stage.expected, sizeof(stage.expected)) != 0) {
                BL_ERROR("system stage %s: the native body does not match", stage.name);
                return false;
            }
            if (!hook::install(const_cast<uint8_t*>(entry + stage.offset), reinterpret_cast<void*>(stage.bridge), stage.original)) {
                BL_ERROR("system stage %s: the native hook was refused", stage.name);
                return false;
            }
        }
        stage.callback.store(fn, std::memory_order_release);
    }
    if (index == kStageClockAdvance && !g_clockPublished.load(std::memory_order_acquire)) {
        double probe = NAN;
        __atomic_store(&g_clockRate, &probe, __ATOMIC_RELAXED);
        fn(kStageClockRateSlot, &g_clockRate);
        double published = NAN;
        __atomic_load(&g_clockRate, &published, __ATOMIC_RELAXED);
        g_clockPublished.store(std::isfinite(published), std::memory_order_release);
    }
    return true;
}

}
#elif defined(__arm__)

#include "core/Log.h"
#include "hook/Arm32Frame.h"
#include "hook/HookManager.h"
#include "il2cpp/Resolver.h"
#include "il2cpp/Signature.h"

#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>

namespace {

constexpr size_t kClockAdvanceOffset = 0x4a8;
constexpr uint32_t kClockAdvanceExpected[] = {
    0xedc00be6, 0xe3a00000, 0xebe91a20, 0xe59f0fbc
};

struct Arm32SystemContext {
    int32_t index;
};

struct Arm32UpdateStage {
    size_t offset;
    uint32_t expected[4];
    Arm32SystemContext context;
    void* original = nullptr;
    int state = 0;
};

Arm32UpdateStage g_arm32UpdateStages[] = {
    {0x1b8, {0xe59b0000, 0xe590005c, 0xe59009b0, 0xe5c0918b}, {bl::runtime::kStagePlayersBegin}},
    {0x5d4, {0xe59f0ff8, 0xe3a06000, 0xe28d7014, 0xe79f0000}, {bl::runtime::kStagePlayersEnd}},
    {0xfec, {0xeb0dad5f, 0xe58d6030, 0xe59f7f88, 0xe79f7007}, {bl::runtime::kStageNpcsBegin}},
    {0x144c, {0xe59f0ffc, 0xe2061001, 0xe28da02c, 0xe79f0000}, {bl::runtime::kStageNpcsEnd}},
    {0x16c4, {0xe59fafb8, 0xe3a06000, 0xe79fa00a, 0xea000005}, {bl::runtime::kStageGoresEnd}},
    {0x1eb8, {0xe59f8de8, 0xe28d6024, 0xe79f8008, 0xe59f7de0}, {bl::runtime::kStageItemsBegin}},
    {0x2234, {0xe59f0fe4, 0xe3510000, 0xe79f0000, 0xe5900000}, {bl::runtime::kStageItemsEnd}},
    {0x2468, {0xebcabc12, 0xe5d80000, 0xe3500000, 0x1a000004}, {bl::runtime::kStageTransform}}
};

std::mutex g_arm32SystemMutex;
std::atomic<bl::runtime::SystemStageFn> g_arm32SystemCallback{nullptr};
std::atomic<bool> g_arm32ClockPublished{false};
alignas(8) double g_arm32ClockRate = 1.0;
void* g_arm32ClockOriginal = nullptr;
int g_arm32ClockStageId = -1;
int g_arm32ClockState = 0;

void* arm32UpdateStage(Arm32RegisterFrame*, void* opaque) {
    auto* context = static_cast<Arm32SystemContext*>(opaque);
    if (auto callback = g_arm32SystemCallback.load(std::memory_order_acquire)) {
        callback(context->index, nullptr);
    }
    return nullptr;
}

void* arm32ClockAdvanceStage(Arm32RegisterFrame* frame, void* context) {
    double value;
    std::memcpy(&value, frame->vectors[16], sizeof(value));
    const double before = value;

    if (g_arm32ClockPublished.load(std::memory_order_acquire)) {
        __atomic_load(&g_arm32ClockRate, &value, __ATOMIC_RELAXED);
    } else if (auto callback = g_arm32SystemCallback.load(std::memory_order_acquire)) {
        callback(bl::runtime::kStageClockAdvance, &value);
    }

    if (value != before && std::isfinite(value) && value >= 0.0) {
        std::memcpy(frame->vectors[16], &value, sizeof(value));
    }
    return *static_cast<void**>(context);
}

bool installArm32UpdateStage(int32_t index) {
    Arm32UpdateStage* stage = nullptr;
    for (Arm32UpdateStage& candidate : g_arm32UpdateStages) {
        if (candidate.context.index == index) {
            stage = &candidate;
            break;
        }
    }
    if (stage == nullptr) return false;
    if (stage->state != 0) return stage->state > 0;

    auto* main = bl::il2cpp::findClass({"Terraria", "Main", ""});
    const auto* method = main ? bl::il2cpp::findMethodBySignature(
        main, bl::il2cpp::parseSignature("void DoUpdateInWorld()")) : nullptr;
    auto* code = method ? static_cast<uint8_t*>(bl::il2cpp::methodPointer(method)) : nullptr;
    if (!code || std::memcmp(code + stage->offset, stage->expected,
        sizeof(stage->expected)) != 0) {
        BL_ERROR("system stage %d: unexpected ARM32 DoUpdateInWorld body", index);
        stage->state = -1;
        return false;
    }

    const int stageId = bl::hook::registerArm32FrameStage(arm32UpdateStage, &stage->context);
    void* thunk = stageId < 0 ? nullptr : bl::hook::arm32FrameThunk(stageId);
    if (!thunk || !bl::hook::install(code + stage->offset, thunk, &stage->original)) {
        BL_ERROR("system stage %d: cannot install the ARM32 hook", index);
        stage->state = -1;
        return false;
    }

    stage->state = 1;
    return true;
}

bool installArm32ClockAdvance() {
    if (g_arm32ClockState != 0) return g_arm32ClockState > 0;

    auto* main = bl::il2cpp::findClass({"Terraria", "Main", ""});
    const auto* method = main ? bl::il2cpp::findMethodBySignature(
        main, bl::il2cpp::parseSignature("void UpdateTime()")) : nullptr;
    auto* code = method ? static_cast<uint8_t*>(bl::il2cpp::methodPointer(method)) : nullptr;
    if (!code || std::memcmp(code + kClockAdvanceOffset, kClockAdvanceExpected,
        sizeof(kClockAdvanceExpected)) != 0) {
        BL_ERROR("system stage ClockAdvance: unexpected ARM32 UpdateTime body");
        g_arm32ClockState = -1;
        return false;
    }

    g_arm32ClockStageId = bl::hook::registerArm32FrameStage(
        arm32ClockAdvanceStage, &g_arm32ClockOriginal);
    void* thunk = g_arm32ClockStageId < 0
        ? nullptr : bl::hook::arm32FrameThunk(g_arm32ClockStageId);
    if (!thunk || !bl::hook::install(
        code + kClockAdvanceOffset, thunk, &g_arm32ClockOriginal)) {
        BL_ERROR("system stage ClockAdvance: cannot install the ARM32 hook");
        g_arm32ClockState = -1;
        return false;
    }

    g_arm32ClockState = 1;
    return true;
}

}

namespace bl::runtime {

bool installSystemStage(int32_t index, SystemStageFn callback) {
    if (!callback) return false;
    if (index != kStagePlayersBegin && index != kStagePlayersEnd &&
        index != kStageNpcsBegin && index != kStageNpcsEnd &&
        index != kStageGoresEnd && index != kStageItemsBegin &&
        index != kStageItemsEnd && index != kStageTransform &&
        index != kStageClockAdvance) {
        BL_ERROR("system stage %d is not yet ported to ARM32", index);
        return false;
    }

    std::lock_guard<std::mutex> lock(g_arm32SystemMutex);
    const bool installed = index == kStageClockAdvance
        ? installArm32ClockAdvance() : installArm32UpdateStage(index);
    if (!installed) return false;
    g_arm32SystemCallback.store(callback, std::memory_order_release);

    if (index == kStageClockAdvance &&
        !g_arm32ClockPublished.load(std::memory_order_acquire)) {
        double probe = NAN;
        __atomic_store(&g_arm32ClockRate, &probe, __ATOMIC_RELAXED);
        callback(kStageClockRateSlot, &g_arm32ClockRate);
        double published = NAN;
        __atomic_load(&g_arm32ClockRate, &published, __ATOMIC_RELAXED);
        g_arm32ClockPublished.store(std::isfinite(published), std::memory_order_release);
    }
    return true;
}

}
#else
namespace bl::runtime {
bool installSystemStage(int32_t, SystemStageFn) { return false; }
}
#endif
