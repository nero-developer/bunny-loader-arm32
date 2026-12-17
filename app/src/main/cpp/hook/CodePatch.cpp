#include "hook/CodePatch.h"
#include "core/Log.h"
#include "il2cpp/Api.h"

#include <dlfcn.h>
#include <sys/mman.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>

namespace bl::runtime {

namespace {

constexpr uintptr_t kMaxMethodBytes = 512 * 1024;

std::atomic<int> g_writeFailures{0};
std::atomic<int> g_lastWriteErrno{0};

void* methodPointerOf(const MethodInfo* m) {
    return *reinterpret_cast<void* const*>(m);
}

uintptr_t methodEnd(const MethodInfo* m, uintptr_t start) {
    auto& a = il2cpp::api();
    uintptr_t end = start + kMaxMethodBytes;
    Il2CppClass* cls = a.method_get_class ? a.method_get_class(m) : nullptr;
    if (!cls || !a.class_get_methods) return end;
    void* it = nullptr;
    while (const MethodInfo* other = a.class_get_methods(cls, &it)) {
        const auto p = reinterpret_cast<uintptr_t>(methodPointerOf(other));
        if (p > start && p < end) end = p;
    }
    return end;
}

#if defined(__arm__) && !defined(__aarch64__)

uint32_t ror32(uint32_t value, unsigned shift) {
    shift &= 31;
    return shift ? (value >> shift) | (value << (32 - shift)) : value;
}

bool decodeArmImmediate(uint32_t insn, uint32_t& value) {
    if ((insn & 0x0E000000u) != 0x02000000u) return false;
    value = ror32(insn & 0xFFu, ((insn >> 8) & 0xFu) * 2);
    return true;
}

bool encodeArmImmediate(uint32_t value, uint32_t& field) {
    for (unsigned rotate = 0; rotate < 16; ++rotate) {
        const uint32_t candidate = (value << (rotate * 2)) | (value >> ((32 - rotate * 2) & 31));
        if (candidate <= 0xFF && ror32(candidate, rotate * 2) == value) {
            field = (rotate << 8) | candidate;
            return true;
        }
    }
    return false;
}

bool decodeArmMoveImmediate(uint32_t insn, uint32_t& value) {
    if ((insn & 0x0FEF0000u) == 0x03A00000u) return decodeArmImmediate(insn, value);
    if ((insn & 0x0FF00000u) == 0x03000000u) {
        value = (((insn >> 4) & 0xF000u) | (insn & 0xFFFu));
        return true;
    }
    return false;
}

bool updateArmMoveImmediate(uint32_t insn, uint32_t value, uint32_t& replacement) {
    if ((insn & 0x0FEF0000u) == 0x03A00000u) {
        uint32_t field;
        if (!encodeArmImmediate(value, field)) return false;
        replacement = (insn & ~0xFFFu) | field;
        return true;
    }
    if ((insn & 0x0FF00000u) == 0x03000000u && value <= 0xFFFFu) {
        replacement = (insn & ~0x000F0FFFu) | ((value & 0xF000u) << 4) | (value & 0xFFFu);
        return true;
    }
    return false;
}

bool isArmRegisterCompare(uint32_t insn) {
    return (insn & 0x0FF0F010u) == 0x01500000u;
}

uint32_t branchCondition(uint32_t insn) {
    return insn >> 28;
}

bool isLimitCondition(uint32_t cond, bool belowToo) {
    if (cond == 0x8 || cond == 0x9 || cond == 0xC || cond == 0xD) return true;
    return belowToo && (cond == 0x2 || cond == 0x3 || cond == 0xA || cond == 0xB);
}

bool isArmBranch(uint32_t insn) {
    return (insn & 0x0F000000u) == 0x0A000000u;
}

bool keepsFlags(uint32_t insn);

bool branchAfter(const uint32_t* p, uintptr_t end, bool belowToo, int loopMode = 0) {
    for (int k = 1; k <= 4 && reinterpret_cast<uintptr_t>(p + k) < end; ++k) {
        const uint32_t insn = p[k];
        if (isArmBranch(insn)) {
            const uint32_t cond = branchCondition(insn);
            if (loopMode == 1) return cond == 0x0;
            if (loopMode == 2) return cond == 0x1 || cond == 0xB || cond == 0x3;
            return isLimitCondition(cond, belowToo);
        }
        if (!keepsFlags(insn)) return false;
    }
    return false;
}

#endif

bool isCompareImmediate(uint32_t insn, uint32_t imm, bool shifted = false) {
#if defined(__arm__) && !defined(__aarch64__)
    if ((insn & 0x0FF0F000u) != 0x03500000u) return false;
    uint32_t value;
    if (!decodeArmImmediate(insn, value)) return false;
    return value == (shifted ? imm << 12 : imm);
#else
    const uint32_t op = shifted ? 0x7140001Fu : 0x7100001Fu;
    return (insn & 0xFFC0001Fu) == op && ((insn >> 10) & 0xFFFu) == imm;
#endif
}

bool isLimitBranch(uint32_t insn, bool belowToo) {
#if defined(__arm__) && !defined(__aarch64__)
    return isArmBranch(insn) && isLimitCondition(branchCondition(insn), belowToo);
#else
    if ((insn & 0xFF000010u) != 0x54000000u) return false;
    const uint32_t cond = insn & 0xFu;
    if (cond == 0x8 || cond == 0x9 || cond == 0xC || cond == 0xD) return true;
    return belowToo && (cond == 0x2 || cond == 0x3 || cond == 0xA || cond == 0xB);
#endif
}

bool keepsFlags(uint32_t insn) {
#if defined(__arm__) && !defined(__aarch64__)
    const uint32_t group = (insn >> 25) & 7u;
    if (group <= 1) {
        const uint32_t opcode = (insn >> 21) & 0xFu;
        if (opcode >= 8 && opcode <= 11) return false;
        return (insn & (1u << 20)) == 0;
    }
    return true;
#else
    if ((insn & 0x0A000000u) == 0x08000000u) return true;
    if ((insn & 0x1F800000u) == 0x13000000u) return true;
    return (insn & 0x7F2003E0u) == 0x2A0003E0u;
#endif
}

bool limitBranchAfter(const uint32_t* p, uintptr_t end, bool belowToo) {
    for (int k = 1; k <= 4 && reinterpret_cast<uintptr_t>(p + k) < end; ++k) {
        if (isLimitBranch(p[k], belowToo)) return true;
        if (!keepsFlags(p[k])) return false;
    }
    return false;
}

bool writeInstruction(uint32_t* at, uint32_t insn) {
    const long pageSize = sysconf(_SC_PAGESIZE);
    auto page = reinterpret_cast<uintptr_t>(at) & ~static_cast<uintptr_t>(pageSize - 1);
    if (mprotect(reinterpret_cast<void*>(page), static_cast<size_t>(pageSize),
                 PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        g_lastWriteErrno.store(errno);
        g_writeFailures.fetch_add(1);
        return false;
    }
    *at = insn;
    mprotect(reinterpret_cast<void*>(page), static_cast<size_t>(pageSize), PROT_READ | PROT_EXEC);
    __builtin___clear_cache(reinterpret_cast<char*>(at), reinterpret_cast<char*>(at + 1));
    return true;
}

#if defined(__arm__) && !defined(__aarch64__)

int patchArmRegisterLimit(const MethodInfo* m, uint32_t oldLimit, uint32_t newLimit,
                          bool belowToo, int loopMode) {
    if (newLimit > 0xFFFF || oldLimit > 0xFFFF) return 0;
    const auto start = reinterpret_cast<uintptr_t>(methodPointerOf(m));
    const uintptr_t end = methodEnd(m, start);
    int patched = 0;
    for (auto* move = reinterpret_cast<uint32_t*>(start); reinterpret_cast<uintptr_t>(move + 1) < end; ++move) {
        uint32_t value;
        if (!decodeArmMoveImmediate(*move, value) || value != oldLimit) continue;
        const uint32_t reg = (*move >> 12) & 0xFu;
        uint32_t replacement;
        if (!updateArmMoveImmediate(*move, newLimit, replacement)) continue;
        for (int k = 1; k <= 3 && reinterpret_cast<uintptr_t>(move + k) < end; ++k) {
            const uint32_t compare = move[k];
            if (!isArmRegisterCompare(compare) || (compare & 0xFu) != reg ||
                !branchAfter(move + k, end, belowToo, loopMode)) continue;
            if (writeInstruction(move, replacement)) ++patched;
            break;
        }
    }
    return patched;
}

#endif

}

int patchCompareLimit(const MethodInfo* m, uint32_t oldLimit, uint32_t newLimit, bool belowToo,
                      bool shifted) {
    if (!m || newLimit > 0xFFF || oldLimit > 0xFFF) return 0;
    const auto start = reinterpret_cast<uintptr_t>(methodPointerOf(m));
    if (!start) return 0;
    const uintptr_t end = methodEnd(m, start);
    int patched = 0;
    for (auto* p = reinterpret_cast<uint32_t*>(start); reinterpret_cast<uintptr_t>(p + 1) < end; ++p) {
        if (!isCompareImmediate(*p, oldLimit, shifted) || !limitBranchAfter(p, end, belowToo)) continue;
#if defined(__arm__) && !defined(__aarch64__)
        uint32_t field;
        if (!encodeArmImmediate(shifted ? newLimit << 12 : newLimit, field)) continue;
        const uint32_t insn = (*p & ~0xFFFu) | field;
#else
        const uint32_t insn = (*p & ~(0xFFFu << 10)) | (newLimit << 10);
#endif
        if (writeInstruction(p, insn)) ++patched;
    }
#if defined(__arm__) && !defined(__aarch64__)
    if (patched == 0) patched = patchArmRegisterLimit(m, oldLimit, newLimit, belowToo, 0);
#endif
    return patched;
}

std::string describeMethodCode(const MethodInfo* m) {
    if (!m) return "method not found by name";
    const auto start = reinterpret_cast<uintptr_t>(methodPointerOf(m));
    if (!start) return "method without code (null methodPointer)";
    const uintptr_t end = methodEnd(m, start);
    char where[160];
    Dl_info info{};
    if (dladdr(reinterpret_cast<void*>(start), &info) && info.dli_fbase) {
        const char* lib = info.dli_fname ? std::strrchr(info.dli_fname, '/') : nullptr;
        std::snprintf(where, sizeof(where), "%s+0x%lx", lib ? lib + 1 : "?",
                      static_cast<unsigned long>(start - reinterpret_cast<uintptr_t>(info.dli_fbase)));
    } else {
        std::snprintf(where, sizeof(where), "0x%lx", static_cast<unsigned long>(start));
    }
    const auto* p = reinterpret_cast<const uint32_t*>(start);
    char out[320];
    std::snprintf(out, sizeof(out), "method at %s, %lu bytes, entry %08x %08x %08x %08x", where,
                  static_cast<unsigned long>(end - start), p[0], p[1], p[2], p[3]);
    return out;
}

std::string describeCompareMiss(const MethodInfo* m, uint32_t oldLimit, uint32_t newLimit, bool belowToo,
                                bool shifted) {
    if (!m) return "method not found by name";
    if (newLimit > 0xFFF || oldLimit > 0xFFF) return "limit does not fit the 12-bit cmp immediate";
    const auto start = reinterpret_cast<uintptr_t>(methodPointerOf(m));
    if (!start) return describeMethodCode(m);
    const uintptr_t end = methodEnd(m, start);
    int old = 0, oldOtherBranch = 0, already = 0;
    uint32_t otherInsn = 0;
    for (auto* p = reinterpret_cast<const uint32_t*>(start); reinterpret_cast<uintptr_t>(p + 1) < end; ++p) {
        if (isCompareImmediate(*p, oldLimit, shifted)) {
            if (limitBranchAfter(p, end, belowToo)) ++old;
            else if (!oldOtherBranch++) otherInsn = p[1];
        } else if (isCompareImmediate(*p, newLimit, shifted) && limitBranchAfter(p, end, belowToo)) {
            ++already;
        }
    }
    char why[200];
    if (old > 0) {
        const int err = g_lastWriteErrno.load();
        std::snprintf(why, sizeof(why), "cmp #%u is there (%d time(s)), but the write was refused "
                      "(%d mprotect failure(s), the last: %s)", oldLimit, old, g_writeFailures.load(),
                      err ? std::strerror(err) : "?");
    } else if (already > 0) {
        std::snprintf(why, sizeof(why), "already #%u (%d time(s)): swapped before, repeated installation?",
                      newLimit, already);
    } else if (oldOtherBranch > 0) {
        std::snprintf(why, sizeof(why), "cmp #%u exists (%d time(s)), but no ordered branch right "
                      "after it (next instruction: %08x)", oldLimit, oldOtherBranch, otherInsn);
    } else {
        std::snprintf(why, sizeof(why), "no cmp #%u in the method", oldLimit);
    }
    return std::string(why) + "; " + describeMethodCode(m);
}

int patchLoopEnd(const MethodInfo* m, uint32_t oldEnd, uint32_t newEnd, bool exitOnEqual) {
    if (!m || newEnd > 0xFFF || oldEnd > 0xFFF) return 0;
    const auto start = reinterpret_cast<uintptr_t>(methodPointerOf(m));
    if (!start) return 0;
    const uintptr_t end = methodEnd(m, start);
    int patched = 0;
    for (auto* p = reinterpret_cast<uint32_t*>(start); reinterpret_cast<uintptr_t>(p + 1) < end; ++p) {
#if defined(__arm__) && !defined(__aarch64__)
        if (!isCompareImmediate(*p, oldEnd) || !isArmBranch(p[1])) continue;
        const uint32_t cond = branchCondition(p[1]);
        if (exitOnEqual ? cond != 0x0 : cond != 0x1 && cond != 0xB && cond != 0x3) continue;
        uint32_t field;
        if (!encodeArmImmediate(newEnd, field)) continue;
        if (writeInstruction(p, (*p & ~0xFFFu) | field)) ++patched;
#else
        if ((*p & 0xFFC0001Fu) != 0xF100001Fu || ((*p >> 10) & 0xFFFu) != oldEnd) continue;
        if ((p[1] & 0xFF000010u) != 0x54000000u) continue;
        const uint32_t cond = p[1] & 0xFu;
        if (exitOnEqual ? cond != 0x0 : cond != 0x1 && cond != 0xB && cond != 0x3) continue;
        if (writeInstruction(p, (*p & ~(0xFFFu << 10)) | (newEnd << 10))) ++patched;
#endif
    }
#if defined(__arm__) && !defined(__aarch64__)
    if (patched == 0) patched = patchArmRegisterLimit(m, oldEnd, newEnd, false, exitOnEqual ? 1 : 2);
#endif
    return patched;
}

int patchRegisterLimit(const MethodInfo* m, uint32_t oldLimit, uint32_t newLimit) {
    if (!m || newLimit > 0xFFFF || oldLimit > 0xFFFF) return 0;
    const auto start = reinterpret_cast<uintptr_t>(methodPointerOf(m));
    if (!start) return 0;
#if defined(__arm__) && !defined(__aarch64__)
    return patchArmRegisterLimit(m, oldLimit, newLimit, false, 0);
#else
    const uintptr_t end = methodEnd(m, start);
    int patched = 0;
    for (auto* p = reinterpret_cast<uint32_t*>(start); reinterpret_cast<uintptr_t>(p + 4) < end; ++p) {
        if ((*p & 0xFFE00000u) != 0x52800000u || ((*p >> 5) & 0xFFFFu) != oldLimit) continue;
        const uint32_t reg = *p & 31u;
        for (int k = 1; k <= 3; ++k) {
            if ((p[k] & 0xFFE0FC1Fu) != 0x6B00001Fu || ((p[k] >> 16) & 31u) != reg) continue;
            if (limitBranchAfter(p + k, end, false) &&
                writeInstruction(p, (*p & ~(0xFFFFu << 5)) | (newLimit << 5))) {
                ++patched;
            }
            break;
        }
    }
    return patched;
#endif
}

int patchMovImmediate(const MethodInfo* m, uint32_t oldValue, uint32_t newValue) {
    if (!m || newValue > 0xFFFF || oldValue > 0xFFFF) return 0;
    const auto start = reinterpret_cast<uintptr_t>(methodPointerOf(m));
    if (!start) return 0;
    const uintptr_t end = methodEnd(m, start);
    int patched = 0;
    for (auto* p = reinterpret_cast<uint32_t*>(start); reinterpret_cast<uintptr_t>(p) < end; ++p) {
#if defined(__arm__) && !defined(__aarch64__)
        uint32_t value, replacement;
        if (!decodeArmMoveImmediate(*p, value) || value != oldValue ||
            !updateArmMoveImmediate(*p, newValue, replacement)) continue;
        if (writeInstruction(p, replacement)) ++patched;
#else
        if ((*p & 0xFFE00000u) != 0x52800000u || ((*p >> 5) & 0xFFFFu) != oldValue) continue;
        if (writeInstruction(p, (*p & ~(0xFFFFu << 5)) | (newValue << 5))) ++patched;
#endif
    }
    return patched;
}

bool replaceInstruction(const void* code, size_t offset, uint32_t expected, uint32_t replacement) {
    if (!code) return false;
    auto* at = reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(code) + offset);
    if (*at == replacement) return true;
    if (*at != expected) return false;
    return writeInstruction(at, replacement);
}

}
