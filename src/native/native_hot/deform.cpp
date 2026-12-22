// native_hot/deform.cpp -- native mode, CRASH-N: the vehicle deformation's nearest-point leaf made native (see hot.h).
//   FindPointNearestTo  0x3DA920 CB3VehicleDeform::FindPointNearestTo(self, v, hull, pts, bone, out)
//   NearestPointOnHull  0x3DAA70 CB3VehicleDeform::NearestPointOnHull(hull, verts, &pos, out)
#if B3_NATIVE_MODE
#include "hot.h"
#include "shadow.h"

#include "b3gen/prelude.h"
#include "b3/GtMath.h"
#include "b3/GtMathPs2.h"

#include <cstdio>
#include <cstdlib>

namespace b3native::hot {
namespace {

constexpr gaddr kFindNearest = 0x003DA920u;
constexpr gaddr kNearestHull = 0x003DAA70u;
constexpr gaddr kNearestTri = 0x003DABE0u;
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflowDeform = true;
#else
constexpr bool kDataflowDeform = false;
#endif

template <class T> [[gnu::always_inline]] inline T* hp(gaddr a, unsigned count = 1) {
    void* p = b3host::host_pointer(a, static_cast<std::uint32_t>(sizeof(T) * (count ? count : 1u)));
    if (!p) [[unlikely]] b3host::fatal("native_hot: guest access outside RAM / scratchpad");
    return static_cast<T*>(p);
}

}  // namespace

namespace dn {
using namespace GtMathPs2;

// ---- NearestPointOnTriangle__...e5f4f8ea.cpp's helpers, verbatim ----
static inline CGtV3d func_003DABE0_inl1(const CGtV3d &a, const CGtV3d &b) { u_long128 r; do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vadd.xyz %0, %1, %2 */ _o0 = b3asm::vadd<7>(_o1, _o1, _o2); b3asm::vf_out(r, _o0); } while (0); return CGtV3d(r); }
static inline CGtV3d func_003DABE0_inl2(const CGtV3d &a, const CGtV3d &b) { u_long128 r; do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vsub.xyz %0, %1, %2 */ _o0 = b3asm::vsub<7>(_o1, _o1, _o2); b3asm::vf_out(r, _o0); } while (0); return CGtV3d(r); }
static inline CGtV3d func_003DABE0_inl3(const CGtV3d &a, ps2f s)
{
    u_long128 sv, r;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(s); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(sv, _o0); } while (0);
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(sv); /* vmulx.xyz %0, %1, %2x */ _o0 = b3asm::vmul<7>(_o1, _o1, b3asm::bc<0>(_o2)); b3asm::vf_out(r, _o0); } while (0);
    return CGtV3d(r);
}
static inline CGtV3d func_003DABE0_inl4(const CGtV3d &a, const CGtV3d &b)
{
    u_long128 r, t;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vopmula.xyz $ACC, %1, %2 */ _eS.acc = b3asm::vopmula(_eS.acc, _o1, _o2); /* vopmsub.xyz %0, %2, %1 */ _o0 = b3asm::vopmsub(_o2, _eS.acc, _o2, _o1); b3asm::vf_out(r, _o0); } while (0);
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(r); /* qmfc2.i %0, %1 */ _o0 = _o1; b3asm::gpr_out(t, _o0); } while (0);
    return CGtV3d(t);
}
static inline ps2f func_003DABE0_inl5(u_long128 x) { ps2f f; do { auto& _eS = b3asm::state(); (void)_eS; std::uint32_t _o0 = 0; b3asm::Q _o1 = b3asm::gpr_in(x); /* mtc1 %1, %0 */ _o0 = _o1.w[0]; b3asm::fpr_out(f, _o0); } while (0); return f; }

// CB3VehicleDeform::NearestPointOnTriangle (0x3DABE0), the generated body; out a host pointer (NearestPointOnHull's pt)
static inline bool nearest_on_triangle(CGtV3d p, CGtV3d a, CGtV3d b, CGtV3d c, CGtV3d n, ps2f maxSq, CGtV3d *out)
{
    CGtV3d centre = func_003DABE0_inl3(func_003DABE0_inl1(func_003DABE0_inl1(a, b), c), 0.33333334f);
    ps2f dist = func_003DABE0_inl5(DotProduct(func_003DABE0_inl2(p, centre), n).lVector);
    if (!(dist * dist <= maxSq)) return false;
    CGtV3d d0 = func_003DABE0_inl2(a, centre);
    *out = func_003DABE0_inl2(p, func_003DABE0_inl3(n, dist));
    CGtV3d pc = func_003DABE0_inl2(*out, centre);
    CGtV3d e0, e1;
    if (func_003DABE0_inl5(DotProduct(func_003DABE0_inl4(d0, n), pc).lVector) > 0.0f) {
        if (func_003DABE0_inl5(DotProduct(func_003DABE0_inl4(func_003DABE0_inl2(b, centre), n), pc).lVector) > 0.0f) {
            e0 = b; e1 = c;
        } else {
            e0 = a; e1 = b;
        }
    } else {
        if (func_003DABE0_inl5(DotProduct(func_003DABE0_inl4(func_003DABE0_inl2(c, centre), n), pc).lVector) > 0.0f) {
            e0 = c; e1 = a;
        } else {
            e0 = b; e1 = c;
        }
    }
    CGtV3d edge = func_003DABE0_inl2(e1, e0);
    if (func_003DABE0_inl5(DotProduct(func_003DABE0_inl2(*out, e0), edge).lVector) <= 0.0f) {
        *out = e0;
        return true;
    }
    if (!(func_003DABE0_inl5(DotProduct(func_003DABE0_inl2(*out, e1), edge).lVector) < 0.0f)) {
        *out = e1;
        return true;
    }
    CGtV3d m = func_003DABE0_inl4(n, edge);
    m.Normalise();
    ps2f d = func_003DABE0_inl5(DotProduct(func_003DABE0_inl2(*out, e0), m).lVector);
    if (d > 0.0f) *out = func_003DABE0_inl2(*out, func_003DABE0_inl3(m, d));
    return true;
}

// ---- NearestPointOnHull__...c931c84d.cpp's helpers, verbatim ----
static inline ps2f sqrtf(ps2f x) { return b3fp::sqrt(x); }   /* decomp2host T16: sqrt.s */
static inline u_long128 v241_one() { u_long128 o, one; do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; /* vaddw.x %0, $vf0, $vf0w */ _o0 = b3asm::vadd<1>(b3asm::vf0(), b3asm::vf0(), b3asm::bc<3>(b3asm::vf0())); b3asm::vf_out(o, _o0); } while (0); do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(o); /* qmfc2.i %0, %1 */ _o0 = _o1; b3asm::gpr_out(one, _o0); } while (0); return one; }
static inline ps2f v241_sqlen(CGtV3d v)
{
    u_long128 one = v241_one();
    u_long128 m, d;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(v.mData); /* vmul.xyz %0, %1, %1 */ _o0 = b3asm::vmul<7>(_o1, _o1, _o1); /* vadday.x $ACC, %0, %0y */ _eS.acc = b3asm::vadd<1>(_eS.acc, _o0, b3asm::bc<1>(_o0)); b3asm::vf_out(m, _o0); } while (0);
    u_long128 w;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = {}; b3asm::Q _o2 = b3asm::gpr_in(one); b3asm::Q _o3 = b3asm::vf_in(m); /* qmtc2.i %2, %1 */ _o1 = _o2; /* vmaddz.x %1, %1, %3z */ _o1 = b3asm::vmadd<1>(_o1, _eS.acc, _o1, b3asm::bc<2>(_o3)); /* qmfc2.i %0, %1 */ _o0 = _o1; b3asm::gpr_out(d, _o0); b3asm::vf_out(w, _o1); } while (0);
    return XAxisType(d);
}

// the hull as NearestPointOnHull reads it (UnkStruct_003DAA70_1)
struct HullF {
    gaddr field_0;              // unsigned char[3][] face vertex indices
    gaddr field_4;              // CGtV3d[] face normals
    unsigned char pad_8[0x11];
    unsigned char field_19;     // face count
};
static_assert(offsetof(HullF, field_19) == 0x19);

// the face loop's inputs as host pointers, taken before anything runs: 0 ok, 2 outside RAM / scratchpad, 3 misaligned
// (the refusal reasons: the generated function runs)
struct Faces {
    const unsigned char *idx = nullptr;
    const CGtV3d *n = nullptr;
    const CGtV3d *verts = nullptr;
    int nf = 0;
};
static inline int faces_of(gaddr hull_a, gaddr verts_a, Faces &f)
{
    const HullF *h = static_cast<const HullF *>(b3host::host_pointer(hull_a, sizeof(HullF)));
    if (!h) return 2;
    f.nf = h->field_19;
    if (f.nf == 0) return 0;
    if (((h->field_4 | verts_a) & 15u) != 0) return 3;
    f.idx = static_cast<const unsigned char *>(b3host::host_pointer(h->field_0, 3u * static_cast<unsigned>(f.nf)));
    f.n = static_cast<const CGtV3d *>(b3host::host_pointer(h->field_4, 16u * static_cast<unsigned>(f.nf)));
    if (!f.idx || !f.n) return 2;
    unsigned hi = 0;
    for (int k = 0; k < 3 * f.nf; k++)
        if (f.idx[k] > hi) hi = f.idx[k];
    f.verts = static_cast<const CGtV3d *>(b3host::host_pointer(verts_a, 16u * (hi + 1u)));
    return f.verts ? 0 : 2;
}

// CB3VehicleDeform::NearestPointOnHull (0x3DAA70), the generated body: *out (host) written when a face is near
static inline ps2f nearest_on_hull(const Faces &f, CGtV3d pos, CGtV3d *out, std::uint32_t c_tri)
{
    CGtV3d pc = pos;
    ps2f best = 3.4028235e38f;
    CGtV3d bestPt;
    const unsigned char *idx = f.idx;
    const CGtV3d *n = f.n;
    for (int i = 0; i < f.nf; i++) {
        CGtV3d pt;
        const bool hit = nearest_on_triangle(pc, f.verts[idx[0]], f.verts[idx[1]], f.verts[idx[2]], *n, best, &pt);
        charge(c_tri);   // call_direct's charge of NearestPointOnTriangle's row, after its body
        if (hit) {
            ps2f d = v241_sqlen(pc - pt);
            if (d < best) {
                bestPt = pt;
                best = d;
            }
        }
        idx += 3;
        n++;
    }
    if (best < 3.4028235e38f) {
        ps2f r = sqrtf(best);
        *out = bestPt;
        return r;
    }
    return 3.4028235e38f;
}

// ---- B3VehicleDeform_003DA920.cpp ----
struct H {   // UnkStruct_003DA920_h
    unsigned char pad_0[0x8];
    unsigned char field_8;
    unsigned char field_9;
    unsigned char pad_A[2];
};
static_assert(sizeof(H) == 0xC);
struct HullB {   // UnkStruct_003DA920_hull
    unsigned char pad_0[0x10];
    gaddr field_10;             // H[]
    unsigned char pad_14[4];
    unsigned char field_18;
};
struct Body {   // UnkStruct_003DA920_b
    unsigned char pad_0[0xE80];
    CGtV3d field_E80;
    CGtV3d field_E90;
};
static_assert(offsetof(Body, field_E90) == 0xE90);

static inline u_long128 func_003DA920_inl1(const CGtV3d *v, const Body *b)
{
    u_long128 m;
    u_long128 d;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(b->field_E90.mData); b3asm::Q _o2 = b3asm::vf_in(b->field_E80.mData); /* vsub.xyz %0, %2, %1 */ _o0 = b3asm::vsub<7>(_o2, _o2, _o1); b3asm::vf_out(d, _o0); } while (0);
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(v->mData); b3asm::Q _o2 = b3asm::vf_in(d); /* vmul.xyz %0, %1, %2 */ _o0 = b3asm::vmul<7>(_o1, _o1, _o2); b3asm::vf_out(m, _o0); } while (0);
    return m;
}

// the call's operands, taken before anything is written
struct FindArgs {
    const Body *b = nullptr;
    const CGtV3d *v = nullptr;
    gaddr hull = 0, pts = 0;
    int bone = 0;
    CGtV3d *out = nullptr;
};

// CB3VehicleDeform::FindPointNearestTo (0x3DA920), the generated body
static inline void find_point_nearest_to(const FindArgs &t, const Faces &f, std::uint32_t c_tri, std::uint32_t c_hull)
{
    const Body *b = t.b;
    u_long128 m = func_003DA920_inl1(t.v, b);
    u_long128 p;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(b -> field_E90 . mData); b3asm::Q _o2 = b3asm::vf_in(m); /* vadd.xyz %0, %1, %2 */ _o0 = b3asm::vadd<7>(_o1, _o1, _o2); b3asm::vf_out(p, _o0); } while (0) ;
    CGtV3d pos(p);
    if (t.bone == 8) {
        nearest_on_hull(f, pos, t.out, c_tri);
        charge(c_hull);   // NearestPointOnHull's row, after its body (call_direct)
        return;
    }
    const HullB *hull = hp<HullB>(t.hull);
    ps2f best = 3.402823466e+38f;
    int bi = -1;
    unsigned char n = hull->field_18;
    if (n != 0) {
        const H *hs = hp<H>(hull->field_10, n);
        const CGtV3d *pts = hp<CGtV3d>(t.pts, n);
        for (int i = 0; i < n; i++) {
            const H *e = &hs[i];
            if ((t.bone == e->field_8) || (t.bone == e->field_9)) {
                CGtV3d dv = pts[i];
                dv -= pos;
                ps2f d = dv.GetLength();
                if (d < best) {
                    best = d;
                    bi = i;
                }
            }
        }
        if (bi >= 0) {
            *t.out = pts[bi];
            return;
        }
    }
    nearest_on_hull(f, pos, t.out, c_tri);
    charge(c_hull);
}

}  // namespace dn

namespace {

shadow::Counts g_fn{"NEAREST", "NEAREST", "dataflow/range/align/body/-", &nearest_mode};   // FindPointNearestTo
shadow::Counts g_hn{"NEAREST NearestPointOnHull", "NEAREST", "dataflow/range/align/-/-", &nearest_mode}; // NearestPointOnHull (other callers)
int g_ref = 0;   // >0: inside a check's generated run (a nested hooked call runs the generated function)

void nearest_at_exit() {
    shadow::summary(g_fn, " (end)");
    shadow::summary(g_hn, " (end)");
}

// FindPointNearestTo's operands (0: ok, else the refusal reason); the face loop's too (read-only: whichever path runs)
int find_prep(const CallArgs& a, dn::FindArgs& t, dn::Faces& f) {
    if (kDataflowDeform) return 1;
    const gaddr out_a = arg(a, 5);
    t.out = static_cast<GtMathPs2::CGtV3d*>(b3host::host_pointer(out_a, 16));
    if (!t.out) return 2;
    if (out_a & 15u) return 3;
    if (!b3host::host_pointer(arg(a, 0), 0x14)) return 4;
    const gaddr p_a = ldw(arg(a, 0) + 0x10u);
    if (!b3host::host_pointer(p_a, 0x44)) return 4;
    const gaddr b_a = ldw(p_a + 0x40u);
    t.b = static_cast<const dn::Body*>(b3host::host_pointer(b_a, sizeof(dn::Body)));
    if (!t.b) return 4;
    t.v = static_cast<const GtMathPs2::CGtV3d*>(b3host::host_pointer(arg(a, 1), 16));
    if (!t.v) return 4;
    if (((b_a | arg(a, 1)) & 15u) != 0) return 3;
    t.hull = arg(a, 2);
    t.pts = arg(a, 3);
    t.bone = iarg(a, 4);
    if (t.pts & 15u) return 3;
    if (!b3host::host_pointer(t.hull, sizeof(dn::HullB))) return 2;
    return dn::faces_of(t.hull, t.pts, f);
}

// NearestPointOnHull's operands: hull, verts, &pos, out
struct HullArgs {
    dn::Faces f;
    const GtMathPs2::CGtV3d* pos = nullptr;
    GtMathPs2::CGtV3d* out = nullptr;
};
int hull_prep(const CallArgs& a, HullArgs& t) {
    if (kDataflowDeform) return 1;
    const gaddr out_a = arg(a, 3), pos_a = arg(a, 2);
    t.out = static_cast<GtMathPs2::CGtV3d*>(b3host::host_pointer(out_a, 16));
    t.pos = static_cast<const GtMathPs2::CGtV3d*>(b3host::host_pointer(pos_a, 16));
    if (!t.out || !t.pos) return 2;
    if (((out_a | pos_a) & 15u) != 0) return 3;
    return dn::faces_of(arg(a, 0), arg(a, 1), t.f);
}

std::uint32_t cost_tri() { static const std::uint32_t c = cost_of(kNearestTri); return c; }
std::uint32_t cost_hull() { static const std::uint32_t c = cost_of(kNearestHull); return c; }

// the =2 check (shadow.h): the native on the real state (charges counted), out and the registers put back, then the
// generated function (kept); out_h the guest out (both functions' only guest write)
template <class Native>
void check(shadow::Counts& c, gaddr out_a, GtMathPs2::CGtV3d* out_h, const CallArgs& a, CallResult& r, HookEntry next,
           Native&& native) {
    b3asm::State& s = b3asm::state();
    static b3asm::State s0, sn;
    unsigned char o0[16], on[16];
    const std::uint64_t te = shadow::nb()->time_event_;
    s0 = s;
    std::memcpy(o0, out_h, 16);
    CallResult rn = r;
    std::uint64_t cost_n;
    {
        const std::uint64_t cb = shadow::nb()->cost();
        shadow::Counting counting;
        native(rn);
        cost_n = counting.counted() + (shadow::nb()->cost() - cb);
    }
    sn = s;
    std::memcpy(on, out_h, 16);
    s = s0;
    std::memcpy(out_h, o0, 16);
    ++g_ref;
    const std::uint64_t c1 = shadow::nb()->cost();
    next(a, r);
    const std::uint64_t cost_g = shadow::nb()->cost() - c1;
    --g_ref;
    if (shadow::time_event_inside(c, te)) return;
    ++c.checks;
    bool bad = shadow::check_ret(c, rn, r);
    bad |= shadow::check_cost(c, cost_n, cost_g);
    bad |= shadow::check_state(c, sn, s);
    bad |= shadow::check_bytes(c, "out byte", out_a, on, out_h, 16);
    shadow::after_check(c, bad);
}

// 0x3DA920 FindPointNearestTo(self, v, hull, pts, bone, out) (void)
void find_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_fn;
    ++c.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    dn::FindArgs t;
    dn::Faces f;
    if (const int why = find_prep(a, t, f)) [[unlikely]] {
        ++c.refused[why];
        next(a, r);
        return;
    }
    if (nearest_mode() == 2) [[unlikely]] {
        if (detail::g_counting) { ++c.skipped; next(a, r); return; }
        check(c, arg(a, 5), t.out, a, r, next, [&](CallResult&) { dn::find_point_nearest_to(t, f, cost_tri(), cost_hull()); });
        return;
    }
    ++c.native;
    dn::find_point_nearest_to(t, f, cost_tri(), cost_hull());
}

// 0x3DAA70 NearestPointOnHull(hull, verts, &pos, out): the distance in f0
void hull_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_hn;
    ++c.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    HullArgs t;
    if (const int why = hull_prep(a, t)) [[unlikely]] {
        ++c.refused[why];
        next(a, r);
        return;
    }
    if (nearest_mode() == 2) [[unlikely]] {
        if (detail::g_counting) { ++c.skipped; next(a, r); return; }
        check(c, arg(a, 3), t.out, a, r, next,
              [&](CallResult& rn) { ret_float(rn, static_cast<float>(dn::nearest_on_hull(t.f, *t.pos, t.out, cost_tri()))); });
        return;
    }
    ++c.native;
    ret_float(r, static_cast<float>(dn::nearest_on_hull(t.f, *t.pos, t.out, cost_tri())));
}

}  // namespace

int nearest_mode() {
    static const int m = shadow::env_mode("B3NATIVE_NEAREST");
    return m;
}
void nearest_announce() {
    static const bool once = [] {
        std::printf("[b3native] NEAREST (B3NATIVE_NEAREST %d): FindPointNearestTo 0x3DA920 and NearestPointOnHull 0x3DAA70 "
                    "(NearestPointOnTriangle 0x3DABE0 inline) as exact host functions%s%s\n",
                    nearest_mode(), kDataflowDeform ? " (B3_DATAFLOW build: every call refused)" : "",
                    nearest_mode() == 2 ? "; the check: the generated function kept, every call compared" : "");
        std::atexit(nearest_at_exit);
        return true;
    }();
    (void)once;
}

// deform2.cpp: GetHullPoints inline: FindPointNearestTo run directly when B3NATIVE_NEAREST is 1 and its hook is the
// entry dispatch would run -- find_entry's =1 path (its counts; a refused call is left to dispatch, which counts it)
bool nearest_direct(gaddr self, gaddr v, gaddr hull, gaddr pts, int bone, gaddr out) {
    if (nearest_mode() != 1) return false;
    static HotDirect hd;
    const b3host::NativeOverride* n = hd.get(kFindNearest, &find_entry);
    if (!n) return false;
    CallArgs a;
    const std::uint32_t regs[6] = {self, v, hull, pts, static_cast<std::uint32_t>(bone), out};
    for (unsigned k = 0; k < 6; ++k) {
        a.gpr[k].w[0] = regs[k];
        a.gpr[k].w[1] = (regs[k] & 0x80000000u) ? 0xFFFFFFFFu : 0u;
    }
    a.n_gpr = 6;
    a.sp = b3host::backend().stack_pointer();
    dn::FindArgs t;
    dn::Faces f;
    if (find_prep(a, t, f)) return false;
    ++g_fn.calls;
    ++g_fn.native;
    dn::find_point_nearest_to(t, f, cost_tri(), cost_hull());
    charge(n->cost);
    return true;
}

void register_deform(std::vector<Fn>& out) {
    // zero tolerance: the generated statements in their order (B3NATIVE_HOT_CHECK expects 0 words)
    out.push_back({kFindNearest, "FindPointNearestTo", &find_entry, false, 0.0f, 0.0f});
    out.push_back({kNearestHull, "NearestPointOnHull", &hull_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
