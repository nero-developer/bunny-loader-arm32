#include "Arm32Frame.h"

#if defined(__arm__)

#include "core/Log.h"

#include <array>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <asm/hwcap.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/auxv.h>

namespace {

constexpr std::uint32_t kArm32FrameStageCapacity = 256;

struct Arm32FrameStageBinding {
    std::atomic<bl::hook::Arm32FrameStage> stage{nullptr};
    std::atomic<void*> context{nullptr};
};

std::array<Arm32FrameStageBinding, kArm32FrameStageCapacity> g_arm32FrameStages;
std::atomic<std::uint32_t> g_nextArm32FrameStage{0};

extern "C" std::uint8_t bl_arm32_frame_thunks[];
extern "C" std::uint8_t bl_arm32_frame_thunks_d16[];
extern "C" void bl_arm32_probe_vfpd32();

thread_local sigjmp_buf* t_vfpProbeEnv = nullptr;
struct sigaction g_previousSigill{};

void arm32VfpProbeSignal(int signal, siginfo_t* info, void* context) {
    if (signal == SIGILL && t_vfpProbeEnv != nullptr) {
        siglongjmp(*t_vfpProbeEnv, 1);
    }

    if (g_previousSigill.sa_handler == SIG_IGN) return;
    if (g_previousSigill.sa_handler == SIG_DFL) {
        sigaction(signal, &g_previousSigill, nullptr);
        raise(signal);
        return;
    }
    if ((g_previousSigill.sa_flags & SA_SIGINFO) != 0) {
        g_previousSigill.sa_sigaction(signal, info, context);
    } else {
        g_previousSigill.sa_handler(signal);
    }
}

bool probeArm32VfpD32() {
    if ((getauxval(AT_HWCAP) & HWCAP_VFPD32) != 0) return true;

    struct sigaction previous{};
    if (sigaction(SIGILL, nullptr, &previous) != 0) {
        BL_ERROR("ARM32 VFP feature probe could not read SIGILL handler (errno %d)", errno);
        return false;
    }

    struct sigaction probe{};
    probe.sa_sigaction = arm32VfpProbeSignal;
    probe.sa_flags = SA_SIGINFO;
    sigemptyset(&probe.sa_mask);
    g_previousSigill = previous;
    if (sigaction(SIGILL, &probe, nullptr) != 0) {
        BL_ERROR("ARM32 VFP feature probe could not install SIGILL handler (errno %d)", errno);
        return false;
    }

    sigjmp_buf env;
    t_vfpProbeEnv = &env;
    const bool supported = sigsetjmp(env, 1) == 0;
    if (supported) bl_arm32_probe_vfpd32();
    t_vfpProbeEnv = nullptr;
    if (sigaction(SIGILL, &previous, nullptr) != 0) {
        BL_ERROR("ARM32 VFP feature probe could not restore SIGILL handler (errno %d)", errno);
    }
    return supported;
}

bool arm32VfpD32Available() {
    static const bool available = probeArm32VfpD32();
    return available;
}

}

namespace bl::hook {

int registerArm32FrameStage(Arm32FrameStage stage, void* context) {
    if (stage == nullptr) {
        BL_ERROR("ARM32 frame stage registration rejected a null callback");
        return -1;
    }

    const std::uint32_t id = g_nextArm32FrameStage.fetch_add(1, std::memory_order_relaxed);
    if (id >= kArm32FrameStageCapacity) {
        BL_ERROR("ARM32 frame stage table is full");
        return -1;
    }

    g_arm32FrameStages[id].context.store(context, std::memory_order_relaxed);
    g_arm32FrameStages[id].stage.store(stage, std::memory_order_release);
    return static_cast<int>(id);
}

void* arm32FrameThunk(int id) {
    if (id < 0 || static_cast<std::uint32_t>(id) >= kArm32FrameStageCapacity) {
        BL_ERROR("ARM32 frame thunk requested for invalid stage %d", id);
        return nullptr;
    }

    auto* thunks = arm32VfpD32Available()
        ? bl_arm32_frame_thunks : bl_arm32_frame_thunks_d16;
    return thunks + static_cast<std::uint32_t>(id) * 16;
}

bool arm32FrameHasVfpD32() {
    return arm32VfpD32Available();
}

}

extern "C" void* blArm32FrameDispatch(Arm32RegisterFrame* frame, std::uint32_t id) {
    if (id >= kArm32FrameStageCapacity) {
        BL_ERROR("ARM32 frame bridge received invalid stage %u", id);
        return nullptr;
    }

    const auto stage = g_arm32FrameStages[id].stage.load(std::memory_order_acquire);
    if (stage == nullptr) {
        BL_ERROR("ARM32 frame bridge reached unregistered stage %u", id);
        return nullptr;
    }

    frame->target = nullptr;
    void* target = stage(
        frame,
        g_arm32FrameStages[id].context.load(std::memory_order_relaxed));
    target = target == nullptr ? frame->target : target;
    if (target == nullptr) {
        BL_ERROR("ARM32 frame stage %u did not provide a continuation", id);
    }
    return target;
}

#endif
