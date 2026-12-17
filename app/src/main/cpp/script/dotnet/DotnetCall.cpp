#include "script/dotnet/DotnetCall.h"
#include "il2cpp/GuardedCall.h"

#include <cstring>
#include <string>
#include <utility>

namespace bl::dotnet {

namespace {

#define BL_CS_PARAMS                                                      \
    intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, \
    intptr_t, double, double, double, double, double, double, double,    \
    double, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t,  \
    intptr_t, intptr_t

struct S16 { uint64_t a, b; };
struct H1F { float a; };
struct H2F { float a, b; };
struct H3F { float a, b, c; };
struct H4F { float a, b, c, d; };
struct H1D { double a; };
struct H2D { double a, b; };
struct H3D { double a, b, c; };
struct H4D { double a, b, c, d; };
struct Big { uint8_t b[kMaxIndirectReturn]; };

struct Pending {
    void* fn;
    CallFrame* frame;
};

#if defined(__arm__)
template<size_t> using ArmWord = uint32_t;

template<class Result, size_t... I>
Result callArm(void* fn, const uint32_t* words, std::index_sequence<I...>) {
    return reinterpret_cast<Result (*)(ArmWord<I>...)>(fn)(words[I]...);
}

void runArm(const Pending& call) {
    CallFrame& frame = *call.frame;
    uint32_t words[32];
    static_assert(sizeof(words) == sizeof(frame.x));
    std::memcpy(words, frame.x, sizeof(words));
    constexpr auto indices = std::make_index_sequence<32>{};
    switch (static_cast<RetKind>(frame.ret)) {
        case RetKind::ArmVoid:
        case RetKind::ArmIndirect:
            callArm<void>(call.fn, words, indices);
            break;
        case RetKind::ArmWord:
            frame.out[0] = callArm<uint32_t>(call.fn, words, indices);
            break;
        case RetKind::ArmLong:
            frame.out[0] = callArm<uint64_t>(call.fn, words, indices);
            break;
        case RetKind::ArmFloat: {
            float value = callArm<float>(call.fn, words, indices);
            std::memcpy(frame.out, &value, sizeof(value));
            break;
        }
        case RetKind::ArmDouble: {
            double value = callArm<double>(call.fn, words, indices);
            std::memcpy(frame.out, &value, sizeof(value));
            break;
        }
        default: break;
    }
}
#endif

void run(void* p) {
    const Pending& c = *static_cast<const Pending*>(p);
    CallFrame& f = *c.frame;
#if defined(__arm__)
    if (f.ret >= static_cast<int32_t>(RetKind::ArmVoid)) {
        runArm(c);
        return;
    }
#endif
    const int64_t* x = f.x;
    double d[8];
    std::memcpy(d, f.d, sizeof(d));

#define BL_CS_ARGS x[0], x[1], x[2], x[3], x[4], x[5], x[6], x[7], \
                   d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], \
                   x[8], x[9], x[10], x[11], x[12], x[13], x[14], x[15]
#define BL_CS_CALL(T)                                                      \
    do {                                                                   \
        T r = reinterpret_cast<T (*)(BL_CS_PARAMS)>(c.fn)(BL_CS_ARGS);     \
        std::memcpy(f.out, &r, sizeof(r));                                 \
    } while (0)

    switch (static_cast<RetKind>(f.ret)) {
        case RetKind::Int:
            f.out[0] = reinterpret_cast<uintptr_t (*)(BL_CS_PARAMS)>(c.fn)(BL_CS_ARGS);
            break;
        case RetKind::F32: BL_CS_CALL(float); break;
        case RetKind::F64: BL_CS_CALL(double); break;
        case RetKind::S16: BL_CS_CALL(S16); break;
        case RetKind::H1F: BL_CS_CALL(H1F); break;
        case RetKind::H2F: BL_CS_CALL(H2F); break;
        case RetKind::H3F: BL_CS_CALL(H3F); break;
        case RetKind::H4F: BL_CS_CALL(H4F); break;
        case RetKind::H1D: BL_CS_CALL(H1D); break;
        case RetKind::H2D: BL_CS_CALL(H2D); break;
        case RetKind::H3D: BL_CS_CALL(H3D); break;
        case RetKind::H4D: BL_CS_CALL(H4D); break;
        case RetKind::Indirect: {
            Big r = reinterpret_cast<Big (*)(BL_CS_PARAMS)>(c.fn)(BL_CS_ARGS);
            std::memcpy(f.indirect, &r, static_cast<size_t>(f.retSize));
            break;
        }
        default: break;
    }
#undef BL_CS_CALL
#undef BL_CS_ARGS
}

thread_local std::string t_lastError;

}

int32_t callGame(void* fn, CallFrame* frame) {
    if (!fn || !frame) return 0;
    if (frame->ret >= static_cast<int32_t>(RetKind::ArmVoid)) {
#if defined(__arm__)
        if (frame->ret > static_cast<int32_t>(RetKind::ArmIndirect)) return 0;
        if (static_cast<RetKind>(frame->ret) == RetKind::ArmIndirect &&
            (!frame->indirect || frame->retSize <= 4 || frame->retSize > kMaxIndirectReturn)) {
            t_lastError = "invalid ARM32 indirect return";
            return 0;
        }
#else
        return 0;
#endif
    }
    if (static_cast<RetKind>(frame->ret) == RetKind::Indirect &&
        (frame->retSize <= 0 || frame->retSize > kMaxIndirectReturn || !frame->indirect)) {
        t_lastError = "invalid indirect return";
        return 0;
    }
    Pending p{fn, frame};
    il2cpp::Caught caught;
    if (il2cpp::guardedCall(run, &p, &caught)) return 1;
    t_lastError = il2cpp::describeCaught(caught);
    return 0;
}

const char* lastCallError() { return t_lastError.c_str(); }

}
