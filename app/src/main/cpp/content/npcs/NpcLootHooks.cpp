#include "content/npcs/NpcLootHooks.h"
#include "core/Log.h"
#include "hook/Arm64Frame.h"
#include "hook/Arm32Frame.h"
#include "hook/HookManager.h"
#include "il2cpp/Resolver.h"
#include "il2cpp/Signature.h"
#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <vector>

extern "C" {
__attribute__((visibility("hidden"))) void* g_blNpcLootPreOriginal = nullptr;
__attribute__((visibility("hidden"))) void* g_blNpcLootKillOriginal = nullptr;
__attribute__((visibility("hidden"))) void* g_blNpcLootBossOriginal = nullptr;
__attribute__((visibility("hidden"))) void* g_blNpcLootHeartsOriginal = nullptr;
}

namespace {

using namespace bl;
std::atomic<runtime::NpcLootCallback> g_callback{nullptr};
std::mutex g_gate;
uint32_t g_installed = 0;
void* g_return = nullptr;
void* g_hearts = nullptr;
void* g_heartsLoop = nullptr;
thread_local std::vector<int32_t> t_hearts;

#if defined(__arm__)
using LootFn = void (*)(Il2CppObject*, const MethodInfo*);
LootFn originalLoot = nullptr;
struct Arm32NpcBossContext {
    void* skipPotion;
};
Arm32NpcBossContext g_arm32NpcBossContext{nullptr};
void* g_arm32NpcBossOriginal = nullptr;
void* g_arm32NpcHeartsOriginal = nullptr;
int g_arm32NpcBossStageId = -1;
int g_arm32NpcHeartsStageId = -1;
bool g_arm32NpcBossInstalled = false;
bool g_arm32NpcHeartsInstalled = false;
std::atomic<uint32_t> g_arm32LootEvents{0};

void loot(Il2CppObject* npc, const MethodInfo* method) {
    const auto flags = g_arm32LootEvents.load(std::memory_order_acquire);
    const auto callback = g_callback.load(std::memory_order_acquire);
    if (callback && (flags & 1u) && !callback(0, npc, nullptr)) return;
    originalLoot(npc, method);
    if (callback && (flags & 2u)) callback(1, npc, nullptr);
}

std::atomic<bool> lootStagesReady{false};

void* arm32LootStage(Arm32RegisterFrame* frame, void* context) {
    auto* original = static_cast<void**>(context);
    if (!lootStagesReady.load(std::memory_order_acquire)) return *original;
    const auto flags = g_arm32LootEvents.load(std::memory_order_acquire);
    auto callback = g_callback.load(std::memory_order_acquire);
    if (!callback) return *original;
    auto* npc = reinterpret_cast<Il2CppObject*>(frame->general[8]);
    if (original == &g_blNpcLootPreOriginal) {
        if ((flags & 1u) && !callback(0, npc, nullptr)) return g_return;
    } else if (flags & 2u) {
        callback(1, npc, nullptr);
    }
    return *original;
}

bool installLootStages(const MethodInfo* method) {
    auto* code = static_cast<uint8_t*>(il2cpp::methodPointer(method));
    constexpr size_t pre = 0x3a8, kill = 0x490, finish = 0x5fc;
    constexpr uint32_t before[] = {0xe5960000, 0xe5901074, 0xe3510000, 0x1a000001};
    constexpr uint32_t after[] = {0xe1a00008, 0xe1a0100a, 0xeb000b84, 0xe3a00000};
    constexpr uint32_t epilogue[] = {0xe28dd008, 0xecbd8b02, 0xe28dd004, 0xe8bd8ff0};
    if (!code || std::memcmp(code + pre, before, sizeof(before)) ||
        std::memcmp(code + kill, after, sizeof(after)) ||
        std::memcmp(code + finish, epilogue, sizeof(epilogue))) return false;
    auto install = [code](size_t offset, void** original) {
        int id = hook::registerArm32FrameStage(arm32LootStage, original);
        void* thunk = id < 0 ? nullptr : hook::arm32FrameThunk(id);
        return thunk && hook::install(code + offset, thunk, original);
    };
    g_return = code + finish;
    if (!install(pre, &g_blNpcLootPreOriginal) || !install(kill, &g_blNpcLootKillOriginal))
        return false;
    lootStagesReady.store(true, std::memory_order_release);
    return true;
}

void* arm32NpcBossLootStage(Arm32RegisterFrame* frame, void* opaque) {
    if ((g_arm32LootEvents.load(std::memory_order_acquire) & 4u) == 0) return g_arm32NpcBossOriginal;
    auto callback = g_callback.load(std::memory_order_acquire);
    if (!callback) return g_arm32NpcBossOriginal;

    auto* stack = reinterpret_cast<int32_t*>(frame->stackPointer);
    int32_t args[]{stack[0], stack[1], -1};
    const bool modified = callback(2,
        reinterpret_cast<Il2CppObject*>(frame->general[11]), args) != 0;
    t_hearts.push_back(modified ? args[2] : -1);
    if (!modified) return g_arm32NpcBossOriginal;

    stack[0] = args[0];
    stack[1] = args[1];
    if (args[0] <= 0 || args[1] <= 0) {
        return static_cast<Arm32NpcBossContext*>(opaque)->skipPotion;
    }
    return g_arm32NpcBossOriginal;
}

void* arm32NpcBossHeartsStage(Arm32RegisterFrame* frame, void*) {
    const int32_t hearts = t_hearts.empty() ? -1 : t_hearts.back();
    if (!t_hearts.empty()) t_hearts.pop_back();
    if (hearts >= 0) frame->general[4] = static_cast<uint32_t>(hearts);
    return g_arm32NpcHeartsOriginal;
}
#endif

bool stage(Il2CppClass* npc, const char* signature, size_t offset, std::array<uint32_t, 4> expected, void* replacement, void** original) {
    const MethodInfo* method = il2cpp::findMethodBySignature(npc, il2cpp::parseSignature(signature));
    auto* code = method ? static_cast<uint8_t*>(il2cpp::methodPointer(method)) : nullptr;
    if (!code || std::memcmp(code + offset, expected.data(), 16) != 0 || !hook::install(code + offset, replacement, original)) {
        BL_ERROR("NPC loot: cannot hook %s at +0x%zx", signature, offset);
        return false;
    }
    return true;
}

bool target(Il2CppClass* npc, const char* signature, size_t offset, std::array<uint32_t, 4> expected, void** address) {
    const MethodInfo* method = il2cpp::findMethodBySignature(npc, il2cpp::parseSignature(signature));
    auto* code = method ? static_cast<uint8_t*>(il2cpp::methodPointer(method)) : nullptr;
    if (!code || std::memcmp(code + offset, expected.data(), 16) != 0) return false;
    *address = code + offset;
    return true;
}

}

#if defined(__aarch64__)
extern "C" __attribute__((visibility("hidden"))) void blNpcLootPreStage(RegisterFrame* frame) {
    auto callback = g_callback.load(std::memory_order_acquire);
    void* npc = reinterpret_cast<void*>(frame->general[19]);
    frame->general[16] = reinterpret_cast<uintptr_t>(callback && !callback(0, npc, nullptr) ? g_return : g_blNpcLootPreOriginal);
}

extern "C" __attribute__((visibility("hidden"))) void blNpcLootKillStage(RegisterFrame* frame) {
    auto callback = g_callback.load(std::memory_order_acquire);
    if (callback) callback(1, reinterpret_cast<void*>(frame->general[19]), nullptr);
}

extern "C" __attribute__((visibility("hidden"))) void blNpcLootBossStage(RegisterFrame* frame) {
    auto callback = g_callback.load(std::memory_order_acquire);
    int32_t args[]{static_cast<int32_t>(frame->general[21]), static_cast<int32_t>(frame->general[20]), -1};
    const bool modified = callback && callback(2, reinterpret_cast<void*>(frame->general[19]), args);
    t_hearts.push_back(modified ? args[2] : -1);
    if (modified) {
        frame->general[21] = static_cast<uint32_t>(args[0]);
        frame->general[20] = static_cast<uint32_t>(args[1]);
    }
    frame->general[16] = reinterpret_cast<uintptr_t>(modified && (args[0] <= 0 || args[1] <= 0) ? g_hearts : g_blNpcLootBossOriginal);
}

extern "C" __attribute__((visibility("hidden"))) void blNpcLootHeartsStage(RegisterFrame* frame) {
    int32_t hearts = t_hearts.empty() ? -1 : t_hearts.back();
    if (!t_hearts.empty()) t_hearts.pop_back();
    if (hearts >= 0) frame->general[23] = static_cast<uint32_t>(hearts);
    frame->general[16] = reinterpret_cast<uintptr_t>(hearts >= 0 ? g_heartsLoop : g_blNpcLootHeartsOriginal);
}

__attribute__((naked)) void blNpcLootPreBridge() {
    __asm__ volatile(BL_ARM64_SAVE_FRAME "mov x0, sp\n" "bl blNpcLootPreStage\n" BL_ARM64_RESTORE_FRAME "br x16\n");
}

__attribute__((naked)) void blNpcLootKillBridge() {
    __asm__ volatile(BL_ARM64_SAVE_FRAME "mov x0, sp\n" "bl blNpcLootKillStage\n" BL_ARM64_RESTORE_FRAME
        "adrp x16, g_blNpcLootKillOriginal\n" "ldr x16, [x16, :lo12:g_blNpcLootKillOriginal]\n" "br x16\n");
}

__attribute__((naked)) void blNpcLootBossBridge() {
    __asm__ volatile(BL_ARM64_SAVE_FRAME "mov x0, sp\n" "bl blNpcLootBossStage\n" BL_ARM64_RESTORE_FRAME "br x16\n");
}

__attribute__((naked)) void blNpcLootHeartsBridge() {
    __asm__ volatile(BL_ARM64_SAVE_FRAME "mov x0, sp\n" "bl blNpcLootHeartsStage\n" BL_ARM64_RESTORE_FRAME "br x16\n");
}
#endif

namespace bl::runtime {

bool installNpcLootHooks(uint32_t flags, NpcLootCallback callback) {
    if (!callback || (flags & ~7u)) return false;
#if defined(__arm__)
    constexpr uint32_t arm32SupportedFlags = 7u;
    if (flags & ~arm32SupportedFlags) {
        BL_ERROR("NPC loot: requested hooks have no verified ARM32 stages (mask 0x%x)",
            flags & ~arm32SupportedFlags);
        return false;
    }
#endif
    std::lock_guard<std::mutex> lock(g_gate);
    auto* npc = il2cpp::findClass({"Terraria", "NPC", ""});
    const uint32_t missing = flags & ~g_installed;
    if (!npc) return false;
#if defined(__aarch64__)
    if ((missing & 1) && (!target(npc, "void NPCLoot()", 0x4a4, {0xa9457bf3, 0xa94453f5, 0xa9435bf7, 0xa94263f9}, &g_return) ||
        !stage(npc, "void NPCLoot()", 0x2f8, {0xf94002e0, 0xb940e008, 0x35000068, 0x97d10865}, reinterpret_cast<void*>(blNpcLootPreBridge), &g_blNpcLootPreOriginal))) return false;
    if ((missing & 2) && !stage(npc, "void NPCLoot()", 0x368, {0xaa1303e0, 0xaa1403e1, 0x94000861, 0xaa1f03e0},
        reinterpret_cast<void*>(blNpcLootKillBridge), &g_blNpcLootKillOriginal)) return false;
    if (missing & 4) {
        if (!target(npc, "void DoDeathEvents_DropBossPotionsAndHearts()", 0x1b0, {0x710006ff, 0x5400044b, 0x52aff018, 0x52b0001a}, &g_heartsLoop) ||
            !target(npc, "void DoDeathEvents_DropBossPotionsAndHearts()", 0x180, {0xf9400340, 0xb940e008, 0x35000068, 0x97d0f2fc}, &g_hearts) ||
            !stage(npc, "void DoDeathEvents_DropBossPotionsAndHearts()", 0x108, {0xaa1303e0, 0x97ffa92c, 0xf9400328, 0x2d42a269}, reinterpret_cast<void*>(blNpcLootBossBridge), &g_blNpcLootBossOriginal) ||
            !stage(npc, "void DoDeathEvents_DropBossPotionsAndHearts()", 0x180, {0xf9400340, 0xb940e008, 0x35000068, 0x97d0f2fc}, reinterpret_cast<void*>(blNpcLootHeartsBridge), &g_blNpcLootHeartsOriginal)) return false;
    }
#elif defined(__arm__)
    if ((missing & 3u) && !originalLoot && !lootStagesReady.load(std::memory_order_acquire)) {
        const MethodInfo* method = il2cpp::findMethodBySignature(
            npc, il2cpp::parseSignature("void NPCLoot()"));
        if (!method) return false;
        static const bool installed = installLootStages(method);
        if (!installed) {
            BL_WARN("NPC loot: using ARM32 method callbacks instead of internal loot stages");
            if (!hook::install(method, reinterpret_cast<void*>(loot), reinterpret_cast<void**>(&originalLoot)))
                return false;
        }
    }
    if (missing & 4) {
        const MethodInfo* method = il2cpp::findMethodBySignature(
            npc, il2cpp::parseSignature("void DoDeathEvents_DropBossPotionsAndHearts()"));
        auto* code = method ? static_cast<uint8_t*>(il2cpp::methodPointer(method)) : nullptr;
        constexpr std::array<uint32_t, 4> potionExpected{
            0xebebae58, 0xe59f439c, 0xe79f4004, 0xe5940000
        };
        constexpr std::array<uint32_t, 4> potionArgsExpected{
            0xe88d0410, 0xee111a10, 0xe58d9008, 0xe58d500c
        };
        constexpr std::array<uint32_t, 4> heartsExpected{
            0xe3540001, 0xba00003c, 0xe3a0a001, 0xea00001a
        };
        constexpr uint32_t heartsCountExpected = 0xe2804005;
        constexpr size_t stageOffset = 0x228;
        constexpr uint32_t stageExpected[] = {0xe58d5010, 0xe58d5014, 0xe58d5018, 0xe58d501c};
        constexpr size_t potionOffset = 0x244;
        constexpr size_t heartsOffset = 0x294;
        if (!code || std::memcmp(code + stageOffset, stageExpected, sizeof(stageExpected)) != 0 ||
            std::memcmp(code + potionOffset, potionExpected.data(),
                sizeof(potionExpected)) != 0 ||
            std::memcmp(code + potionOffset - 0x2c, potionArgsExpected.data(),
                sizeof(potionArgsExpected)) != 0 ||
            std::memcmp(code + heartsOffset - sizeof(heartsCountExpected),
                &heartsCountExpected, sizeof(heartsCountExpected)) != 0 ||
            std::memcmp(code + heartsOffset, heartsExpected.data(),
                sizeof(heartsExpected)) != 0) {
            BL_ERROR("NPC loot: unexpected ARM32 BossLoot control flow");
            return false;
        }

        g_arm32NpcBossContext.skipPotion = code + potionOffset + sizeof(uint32_t);
        if (!g_arm32NpcBossInstalled) {
            if (g_arm32NpcBossStageId < 0) {
                g_arm32NpcBossStageId = hook::registerArm32FrameStage(
                    arm32NpcBossLootStage, &g_arm32NpcBossContext);
            }
            void* thunk = g_arm32NpcBossStageId < 0
                ? nullptr : hook::arm32FrameThunk(g_arm32NpcBossStageId);
            if (!thunk ||
                !hook::install(code + stageOffset, thunk, &g_arm32NpcBossOriginal)) {
                BL_ERROR("NPC loot: cannot install the ARM32 BossLoot potion stage");
                return false;
            }
            g_arm32NpcBossInstalled = true;
        }
        if (!g_arm32NpcHeartsInstalled) {
            if (g_arm32NpcHeartsStageId < 0) {
                g_arm32NpcHeartsStageId = hook::registerArm32FrameStage(
                    arm32NpcBossHeartsStage, nullptr);
            }
            void* thunk = g_arm32NpcHeartsStageId < 0
                ? nullptr : hook::arm32FrameThunk(g_arm32NpcHeartsStageId);
            if (!thunk ||
                !hook::install(code + heartsOffset, thunk, &g_arm32NpcHeartsOriginal)) {
                BL_ERROR("NPC loot: cannot install the ARM32 BossLoot hearts stage");
                return false;
            }
            g_arm32NpcHeartsInstalled = true;
        }
        g_installed |= 4;
    }
#endif
    g_installed |= missing;
    g_callback.store(callback, std::memory_order_release);
#if defined(__arm__)
    g_arm32LootEvents.fetch_or(flags, std::memory_order_release);
#endif
    return true;
}

}
