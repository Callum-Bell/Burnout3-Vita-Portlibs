// native_hot/sndtree.cpp -- native mode, CRASH-CPU 14: RW Audio's per-update execute tree, the sound library's voice
// callbacks entered without the function-pointer dispatch.
//   ObjStart   0x2928D0 _rwaObjStartExecute(obj, childrenOnly) (hooked)
//   ObjFinish  0x292820 _rwaObjFinishExecute(obj, childrenOnly) (hooked)
//   - a callback at one of the library's execute functions (the definitions' only callbacks, rwa_*.cpp: virtual voice
//     start 0x297A40, SPU2 voice finish 0x2B1000, SPU2 output finish 0x2B3110, stream finish 0x2A3150, fan-out
//     0x2A6B80 / 0x2A6B70, stream source start 0x2A78E0, wave renderer 0x2AB4F0 / 0x2AB500) is called through
// Exact by construction: guest RAM, results and virtual-time charges (same amounts, same order) are the generated
// walk's
//     b3host::call_direct<R, A, b3gen_A> -- the generated C-name call path: the same register image, PtrArg and result
//     conversion as gfn's call_guest; its dispatch step takes the plain row inline when dispatch would run exactly that
//   - an idle virtual voice (state.Flags bit 2 clear: _RwaVirtualVoiceStartExecute then only clears Flags bit 5)
//   - any other callback: the generated gfn call.
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3gen/prelude.h"
#include "b3host/native_backend.h"
#include "b3host/plain_row.h"
#include "rwa/rwacore.h"
#include "rwa/rwaspu2.h"
#include "rwa/rwavirtualvoice.h"

#include <cstdio>
#include <cstdlib>

// the generated wrappers (defined in their own units)
b3host::gp<void> b3gen_00297A40(b3host::gp<void> a0);
b3host::gp<void> b3gen_002B1000(b3host::gp<void> a0);
b3host::gp<void> b3gen_002B3110(b3host::gp<void> a0);
b3host::gp<void> b3gen_002A3150(b3host::gp<void> a0);
b3host::gp<void> b3gen_002A6B80(b3host::gp<void> a0);
b3host::gp<void> b3gen_002A6B70(b3host::gp<void> a0);
b3host::gp<void> b3gen_002A78E0(b3host::gp<void> a0);
b3host::gp<void> b3gen_002AB4F0(b3host::gp<void> a0);
b3host::gp<void> b3gen_002AB500(b3host::gp<void> a0);

namespace b3native::hot {
namespace {
constexpr gaddr kObjStart = 0x002928D0u;
constexpr gaddr kObjFinish = 0x00292820u;
constexpr gaddr kVVStart = 0x00297A40u;
constexpr gaddr kSpuFinish = 0x002B1000u;
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif

int g_mode = -1;
unsigned g_every = 32;
int g_ref = 0;
shadow::Counts g_counts{"SNDTREE", "SNDTREE", "dataflow/-/-/-/-", &sndtree_mode};

struct Stats {
    std::uint64_t calls = 0, native = 0, cbs = 0, direct = 0, vv_idle = 0, spu_quiet = 0, other = 0;
};
Stats g_st, g_last;

template <gaddr A, auto Fn> inline const b3host::NativeOverride* row_of() {
#if defined(B3NM_CALLS) && B3NM_CALLS
    return b3host::direct_row<A, Fn>();
#else
    return nullptr;
#endif
}

// dispatch's bookkeeping around a row done in place: its count, traced_entry's chain entry (Scope by the caller), the
// row's cost after it
inline void count_row(const b3host::NativeOverride* n) {
#if defined(__vita__)
    ++b3host::g_nested_calls_any;
#else
    n->nested_calls->fetch_add(1, std::memory_order_relaxed);
#endif
}

#if defined(B3NM_CALLS) && B3NM_CALLS
#define B3_SND_DIRECT(A, FN) return b3host::call_direct<RwaObj*, A, &::FN>(b3host::stub_arg<RwaObj*>(o))
#else
#define B3_SND_DIRECT(A, FN) return f(o)
#endif

// f(o) for a definition's execute callback f
RwaObj* call_cb(RwaObjExecuteFunc f, RwaObj* o) {
    ++g_st.cbs;
    switch (f.raw) {
    case kVVStart: {
        // _RwaVirtualVoiceStartExecute(vv): `if (vv->state.Flags & 2) {...}` then `v->Flags &= 0xDF; return vv;`
        RwaVirtualVoice* vv = b3host::pcast<RwaVirtualVoice>(o);
        if (!(vv->state.Flags & 2)) {
            if (const b3host::NativeOverride* n = row_of<kVVStart, &::b3gen_00297A40>()) {
                count_row(n);
                {
                    b3host::native_chain::Scope s(*b3host::host_thread(), kVVStart);
                    vv->state.Flags &= 0xDF;
                }
                if (n->cost != 0) charge(n->cost);
                ++g_st.vv_idle;
                return o;
            }
        }
        ++g_st.direct;
        B3_SND_DIRECT(0x00297A40u, b3gen_00297A40);
    }
    case kSpuFinish: {
        // _RwaSPU2VoiceFinishExecute(v) with no pending updates: `st->Reserved = 0;` then the returns before the
        // listener part (PlayState 3; not spatial and no gain array). `out` (st->Output->state) is read first, as
        // there.
        RwaSPU2Voice* v = b3host::pcast<RwaSPU2Voice>(o);
        RwaSPU2VoiceState* st = &v->state;
        RwaSPU2VoiceStateDMA* dma = st->StateDMA;
        (void)b3host::pcast<RwaSPU2OutputState>(st->Output->state);
        if (!v->state.updateFlags) {
            const bool stopped = dma->PlayState == 3;
            const bool spatial = !(dma->PlayState == 1 || !st->Is3D);
            if (stopped || (!spatial && !st->gainArray)) {
                if (const b3host::NativeOverride* n = row_of<kSpuFinish, &::b3gen_002B1000>()) {
                    count_row(n);
                    {
                        b3host::native_chain::Scope s(*b3host::host_thread(), kSpuFinish);
                        st->Reserved = 0;
                    }
                    if (n->cost != 0) charge(n->cost);
                    ++g_st.spu_quiet;
                    return o;
                }
            }
        }
        ++g_st.direct;
        B3_SND_DIRECT(0x002B1000u, b3gen_002B1000);
    }
    case 0x002B3110u: ++g_st.direct; B3_SND_DIRECT(0x002B3110u, b3gen_002B3110);
    case 0x002A3150u: ++g_st.direct; B3_SND_DIRECT(0x002A3150u, b3gen_002A3150);
    case 0x002A6B80u: ++g_st.direct; B3_SND_DIRECT(0x002A6B80u, b3gen_002A6B80);
    case 0x002A6B70u: ++g_st.direct; B3_SND_DIRECT(0x002A6B70u, b3gen_002A6B70);
    case 0x002A78E0u: ++g_st.direct; B3_SND_DIRECT(0x002A78E0u, b3gen_002A78E0);
    case 0x002AB4F0u: ++g_st.direct; B3_SND_DIRECT(0x002AB4F0u, b3gen_002AB4F0);
    case 0x002AB500u: ++g_st.direct; B3_SND_DIRECT(0x002AB500u, b3gen_002AB500);
    default: ++g_st.other; return f(o);
    }
}
#undef B3_SND_DIRECT

// rwa_rwaobj.cpp func_00292820_inl1, verbatim but for the callback call
RwaObj* walk(RwaObj* obj, RwBool childrenOnly, RwBool finish) {
    RwaObj* result = obj;
    RwaObj* last = obj;
    if (!childrenOnly) {
        RwaObjExecuteFunc f = finish ? obj->definition->finishExecuteFunc : obj->definition->startExecuteFunc;
        if (f)
            last = call_cb(f, obj);
        if (!last)
            result = 0;
    }
    RwLLLink* n = obj->executeList.link.next;
    while (n != &obj->executeList.link) {
        RwaObj* child = b3host::pcast<RwaObj>((b3host::pcast<char>(n) - 0x14));
        n = n->next;
        RwaObjExecuteFunc f = finish ? child->definition->finishExecuteFunc : child->definition->startExecuteFunc;
        if (f)
            last = call_cb(f, child);
        if (!last)
            result = 0;
    }
    return result;
}
// the guest-ABI wrappers (as b3gen_002928D0 / b3gen_00292820): native_entry reads the call's registers into them
b3host::gp<void> start_w(b3host::gp<void> a0, int a1) { return b3host::gp<void>(walk(a0.cast<RwaObj>(), a1, 0)); }
b3host::gp<void> finish_w(b3host::gp<void> a0, int a1) { return b3host::gp<void>(walk(a0.cast<RwaObj>(), a1, 1)); }

template <bool Finish>
void tree_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_counts;
    ++c.calls;
    ++g_st.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    if constexpr (kDataflow) {
        ++c.refused[1];
        next(a, r);
        return;
    }
    auto native = [&](CallResult& rn) {
        if constexpr (Finish) b3host::native_entry<&finish_w>(a, rn);
        else b3host::native_entry<&start_w>(a, rn);
    };
    if (g_mode == 2 && c.calls % g_every == 0) [[unlikely]] {
        if (!detail::g_counting && !ramcheck::g_active && ramcheck::run(c, a, r, next, g_ref, 300000u, native))
            return;
        ++c.skipped;
    }
    ++c.native;
    ++g_st.native;
    native(r);
}
}  // namespace

int sndtree_mode() {
    if (g_mode < 0) g_mode = shadow::env_mode("B3NATIVE_SNDTREE");
    return g_mode;
}
void sndtree_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_SNDTREE_CHECK_EVERY", 32);
        std::printf("[b3native] SNDTREE (B3NATIVE_SNDTREE %d; CRASH-CPU 14): RW Audio's execute tree _rwaObjStartExecute 0x2928D0 / "
                    "_rwaObjFinishExecute 0x292820 as host functions, the library's execute callbacks through call_direct, idle "
                    "virtual voices and quiet SPU2 voices in place%s%s\n",
                    sndtree_mode(), kDataflow ? " (B3_DATAFLOW build: every call refused)" : "",
                    sndtree_mode() == 2 ? "; the check: whole guest RAM, the generated function kept" : "");
        if (sndtree_mode() == 2) std::printf("[b3native] SNDTREE check: every %u-th call\n", g_every);
        return true;
    }();
    (void)once;
}
void sndtree_counters(std::uint64_t vblank) {
    const Stats& s = g_st;
    const Stats& l = g_last;
    if (s.calls == l.calls && s.calls != 0) return;
    std::printf("[b3native] SNDTREE at VBlank %llu (B3NATIVE_SNDTREE %d): walks %llu (+%llu), native %llu; callbacks %llu (+%llu): "
                "idle virtual voices in place %llu (+%llu), quiet SPU2 voices in place %llu (+%llu), call_direct %llu (+%llu), "
                "other %llu; RAM check %llu, differ %llu, not checked %llu\n",
                (unsigned long long)vblank, g_mode, (unsigned long long)s.calls, (unsigned long long)(s.calls - l.calls),
                (unsigned long long)s.native, (unsigned long long)s.cbs, (unsigned long long)(s.cbs - l.cbs),
                (unsigned long long)s.vv_idle, (unsigned long long)(s.vv_idle - l.vv_idle), (unsigned long long)s.spu_quiet,
                (unsigned long long)(s.spu_quiet - l.spu_quiet), (unsigned long long)s.direct,
                (unsigned long long)(s.direct - l.direct), (unsigned long long)s.other, (unsigned long long)g_counts.checks,
                (unsigned long long)g_counts.differ, (unsigned long long)g_counts.skipped);
    g_last = s;
}
void register_sndtree(std::vector<Fn>& out) {
    out.push_back({kObjStart, "ObjStart", &tree_entry<false>, false, 0.0f, 0.0f});
    out.push_back({kObjFinish, "ObjFinish", &tree_entry<true>, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
