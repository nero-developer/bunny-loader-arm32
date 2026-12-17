#pragma once

#include <cstddef>
#include <cstdint>

#if defined(__arm__)

struct alignas(8) Arm32RegisterFrame {
    uint32_t general[13];
    uint32_t link;
    uint8_t vectors[32][8];
    uint32_t flags;
    uintptr_t stackPointer;
    void* target;
    uint32_t reserved;
};

static_assert(offsetof(Arm32RegisterFrame, vectors) == 56);
static_assert(offsetof(Arm32RegisterFrame, flags) == 312);
static_assert(offsetof(Arm32RegisterFrame, stackPointer) == 316);
static_assert(offsetof(Arm32RegisterFrame, target) == 320);
static_assert(sizeof(Arm32RegisterFrame) == 328);

namespace bl::hook {

using Arm32FrameStage = void* (*)(Arm32RegisterFrame*, void*);

int registerArm32FrameStage(Arm32FrameStage stage, void* context);
void* arm32FrameThunk(int id);
bool arm32FrameHasVfpD32();

}
#endif
