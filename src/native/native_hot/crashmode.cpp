// native_hot/crashmode.cpp -- native mode, CRASH-CPU 14: CB3Game::IsCrashMode and the world-collision triangle cache's
// copy of it, with their virtual calls to the game mode's trivial getters evaluated in place.
//   IsCrashMode  0x131E40 func_00131E40(game): game->0x2DA48 (the stage), ->0x1B4 (the game mode)
//   world.cpp's crash_mode()
//   - the target's row (b3host::native_row, cached per table generation and target) is enabled (read live)
//   - retail's code at the target (guest RAM, the code range) is `jr ra` with one of these in its delay slot
//   - then: dispatch's count, the native chain entry for the target (traced_entry's Scope), the value
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3host/native_backend.h"
#include "b3host/watch.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace b3native::hot {
namespace {
constexpr gaddr kIsCrashMode = 0x00131E40u;
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif

int g_mode = -1;
unsigned g_every = 64;
int g_ref = 0;   // inside the check's generated run
const HookTable* g_hooks = nullptr;
shadow::Counts g_counts{"CRASHMODE", "CRASHMODE", "dataflow/-/-/-/-", &crashmode_mode};

struct Stats {
    std::uint64_t calls = 0, native = 0, vcalls = 0, fast = 0, slow = 0, resolves = 0, accepted = 0;
};
Stats g_st, g_last;

// one resolved call target: how to evaluate it (kind 0: not a getter, the generated call)
enum Kind : std::uint8_t { kNone, kConst, kLw, kLh, kLhu, kLb, kLbu };
struct Target {
    gaddr addr = 0;
    std::uint32_t gen = ~0u;
    const b3host::NativeOverride* row = nullptr;
    HookEntry base = nullptr;
    Kind kind = kNone;
    std::int32_t imm = 0;   // kConst: the value; loads: the offset
};
constexpr unsigned kTargets = 8;
Target g_targets[kTargets];   // a few distinct targets (the game mode classes' getters)
unsigned g_next = 0;

// retail's instruction X (the getter's one) as an evaluation; false: not one of the forms
bool decode_op(std::uint32_t x, Kind& kind, std::int32_t& imm) {
    const std::uint32_t op = x >> 26, rs = (x >> 21) & 31u, rt = (x >> 16) & 31u;
    const std::int32_t s16 = static_cast<std::int16_t>(x & 0xFFFFu);
    if (op == 0x09u && rs == 0 && rt == 2) { kind = kConst; imm = s16; return true; }                       // addiu v0, zero, imm
    if (op == 0x0Du && rs == 0 && rt == 2) { kind = kConst; imm = std::int32_t(x & 0xFFFFu); return true; }   // ori v0, zero, imm
    if (op == 0 && rs == 0 && rt == 0 && ((x >> 11) & 31u) == 2 && ((x >> 6) & 31u) == 0) {
        const std::uint32_t f = x & 63u;
        if (f == 0x21u || f == 0x25u || f == 0x2Du) { kind = kConst; imm = 0; return true; }   // addu / or / daddu v0, zero, zero
    }
    if (rs != 4 || rt != 2) return false;   // loads: v0 <- off(a0)
    imm = s16;
    switch (op) {
    case 0x23u: kind = kLw; return true;
    case 0x21u: kind = kLh; return true;
    case 0x25u: kind = kLhu; return true;
    case 0x20u: kind = kLb; return true;
    case 0x24u: kind = kLbu; return true;
    default: return false;
    }
}

// the row at `t` (target, table generation) looked up and the getter decoded
void resolve(Target& t, gaddr target, std::uint32_t gen) {
    ++g_st.resolves;
    t = Target{};
    t.addr = target;
    t.gen = gen;
#if defined(B3NM_CALLS) && B3NM_CALLS
    if (!g_hooks || (target & 3u) != 0) return;
    const b3host::NativeOverride* n = b3host::native_row(target);
    if (!n) return;
    const TableEntry* te = entry_at(target);
    if (!te || !te->source || std::strcmp(te->source, "game:matched") != 0) return;
    const HookEntry base = g_hooks->generated(target);
    if (!base) return;
    const std::uint32_t* code = static_cast<const std::uint32_t*>(b3host::host_pointer(target, 12u));
    if (!code) return;
    Kind kind = kNone;
    std::int32_t imm = 0;
    if (n->cost == 2 && code[0] == 0x03E00008u && decode_op(code[1], kind, imm)) {
    } else if (n->cost == 3 && code[1] == 0x03E00008u && code[2] == 0 && decode_op(code[0], kind, imm)) {
    } else {
        return;
    }
    t.row = n;
    t.base = base;
    t.kind = kind;
    t.imm = imm;
    ++g_st.accepted;
#else
    (void)target;
#endif
}
}  // namespace

// obj->vtable[slot](obj) as an int when dispatch would run a plain matched getter row there (see the head); false: the
// caller makes the generated call
bool getter_vcall(gaddr obj, std::uint32_t slot, std::int32_t* v) {
#if defined(B3NM_CALLS) && B3NM_CALLS
    if constexpr (kDataflow) return false;
    ++g_st.vcalls;
    const gaddr target = ldw(ldw(obj) + slot);
    const std::uint32_t gen = b3host::g_table_generation;
    Target* t = nullptr;
    for (unsigned k = 0; k < kTargets; ++k)
        if (g_targets[k].addr == target && g_targets[k].gen == gen) { t = &g_targets[k]; break; }
    if (!t) [[unlikely]] {
        t = &g_targets[g_next];
        g_next = (g_next + 1) % kTargets;
        resolve(*t, target, gen);
    }
    const b3host::NativeOverride* n = t->row;
    if (!n || !n->enabled->load(std::memory_order_relaxed) || n->entry != t->base || b3host::oracle_wants(target) ||
        (b3host::g_watch_hook != nullptr && target >= b3host::kWatchLo && target < b3host::kWatchHi && b3host::watch_bit(target))) {
        ++g_st.slow;
        return false;
    }
    // as dispatch: its count, traced_entry's chain entry, the function, the row's cost
#if defined(__vita__)
    ++b3host::g_nested_calls_any;
#else
    n->nested_calls->fetch_add(1, std::memory_order_relaxed);
#endif
    std::int32_t x;
    {
        b3host::native_chain::Scope s(*b3host::host_thread(), target);
        switch (t->kind) {
        case kConst: x = t->imm; break;
        case kLw: x = static_cast<std::int32_t>(ldw(obj + t->imm)); break;
        case kLh: x = *gp<std::int16_t>(obj + t->imm); break;
        case kLhu: x = *gp<std::uint16_t>(obj + t->imm); break;
        case kLb: x = *gp<std::int8_t>(obj + t->imm); break;
        case kLbu: x = *gp<std::uint8_t>(obj + t->imm); break;
        default: return false;
        }
    }
    if (n->cost != 0) charge(n->cost);
    ++g_st.fast;
    *v = x;
    return true;
#else
    (void)obj, (void)slot, (void)v;
    return false;
#endif
}

namespace {
// the virtual call as the generated IsCrashMode makes it (b3host::vcall_this: call_guest with the incoming image)
inline std::int32_t mode_vcall(gaddr gm, std::uint32_t slot) {
    std::int32_t v;
    if (getter_vcall(gm, slot, &v)) return v;
    return b3host::vcall<int>(gm, 0u, slot);
}

// 0x131E40 func_00131E40(game) -> v0 (the generated function's statements; the vcalls through mode_vcall)
inline void crash_native(const CallArgs& a, CallResult& r) {
    const b3host::detail::IncomingScope incoming(*b3host::host_thread(), a);   // native_entry's (the vcalls' pass-through)
    const gaddr self = arg(a, 0);
    const gaddr st = ldw(self + 0x2DA48u);
    std::int32_t res = 0;
    if (st != 0) {
        const gaddr gm = ldw(st + 0x1B4u);
        if (gm != 0 && (mode_vcall(gm, 0x98u) == 6 || mode_vcall(gm, 0x9Cu) == 3 || mode_vcall(gm, 0x9Cu) == 4 ||
                        mode_vcall(gm, 0x9Cu) == 5))
            res = 1;
    }
    ret_int(r, res);
}

void crash_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_counts;
    ++c.calls;
    ++g_st.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    if constexpr (kDataflow) {
        ++c.refused[1];
        next(a, r);
        return;
    }
    if (g_mode == 2 && c.calls % g_every == 0) [[unlikely]] {
        if (!detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_ref, 20000u, [&](CallResult& rn) { crash_native(a, rn); }))
            return;
        ++c.skipped;
    }
    ++c.native;
    ++g_st.native;
    crash_native(a, r);
}
}  // namespace

int crashmode_mode() {
    if (g_mode < 0) g_mode = shadow::env_mode("B3NATIVE_CRASHMODE");
    return g_mode;
}
void crashmode_set_hooks(const HookTable* hooks) { g_hooks = hooks; }
void crashmode_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_CRASHMODE_CHECK_EVERY", 64);
        std::printf("[b3native] CRASHMODE (B3NATIVE_CRASHMODE %d; CRASH-CPU 14): IsCrashMode 0x131E40 as a host function and "
                    "world.cpp's CacheWorldTriangle copy of it, the game mode's virtual calls to plain matched 2-instruction "
                    "getters evaluated in place (dispatch's count, chain entry and row cost kept)%s%s\n",
                    crashmode_mode(), kDataflow ? " (B3_DATAFLOW build: every call refused)" : "",
                    crashmode_mode() == 2 ? "; the check: whole guest RAM, the generated function kept" : "");
        if (crashmode_mode() == 2) std::printf("[b3native] CRASHMODE check: every %u-th call\n", g_every);
        return true;
    }();
    (void)once;
}
void crashmode_counters(std::uint64_t vblank) {
    const Stats& s = g_st;
    const Stats& l = g_last;
    if (s.calls == l.calls && s.vcalls == l.vcalls && s.calls != 0) return;
    std::printf("[b3native] CRASHMODE at VBlank %llu (B3NATIVE_CRASHMODE %d): IsCrashMode calls %llu (+%llu), native %llu; "
                "getter vcalls %llu (+%llu): in place %llu (+%llu), generated %llu (+%llu); targets resolved %llu, getters %llu; "
                "RAM check %llu, differ %llu, not checked %llu\n",
                (unsigned long long)vblank, g_mode, (unsigned long long)s.calls, (unsigned long long)(s.calls - l.calls),
                (unsigned long long)s.native, (unsigned long long)s.vcalls, (unsigned long long)(s.vcalls - l.vcalls),
                (unsigned long long)s.fast, (unsigned long long)(s.fast - l.fast), (unsigned long long)s.slow,
                (unsigned long long)(s.slow - l.slow), (unsigned long long)s.resolves, (unsigned long long)s.accepted,
                (unsigned long long)g_counts.checks, (unsigned long long)g_counts.differ, (unsigned long long)g_counts.skipped);
    g_last = s;
}
void register_crashmode(std::vector<Fn>& out) {
    out.push_back({kIsCrashMode, "IsCrashMode", &crash_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
