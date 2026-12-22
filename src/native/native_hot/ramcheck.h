// native_hot/ramcheck.h -- native mode, CRASH-P: the =2 shadow check of natives whose kept callees can write anywhere
// in guest memory
//   - main RAM (32 MB, page by page), the scratchpad
//   - the native runs on the real state with its virtual-time charges real (dispatched callees and hot::charge alike);
//   - what it changed is saved aside (the RAM pages that differ from the snapshot, the rest whole) and undone
//   - the generated function runs (its result kept) and both are compared
#ifndef B3NATIVE_HOT_RAMCHECK_H
#define B3NATIVE_HOT_RAMCHECK_H
#if B3_NATIVE_MODE
#include "shadow.h"

#include "platform_vu0.h"
#include "vu0_aot_rt.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

namespace b3native::hot::ramcheck {

constexpr std::uint32_t kPage = 4096;
constexpr std::uint32_t kStackMask = 0x40000;   // the guest stack below the caller's sp: dead after the return

struct Snap {
    std::uint8_t* ram = nullptr;                    // main RAM before the call
    std::vector<std::uint32_t> pages;               // the pages the native changed
    std::vector<std::uint8_t> npage;                // their native contents (kPage each, in `pages` order)
    std::vector<std::uint8_t> spr0, sprn, arena0, arenan;
    std::uint8_t vu0[4096], vu0n[4096];
    vu0aot::Core core0, coren;
    b3asm::State s0, sn;
    bool failed = false;
};
inline Snap* snap() {
    static Snap* s = nullptr;
    if (!s) s = new Snap;
    return s;
}
inline bool g_active = false;   // a check's runs are going on (a nested =2 entry runs its native unchecked)

// B3NATIVE_<SW>_CHECK_EVERY (>= 1; unset or invalid: dflt)
inline unsigned env_every(const char* key, unsigned dflt) {
    const char* e = std::getenv(key);
    const long v = e && *e ? std::strtol(e, nullptr, 10) : 0;
    return v >= 1 ? unsigned(v) : dflt;
}

// the first differing word of two copies of one guest range [base, base + n); dead [lo, hi) skipped
inline bool diff_range(shadow::Counts& c, const char* what, gaddr base, const std::uint8_t* nat, const std::uint8_t* gen, std::uint32_t n,
                       gaddr lo, gaddr hi) {
    if (std::memcmp(nat, gen, n) == 0) return false;
    for (std::uint32_t k = 0; k + 4 <= n; k += 4) {
        const gaddr ad = base + k;
        if (ad >= lo && ad < hi) continue;
        std::uint32_t x, y;
        std::memcpy(&x, nat + k, 4);
        std::memcpy(&y, gen + k, 4);
        if (x != y) {
            ++c.ram_bad;
            shadow::detail(c, what, unsigned(ad), x, y);
            return true;
        }
    }
    return false;
}

// The check of one call. native(CallResult&) runs the native on the real state; next is the generated function; ref is
// the caller's "inside the generated run" counter (its nested entries run the generated function).
template <class Native>
bool run(shadow::Counts& c, const CallArgs& a, CallResult& r, HookEntry next, int& ref, std::uint64_t headroom, Native&& native) {
    b3host::NativeBackend* nb = shadow::nb();
    const b3host::Windows w = b3host::detail::g_windows;
    if (!w.ram || w.ram_size < b3host::kMainRamSize || nb->time_event_ < nb->cost() || nb->time_event_ - nb->cost() < headroom)
        return false;
    Snap& s = *snap();
    if (!s.ram) {
        if (s.failed) return false;
        s.ram = new (std::nothrow) std::uint8_t[b3host::kMainRamSize];
        if (!s.ram) {
            s.failed = true;
            std::printf("[b3native] %s check: no memory for the 32 MB RAM snapshot: calls run native, not checked\n", c.name);
            return false;
        }
    }
    std::uint8_t* const ram = w.ram;
    const std::uint32_t spr_n = w.scratchpad ? b3host::kScratchpadSize : 0;
    // the live arena: this thread's slice up to its top at the call
    std::uint8_t* arena_lo = nullptr;
    std::uint8_t* arena_hi = nullptr;
#if defined(B3NM_MEM) && B3NM_MEM
    if (const b3host::HostThread* ht = b3host::host_thread(); ht->arena_top != nullptr) {
        arena_hi = ht->arena_top;
        arena_lo = ht->arena_end - b3host::kArenaSlice;
    }
#endif
    const std::size_t arena_n = arena_hi ? std::size_t(arena_hi - arena_lo) : 0;
    b3asm::State& st = b3asm::state();
    vu0aot::Core& core = platform::vu0_core();
    std::uint8_t* vu0 = platform::vu0_data_bytes();
    const gaddr sp = b3host::backend().stack_pointer();
    const gaddr dead_lo = sp > kStackMask ? sp - kStackMask : 0, dead_hi = sp;

    // the state before
    std::memcpy(s.ram, ram, b3host::kMainRamSize);
    s.spr0.assign(w.scratchpad, w.scratchpad + spr_n);
    s.arena0.assign(arena_lo, arena_lo + arena_n);
    std::memcpy(s.vu0, vu0, 4096);
    s.core0 = core;
    s.s0 = st;
    const std::uint64_t cost0 = nb->cost(), te0 = nb->time_event_;

    // the native run, real charges
    g_active = true;
    CallResult rn = r;
    native(rn);
    if (nb->time_event_ != te0) {   // a time event ran inside: nothing can be undone, the native's result stands
        g_active = false;
        r = rn;
        ++c.skipped;
        return true;
    }
    const std::uint64_t cost_n = nb->cost() - cost0;
    // what it changed, saved and undone
    s.pages.clear();
    s.npage.clear();
    for (std::uint32_t p = 0; p < b3host::kMainRamSize; p += kPage)
        if (std::memcmp(ram + p, s.ram + p, kPage) != 0) {
            s.pages.push_back(p);
            s.npage.insert(s.npage.end(), ram + p, ram + p + kPage);
            std::memcpy(ram + p, s.ram + p, kPage);
        }
    s.sprn.assign(w.scratchpad, w.scratchpad + spr_n);
    if (spr_n) std::memcpy(w.scratchpad, s.spr0.data(), spr_n);
    s.arenan.assign(arena_lo, arena_lo + arena_n);
    if (arena_n) std::memcpy(arena_lo, s.arena0.data(), arena_n);
    std::memcpy(s.vu0n, vu0, 4096);
    std::memcpy(vu0, s.vu0, 4096);
    s.coren = core;
    core = s.core0;
    s.sn = st;
    st = s.s0;
    nb->cost_ = cost0;   // the virtual time back (no event between: te0 unchanged)

    // the generated function: its result kept
    ++ref;
    next(a, r);
    --ref;
    g_active = false;
    if (nb->time_event_ != te0) {
        ++c.skipped;
        return true;
    }
    const std::uint64_t cost_g = nb->cost() - cost0;
    ++c.checks;
    bool bad = shadow::check_ret(c, rn, r);
    bad |= shadow::check_cost(c, cost_n, cost_g);
    bad |= shadow::check_state(c, s.sn, st);
    if (spr_n) bad |= diff_range(c, "scratchpad byte", b3host::kScratchpadBase, s.sprn.data(), w.scratchpad, spr_n, 0, 0);
    if (arena_n) bad |= diff_range(c, "arena byte", gaddr(arena_lo - ram), s.arenan.data(), arena_lo, std::uint32_t(arena_n), 0, 0);
    if (std::memcmp(s.vu0n, vu0, 4096) != 0 || s.coren.mac != core.mac || s.coren.status != core.status || s.coren.clip != core.clip ||
        s.coren.P != core.P || s.coren.tpc != core.tpc || std::memcmp(&s.coren.stats, &core.stats, sizeof core.stats) != 0) {
        ++c.vu0_bad;
        bad = true;
        shadow::detail(c, "VU0 data / settled state (MAC native, generated)", 0, s.coren.mac, core.mac);
    }
    // main RAM: the native's pages against the current ones; every other page the generated run changed against the
    // snapshot (the native left those as they were)
    bool ram_bad = false;
    std::size_t k = 0;
    for (std::uint32_t p = 0; p < b3host::kMainRamSize && !ram_bad; p += kPage) {
        const std::uint8_t* nat = s.ram + p;
        if (k < s.pages.size() && s.pages[k] == p) nat = s.npage.data() + std::size_t(k++) * kPage;
        if (std::memcmp(nat, ram + p, kPage) != 0) ram_bad = diff_range(c, "guest RAM word", p, nat, ram + p, kPage, dead_lo, dead_hi);
    }
    bad |= ram_bad;
    shadow::after_check(c, bad);
    return true;
}

}  // namespace b3native::hot::ramcheck
#endif
#endif
