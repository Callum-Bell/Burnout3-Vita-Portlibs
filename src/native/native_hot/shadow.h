// native_hot/shadow.h -- native mode, CRASH-N: the =2 shadow check shared by the switches B3NATIVE_HULL,
// B3NATIVE_HULLTRIS (hull2.cpp) and B3NATIVE_NEAREST (deform.cpp), after triclip.cpp's
#ifndef B3NATIVE_HOT_SHADOW_H
#define B3NATIVE_HOT_SHADOW_H
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3host/native_backend.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace b3native::hot::shadow {

// a switch's value: 1 or 2, else 0 (unset, empty, anything else)
inline int env_mode(const char* key) {
    const char* e = std::getenv(key);
    const int v = e && *e ? std::atoi(e) : 0;
    return v == 1 || v == 2 ? v : 0;
}

inline b3host::NativeBackend* nb() { return static_cast<b3host::NativeBackend*>(&b3host::backend()); }

struct Counts {
    const char* name;            // "HULL" (the line's name)
    const char* sw;              // "HULL" (B3NATIVE_<sw>)
    const char* what;            // the refusal reasons' names, "/"-separated, in index order (1..)
    int (*mode)();
    std::uint64_t calls = 0, native = 0, refused[6] = {}, skipped = 0;
    std::uint64_t checks = 0, differ = 0, ret_bad = 0, cost_bad = 0, state_bad = 0, ram_bad = 0, vu0_bad = 0;
    unsigned printed = 0;
};

inline void summary(const Counts& c, const char* when) {
    std::printf("[b3native] %s (B3NATIVE_%s %d)%s: %llu calls, %llu native; refused (%s): %llu %llu %llu %llu %llu\n", c.name,
                c.sw, c.mode(), when, (unsigned long long)c.calls, (unsigned long long)c.native, c.what,
                (unsigned long long)c.refused[1], (unsigned long long)c.refused[2], (unsigned long long)c.refused[3],
                (unsigned long long)c.refused[4], (unsigned long long)c.refused[5]);
    if (c.mode() == 2)
        std::printf("[b3native] %s check%s: %llu calls compared, %llu differ (return %llu, cost %llu, VU0 / asm registers %llu, "
                    "guest RAM %llu, VU0 data / settled state %llu); %llu not checked (the generated function run: a nested "
                    "check or a time event near)\n",
                    c.name, when, (unsigned long long)c.checks, (unsigned long long)c.differ, (unsigned long long)c.ret_bad,
                    (unsigned long long)c.cost_bad, (unsigned long long)c.state_bad, (unsigned long long)c.ram_bad,
                    (unsigned long long)c.vu0_bad, (unsigned long long)c.skipped);
}
inline void detail(Counts& c, const char* what, unsigned at, std::uint32_t nv, std::uint32_t gv) {
    if (c.printed >= 12) return;
    ++c.printed;
    std::printf("[b3native] %s check: call %llu differs: %s %u native %08X generated %08X\n", c.name, (unsigned long long)c.calls,
                what, at, unsigned(nv), unsigned(gv));
}
// after a check: the summary every 2^k checks from 16
inline void after_check(Counts& c, bool bad) {
    if (bad) ++c.differ;
    if ((c.checks & (c.checks - 1)) == 0 && c.checks >= 16) summary(c, "");
}

// the asm state as its fields (State has padding: never compared or copied as bytes)
inline const char* state_differ(const b3asm::State& a, const b3asm::State& b, unsigned& at, std::uint32_t& av, std::uint32_t& bv) {
    for (unsigned k = 0; k < 32; ++k)
        for (unsigned l = 0; l < 4; ++l)
            if (a.vf[k].w[l] != b.vf[k].w[l]) { at = k * 4 + l; av = a.vf[k].w[l]; bv = b.vf[k].w[l]; return "vf (reg*4+lane)"; }
    for (unsigned l = 0; l < 4; ++l)
        if (a.acc.w[l] != b.acc.w[l]) { at = l; av = a.acc.w[l]; bv = b.acc.w[l]; return "ACC lane"; }
    at = 0;
    if (a.q != b.q) { av = a.q; bv = b.q; return "Q"; }
    if (a.i != b.i) { av = a.i; bv = b.i; return "I"; }
    if (a.r != b.r) { av = a.r; bv = b.r; return "R"; }
    for (unsigned k = 0; k < 16; ++k)
        if (a.vi[k] != b.vi[k]) { at = k; av = a.vi[k]; bv = b.vi[k]; return "vi"; }
    for (unsigned k = 0; k < 32; ++k)
        for (unsigned l = 0; l < 4; ++l)
            if (a.gpr[k].w[l] != b.gpr[k].w[l]) { at = k * 4 + l; av = a.gpr[k].w[l]; bv = b.gpr[k].w[l]; return "asm gpr (reg*4+word)"; }
    for (unsigned k = 0; k < 32; ++k)
        if (a.fpr[k] != b.fpr[k]) { at = k; av = a.fpr[k]; bv = b.fpr[k]; return "asm fpr"; }
    av = bv = 0;
    if (a.sa != b.sa) return "SA";
    if (a.lo != b.lo || a.hi != b.hi || a.lo1 != b.lo1 || a.hi1 != b.hi1) return "LO / HI";
    if (a.cmsar0 != b.cmsar0) return "CMSAR0";
    return nullptr;
}
inline bool check_state(Counts& c, const b3asm::State& native, const b3asm::State& gen) {
    unsigned at = 0;
    std::uint32_t nv = 0, gv = 0;
    if (const char* w = state_differ(native, gen, at, nv, gv)) {
        ++c.state_bad;
        detail(c, w, at, nv, gv);
        return true;
    }
    return false;
}
// two copies of a guest range: the first differing word reported
inline bool check_bytes(Counts& c, const char* what, gaddr base, const void* native, const void* gen, std::uint32_t n) {
    if (std::memcmp(native, gen, n) == 0) return false;
    ++c.ram_bad;
    const auto* x = static_cast<const unsigned char*>(native);
    const auto* y = static_cast<const unsigned char*>(gen);
    for (std::uint32_t k = 0; k + 4 <= n; k += 4)
        if (std::memcmp(x + k, y + k, 4) != 0) {
            std::uint32_t a, b;
            std::memcpy(&a, x + k, 4);
            std::memcpy(&b, y + k, 4);
            detail(c, what, unsigned(base + k), a, b);
            return true;
        }
    detail(c, what, unsigned(base), 0, 0);
    return true;
}
inline bool check_cost(Counts& c, std::uint64_t native, std::uint64_t gen) {
    if (native == gen) return false;
    ++c.cost_bad;
    detail(c, "virtual cost", 0, std::uint32_t(native), std::uint32_t(gen));
    return true;
}
inline bool check_ret(Counts& c, const CallResult& native, const CallResult& gen) {
    if (native.v0.w[0] == gen.v0.w[0] && native.v0.w[1] == gen.v0.w[1] && native.f0 == gen.f0) return false;
    ++c.ret_bad;
    if (native.f0 != gen.f0) detail(c, "f0", 0, native.f0, gen.f0);
    else detail(c, "v0", 0, native.v0.w[0], gen.v0.w[0]);
    return true;
}

// a time event (VBlank / alarm ISR, a thread switch) inside a check's runs: the handlers' guest work is in the cost
// delta and their writes in the state and guest bytes, so the call is counted not checked (Counts::skipped)
inline bool time_event_inside(Counts& c, std::uint64_t te) {
    if (nb()->time_event_ == te) return false;
    ++c.skipped;
    return true;
}

// the native run's counting (hot.h charge): its charges summed, not charged; restored after (a check inside another
// counting run is never made: the caller tests detail::g_counting first)
struct Counting {
    Counting() { detail::g_counting = true; detail::g_counted = 0; }
    ~Counting() { detail::g_counting = false; }
    std::uint64_t counted() const { return detail::g_counted; }
};

}  // namespace b3native::hot::shadow
#endif
#endif
