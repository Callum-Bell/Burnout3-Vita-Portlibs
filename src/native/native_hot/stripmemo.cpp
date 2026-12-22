// native_hot/stripmemo.cpp -- native mode, CRASH-CPU cut 3: Gt2dRenderer::RenderTriStripFlatTex 0x218D00 with its
// vertex loop memoised.
//   FlatTexMemo 0x218D00  hooked: the generated function statement for statement
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3host/host_thread.h"
#include "b3/GtMathPs2.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

void b3gen_0021A4F0();

namespace b3native::hot::stripmemo {
constexpr gaddr kFlatTex = 0x00218D00u;
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif
constexpr int kSlots = 48;
constexpr int kMaxN = 160;
struct Key {
    std::int32_t n;
    std::uint32_t off[4];
    std::uint64_t z;
    std::int32_t ox, oy;
};
struct Slot {
    bool used = false;
    Key key{};
    std::uint8_t pts[8 * kMaxN];
    std::uint8_t uvs[8 * kMaxN];
    std::uint8_t out[16 * kMaxN];
};
std::unique_ptr<Slot> g_slot[kSlots];
struct Stats {
    std::uint64_t calls = 0, native = 0, refused = 0, loops = 0, hits = 0, misses = 0, longer = 0, vhit = 0, vall = 0, hit_checked = 0,
                  hit_bad = 0;
};
Stats g_st, g_last;
int g_mode = -1;
unsigned g_printed = 0;

inline std::uint32_t mix(std::uint32_t h, std::uint32_t v) { return (h ^ v) * 16777619u; }
inline std::uint32_t key_hash(const Key& k, const void* pts, const void* uvs) {
    std::uint32_t h = 2166136261u;
    h = mix(h, std::uint32_t(k.n));
    for (std::uint32_t w : k.off) h = mix(h, w);
    h = mix(h, std::uint32_t(k.z >> 32));
    h = mix(h, std::uint32_t(k.ox));
    h = mix(h, std::uint32_t(k.oy));
    std::uint32_t w[4];
    std::memcpy(w, pts, 8);
    std::memcpy(w + 2, static_cast<const std::uint8_t*>(pts) + 8 * (k.n - 1), 8);
    for (std::uint32_t x : w) h = mix(h, x);
    std::memcpy(w, uvs, 8);
    std::memcpy(w + 2, static_cast<const std::uint8_t*>(uvs) + 8 * (k.n - 1), 8);
    for (std::uint32_t x : w) h = mix(h, x);
    return h;
}
inline bool key_eq(const Key& a, const Key& b) {
    return a.n == b.n && std::memcmp(a.off, b.off, sizeof a.off) == 0 && a.z == b.z && a.ox == b.ox && a.oy == b.oy;
}
}  // namespace b3native::hot::stripmemo

// ---------------------------------------------------------------------------------------------------------------------
// the generated unit's namespace
// (b3gen_RenderTriStripFlatTex__12Gt2dRendererFQ29GtMathPs26CGtV4dRCQ29GtMathPs_7bcfa5b5), verbatim; the vertex loop
// between `loop_begin` and its end memoised
namespace b3n_ftx {
using GtMathPs2::CGtV2d;
using GtMathPs2::CGtV4d;
static inline void dispatch_2d() { b3host::call_direct<void, 0x0021A4F0u, &::b3gen_0021A4F0>(); }
static inline CGtV4d func_00218D00_inl1(const CGtV4d &c, CGtV4d k)
{
    u_long128 t;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(k.mData); b3asm::Q _o2 = b3asm::gpr_in(c.mData); _eS.vf[1] = _o1; _eS.vf[2] = _o2; _eS.vf[1] = b3asm::vmul<15>(_eS.vf[1], _eS.vf[2], b3asm::bc<3>(_eS.vf[1])); _o0 = _eS.vf[1]; b3asm::gpr_out(t, _o0); } while (0);
    return CGtV4d(t);
}
static inline CGtV4d func_00218D00_inl2(CGtV4d a, const CGtV4d &b)
{
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(a.mData); b3asm::Q _o1 = b3asm::vf_in(b.mData); _o0 = b3asm::vadd<15>(_o0, _o0, _o1); b3asm::vf_out(a.mData, _o0); } while (0);
    return CGtV4d(a.mData);
}
static inline ps2f func_00218D00_inl3(ps2f v)
{
    union { ps2f f; int u; } h;
    union { ps2f f; int u; } s;
    h.f = 0.5f;
    s.f = v;
    h.u = h.u | (s.u & 0x80000000);
    return (ps2f)(int)(v + h.f);
}
static inline b3host::ps2_ulong func_00218D00_inl4(const CGtV2d *p)
{
    const unsigned int *w = b3host::pcast<const unsigned int>(p);
    return b3host::icast<b3host::ps2_ulong>(w[1]) << 32 | w[0];
}
// the generated vertex loop (pair loop, then the tail), from p; returns the end
static inline b3host::ps2_ulong *vertex_loop(b3host::ps2_ulong *p, int n, const CGtV2d *pts, const CGtV2d *uvs, const CGtV4d &off,
                                             b3host::ps2_ulong z, int ox, int oy)
{
    int i = 0;
    int m2 = n - 2;
    if (0 < m2) {
        b3host::ps2_ulong m = 0xFFFFFFFFULL;
        while (i < m2) {
            b3host::ps2_ulong p0 = func_00218D00_inl4(&pts[0]);
            i += 2;
            b3host::ps2_ulong p1 = func_00218D00_inl4(&pts[1]);
            b3host::ps2_ulong t0 = func_00218D00_inl4(&uvs[0]);
            b3host::ps2_ulong t1 = func_00218D00_inl4(&uvs[1]);
            u_long128 q, v;
            b3host::ps2_ulong x;
            do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(p1); b3asm::Q _o2 = b3asm::gpr_in(p0); _o0 = b3asm::pcpyld(_o1, _o2); b3asm::gpr_out(q, _o0); } while (0);
            pts += 2;
            uvs += 2;
            do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(q); _o0 = _o1; b3asm::vf_out(v, _o0); } while (0);
            do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(v); b3asm::Q _o1 = b3asm::vf_in(off.mData); _o0 = b3asm::vadd<15>(_o0, _o0, _o1); b3asm::vf_out(v, _o0); } while (0);
            do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(v); _o0 = b3asm::vftoi<15, 4>(_o0, _o0); b3asm::vf_out(v, _o0); } while (0);
            do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(v); _o0 = _o1; _o0 = b3asm::ppach(b3asm::Q{}, _o0); b3asm::gpr_out(x, _o0); } while (0);
            b3host::ps2_ulong a = x & m;
            b3host::ps2_ulong bb = x >> 32;
            bb &= m;
            a |= z;
            do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(a); b3asm::Q _o2 = b3asm::gpr_in(t0); _o0 = b3asm::pcpyld(_o1, _o2); b3asm::gpr_out(*b3host::pcast<u_long128>(p), _o0); } while (0);
            bb |= z;
            do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(bb); b3asm::Q _o2 = b3asm::gpr_in(t1); _o0 = b3asm::pcpyld(_o1, _o2); b3asm::gpr_out(*b3host::pcast<u_long128>((p + 2)), _o0); } while (0);
            p += 4;
        }
    }
    while (i < n) {
        b3host::ps2_ulong uv = func_00218D00_inl4(uvs);
        i++;
        b3host::ps2_ulong xy = z | (b3host::icast<b3host::ps2_long>((ox + b3host::icast<int>((16.0f * pts->marValues[0])))) | b3host::icast<b3host::ps2_long>((oy + b3host::icast<int>((16.0f * pts->marValues[1])))) << 16);
        uvs++;
        pts++;
        do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(xy); b3asm::Q _o2 = b3asm::gpr_in(uv); _o0 = b3asm::pcpyld(_o1, _o2); b3asm::gpr_out(*b3host::pcast<u_long128>(p), _o0); } while (0);
        p += 2;
    }
    return p;
}
// the loop through the memo (the first caller's thread only; else straight)
static inline b3host::ps2_ulong *memo_loop(b3host::ps2_ulong *p, int n, const CGtV2d *pts, const CGtV2d *uvs, const CGtV4d &off,
                                           b3host::ps2_ulong z, int ox, int oy)
{
    using namespace b3native::hot::stripmemo;
    ++g_st.loops;
    g_st.vall += std::uint64_t(n > 0 ? n : 0);
    if (n <= 0) return vertex_loop(p, n, pts, uvs, off, z, ox, oy);
    if (n > kMaxN) {
        ++g_st.longer;
        return vertex_loop(p, n, pts, uvs, off, z, ox, oy);
    }
    Key k;
    k.n = n;
    std::memcpy(k.off, &off, 16);
    k.z = z;
    k.ox = ox;
    k.oy = oy;
    const std::size_t bytes = 8u * std::size_t(n);
    std::unique_ptr<Slot>& sp = g_slot[key_hash(k, pts, uvs) % std::uint32_t(kSlots)];
    if (sp && sp->used && key_eq(sp->key, k) && std::memcmp(sp->pts, pts, bytes) == 0 && std::memcmp(sp->uvs, uvs, bytes) == 0) {
        ++g_st.hits;
        g_st.vhit += std::uint64_t(n);
        if (g_mode == 2) {   // the check: the generated loop runs (kept), its bytes compared with the memo's
            b3host::ps2_ulong *e = vertex_loop(p, n, pts, uvs, off, z, ox, oy);
            ++g_st.hit_checked;
            if (std::memcmp(p, sp->out, 2 * bytes) != 0) {
                ++g_st.hit_bad;
                if (g_printed < 12) {
                    ++g_printed;
                    std::printf("[b3native] STRIPMEMO check: hit %llu differs (n %d)\n", (unsigned long long)g_st.hits, n);
                }
            }
            return e;
        }
        std::memcpy(p, sp->out, 2 * bytes);
        return p + 2 * n;
    }
    ++g_st.misses;
    b3host::ps2_ulong *e = vertex_loop(p, n, pts, uvs, off, z, ox, oy);
    if (!sp) sp.reset(new (std::nothrow) Slot);
    if (sp) {
        sp->used = true;
        sp->key = k;
        std::memcpy(sp->pts, pts, bytes);
        std::memcpy(sp->uvs, uvs, bytes);
        std::memcpy(sp->out, p, 2 * bytes);
    }
    return e;
}
// 0x00218D00
void flat_tex(const CGtV4d colour, const CGtV2d &pos, int n, const CGtV2d *pts, const CGtV2d *uvs)
{
    int ox = (b3host::guest_global<int>(0x004E2908u)) + b3host::icast<int>(func_00218D00_inl3(16.0f * pos.marValues[0]));
    int oy = (b3host::guest_global<int>(0x004E290Cu)) + b3host::icast<int>(func_00218D00_inl3(16.0f * pos.marValues[1]));
    CGtV4d c = func_00218D00_inl1(colour, (b3host::guest_global<CGtV4d>(0x004B9BB0u)));
    if (511 - b3host::icast<int>(((b3host::icast<unsigned int>(((b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)) + 1)) - b3host::icast<unsigned int>((b3host::guest_global<b3host::gp<u_long128>>(0x004E1950u)))) >> 4)) < n + 5) {
        dispatch_2d();
    }
    u_long128 i0;
    b3host::ps2_ulong h, b;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(c.mData); _o0 = b3asm::vftoi<15, 0>(_o0, _o1); b3asm::vf_out(i0, _o0); } while (0);
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(i0); _o0 = _o1; _o0 = b3asm::ppach(b3asm::Q{}, _o0); b3asm::gpr_out(h, _o0); } while (0);
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(h); _o0 = b3asm::ppacb(b3asm::Q{}, _o1); b3asm::gpr_out(b, _o0); } while (0);
    bool fresh;
    if ((b3host::guest_global<int>(0x004E28E0u)) != 6 || (b | 0x3F80000000000000ULL) != (b3host::guest_global<b3host::ps2_ulong>(0x004E28E8u))) {
        if ((b3host::icast<int>((b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u))) & 0xF) != 0) {
            (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)) = (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)) + 1;
        }
        (b3host::guest_global<int>(0x004E28E0u)) = 6;
        b3host::ps2_ulong rgbaq = b | 0x3F80000000000000ULL;
        b3host::ps2_ulong *p = (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u));
        (b3host::guest_global<b3host::ps2_ulong>(0x004E28E8u)) = rgbaq;
        *b3host::pcast<u_long128>(p) = (b3host::guest_global<u_long128>(0x0067CDB0u));
        p[2] = (&b3host::guest_global<b3host::ps2_ulong>(0x0067CDC0u))[6];
        p[3] = rgbaq;
        (b3host::pcast<u_long128>(p))[2] = (&b3host::guest_global<u_long128>(0x0067CE10u))[6];
        (b3host::guest_global<b3host::gp<unsigned int>>(0x004E28DCu)) = b3host::pcast<unsigned int>((p + 4));
        (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)) = (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)) + 6;
        fresh = true;
    } else {
        fresh = false;
    }
    if (fresh) {
        *(b3host::guest_global<b3host::gp<unsigned int>>(0x004E28DCu)) += n;
    } else {
        *(b3host::guest_global<b3host::gp<unsigned int>>(0x004E28DCu)) += n + 2;
        b3host::ps2_ulong uv = func_00218D00_inl4(uvs);
        n--;
        b3host::ps2_ulong xy = b3host::icast<b3host::ps2_ulong>((b3host::guest_global<int>(0x004E2900u))) << 32 | (b3host::icast<b3host::ps2_long>((ox + b3host::icast<int>((16.0f * pts->marValues[0])))) | b3host::icast<b3host::ps2_long>((oy + b3host::icast<int>((16.0f * pts->marValues[1])))) << 16);
        uvs++;
        pts++;
        *b3host::pcast<u_long128>((b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u))) = (b3host::pcast<u_long128>((b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u))))[-1];
        u_long128 *q = b3host::pcast<u_long128>((b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)));
        (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)) = b3host::pcast<b3host::ps2_ulong>((q + 1));
        u_long128 v;
        do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(xy); b3asm::Q _o2 = b3asm::gpr_in(uv); _o0 = b3asm::pcpyld(_o1, _o2); b3asm::gpr_out(v, _o0); } while (0);
        q[1] = v;
        q[2] = v;
        (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)) = (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)) + 4;
    }
    ps2f py = pos.marValues[1];
    ps2f px = pos.marValues[0];
    CGtV4d o = CGtV4d(px, py, px, py);
    CGtV4d off = func_00218D00_inl2(o, *b3host::pcast<const CGtV4d>(&(b3host::guest_global<u_long128>(0x0067CD90u))));
    b3host::ps2_ulong *p = (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u));
    b3host::ps2_ulong z = b3host::icast<b3host::ps2_ulong>((b3host::guest_global<int>(0x004E2900u))) << 32;
    p = memo_loop(p, n, pts, uvs, off, z, ox, oy);
    (b3host::guest_global<b3host::gp<b3host::ps2_ulong>>(0x004E28D8u)) = p;
}
// the guest-ABI wrapper (as b3gen_00218D00)
void flat_tex_wrapper(b3host::gp<void> a0, b3host::gp<void> a1, int a2, b3host::gp<void> a3, b3host::gp<void> a4) {
    flat_tex(*a0.cast<::GtMathPs2::CGtV4d>(), *a1.cast<const CGtV2d>(), a2, a3.cast<const CGtV2d>(), a4.cast<const CGtV2d>());
}
}  // namespace b3n_ftx

namespace b3native::hot {
namespace {
using namespace stripmemo;
unsigned g_every = 64;
int g_ref = 0;
const b3host::HostThread* g_owner = nullptr;
shadow::Counts g_counts{"STRIPMEMO", "STRIPMEMO", "dataflow/thread/-/-/-", &stripmemo_mode};

inline void ftx_native(const CallArgs& a, CallResult& r) { b3host::native_entry<&b3n_ftx::flat_tex_wrapper>(a, r); }

// 0x218D00 Gt2dRenderer::RenderTriStripFlatTex(colour, pos, n, pts, uvs) (void)
void ftx_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_counts;
    ++c.calls;
    ++g_st.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    if constexpr (kDataflow) {
        ++c.refused[1];
        ++g_st.refused;
        next(a, r);
        return;
    }
    const b3host::HostThread* t = b3host::host_thread();
    if (!g_owner) g_owner = t;
    if (t != g_owner) [[unlikely]] {
        ++c.refused[2];
        ++g_st.refused;
        next(a, r);
        return;
    }
    if (g_mode == 2 && c.calls % g_every == 0) [[unlikely]] {
        if (!detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_ref, 300000u, [&](CallResult& rn) { ftx_native(a, rn); }))
            return;
        ++c.skipped;
    }
    ++c.native;
    ++g_st.native;
    ftx_native(a, r);
}
}  // namespace

int stripmemo_mode() {
    if (g_mode < 0) g_mode = shadow::env_mode("B3NATIVE_STRIPMEMO");
    return g_mode;
}
void stripmemo_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_STRIPMEMO_CHECK_EVERY", 64);
        std::printf("[b3native] STRIPMEMO (B3NATIVE_STRIPMEMO %d; CRASH-CPU cut 3): Gt2dRenderer::RenderTriStripFlatTex 0x218D00 with its "
                    "vertex loop memoised (%d slots, up to %d vertices; the inputs compared in full)%s%s\n",
                    stripmemo_mode(), kSlots, kMaxN, kDataflow ? " (B3_DATAFLOW build: every call refused)" : "",
                    stripmemo_mode() == 2 ? "; the check: every hit against the generated loop (kept), whole guest RAM every "
                                            "B3NATIVE_STRIPMEMO_CHECK_EVERY-th call" : "");
        if (stripmemo_mode() == 2) std::printf("[b3native] STRIPMEMO check: RAM every %u-th call\n", g_every);
        return true;
    }();
    (void)once;
}
void stripmemo_counters(std::uint64_t vblank) {
    const Stats& s = g_st;
    const Stats& l = g_last;
    if (s.calls == l.calls && s.calls != 0) return;
    int slots = 0;
    for (const auto& p : g_slot) slots += p ? 1 : 0;
    const std::uint64_t dl = s.loops - l.loops;
    std::printf("[b3native] STRIPMEMO at VBlank %llu (B3NATIVE_STRIPMEMO %d): calls %llu (+%llu), native %llu, refused %llu; loops +%llu: hits "
                "+%llu, misses +%llu, longer than %d +%llu; vertices +%llu, from the memo +%llu (%.0f %%); slots %d of %d; hit check %llu, "
                "differ %llu; RAM check %llu, differ %llu, not checked %llu\n",
                (unsigned long long)vblank, g_mode, (unsigned long long)s.calls, (unsigned long long)(s.calls - l.calls),
                (unsigned long long)s.native, (unsigned long long)s.refused, (unsigned long long)dl,
                (unsigned long long)(s.hits - l.hits), (unsigned long long)(s.misses - l.misses), kMaxN,
                (unsigned long long)(s.longer - l.longer), (unsigned long long)(s.vall - l.vall), (unsigned long long)(s.vhit - l.vhit),
                s.vall > l.vall ? 100.0 * double(s.vhit - l.vhit) / double(s.vall - l.vall) : 0.0, slots, kSlots,
                (unsigned long long)s.hit_checked, (unsigned long long)s.hit_bad, (unsigned long long)g_counts.checks,
                (unsigned long long)g_counts.differ, (unsigned long long)g_counts.skipped);
    g_last = s;
}
void register_stripmemo(std::vector<Fn>& out) {
    out.push_back({kFlatTex, "FlatTexMemo", &ftx_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
