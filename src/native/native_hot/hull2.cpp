// Exact by construction: the generated units' own statements on the same operands in the same order -- the GtMathPs2
// header's operations
//   HullToHull 0x2B8920  CB3ConvexHullCollide::DoCollideHullToHull(params)
//   HullTris   0x2B7F70 func_002B7F70 (CollideBodyHullWithWorld's work)
#if B3_NATIVE_MODE
#include "hot.h"
#include "hull_clip.h"
#include "shadow.h"

#include "platform_vu0.h"
#include "vu0_aot_rt.h"

#include "b3gen/prelude.h"
#include "b3/GtMath.h"
#include "b3/GtMathPs2.h"

#include "b3live/core_mask.h"   // the SPEC-HULL helper's cores

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#if defined(__vita__)
#include <pthread.h>
#include <psp2/kernel/threadmgr.h>
#elif (defined(__SSE__) || defined(_M_X64)) && !defined(__arm__)
#include <xmmintrin.h>
#endif

namespace b3native::hot {
namespace {

constexpr gaddr kHullToHull = 0x002B8920u;
constexpr gaddr kBuildEdges = 0x002B87E0u;
constexpr gaddr kExitRay = 0x002B7BF0u;    // func_002B7BF0
constexpr gaddr kHullTris = 0x002B7F70u;
constexpr gaddr kThunk = 0x002BEDB0u;      // func_002BEDB0 -> func_00272EA0
constexpr gaddr kTriClip = 0x00272EA0u;    // func_00272EA0 (VU0)
constexpr gaddr kPenRay = 0x002B7DB0u;     // func_002B7DB0
constexpr gaddr kAcos = 0x0011E328u;       // acosf

struct Counts {
    std::atomic<std::uint64_t> calls{0}, fallback{0};
};
Counts g_hh, g_ht;
void stats_report() {
    std::fprintf(stderr, "hot-stats HullToHull: %llu calls, %llu to the generated function; HullTris: %llu calls, %llu to the generated function\n",
                 (unsigned long long)g_hh.calls.load(), (unsigned long long)g_hh.fallback.load(),
                 (unsigned long long)g_ht.calls.load(), (unsigned long long)g_ht.fallback.load());
}
void stats_once() {
    static const bool on = [] {
        const char* e = std::getenv("B3NATIVE_HOT_STATS");
        if (e && *e == '1') std::atexit(stats_report);
        return true;
    }();
    (void)on;
}

template <class T> [[gnu::always_inline]] inline T* arr(gaddr a, unsigned count) {
    void* p = b3host::host_pointer(a, static_cast<std::uint32_t>(sizeof(T) * (count ? count : 1u)));
    if (!p) [[unlikely]] b3host::fatal("native_hot: guest access outside RAM / scratchpad");
    return static_cast<T*>(p);
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// HullToHull: the generated unit's statements (gen/native_nm/units/DoCollideHullToHull__20CB3ConvexHullCollideFP20
// CB3HullCollideParams.cpp, B3ConvexHullCollide_002B87E0.cpp, func_002B7BF0.cpp) on host pointers
namespace hh {
using namespace GtMathPs2;

struct Hull {   // CB3ConvexHull as the three units read it
    gaddr shape;        // +0 passed on to func_002B7BF0 (not read there)
    gaddr planes;       // +4 CGtPlane[]
    gaddr verts;        // +8 CGtV3d[]
    gaddr edges;        // +C unsigned char[2][]
    unsigned char pad_10[8];
    unsigned char nverts;
    unsigned char nplanes;
    unsigned char nedges;   // +1A
};
static_assert(offsetof(Hull, nverts) == 0x18 && offsetof(Hull, nedges) == 0x1A);
struct Params {   // CB3HullCollideParams
    gaddr hullA;
    unsigned char pad_4[0x2C];
    CGtMatrix3x4 field_30;
    CGtMatrix3x4 field_70;
    unsigned char pad_B0[0x40];
    gaddr hullB;
    unsigned char pad_F4[0x2C];
    CGtMatrix3x4 field_120;
    CGtMatrix3x4 field_160;
    unsigned char pad_1A0[0x40];
    int field_1E0;
    int field_1E4;
    unsigned char pad_1E8[0x8];
    CGtV3d field_1F0;
    CGtV3d field_200;
};
static_assert(offsetof(Params, field_30) == 0x30 && offsetof(Params, hullB) == 0xF0 && offsetof(Params, field_160) == 0x160);
static_assert(offsetof(Params, field_1E4) == 0x1E4 && offsetof(Params, field_200) == 0x200);

// func_002B8920_inl1: the face of the hull nearest to a point (smallest |n.c - d|)
static inline unsigned char func_002B8920_inl1(const CGtPlane * planes, unsigned char n, CGtV3d c)
{
    unsigned char lnBest = 0;
    ps2f lrBest = GtMath::Abs(DotProduct(planes[0].Normal(), c) - planes[0].Distance());
    for (unsigned char i = 1; i < n; i++) {
        ps2f d = GtMath::Abs(DotProduct(planes[i].Normal(), c) - planes[i].Distance());
        if (d < lrBest) {
            lrBest = d;
            lnBest = i;
        }
    }
    return lnBest;
}

// CB3ConvexHullCollide::BuildClippedEdgeList(out, n, pl, h, vtx) (pl by value; h's vertices / edges host arrays)
static inline void build_edges(CGtV3d *out, unsigned *n, CGtV3d pl, unsigned char nv, const CGtV3d *hv, unsigned char ne,
                               const unsigned char (*he)[2], CGtV3d *vtx)
{
    ps2f d[28];
    unsigned char i;
    u_long128 pv = pl.mData;
    for (i = 0; i < nv; i++) {
        d[i] = DotProduct(CGtV3d(pv), hv[i]);
    }
    *n = 0;
    for (i = 0; i < ne; i++) {
        unsigned char a = he[i][0];
        unsigned char b = he[i][1];
        if (d[a] < 0.0f) continue;
        if (d[b] < 0.0f) continue;
        out[(*n)++] = vtx[a];
        out[(*n)++] = vtx[b];
    }
}

// (the three helpers below without the dead `auto& _eS = b3asm::state(); (void)_eS;` the translation opens each asm
// statement with: they read and write locals only, and SPEC-HULL's helper thread runs them)
static inline WAxisType func_002B7BF0_inl1(WAxisType a, ps2f f)
{
    u_long128 s, r;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(f); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(s, _o0); } while (0);
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.lVector); b3asm::Q _o2 = b3asm::vf_in(s); /* vsubx.w %0, %1, %2x */ _o0 = b3asm::vsub<8>(_o1, _o1, b3asm::bc<0>(_o2)); b3asm::vf_out(r, _o0); } while (0);
    return WAxisType(r);
}
static inline CGtV3d func_002B7BF0_inl2(const CGtV3d &a, const CGtV3d &b) { u_long128 t; do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vsub.xyz %0, %1, %2 */ _o0 = b3asm::vsub<7>(_o1, _o1, _o2); b3asm::vf_out(t, _o0); } while (0); return CGtV3d(t); }
static inline CGtV3d func_002B7BF0_inl3(const CGtV3d &a, const CGtV3d &b) { u_long128 t; do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vadd.xyz %0, %1, %2 */ _o0 = b3asm::vadd<7>(_o1, _o1, _o2); b3asm::vf_out(t, _o0); } while (0); return CGtV3d(t); }
// func_002B7BF0(out, n, hull, planes, pos, dir): the face the ray from pos along dir leaves through, and the distance
static inline ps2f exit_ray(int *out, unsigned char n, const CGtPlane *planes, CGtV3d pos, CGtV3d dir)
{
    CGtV3d p = pos;
    ps2f d[44];
    CGtV3d cur = dir * 100.0f;
    cur += p;
    *out = -1;
    for (int i = 0; i < n; i++) {
        d[i] = DotProduct(cur, planes[i].Normal());
        if (!(d[i] < planes[i].Distance())) {
            *out = i;
            ps2f e = DotProduct(p, planes[i].Normal());
            if (!(e < planes[i].Distance())) return 0.005f;
            ps2f diff = d[i] - e;
            if (!(GtMath::Abs(diff) <= 0.0001f)) {
                CGtV3d v = func_002B7BF0_inl2(cur, p);
                ps2f t = b3host::ee_div(func_002B7BF0_inl1(planes[i].Distance(), e), diff);
                cur = func_002B7BF0_inl3(p, v * t);
            }
        }
    }
    if (*out < 0) {
        *out = 0;
        return 0.005f;
    }
    ps2f len = func_002B7BF0_inl2(p, cur).GetLength();
    if (len < 0.005f) len = 0.005f;
    return len;
}

// The native's environment: where the ping-pong buffers are, where the charges go, which asm state the clips use, the
// callees' costs.
struct Costs {
    std::uint32_t build, hull, ray, plane;
};
// the callees' costs (B3HOT_COST's statics: the game thread only)
static inline Costs game_costs() {
    return Costs{B3HOT_COST(kBuildEdges), B3HOT_COST(hullclip::kClipHull), B3HOT_COST(kExitRay), B3HOT_COST(hullclip::kClipPlane)};
}
struct HullIn {   // one hull's arrays as host pointers (guest RAM, or a snapshot) and its counts
    const CGtPlane *planes;
    const CGtV3d *verts;
    const unsigned char (*edges)[2];
    unsigned char nv, np, ne;
};
static inline HullIn hull_in(const Hull *h) {
    return HullIn{arr<CGtPlane>(h->planes, h->nplanes), arr<CGtV3d>(h->verts, h->nverts),
                  arr<const unsigned char[2]>(h->edges, h->nedges), h->nverts, h->nplanes, h->nedges};
}
struct GuestEnv {
    b3asm::State &s;
    Costs c;
    // ClipEdgesByHull on the host frame + its own cost (dispatch's charge after the call)
    unsigned clip(CGtV3d *out, const CGtV3d *in, unsigned n_in, const CGtPlane *planes, unsigned n_planes) {
        const unsigned k = hullclip::clip_hull_on(hullclip::qp(hullclip::kPingPong, 2u * hullclip::kPingPongN),
                                                  [](std::uint32_t x) { ::b3native::hot::charge(x); }, c.plane,
                                                  reinterpret_cast<b3asm::Q*>(out), reinterpret_cast<const b3asm::Q*>(in), n_in,
                                                  reinterpret_cast<const b3asm::Q*>(planes), n_planes, s, nullptr);
        ::b3native::hot::charge(c.hull);
        return k;
    }
    void charge(std::uint32_t x) { ::b3native::hot::charge(x); }
};
// at most 2 BuildClippedEdgeList + 44 + 44 ClipEdgesByPlane + 2 ClipEdgesByHull + 2 func_002B7BF0 charges a call
constexpr unsigned kMaxCharges = 96;
struct HostEnv {
    b3asm::State &s;
    Costs c;
    b3asm::Q *buf;                 // 2 x kPingPongN, buffer b at buf + b * kPingPongN
    unsigned ext[2];               // the points written into each buffer (hull_clip.h)
    std::uint32_t *ch;             // kMaxCharges
    unsigned nch = 0;
    std::uint64_t sum = 0;
    bool dots = false;             // some ClipEdgesByPlane ran a DotProduct: vf1 and ACC.x written
    void charge(std::uint32_t x) {
        if (nch < kMaxCharges) ch[nch] = x;
        ++nch;
        sum += x;
    }
    unsigned clip(CGtV3d *out, const CGtV3d *in, unsigned n_in, const CGtPlane *planes, unsigned n_planes) {
        // ClipEdgesByHull's first ClipEdgesByPlane tests every input pair; the later ones run only after it kept 2+
        // points
        if (n_in) dots = true;
        const unsigned k = hullclip::clip_hull_on(buf, [this](std::uint32_t x) { charge(x); }, c.plane, reinterpret_cast<b3asm::Q*>(out),
                                                  reinterpret_cast<const b3asm::Q*>(in), n_in, reinterpret_cast<const b3asm::Q*>(planes),
                                                  n_planes, s, ext);
        charge(c.hull);
        return k;
    }
};

// DoCollideHullToHull's body after the size test, on any environment
template <class Env>
static inline void hh_body(Env &env, Params *p, const HullIn &A, const HullIn &B, CallResult &r) {
    const unsigned char npA = A.np, npB = B.np;
    const CGtPlane *lpPlanesA = A.planes;
    const CGtV3d *lpVertsA = A.verts;
    const CGtPlane *lpPlanesB = B.planes;
    const CGtV3d *lpVertsB = B.verts;
    const unsigned char (*eA)[2] = A.edges;
    const unsigned char (*eB)[2] = B.edges;

    CGtMatrix3x4 lAToB;
    lAToB = p->field_30 * p->field_160;
    CGtMatrix3x4 lBToA;
    lBToA = p->field_120 * p->field_70;
    CGtV3d lAInB(TransformPoint(p->field_160, p->field_30.mPos));
    CGtV3d lBInA(TransformPoint(p->field_70, p->field_120.mPos));
    alignas(16) CGtV3d laVertsB[22];
    alignas(16) CGtV3d laVertsA[22];
    TransformPoints(lAToB, laVertsA, lpVertsA, A.nv);
    TransformPoints(lBToA, laVertsB, lpVertsB, B.nv);

    alignas(16) CGtV3d laEdges[120];
    // laPoints[64], then the arena's lnEdges slot and lDir, then the arena beyond (see the head)
    alignas(16) CGtV3d pts[64 + 2 + 120];
    CGtV3d (&laPoints)[64 + 2 + 120] = pts;
    unsigned int &lnEdges = *reinterpret_cast<unsigned int*>(&pts[64]);
    CGtV3d &lDir = pts[65];
    lDir = lBInA;
    lDir.Normalise();
    build_edges(laEdges, &lnEdges, lDir, A.nv, lpVertsA, A.ne, eA, laVertsA);
    env.charge(env.c.build);
    unsigned int lnFromA = env.clip(laPoints, laEdges, lnEdges, lpPlanesB, npB);
    lDir = lAInB;
    lDir.Normalise();
    build_edges(laEdges, &lnEdges, lDir, B.nv, lpVertsB, B.ne, eB, laVertsB);
    env.charge(env.c.build);
    unsigned int lnFromB = env.clip(&laPoints[lnFromA], laEdges, lnEdges, lpPlanesA, npA);
    unsigned int lnPoints = lnFromA + lnFromB;
    if (lnPoints < 2) {
        ret_int(r, 0);
        return;
    }
    int i;
    for (i = 0; i < b3host::icast<int>(lnFromA); i++)
        laPoints[i] = TransformPoint(p->field_120, laPoints[i]);
    unsigned int lnRest = lnPoints - lnFromA;
    for (i = 0; i < b3host::icast<int>(lnRest); i++)
        laPoints[lnFromA + i] = TransformPoint(p->field_30, laPoints[lnFromA + i]);
    CGtV3d lMin = laPoints[0];
    CGtV3d lMax = laPoints[0];
    for (i = 1; i < b3host::icast<int>(lnPoints); i++) {
        lMin = Min(lMin, laPoints[i]);
        lMax = Max(lMax, laPoints[i]);
    }
    CGtV3d lContact = (lMin + lMax) * 0.5f;
    CGtV3d lContactA(TransformPoint(p->field_70, lContact));
    CGtV3d lContactB(TransformPoint(p->field_160, lContact));
    unsigned char lnFaceA = func_002B8920_inl1(lpPlanesA, npA, lContactA);
    CGtV3d lNormalA = TransformVector(p->field_30, lpPlanesA[lnFaceA].Normal());
    unsigned char lnFaceB = func_002B8920_inl1(lpPlanesB, npB, lContactB);
    CGtV3d lNormal = lNormalA - TransformVector(p->field_120, lpPlanesB[lnFaceB].Normal());
    if (lNormal.GetSquaredLength() < 2.3283064e-10f) {
        ret_int(r, 0);
        return;
    }
    lNormal.Normalise();
    p->field_200 = lContact;
    p->field_1F0 = lNormal;

    int lnExitA = 0;
    int lnExitB = 0;
    exit_ray(&lnExitA, npA, lpPlanesA, lContactA, lBInA);
    env.charge(env.c.ray);
    exit_ray(&lnExitB, npB, lpPlanesB, lContactB, lAInB);
    env.charge(env.c.ray);
    XAxisType lDotA = DotProduct(lContactA, lpPlanesA[lnExitA].Normal());
    XAxisType lDotB = DotProduct(lContactB, lpPlanesB[lnExitB].Normal());
    ps2f lrDepthA = (lpPlanesA[lnExitA].Distance() - lDotA);
    ps2f lrDepthB = (lpPlanesB[lnExitB].Distance() - lDotB);
    if (lrDepthA < 0.0f)
        lrDepthA = 0.0f;
    if (lrDepthB < 0.0f)
        lrDepthB = 0.0f;
    CGtV3d lPushA = lpPlanesA[lnExitA].Normal() * -lrDepthA;
    CGtV3d lPushB = lpPlanesB[lnExitB].Normal() * -lrDepthB;
    p->field_30.mPos += TransformVector(p->field_30, lPushA);
    p->field_120.mPos += TransformVector(p->field_120, lPushB);
    p->field_1E4 = 1;
    ret_int(r, 1);
}

static void do_collide_hull_to_hull(const CallArgs& a, CallResult& r, HookEntry next) {
    stats_once();
    g_hh.calls.fetch_add(1, std::memory_order_relaxed);
    Params *p = arr<Params>(arg(a, 0), 1);
    const Hull *hA = arr<Hull>(p->hullA, 1);
    const Hull *hB = arr<Hull>(p->hullB, 1);
    // the generated frame's sizes (laVerts[22], laEdges[120], func_002B7BF0's d[44], BuildClippedEdgeList's d[28])
    if (hA->nverts > 22 || hB->nverts > 22 || hA->nedges > 60 || hB->nedges > 60 || hA->nplanes > 44 || hB->nplanes > 44) {
        g_hh.fallback.fetch_add(1, std::memory_order_relaxed);
        next(a, r);
        return;
    }
    GuestEnv env{b3asm::state(), game_costs()};
    const HullIn A = hull_in(hA);
    const HullIn B = hull_in(hB);
    hh_body(env, p, A, B, r);
}
}  // namespace hh

// ---------------------------------------------------------------------------------------------------------------------
// HullToHull's whole effect as data (used by HullMemo and SPEC-HULL).
//   - the return (v0);
//   - on the contact path (return 1) the params' field_200, field_1F0, field_30.mPos, field_120.mPos, field_1E4;
//   - the ping-pong buffers D_01E84A00[b][0 .. ext[b])
//   - the asm state, and only through ClipEdgesByHull's stores of vf1 / vf2 / ACC
//   - the virtual time: each callee's static cost in the native's order (hot::charge).
namespace res {
using b3asm::Q;
using namespace GtMathPs2;
constexpr unsigned kPP = 2u * hullclip::kPingPongN;

struct alignas(16) Result {
    std::uint32_t v0[2] = {0, 0};
    bool contact = false, dots = false, isect = false;
    int f1E4 = 0;
    unsigned ext[2] = {0, 0};
    unsigned nch = 0;              // the charges (ch: the first kMaxCharges)
    std::uint64_t sum = 0;         // their sum
    Q f200{}, f1F0{}, pos30{}, pos120{};
    Q vf1{}, vf2{}, acc{};         // the asm state the clips left (valid by dots / isect)
    std::uint32_t ch[hh::kMaxCharges];
    Q pp[kPP];                     // buffer b at pp + b * kPingPongN, [0, ext[b]) written
};

// the native on host inputs (any thread, under the game thread's float control word): `prm` a host copy of the params
// that the run writes (pass a scratch copy), the hulls' arrays read only, `s` a scratch asm state
inline void compute(Result &R, hh::Params *prm, const hh::HullIn &A, const hh::HullIn &B, const hh::Costs &c, b3asm::State &s) {
    s.vf[2].w[2] = 1u;   // the crossing marker: ClipEdgesByPlane's only vf2 write (qmtc2 of t) leaves lane z 0
    hh::HostEnv env{s, c, R.pp, {0u, 0u}, R.ch};
    CallResult rr{};
    hh::hh_body(env, prm, A, B, rr);
    R.v0[0] = rr.v0.w[0];
    R.v0[1] = rr.v0.w[1];
    R.contact = rr.v0.w[0] == 1u;
    if (R.contact) {
        std::memcpy(&R.f200, &prm->field_200, 16);
        std::memcpy(&R.f1F0, &prm->field_1F0, 16);
        std::memcpy(&R.pos30, &prm->field_30.mPos, 16);
        std::memcpy(&R.pos120, &prm->field_120.mPos, 16);
        R.f1E4 = prm->field_1E4;
    }
    R.ext[0] = env.ext[0];
    R.ext[1] = env.ext[1];
    R.nch = env.nch;
    R.sum = env.sum;
    R.dots = env.dots;
    R.isect = s.vf[2].w[2] == 0u;
    R.vf1 = s.vf[1];
    R.vf2 = s.vf[2];
    R.acc = s.acc;
}

// the result can be applied now: no check's counting run, and no time event inside its charges
inline bool fits(std::uint64_t sum) {
    if (detail::g_counting) return false;
    b3host::NativeBackend *b = shadow::nb();
    return !b->on_time || b->cost() + sum < b->time_event_;
}

// the writes onto given targets (the guest's, or the check's copies)
inline void put(const Result &R, hh::Params *p, Q *buf, b3asm::State &s, CallResult &r) {
    if (R.ext[0]) std::memcpy(buf, R.pp, 16u * R.ext[0]);
    if (R.ext[1]) std::memcpy(buf + hullclip::kPingPongN, R.pp + hullclip::kPingPongN, 16u * R.ext[1]);
    if (R.contact) {
        std::memcpy(&p->field_200, &R.f200, 16);
        std::memcpy(&p->field_1F0, &R.f1F0, 16);
        std::memcpy(&p->field_30.mPos, &R.pos30, 16);
        std::memcpy(&p->field_120.mPos, &R.pos120, 16);
        p->field_1E4 = R.f1E4;
    }
    if (R.dots) {
        s.vf[1] = R.vf1;
        s.acc.w[0] = R.acc.w[0];
    }
    if (R.isect) {
        s.vf[2] = R.vf2;
        s.acc.w[1] = R.acc.w[1];
        s.acc.w[2] = R.acc.w[2];
    }
    r.v0.w[0] = R.v0[0];
    r.v0.w[1] = R.v0[1];
}
// the call done from the result (fits() true): the charges, then the writes
inline void apply(const Result &R, hh::Params *p, CallResult &r) {
    ::b3native::hot::charge(static_cast<std::uint32_t>(R.sum));
    put(R, p, hullclip::qp(hullclip::kPingPong, kPP), b3asm::state(), r);
}

// the check (B3NATIVE_SPEC_HULL=2, B3NATIVE_HULL_MEMO_CHECK=1): the call run live (charged as always; the live run
// stands) and compared with what apply() would have left
inline void check_live(shadow::Counts &c, const Result &R, const CallArgs &a, CallResult &r, HookEntry next) {
    hh::Params *p = arr<hh::Params>(arg(a, 0), 1);
    Q *buf = hullclip::qp(hullclip::kPingPong, kPP);
    b3asm::State &s = b3asm::state();
    static b3asm::State sp;
    alignas(16) static unsigned char pp[sizeof(hh::Params)];
    static Q bp[kPP];
    sp = s;
    std::memcpy(pp, p, sizeof pp);
    std::memcpy(bp, buf, sizeof bp);
    CallResult rp = r;
    put(R, reinterpret_cast<hh::Params*>(pp), bp, sp, rp);
    const std::uint64_t c0 = shadow::nb()->cost();
    hh::do_collide_hull_to_hull(a, r, next);
    const std::uint64_t dc = shadow::nb()->cost() - c0;
    ++c.checks;
    bool bad = shadow::check_ret(c, rp, r);
    bad |= shadow::check_cost(c, R.sum, dc);
    bad |= shadow::check_state(c, sp, s);
    bad |= shadow::check_bytes(c, "params byte", arg(a, 0), pp, p, sizeof pp);
    bad |= shadow::check_bytes(c, "ping-pong byte", hullclip::kPingPong, bp, buf, sizeof bp);
    shadow::after_check(c, bad);
}
}  // namespace res

// ---------------------------------------------------------------------------------------------------------------------
// HullMemo: HullToHull's native with an exact input-keyed memo.
namespace hm {
using namespace GtMathPs2;
constexpr unsigned kSets = 64, kWays = 2, kKeyMax = 4096;

struct Entry {
    std::uint64_t hash = 0, used = 0;
    bool valid = false;
    std::vector<unsigned char> key;
    std::unique_ptr<res::Result> R;
};
Entry *g_tab = nullptr;
std::uint64_t g_tick = 0;
struct MemoCounts {
    std::uint64_t calls = 0, hits = 0, misses = 0, live = 0;
} g_mc;
int g_check = 0;
int memo_mode() { return g_check ? 2 : 1; }
shadow::Counts g_memo_c{"HULL_MEMO", "HULL_MEMO_CHECK", "-/-/-/-/-", &memo_mode};

void memo_report() {
    std::fprintf(stderr, "hot-stats HullMemo: %llu calls, %llu hits, %llu misses, %llu run live (a time event inside, or a check's counting run); "
                 "hull-memo check %llu, differ %llu\n",
                 (unsigned long long)g_mc.calls, (unsigned long long)g_mc.hits, (unsigned long long)g_mc.misses,
                 (unsigned long long)g_mc.live, (unsigned long long)g_memo_c.checks, (unsigned long long)g_memo_c.differ);
}

alignas(16) unsigned char g_key[kKeyMax];
unsigned g_keyn = 0;
[[gnu::always_inline]] inline void put(const void *p, unsigned n) {
    std::memcpy(g_key + g_keyn, p, n);
    g_keyn += n;
}
inline void put_hull(const hh::Hull *h) {
    const unsigned char c[4] = {h->nverts, h->nplanes, h->nedges, 0};
    put(c, 4);
    if (h->nplanes) put(arr<unsigned char>(h->planes, 16u * h->nplanes), 16u * h->nplanes);
    if (h->nverts) put(arr<unsigned char>(h->verts, 16u * h->nverts), 16u * h->nverts);
    if (h->nedges) put(arr<unsigned char>(h->edges, 2u * h->nedges), 2u * h->nedges);
}
inline std::uint64_t hash_key() {
    while (g_keyn & 7u) g_key[g_keyn++] = 0;
    std::uint64_t h = 0x243F6A8885A308D3ull;
    for (unsigned i = 0; i < g_keyn; i += 8) {
        std::uint64_t w;
        std::memcpy(&w, g_key + i, 8);
        h = (h ^ w) * 0x9E3779B97F4A7C15ull;
        h ^= h >> 29;
    }
    return h;
}

// the Result from the live inputs (the params copied: the run writes its copy; the hulls read in place)
void fill(res::Result &R, const hh::Params *p, const hh::Hull *hA, const hh::Hull *hB) {
    alignas(16) static unsigned char prm[sizeof(hh::Params)];
    static b3asm::State scratch;
    std::memcpy(prm, p, sizeof prm);
    res::compute(R, reinterpret_cast<hh::Params*>(prm), hh::hull_in(hA), hh::hull_in(hB), hh::game_costs(), scratch);
}

void hull_memo(const CallArgs& a, CallResult& r, HookEntry next) {
    if (!g_tab) [[unlikely]] {
        g_tab = new Entry[kSets * kWays];
        const char *e = std::getenv("B3NATIVE_HULL_MEMO_CHECK");
        g_check = (e && *e == '1') ? 1 : 0;
        const char *st = std::getenv("B3NATIVE_HOT_STATS");
        if (st && *st == '1') std::atexit(memo_report);
    }
    ++g_mc.calls;
    hh::Params *p = arr<hh::Params>(arg(a, 0), 1);
    const hh::Hull *hA = arr<hh::Hull>(p->hullA, 1);
    const hh::Hull *hB = arr<hh::Hull>(p->hullB, 1);
    if (hA->nverts > 22 || hB->nverts > 22 || hA->nedges > 60 || hB->nedges > 60 || hA->nplanes > 44 || hB->nplanes > 44) {
        hh::do_collide_hull_to_hull(a, r, next);   // the generated function (the native's own fallback)
        return;
    }
    g_keyn = 0;
    put(&p->field_30, sizeof(CGtMatrix3x4));
    put(&p->field_70, sizeof(CGtMatrix3x4));
    put(&p->field_120, sizeof(CGtMatrix3x4));
    put(&p->field_160, sizeof(CGtMatrix3x4));
    put_hull(hA);
    put_hull(hB);
    const std::uint64_t h = hash_key();
    Entry *set = &g_tab[(h % kSets) * kWays];
    Entry *hit = nullptr;
    for (unsigned w = 0; w < kWays; ++w)
        if (set[w].valid && set[w].hash == h && set[w].key.size() == g_keyn && std::memcmp(set[w].key.data(), g_key, g_keyn) == 0)
            hit = &set[w];
    if (hit) {
        ++g_mc.hits;
        hit->used = ++g_tick;
    } else {
        ++g_mc.misses;
        // an invalid way, else the least recently used
        Entry *e = !set[0].valid ? &set[0] : !set[1].valid ? &set[1] : set[0].used <= set[1].used ? &set[0] : &set[1];
        e->valid = false;
        if (!e->R) e->R.reset(new res::Result);
        fill(*e->R, p, hA, hB);
        e->key.assign(g_key, g_key + g_keyn);
        e->hash = h;
        e->used = ++g_tick;
        e->valid = true;
        hit = e;
    }
    const res::Result &R = *hit->R;
    if (!res::fits(R.sum)) {
        ++g_mc.live;
        hh::do_collide_hull_to_hull(a, r, next);
        return;
    }
    if (g_check) {
        res::check_live(g_memo_c, R, a, r, next);
        return;
    }
    res::apply(R, p, r);
}
}  // namespace hm

// ---------------------------------------------------------------------------------------------------------------------
// B3NATIVE_SPEC_HULL=1/2, default 0; needs B3NATIVE_HULL=1: the pile-up's hull pair tests computed ahead on a helper
// thread.
//   Queue: a port hook on CollideAndRespondPair 0x1B7220 (above RESPOND's when that is on; it only looks, then calls
//   down). At the pair loop's first call (the pair at CB3PhysicsManager +0xE6210; the sweep and the world collision are
//   done) every pair whose CollideAndRespondPair will reach BodyBodyResponse's CollideBodyHulls (the arms as the
//   generated unit: not traffic / race car vs race car / prop, after its a / b swap; not the box test, not a linked
//   trailer) gets a job: a snapshot, copied by the game thread
//   fills its params -- body a's matrix *(+0x204) and +0x70, body b's the same (the params' field_30 / 70 / 120 / 160),
//   both hulls (+0x208): counts, planes, vertices, edges.
//   Helper (one thread, B3NATIVE_SPEC_HULL_CORE default "23", B3NATIVE_SPEC_HULL_PRIO_AT default the game thread's + 1,
//   under the game thread's float control word): takes the queued job of the lowest pair not yet reached and runs
//   res::compute on the snapshot: host buffers only, never guest RAM, nothing global.
//   Refresh: at each later pair's call, the bodies the previous pair's response may have moved or deformed (both of its
//   bodies when it collided, +0x2C, and a type-4 body's trailer +0x2424)
//   B3NATIVE_SPEC_HULL_WAIT_US, default 150); otherwise the native runs here (a queued job taken back).
namespace sp {
using b3asm::Q;
constexpr gaddr kCollidePair = 0x001B7220u;
constexpr gaddr kPairs = 0x000E6210u;       // CB3PhysicsManager::field_E6210: CB3CollidingPair[256]
constexpr gaddr kPairCount = 0x000E9210u;   // CB3PhysicsManager::field_E9210
constexpr unsigned kPairSize = 0x30, kMaxPairs = 256, kMaxJobs = 64;
enum : int { kFree = 0, kQueued, kRunning, kDone, kTaken, kHeld };

struct alignas(16) Job {
    std::atomic<int> st{kFree};
    int pair = -1;
    gaddr bodyA = 0, bodyB = 0, hullA = 0, hullB = 0;
    bool consumed = false, dirty = false;   // the game thread's
    bool ok = false;                        // the helper's Result complete (written before kDone)
    alignas(16) unsigned char prm[sizeof(hh::Params)];   // the params as CollideBodyHulls fills them
    unsigned char cA[4] = {}, cB[4] = {};   // nverts, nplanes, nedges
    alignas(16) unsigned char pA[44 * 16], vA[22 * 16], eA[60 * 2];
    alignas(16) unsigned char pB[44 * 16], vB[22 * 16], eB[60 * 2];
    res::Result R;
};

int g_mode = 0;
bool g_hooked = false;                     // the pair hook is in the hook set
Job *g_jobs = nullptr;
int g_job_of[kMaxPairs];                   // a pair's job (-1: none)
int g_njobs_gt = 0;                        // the game thread's count of this step's jobs
int g_pair = -1;                           // the current pair (-1: none)
gaddr g_mgr = 0;
hh::Costs g_costs{};
std::uint64_t g_wait_limit_ns = 150000;
shadow::Counts g_chk{"SPEC_HULL", "SPEC_HULL", "-/-/-/-/-", &spec_hull_mode};
struct SpecCounts {
    std::uint64_t steps = 0, calls = 0, hits = 0, not_started = 0, late = 0, changed = 0, event = 0, nojob = 0;
    std::uint64_t queued = 0, requeued = 0, over = 0, wait_ns = 0, held_running = 0;
    // KEEP (exact) and the Jacobi modes 3 / 4
    std::uint64_t kept = 0, stale_used = 0, stale_moved = 0, stale_hull = 0, chk = 0, chk_contact = 0, chk_ok = 0;
    double chk_pos = 0, chk_f200 = 0, chk_f1f0 = 0, stale_max = 0;
} g_sc;
int g_threads_want = 1;   // B3NATIVE_SPEC_HULL_THREADS (1..3)
bool g_keep = false;      // B3NATIVE_SPEC_HULL_KEEP: a touched job whose inputs did not change keeps its result
float g_tol = 0.02f;      // B3NATIVE_SPEC_HULL_TOL: mode 3 / 4's largest matrix element change accepted

// the helper's side
std::mutex g_mu;
std::condition_variable g_cv;
std::atomic<unsigned> g_seq{0};
std::atomic<int> g_idle{0};   // helpers waiting (CRASH60: up to 3 helpers)
std::atomic<int> g_cur{0}, g_njobs{0};
std::atomic<std::uintptr_t> g_fpc{0};
std::atomic<std::uint64_t> g_helper_ns{0}, g_helper_runs{0};
bool g_thread = false;
int g_nthreads = 0;
#if defined(__vita__)
int g_base_prio = 0;
#endif

std::uintptr_t fp_read() {
#if defined(__arm__) && defined(__ARM_FP) && (defined(__GNUC__) || defined(__clang__))
    std::uint32_t v;
    __asm__ __volatile__("vmrs %0, fpscr" : "=r"(v) : : "memory");
    return v & ~std::uint32_t{0x9F};   // the control bits, not the sticky flags
#elif (defined(__SSE__) || defined(_M_X64)) && !defined(__arm__)
    return _mm_getcsr() & ~0x3Fu;
#else
    return 0;
#endif
}
void fp_write(std::uintptr_t v) {
#if defined(__arm__) && defined(__ARM_FP) && (defined(__GNUC__) || defined(__clang__))
    const std::uint32_t w = std::uint32_t(v);
    __asm__ __volatile__("vmsr fpscr, %0" : : "r"(w) : "memory");
#elif (defined(__SSE__) || defined(_M_X64)) && !defined(__arm__)
    _mm_setcsr(unsigned(v));
#else
    (void)v;
#endif
}

[[gnu::always_inline]] inline const unsigned char *hp(gaddr a, std::uint32_t n) {
    return a ? static_cast<const unsigned char*>(b3host::host_pointer(a, n)) : nullptr;
}
[[gnu::always_inline]] inline std::uint32_t ld32(const unsigned char *p) {
    std::uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

inline hh::HullIn job_hull(const unsigned char *c, const unsigned char *pl, const unsigned char *vt, const unsigned char *ed) {
    return hh::HullIn{reinterpret_cast<decltype(hh::HullIn::planes)>(pl), reinterpret_cast<decltype(hh::HullIn::verts)>(vt),
                      reinterpret_cast<const unsigned char (*)[2]>(ed), c[0], c[1], c[2]};
}

void helper_place() {
#if defined(__vita__)
    unsigned mask = b3live::core_spec(std::getenv("B3NATIVE_SPEC_HULL_CORE"), "23").mask;
    if (mask && sceKernelChangeThreadCpuAffinityMask(SCE_KERNEL_THREAD_ID_SELF, int(mask)) < 0) {
        const unsigned alt = (mask & 0x80000u) ? ((mask & ~0x80000u) | 0x40000u) : 0u;
        mask = alt && sceKernelChangeThreadCpuAffinityMask(SCE_KERNEL_THREAD_ID_SELF, int(alt)) >= 0 ? alt : 0u;
    }
    int want = g_base_prio + 1;
    if (const char *e = std::getenv("B3NATIVE_SPEC_HULL_PRIO_AT"); e && *e) want = std::atoi(e);
    if (want >= 64 && want <= 191) sceKernelChangeThreadPriority(SCE_KERNEL_THREAD_ID_SELF, want);
    char ctext[16];
    std::printf("[b3native] SPEC_HULL helper: core %s, priority %d (the game thread's %d)\n", b3live::core_text(mask, ctext),
                sceKernelGetThreadCurrentPriority(), g_base_prio);
    std::fflush(stdout);
    b3live::thread_label("spechull");
#endif
}

void helper_run() {
    helper_place();
    b3asm::State *scratch = new b3asm::State;
    alignas(16) unsigned char prm[sizeof(hh::Params)];   // (each helper its own: CRASH60 up to 3)
    unsigned seen = 0;
    for (;;) {
        {
            std::unique_lock<std::mutex> l(g_mu);
            g_idle.fetch_add(1);
            g_cv.wait(l, [&] { return g_seq.load() != seen; });
            g_idle.fetch_sub(1);
            seen = g_seq.load();
        }
        fp_write(g_fpc.load());
        for (;;) {
            const int cur = g_cur.load(std::memory_order_acquire);
            const int n = g_njobs.load(std::memory_order_acquire);
            Job *job = nullptr;
            for (int k = 0; k < n && !job; ++k) {
                Job &j = g_jobs[k];
                if (j.st.load(std::memory_order_acquire) != kQueued || j.pair < cur) continue;
                int q = kQueued;
                if (j.st.compare_exchange_strong(q, kRunning, std::memory_order_acq_rel)) job = &j;
            }
            if (!job) break;
            const auto t0 = std::chrono::steady_clock::now();
            std::memcpy(prm, job->prm, sizeof prm);
            res::compute(job->R, reinterpret_cast<hh::Params*>(prm), job_hull(job->cA, job->pA, job->vA, job->eA),
                         job_hull(job->cB, job->pB, job->vB, job->eB), g_costs, *scratch);
            job->ok = true;
            g_helper_ns.fetch_add(std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count()),
                                  std::memory_order_relaxed);
            g_helper_runs.fetch_add(1, std::memory_order_relaxed);
            job->st.store(kDone, std::memory_order_release);
        }
    }
}

void start_thread() {
#if defined(__vita__)
    g_base_prio = sceKernelGetThreadCurrentPriority();
#endif
    for (int i = 0; i < g_threads_want; ++i) {   // CRASH60: B3NATIVE_SPEC_HULL_THREADS helpers (default 1)
#if defined(__vita__)
        pthread_attr_t at;
        pthread_attr_init(&at);
        pthread_attr_setstacksize(&at, std::size_t{128} << 10);
        pthread_t th;
        if (pthread_create(&th, &at, [](void*) -> void* { helper_run(); return nullptr; }, nullptr) == 0) {
            pthread_detach(th);
            ++g_nthreads;
        }
        pthread_attr_destroy(&at);
#else
        std::thread(helper_run).detach();
        ++g_nthreads;
#endif
    }
    g_thread = g_nthreads > 0;
    if (!g_thread) std::printf("[b3native] SPEC_HULL: the helper thread was refused (every call runs the native here)\n");
}

// the helper woken (new or requeued jobs)
void wake() {
    g_seq.fetch_add(1);
    if (g_idle.load() > 0) {
        { std::lock_guard<std::mutex> l(g_mu); }
        g_cv.notify_all();
    }
}

// a hull's bytes the native reads, copied (false: outside RAM or over the native's sizes)
bool snap_hull(gaddr h, unsigned char *c, unsigned char *pl, unsigned char *vt, unsigned char *ed) {
    const auto *hd = reinterpret_cast<const hh::Hull*>(hp(h, sizeof(hh::Hull)));
    if (!hd || hd->nverts > 22 || hd->nedges > 60 || hd->nplanes > 44) return false;
    c[0] = hd->nverts;
    c[1] = hd->nplanes;
    c[2] = hd->nedges;
    if (hd->nplanes) {
        const unsigned char *s = hp(hd->planes, 16u * hd->nplanes);
        if (!s) return false;
        std::memcpy(pl, s, 16u * hd->nplanes);
    }
    if (hd->nverts) {
        const unsigned char *s = hp(hd->verts, 16u * hd->nverts);
        if (!s) return false;
        std::memcpy(vt, s, 16u * hd->nverts);
    }
    if (hd->nedges) {
        const unsigned char *s = hp(hd->edges, 2u * hd->nedges);
        if (!s) return false;
        std::memcpy(ed, s, 2u * hd->nedges);
    }
    return true;
}
// the job's snapshot from its bodies, as CollideBodyHulls will fill the params (j.bodyA / bodyB set; the job not the
// helper's: kFree or kHeld)
bool snap(Job &j) {
    const unsigned char *bA = hp(j.bodyA, 0x20C), *bB = hp(j.bodyB, 0x20C);
    if (!bA || !bB) return false;
    const unsigned char *mA = hp(ld32(bA + 0x204), 64), *mB = hp(ld32(bB + 0x204), 64);
    if (!mA || !mB) return false;
    j.hullA = ld32(bA + 0x208);
    j.hullB = ld32(bB + 0x208);
    auto *P = reinterpret_cast<hh::Params*>(j.prm);
    P->hullA = j.hullA;
    P->hullB = j.hullB;
    std::memcpy(&P->field_30, mA, 64);
    std::memcpy(&P->field_70, bA + 0x70, 64);
    std::memcpy(&P->field_120, mB, 64);
    std::memcpy(&P->field_160, bB + 0x70, 64);
    return snap_hull(j.hullA, j.cA, j.pA, j.vA, j.eA) && snap_hull(j.hullB, j.cB, j.pB, j.vB, j.eB);
}
bool same_hull(const hh::Hull *h, const unsigned char *c, const unsigned char *pl, const unsigned char *vt, const unsigned char *ed) {
    if (h->nverts != c[0] || h->nplanes != c[1] || h->nedges != c[2]) return false;
    if (h->nplanes && std::memcmp(arr<unsigned char>(h->planes, 16u * h->nplanes), pl, 16u * h->nplanes) != 0) return false;
    if (h->nverts && std::memcmp(arr<unsigned char>(h->verts, 16u * h->nverts), vt, 16u * h->nverts) != 0) return false;
    if (h->nedges && std::memcmp(arr<unsigned char>(h->edges, 2u * h->nedges), ed, 2u * h->nedges) != 0) return false;
    return true;
}
// the live inputs equal the snapshot (every byte the native reads)
bool same(const Job &j, const hh::Params *p, const hh::Hull *hA, const hh::Hull *hB) {
    const auto *P = reinterpret_cast<const hh::Params*>(j.prm);
    static_assert(offsetof(hh::Params, field_70) == 0x70 && offsetof(hh::Params, field_120) == 0x120);
    if (std::memcmp(&p->field_30, &P->field_30, 128) != 0 || std::memcmp(&p->field_120, &P->field_120, 128) != 0) return false;
    return same_hull(hA, j.cA, j.pA, j.vA, j.eA) && same_hull(hB, j.cB, j.pB, j.vB, j.eB);
}

// CollideAndRespondPair's arm for the pair (the generated unit's tests): the bodies BodyBodyResponse hands
// CollideBodyHulls (after the pair's swap); false: another arm, the box test or a linked trailer
bool predict(gaddr pr, gaddr &bodyA, gaddr &bodyB) {
    const unsigned char *P = hp(pr, kPairSize);
    if (!P) return false;
    const unsigned char *A = hp(ld32(P + 0x24), 0x10), *B = hp(ld32(P + 0x28), 0x10);
    if (!A || !B) return false;
    int ta = static_cast<signed char>(A[0]), tb = static_cast<signed char>(B[0]);
    if (ta == 8 || tb == 8) return false;
    auto veh = [](int t) { return unsigned(t) < 3u || t == 4 || t == 6 || t == 7; };
    gaddr va = ld32(A + 0xC), vb = ld32(B + 0xC);
    const unsigned char *VA = hp(va, 0x214), *VB = hp(vb, 0x214);
    if (!VA || !VB) return false;
    bool swap = false;
    if ((veh(ta) && tb == 3) || (veh(tb) && ta == 3)) return false;   // VehicleTrafficResponse / BodyTrafficResponse
    if (unsigned(ta) < 3u && unsigned(tb) < 3u) {
        if (VA[0x210] == 0 && VB[0x210] == 0) return false;            // RaceCarRaceCarResponse
        if (VB[0x210] == 0) swap = true;
    } else if ((veh(ta) && tb == 5) || (veh(tb) && ta == 5)) {
        return false;                                                   // the prop box test
    } else if (veh(ta) && veh(tb)) {
        if (unsigned(tb) < 3u) swap = true;
    } else {
        return false;
    }
    if (swap) {
        std::swap(va, vb);
        std::swap(VA, VB);
        std::swap(ta, tb);
    }
    const unsigned char *box = hp(0x004EB903u, 1);   // D_004EB903: BodyBodyResponse's box test when both +0x20C are 1
    if (box && *box != 0 && VA[0x20C] == 1 && VB[0x20C] == 1) return false;
    if (ta == 4 && tb == 4) {
        const unsigned char *l = hp(va + 0x2424u, 4);
        if (l && ld32(l) == vb) return false;                           // a and its trailer
    }
    bodyA = va;
    bodyB = vb;
    return true;
}

void report(const char *when) {
    const std::uint64_t runs = g_helper_runs.load(), ns = g_helper_ns.load();
    std::printf("[b3native] SPEC_HULL (B3NATIVE_SPEC_HULL %d)%s: %llu steps, %llu hull calls in the pair loops: %llu hits (%.1f%%); "
                "run here: %llu not started, %llu late (still running after the wait), %llu inputs changed since the snapshot, "
                "%llu a time event inside, %llu no job; jobs %llu queued, %llu queued again, %llu over the %u slots; helper %llu runs, "
                "%.1f ms (%.1f us a run); the game thread waited %.1f ms\n",
                g_mode, when, (unsigned long long)g_sc.steps, (unsigned long long)g_sc.calls, (unsigned long long)g_sc.hits,
                g_sc.calls ? 100.0 * double(g_sc.hits) / double(g_sc.calls) : 0.0, (unsigned long long)g_sc.not_started,
                (unsigned long long)g_sc.late, (unsigned long long)g_sc.changed, (unsigned long long)g_sc.event,
                (unsigned long long)g_sc.nojob, (unsigned long long)g_sc.queued, (unsigned long long)g_sc.requeued,
                (unsigned long long)g_sc.over, kMaxJobs, (unsigned long long)runs, double(ns) / 1e6,
                runs ? double(ns) / 1e3 / double(runs) : 0.0, double(g_sc.wait_ns) / 1e6);
    std::printf("[b3native] SPEC_HULL CRASH60%s: %d helpers, KEEP %d (jobs kept %llu), TOL %.3f: stale results used %llu (moved max %.4f), "
                "moved over TOL %llu, hull changed %llu; check (=4): %llu compared, contact differs %llu, same %llu, max error: "
                "positions %.5f, field_200 %.5f, field_1F0 %.5f\n",
                when, g_nthreads, g_keep ? 1 : 0, (unsigned long long)g_sc.kept, double(g_tol), (unsigned long long)g_sc.stale_used,
                g_sc.stale_max, (unsigned long long)g_sc.stale_moved, (unsigned long long)g_sc.stale_hull, (unsigned long long)g_sc.chk,
                (unsigned long long)g_sc.chk_contact, (unsigned long long)g_sc.chk_ok, g_sc.chk_pos, g_sc.chk_f200, g_sc.chk_f1f0);
    if (g_mode == 2) shadow::summary(g_chk, when);
}

// the job slots and the helper thread(s), once: at the pair loop's first call, or with FIRST-USE F9
// (B3NATIVE_SPEC_HULL_EARLY=1, default 0) at the hook's install (the start)
bool g_costs_read = false;
void init_once() {
    if (g_jobs) return;
    {
        g_jobs = new Job[kMaxJobs];
        if (const char *e = std::getenv("B3NATIVE_SPEC_HULL_WAIT_US"); e && *e) g_wait_limit_ns = std::uint64_t(std::atoll(e)) * 1000u;
        if (const char *e = std::getenv("B3NATIVE_SPEC_HULL_THREADS"); e && *e) g_threads_want = std::atoi(e);
        g_threads_want = g_threads_want < 1 ? 1 : g_threads_want > 3 ? 3 : g_threads_want;
        if (const char *e = std::getenv("B3NATIVE_SPEC_HULL_KEEP"); e && *e) g_keep = *e == '1';
        if (const char *e = std::getenv("B3NATIVE_SPEC_HULL_TOL"); e && *e) g_tol = float(std::atof(e));
        if (!(g_tol >= 0.0f) || g_tol > 1.0f) g_tol = 0.02f;
        start_thread();
        std::printf("[b3native] SPEC_HULL: %d helper thread(s), KEEP %d, mode %d%s\n", g_nthreads, g_keep ? 1 : 0, g_mode,
                    g_mode >= 3 ? " (Jacobi: the pair loop's start poses; a later pair's moved bodies within TOL accepted)" : "");
    }
}
// the pair loop's first call: the step's jobs
void build(gaddr mgr) {
    if (!g_costs_read) [[unlikely]] {
        init_once();
        g_costs = hh::game_costs();
        g_costs_read = true;
    }
    // the last step's jobs retired (a running one finished first: its slot is about to be written)
    for (int k = 0; k < g_njobs_gt; ++k) {
        Job &j = g_jobs[k];
        int q = kQueued;
        if (!j.st.compare_exchange_strong(q, kFree, std::memory_order_acq_rel) && q == kRunning) {
            ++g_sc.held_running;
            while (j.st.load(std::memory_order_acquire) == kRunning) {
            }
        }
        j.st.store(kFree, std::memory_order_release);
    }
    g_njobs.store(0, std::memory_order_release);
    g_mgr = mgr;
    ++g_sc.steps;
    if ((g_sc.steps & 127u) == 0) report("");
    const unsigned char *cnt = hp(mgr + kPairCount, 4);
    int n = cnt ? static_cast<int>(ld32(cnt)) : 0;
    if (n < 0) n = 0;
    if (n > int(kMaxPairs)) n = int(kMaxPairs);
    int nj = 0;
    for (int i = 0; i < int(kMaxPairs); ++i) g_job_of[i] = -1;
    for (int i = 0; i < n; ++i) {
        gaddr ba = 0, bb = 0;
        if (!predict(mgr + kPairs + gaddr(i) * kPairSize, ba, bb)) continue;
        if (nj == int(kMaxJobs)) {
            ++g_sc.over;
            continue;
        }
        Job &j = g_jobs[nj];
        j.pair = i;
        j.bodyA = ba;
        j.bodyB = bb;
        j.consumed = false;
        j.dirty = false;
        j.ok = false;
        if (!snap(j)) continue;
        g_job_of[i] = nj++;
        ++g_sc.queued;
        j.st.store(kQueued, std::memory_order_release);
    }
    g_njobs_gt = nj;
    g_cur.store(0, std::memory_order_release);
    g_fpc.store(fp_read());
    g_njobs.store(nj, std::memory_order_release);
    if (nj && g_thread) wake();
}

// CRASH60: a job's snapshot against its bodies now: 2 every input equal (its result is still the call's), 1 the hulls
// equal but a pose moved, 0 a hull changed (or unreadable)
int unchanged(const Job &j) {
    const unsigned char *bA = hp(j.bodyA, 0x20C), *bB = hp(j.bodyB, 0x20C);
    if (!bA || !bB || ld32(bA + 0x208) != j.hullA || ld32(bB + 0x208) != j.hullB) return 0;
    const hh::Hull *hA = arr<hh::Hull>(j.hullA, 1), *hB = arr<hh::Hull>(j.hullB, 1);
    if (!same_hull(hA, j.cA, j.pA, j.vA, j.eA) || !same_hull(hB, j.cB, j.pB, j.vB, j.eB)) return 0;
    const unsigned char *mA = hp(ld32(bA + 0x204), 64), *mB = hp(ld32(bB + 0x204), 64);
    if (!mA || !mB) return 0;
    const auto *P = reinterpret_cast<const hh::Params*>(j.prm);
    return std::memcmp(&P->field_30, mA, 64) == 0 && std::memcmp(&P->field_70, bA + 0x70, 64) == 0 &&
                   std::memcmp(&P->field_120, mB, 64) == 0 && std::memcmp(&P->field_160, bB + 0x70, 64) == 0
               ? 2
               : 1;
}
// CRASH60 Jacobi: the largest change of the params' four matrices against the snapshot (bit-equal lanes 0; NaN: huge)
float moved_by(const Job &j, const hh::Params *p) {
    const auto *P = reinterpret_cast<const hh::Params*>(j.prm);
    float m = 0.0f;
    const unsigned char *live[4] = {reinterpret_cast<const unsigned char*>(&p->field_30), reinterpret_cast<const unsigned char*>(&p->field_70),
                                    reinterpret_cast<const unsigned char*>(&p->field_120), reinterpret_cast<const unsigned char*>(&p->field_160)};
    const unsigned char *snap[4] = {reinterpret_cast<const unsigned char*>(&P->field_30), reinterpret_cast<const unsigned char*>(&P->field_70),
                                    reinterpret_cast<const unsigned char*>(&P->field_120), reinterpret_cast<const unsigned char*>(&P->field_160)};
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < 16; ++i) {
            if (std::memcmp(live[k] + 4 * i, snap[k] + 4 * i, 4) == 0) continue;
            float a, b;
            std::memcpy(&a, live[k] + 4 * i, 4);
            std::memcpy(&b, snap[k] + 4 * i, 4);
            const float d = std::fabs(a - b);
            if (!(d <= 1e30f)) return 1e30f;
            if (d > m) m = d;
        }
    return m;
}
// the positions' change (live - snapshot) of field_30 / field_120 (lanes x y z)
void pos_delta(const Job &j, const hh::Params *p, float d30[3], float d120[3]) {
    const auto *P = reinterpret_cast<const hh::Params*>(j.prm);
    float a[4], b[4];
    std::memcpy(a, &p->field_30.mPos, 16);
    std::memcpy(b, &P->field_30.mPos, 16);
    for (int k = 0; k < 3; ++k) d30[k] = a[k] - b[k];
    std::memcpy(a, &p->field_120.mPos, 16);
    std::memcpy(b, &P->field_120.mPos, 16);
    for (int k = 0; k < 3; ++k) d120[k] = a[k] - b[k];
}
// CRASH60 Jacobi (=3): the snapshot's result applied to a pair whose bodies moved (within TOL) since
void stale_apply(const Job &j, hh::Params *p, CallResult &r) {
    float d30[3], d120[3];
    pos_delta(j, p, d30, d120);
    res::apply(j.R, p, r);
    if (!j.R.contact) return;
    float o[4];
    std::memcpy(o, &p->field_30.mPos, 16);
    for (int k = 0; k < 3; ++k) o[k] += d30[k];
    std::memcpy(&p->field_30.mPos, o, 16);
    std::memcpy(o, &p->field_120.mPos, 16);
    for (int k = 0; k < 3; ++k) o[k] += d120[k];
    std::memcpy(&p->field_120.mPos, o, 16);
}
// =4: what stale_apply would leave against the live native's (which stands)
void stale_check(const Job &j, const CallArgs &a, CallResult &r, HookEntry next, hh::Params *p) {
    float d30[3], d120[3];
    pos_delta(j, p, d30, d120);
    float p30[4], p120[4], f200[4], f1f0[4];
    std::memcpy(p30, &j.R.pos30, 16);
    std::memcpy(p120, &j.R.pos120, 16);
    std::memcpy(f200, &j.R.f200, 16);
    std::memcpy(f1f0, &j.R.f1F0, 16);
    for (int k = 0; k < 3; ++k) {
        p30[k] += d30[k];
        p120[k] += d120[k];
    }
    hh::do_collide_hull_to_hull(a, r, next);
    ++g_sc.chk;
    const bool live = r.v0.w[0] == 1u;
    if (live != j.R.contact) {
        ++g_sc.chk_contact;
        return;
    }
    ++g_sc.chk_ok;
    if (!live) return;
    float l30[4], l120[4], l200[4], l1f0[4];
    std::memcpy(l30, &p->field_30.mPos, 16);
    std::memcpy(l120, &p->field_120.mPos, 16);
    std::memcpy(l200, &p->field_200, 16);
    std::memcpy(l1f0, &p->field_1F0, 16);
    for (int k = 0; k < 4; ++k) {
        if (k < 3) g_sc.chk_pos = std::max({g_sc.chk_pos, double(std::fabs(l30[k] - p30[k])), double(std::fabs(l120[k] - p120[k]))});
        g_sc.chk_f200 = std::max(g_sc.chk_f200, double(std::fabs(l200[k] - f200[k])));
        g_sc.chk_f1f0 = std::max(g_sc.chk_f1f0, double(std::fabs(l1f0[k] - f1f0[k])));
    }
}

// a later pair's call: the jobs on the bodies the previous pair's response may have changed, snapshotted and queued
// again
void refresh(int idx) {
    gaddr touched[4];
    unsigned nt = 0;
    const unsigned char *P = hp(g_mgr + kPairs + gaddr(idx - 1) * kPairSize, kPairSize);
    if (P && P[0x2C] != 0) {
        for (unsigned side : {0x24u, 0x28u}) {
            const unsigned char *A = hp(ld32(P + side), 0x10);
            if (!A) continue;
            const gaddr v = ld32(A + 0xC);
            touched[nt++] = v;
            if (static_cast<signed char>(A[0]) == 4) {
                const unsigned char *l = hp(v + 0x2424u, 4);
                if (l && ld32(l) != 0) touched[nt++] = ld32(l);
            }
        }
    }
    bool woke = false;
    for (int k = 0; k < g_njobs_gt; ++k) {
        Job &j = g_jobs[k];
        if (j.pair < idx || j.consumed) continue;
        bool hit = j.dirty;
        for (unsigned t = 0; t < nt && !hit; ++t) hit = touched[t] == j.bodyA || touched[t] == j.bodyB;
        if (!hit) continue;
        if (g_keep || g_mode >= 3) {   // CRASH60: inputs unchanged (KEEP, exact) or only the poses moved (Jacobi): kept
            const int u = unchanged(j);
            if (u == 2 || (g_mode >= 3 && u == 1)) {
                j.dirty = false;
                ++g_sc.kept;
                continue;
            }
        }
        int st = j.st.load(std::memory_order_acquire);
        if (st == kRunning) {
            j.dirty = true;
            continue;
        }
        if (st != kQueued && st != kDone) continue;
        if (!j.st.compare_exchange_strong(st, kHeld, std::memory_order_acq_rel)) {
            j.dirty = true;   // the helper took it meanwhile: redone when it ends
            continue;
        }
        j.dirty = false;
        j.ok = false;
        if (!snap(j)) {
            j.st.store(kFree, std::memory_order_release);
            continue;
        }
        ++g_sc.requeued;
        j.st.store(kQueued, std::memory_order_release);
        woke = true;
    }
    if (woke && g_thread) wake();
}

// CollideAndRespondPair's pass-through hook
void pair_hook(const CallArgs& a, CallResult& r, void*, HookEntry next) {
    const gaddr mgr = arg(a, 0), pr = arg(a, 1);
    const gaddr base = mgr + kPairs;
    if (pr >= base && pr < base + kMaxPairs * kPairSize && (pr - base) % kPairSize == 0) {
        const int idx = static_cast<int>((pr - base) / kPairSize);
        if (idx == 0) build(mgr);
        else if (mgr == g_mgr && g_jobs) refresh(idx);
        g_pair = mgr == g_mgr ? idx : -1;
        g_cur.store(g_pair < 0 ? 0 : g_pair, std::memory_order_release);
    } else {
        g_pair = -1;
    }
    next(a, r);
}

// the hull native's entry (HULL 1, refusals passed): true when the call was done from the helper's result (=2: run live
// and compared); false: run the native
bool try_use(const CallArgs& a, CallResult& r, HookEntry next) {
    if (!g_hooked || !g_jobs || g_pair < 0) return false;
    ++g_sc.calls;
    const int k = g_job_of[g_pair];
    hh::Params *p = arr<hh::Params>(arg(a, 0), 1);
    if (k < 0 || g_jobs[k].consumed || p->hullA != g_jobs[k].hullA || p->hullB != g_jobs[k].hullB) {
        ++g_sc.nojob;
        return false;
    }
    Job &j = g_jobs[k];
    j.consumed = true;
    int st = j.st.load(std::memory_order_acquire);
    if (st == kQueued) {
        if (j.st.compare_exchange_strong(st, kTaken, std::memory_order_acq_rel)) {
            ++g_sc.not_started;
            return false;
        }
    }
    if (st == kRunning) {
        const auto t0 = std::chrono::steady_clock::now();
        std::uint64_t waited = 0;
        for (unsigned i = 1;; ++i) {
            st = j.st.load(std::memory_order_acquire);
            if (st != kRunning) break;
            if ((i & 31u) == 0) {
                waited = std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count());
                if (waited > g_wait_limit_ns) break;
            }
        }
        if (!waited) waited = std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count());
        g_sc.wait_ns += waited;
        if (st == kRunning) {
            ++g_sc.late;
            return false;
        }
    }
    if (st != kDone) {
        ++g_sc.nojob;
        return false;
    }
    const hh::Hull *hA = arr<hh::Hull>(p->hullA, 1);
    const hh::Hull *hB = arr<hh::Hull>(p->hullB, 1);
    if (!j.ok) {
        ++g_sc.changed;
        return false;
    }
    const bool exact = same(j, p, hA, hB);
    float moved = 0.0f;
    if (!exact) {   // CRASH60 Jacobi (=3 / 4): the hulls the snapshot's, the poses within TOL
        if (g_mode < 3) {
            ++g_sc.changed;
            return false;
        }
        if (!same_hull(hA, j.cA, j.pA, j.vA, j.eA) || !same_hull(hB, j.cB, j.pB, j.vB, j.eB)) {
            ++g_sc.stale_hull;
            return false;
        }
        moved = moved_by(j, p);
        if (!(moved <= g_tol)) {
            ++g_sc.stale_moved;
            return false;
        }
    }
    if (!res::fits(j.R.sum)) {
        ++g_sc.event;
        return false;
    }
    ++g_sc.hits;
    if (g_mode == 2) {
        res::check_live(g_chk, j.R, a, r, next);
    } else if (exact) {
        res::apply(j.R, p, r);
    } else {
        ++g_sc.stale_used;
        if (moved > g_sc.stale_max) g_sc.stale_max = moved;
        if (g_mode == 3) stale_apply(j, p, r);
        else stale_check(j, a, r, next, p);
    }
    return true;
}
}  // namespace sp

// ---------------------------------------------------------------------------------------------------------------------
// DoCollideHullToHull's clip skipped for a pair a conservative test proves apart. NON-EXACT; B3NATIVE_HULLSEP unset /
// 0: off.
//   - entirely outside one plane of B (min over the box of n.x above d: "by plane", the clip's own test), or
//   - apart from B's local vertex box on one of the 15 SAT axes
//   =3 (check): the test, then the call as always (SPEC-HULL's result or the native)
namespace sep {

struct Stats {
    std::uint64_t tests = 0, separated = 0, by_plane = 0, by_box = 0, skipped = 0, touching = 0, measured_n = 0, measured_sum = 0;
} g_st;
unsigned g_planes = 4;

struct Aff {   // x -> x.r[0] * R + x.r[1] * U + ... : p'_k = sum_i p_i m[i][k] + t[k]
    double m[3][3], t[3];
};
inline Aff aff(const GtMathPs2::CGtMatrix3x4& mx) {
    float f[16];
    std::memcpy(f, &mx, sizeof f);
    Aff a;
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) a.m[i][k] = f[4 * i + k];
    for (int k = 0; k < 3; ++k) a.t[k] = f[12 + k];
    return a;
}
inline void apply(const Aff& a, const double p[3], double q[3]) {
    for (int k = 0; k < 3; ++k) q[k] = p[0] * a.m[0][k] + p[1] * a.m[1][k] + p[2] * a.m[2][k] + a.t[k];
}
struct Box {
    double lo[3], hi[3];
};
inline bool box_of(const hh::HullIn& h, Box& b) {
    if (h.nv == 0) return false;
    for (int k = 0; k < 3; ++k) { b.lo[k] = 1e300; b.hi[k] = -1e300; }
    for (unsigned i = 0; i < h.nv; ++i) {
        float f[4];
        std::memcpy(f, &h.verts[i], 16);
        for (int k = 0; k < 3; ++k) {
            const double c = f[k];
            if (!(c == c)) return false;   // NaN
            b.lo[k] = std::min(b.lo[k], c);
            b.hi[k] = std::max(b.hi[k], c);
        }
    }
    return true;
}
inline double dot3(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline void cross3(const double a[3], const double b[3], double c[3]) {
    c[0] = a[1] * b[2] - a[2] * b[1];
    c[1] = a[2] * b[0] - a[0] * b[2];
    c[2] = a[0] * b[1] - a[1] * b[0];
}

// 0 not proved; 1 by one of `planes` (in the target frame); 2 by the box SAT. `bx` (the moving hull's local box) goes
// through x1 then x2 into the frame of `planes` / `tb`
inline int frame_apart(const Box& bx, const Aff& x1, const Aff& x2, const Box& tb, const hh::HullIn& target, double mag) {
    double c[8][3];
    for (int i = 0; i < 8; ++i) {
        const double p[3] = {(i & 1) ? bx.hi[0] : bx.lo[0], (i & 2) ? bx.hi[1] : bx.lo[1], (i & 4) ? bx.hi[2] : bx.lo[2]};
        double q[3];
        apply(x1, p, q);
        apply(x2, q, c[i]);
    }
    double e[3][3], ca[3], cb[3], hb[3];
    for (int k = 0; k < 3; ++k) {
        e[0][k] = c[1][k] - c[0][k];
        e[1][k] = c[2][k] - c[0][k];
        e[2][k] = c[4][k] - c[0][k];
        ca[k] = 0.5 * (c[0][k] + c[7][k]);
        cb[k] = 0.5 * (tb.lo[k] + tb.hi[k]);
        hb[k] = 0.5 * (tb.hi[k] - tb.lo[k]);
    }
    double ext = 0;
    for (int k = 0; k < 3; ++k) {
        ext = std::max(ext, std::max(bx.hi[k] - bx.lo[k], tb.hi[k] - tb.lo[k]));
        mag = std::max(mag, std::max(std::fabs(ca[k]), std::fabs(cb[k])));
    }
    if (!(ext < 1e6) || !(mag < 1e7)) return 0;   // NaN / absurd: not proved
    const double mg = mag * (1.0 / 65536.0) + ext * (1.0 / 1024.0) + (1.0 / 1024.0);
    auto ra = [&e](const double l[3]) { return 0.5 * (std::fabs(dot3(l, e[0])) + std::fabs(dot3(l, e[1])) + std::fabs(dot3(l, e[2]))); };
    // the target's planes (the clip's own test: every point of the box outside one plane)
    for (unsigned j = 0; j < target.np; ++j) {
        float f[4];
        std::memcpy(f, &target.planes[j], 16);
        const double n[3] = {f[0], f[1], f[2]};
        const double nn = std::sqrt(dot3(n, n));
        if (!(nn > 1e-6)) continue;
        if (dot3(n, ca) - ra(n) > double(f[3]) + mg * nn) return 1;
    }
    // the SAT against the target's vertex box
    double ax[15][3];
    int na = 0;
    for (int k = 0; k < 3; ++k) {
        ax[na][0] = ax[na][1] = ax[na][2] = 0.0;
        ax[na++][k] = 1.0;
    }
    cross3(e[0], e[1], ax[na++]);
    cross3(e[1], e[2], ax[na++]);
    cross3(e[2], e[0], ax[na++]);
    for (int k = 0; k < 3; ++k) {
        const double u[3] = {k == 0 ? 1.0 : 0.0, k == 1 ? 1.0 : 0.0, k == 2 ? 1.0 : 0.0};
        for (int j = 0; j < 3; ++j) cross3(u, e[j], ax[na++]);
    }
    const double d[3] = {ca[0] - cb[0], ca[1] - cb[1], ca[2] - cb[2]};
    for (int i = 0; i < na; ++i) {
        const double* l = ax[i];
        const double len = std::sqrt(dot3(l, l));
        if (!(len > 1e-9 * (1.0 + ext * ext))) continue;   // a degenerate axis proves nothing
        const double rb = std::fabs(l[0]) * hb[0] + std::fabs(l[1]) * hb[1] + std::fabs(l[2]) * hb[2];
        if (std::fabs(dot3(l, d)) > ra(l) + rb + mg * len) return 2;
    }
    return 0;
}

// the pair proved apart (both clips empty)
inline bool apart(const hh::Params* p, const hh::HullIn& A, const hh::HullIn& B) {
    ++g_st.tests;
    Box ba, bb;
    if (!box_of(A, ba) || !box_of(B, bb)) return false;
    const Aff a30 = aff(p->field_30), a70 = aff(p->field_70), a120 = aff(p->field_120), a160 = aff(p->field_160);
    double mag = 0;
    for (int k = 0; k < 3; ++k) mag = std::max(mag, std::max(std::fabs(a30.t[k]), std::fabs(a120.t[k])));
    const int h1 = frame_apart(ba, a30, a160, bb, B, mag);   // clip 1: A's edges in B's frame against B's planes
    if (!h1) return false;
    const int h2 = frame_apart(bb, a120, a70, ba, A, mag);   // clip 2: B's edges in A's frame against A's planes
    if (!h2) return false;
    ++g_st.separated;
    if (h1 == 1 && h2 == 1) ++g_st.by_plane;
    else ++g_st.by_box;
    return true;
}

inline std::uint64_t estimate(const hh::Costs& c) { return 2ull * c.build + 2ull * c.hull + std::uint64_t(g_planes) * c.plane; }

// HULL 1's call (refusals passed): true when done here (=1 skipped; =3 the call run as always and checked)
bool run(const CallArgs& a, CallResult& r, HookEntry next) {
    const int m = hullsep_mode();
    if (m != 1 && m != 3) return false;
    hh::Params* p = arr<hh::Params>(arg(a, 0), 1);
    const hh::HullIn A = hh::hull_in(arr<hh::Hull>(p->hullA, 1));
    const hh::HullIn B = hh::hull_in(arr<hh::Hull>(p->hullB, 1));
    const bool ap = apart(p, A, B);
    if (m == 1) {
        if (!ap) return false;
        ++g_st.skipped;
        charge(static_cast<std::uint32_t>(estimate(hh::game_costs())));
        ret_int(r, 0);
        return true;
    }
    b3host::NativeBackend* nb = shadow::nb();
    const std::uint64_t c0 = nb->cost(), te0 = nb->time_event_;
    if (!sp::try_use(a, r, next)) hh::do_collide_hull_to_hull(a, r, next);
    if (ap) {
        if (nb->time_event_ == te0 && nb->cost() >= c0) {
            ++g_st.measured_n;
            g_st.measured_sum += nb->cost() - c0;
        }
        if (r.v0.w[0] == 1u && g_st.touching++ < 4)
            std::printf("[b3native] HULLSEP check: separated but touching (the test is wrong): params %08X hulls %08X / %08X (%u / %u "
                        "vertices, %u / %u planes)\n", unsigned(arg(a, 0)), unsigned(p->hullA), unsigned(p->hullB), A.nv, B.nv, A.np, B.np);
    }
    return true;
}
}  // namespace sep


// ---------------------------------------------------------------------------------------------------------------------
// HullTris: gen/native_nm/units/func_002B7F70.cpp (+ func_002BEDB0.cpp, func_002B7DB0.cpp) on host pointers
namespace ht {
using namespace GtMathPs2;

struct Hd {   // UnkStruct_002B7F70_hd / UnkStruct_002B7DB0_h
    unsigned char pad_0[4];
    gaddr field_4;              // CGtPlane[]
    unsigned char pad_8[0x11];
    unsigned char field_19;     // plane count
};
static_assert(offsetof(Hd, field_19) == 0x19);
struct Face {
    CGtV3d field_0[3];
    CGtV3d field_30;
};
struct Faces {
    int field_0;
    gaddr field_4;              // Face[]
    gaddr field_8;              // unsigned short[]
};
struct HullP {   // UnkStruct_002B7F70_hull
    gaddr field_0;              // Hd
    unsigned char pad_4[0x2C];
    CGtMatrix3x4 field_30;
    CGtMatrix3x4 field_70;
    CGtV3d field_B0;
    CGtV3d field_C0;
    CGtV3d field_D0;
    unsigned short field_E0;
    unsigned char pad_E2[0xE];
    gaddr field_F0;             // Faces
    gaddr field_F4;
    unsigned char pad_F8[8];
    CGtV3d field_100;
    unsigned char pad_110;
    unsigned char field_111;
    unsigned char pad_112[0xE];
    CGtV3d field_120;
    CGtV3d field_130;
};
static_assert(offsetof(HullP, field_E0) == 0xE0 && offsetof(HullP, field_F0) == 0xF0 && offsetof(HullP, field_100) == 0x100);
static_assert(offsetof(HullP, field_111) == 0x111 && offsetof(HullP, field_120) == 0x120);
struct Ctx {   // UnkStruct_002B7F70_ctx (D_01E83670)
    unsigned char pad_0[0x1360];
    int field_1360;
    int field_1364;
    gaddr field_1368;
    unsigned char pad_136C[4];
    gaddr field_1370;
    unsigned char pad_1374[4];
    gaddr field_1378;
    unsigned char pad_137C[4];
    int field_1380;
    int field_1384;
};
static_assert(offsetof(Ctx, field_1378) == 0x1378 && offsetof(Ctx, field_1384) == 0x1384);
struct Clip {   // UnkStruct_002B7F70_clip
    unsigned int field_0;
    gaddr field_4;
};

[[gnu::always_inline]] inline HullP *hp(gaddr a) { return arr<HullP>(a, 1); }
[[gnu::always_inline]] inline Hd *hdp(gaddr a) { return arr<Hd>(a, 1); }

static inline CGtV3d func_002B7F70_inl1(const CGtMatrix3x4 & m, CGtV3d v)
{
    CGtV4d r(TransformPoint(m, v).mData);
    CGtV4d s(v.mData);
    r.f[3] = s.f[3];
    return CGtV3d(r.mData);
}
static inline CGtV3d func_002B7F70_inl2()
{
    CGtV4d z;
    z.Zero();
    return CGtV3d(z.mData);
}

static inline CGtV3d func_002B7DB0_inl1(const CGtV3d& a, const CGtV3d& b)
{
    u_long128 r;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vsub.xyz %0, %1, %2 */ _o0 = b3asm::vsub<7>(_o1, _o1, _o2); b3asm::vf_out(r, _o0); } while (0);
    return CGtV3d(r);
}
static inline CGtV3d func_002B7DB0_inl2(const CGtV3d& a, const CGtV3d& b)
{
    u_long128 r;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vadd.xyz %0, %1, %2 */ _o0 = b3asm::vadd<7>(_o1, _o1, _o2); b3asm::vf_out(r, _o0); } while (0);
    return CGtV3d(r);
}
static inline WAxisType func_002B7DB0_inl3(WAxisType a, ps2f f)
{
    u_long128 r;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.lVector); b3asm::Q _o2 = b3asm::gpr_in(f); /* qmtc2.ni %2, $vf2 */ _eS.vf[2] = _o2; /* vsubx.w %0, %1, $vf2x */ _o0 = b3asm::vsub<8>(_o1, _o1, b3asm::bc<0>(_eS.vf[2])); b3asm::vf_out(r, _o0); } while (0);
    return WAxisType(r);
}
// func_002B7DB0(idx, h, p0, p1): the hull penetration from p0 along p1 (h's planes a host array)
static inline ps2f pen_ray(int *idx, const Hd *h, CGtV3d p0, CGtV3d p1)
{
    const CGtPlane *planes = arr<CGtPlane>(h->field_4, h->field_19);
    CGtV3d a = p0;
    ps2f d[44];
    *idx = -1;
    CGtV3d end = p1 * 100.0f;
    end += a;
    for (int i = 0; i < h->field_19; i++) {
        CGtPlane pl = planes[i];
        d[i] = DotProduct(end, pl.Normal());
        if (!(d[i] < (ps2f)pl.Distance())) {
            *idx = i;
            CGtPlane q = planes[i];
            ps2f e = DotProduct(a, q.Normal());
            if (!(e < (ps2f)q.Distance())) return 0.005f;
            if (GtMath::Abs(d[i] - e) <= 0.0001f) continue;
            ps2f w = (ps2f)func_002B7DB0_inl3(q.Distance(), e);
            ps2f t = b3host::ee_div(w, (d[i] - e));
            end = func_002B7DB0_inl2(a, func_002B7DB0_inl1(end, a) * t);
        }
    }
    if (*idx < 0) { *idx = 0; return 0.005f; }
    ps2f dist = func_002B7DB0_inl1(a, end).GetLength();
    if (dist < 0.005f) dist = 0.005f;
    return dist;
}

#define D_004C1BB0 (b3host::guest_global<CGtV4d>(0x004C1BB0u))
#define D_004C1BC0 (b3host::guest_global<CGtV4d>(0x004C1BC0u))
#define D_004E0694 (b3host::guest_global<ps2f>(0x004E0694u))
#define D_004E0698 (b3host::guest_global<ps2f>(0x004E0698u))
#define D_004E069C (b3host::guest_global<ps2f>(0x004E069Cu))

static void hull_tris(const CallArgs& ca, CallResult& r, HookEntry next) {
    stats_once();
    g_ht.calls.fetch_add(1, std::memory_order_relaxed);
    const gaddr hull_a = arg(ca, 0), ctx_a = arg(ca, 1);
    HullP *hull = hp(hull_a);
    Ctx *ctx = arr<Ctx>(ctx_a, 1);
    // func_002B7DB0's d[44] (every call reads the planes of hull->field_0, the context's +0x1378 set to it below)
    if (hdp(hull->field_0)->field_19 > 44) {
        g_ht.fallback.fetch_add(1, std::memory_order_relaxed);
        next(ca, r);
        return;
    }
    const std::uint32_t c_thunk = B3HOT_COST(kThunk), c_pen = B3HOT_COST(kPenRay);

    CGtV3d nsum = func_002B7F70_inl2();
    CGtV3d push = func_002B7F70_inl2();
    // the generated arena locals in its order (csum, idx, planes; each face's tri / clipped): the addresses
    // func_00272EA0 is handed are the generated function's
    b3host::GuestLocal<CGtV3d> b3_esc_csum(b3host::copy_init, func_002B7F70_inl2()); CGtV3d &csum = *b3_esc_csum;
    CGtV3d dzero = func_002B7F70_inl2();
    CGtV3d bmin = CGtV3d(D_004C1BC0.mData);
    CGtV3d bmax = CGtV3d(D_004C1BB0.mData);
    unsigned int count = 0;
    unsigned short tag;
    b3host::ArenaLocal<int> b3_esc_idx; int &idx = *b3_esc_idx;
    b3host::GuestLocal<Clip> b3_esc_planes; Clip &planes = *b3_esc_planes;
    const gaddr planes_g = b3_esc_planes.addr();
    const gaddr planeTable = hdp(hull->field_0)->field_4;

    ctx->field_1360 = 0;
    ctx->field_1364 = 0;
    ctx->field_1380 = 0;
    ctx->field_1384 = -1;
    ctx->field_1370 = hull_a;
    ctx->field_1378 = hull->field_0;
    ctx->field_1368 = hull_a;
    hp(ctx->field_1370)->field_D0 = dzero;

    CGtMatrix3x4 m = hp(ctx->field_1370)->field_70;
    Faces *faces = arr<Faces>(hp(ctx->field_1368)->field_F0, 1);

    for (int i = 0; i < faces->field_0; i++) {
        b3host::GuestLocalArray<CGtV3d, (3)> b3_esc_tri; CGtV3d (&tri)[3] = *b3_esc_tri;
        b3host::GuestLocalArray<CGtV3d, (32)> b3_esc_clipped; CGtV3d (&clipped)[32] = *b3_esc_clipped;
        planes.field_0 = hdp(hull->field_0)->field_19;
        planes.field_4 = planeTable;
        const Face *face = &arr<Face>(faces->field_4, static_cast<unsigned>(i) + 1u)[i];
        for (int k = 0; k < 3; k++)
            tri[k] = func_002B7F70_inl1(m, face->field_0[k]);
        // func_002BEDB0(tri, 3, &planes, clipped) -> func_00272EA0(tri, 3, &planes, clipped, 0), dispatched; then the
        // thunk's own cost
        const CallResult cr = call_regs(kTriClip, {b3_esc_tri.addr(), 3u, planes_g, b3_esc_clipped.addr(), 0u});
        charge(c_thunk);
        const int n = static_cast<int>(cr.v0.w[0]);
        if (n == 0)
            continue;
        const Face *fi = &arr<Face>(faces->field_4, static_cast<unsigned>(i) + 1u)[i];
        CGtV3d wn = TransformVector(m, fi->field_30);
        CGtV3d lo = clipped[0];
        CGtV3d hi = clipped[0];
        for (int k = 1; k < n; k++) {
            lo = Min(lo, clipped[k]);
            hi = Max(hi, clipped[k]);
        }
        CGtV3d mid((lo + hi) * 0.5f);
        csum += mid;
        nsum += wn;
        ps2f pen = pen_ray(&idx, hdp(ctx->field_1378), mid, -wn);
        charge(c_pen);
        count++;
        push += fi->field_30 * pen;
        tag = arr<unsigned short>(faces->field_8, static_cast<unsigned>(i) + 1u)[i];
        bmin = Min(lo, bmin);
        bmax = Max(hi, bmax);
    }

    if (count == 0) {
        hull->field_111 = 0;
        ret_int(r, 0);
        return;
    }

    ps2f inv = b3host::ee_div(1.0f, (ps2f)count);
    csum = csum * inv;
    CGtV3d navg = nsum * inv;
    CGtV3d dir;
    if ((ps2f)navg.GetSquaredLength() < D_004E0694) {
        dir = hull->field_100;
        CGtV3d v(TransformVector(m, dir));
        hull->field_111 = 1;
        hp(ctx->field_1370)->field_C0 = dir;
        ps2f pen = pen_ray(&idx, hdp(ctx->field_1378), csum, v);
        charge(c_pen);
        push = dir * pen * (ps2f)count;
    } else {
        hull->field_111 = 0;
        dir = navg;
        dir.Normalise();
        HullP * h = hp(ctx->field_1370);
        h->field_C0 = TransformVector(h->field_30, dir);
    }

    if (!((ps2f)push.GetLength() <= D_004E0698) && !dir.IsEffectivelyZero()) {
        CGtV3d rn = TransformVector(hp(ctx->field_1370)->field_30, dir);
        CGtV3d pn = push; pn.Normalise();
        CGtV3d rnn = rn; rnn.Normalise();
        ps2f angle = D_004E069C * ps2f(call_f1(kAcos, static_cast<float>((ps2f)CosAngleBetweenNormalisedVectors(pn, rnn))));
        if (!(angle <= 60.0f)) {
            ps2f len = (ps2f)push.GetLength();
            CGtV3d a = rn; a.Normalise();
            CGtV3d b = push; b.Normalise();
            b += a;
            push = b;
            if (!push.IsEffectivelyZero()) {
                push.Normalise();
                push = push * (0.5f * len);
            }
        }
    }

    HullP * h = hp(ctx->field_1370);
    h->field_B0 = TransformPoint(h->field_30, csum);
    hp(ctx->field_1370)->field_E0 = tag;
    hp(ctx->field_1370)->field_D0 = push * inv;
    hull->field_120 = bmin;
    hull->field_130 = bmax;
    ret_int(r, 1);
}
#undef D_004C1BB0
#undef D_004C1BC0
#undef D_004E0694
#undef D_004E0698
#undef D_004E069C
}  // namespace ht

// ---------------------------------------------------------------------------------------------------------------------
// the switches B3NATIVE_HULL (HullToHull) and B3NATIVE_HULLTRIS (HullTris), triclip.cpp's pattern
namespace {
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflowHull = true;
#else
constexpr bool kDataflowHull = false;
#endif
shadow::Counts g_hull_n{"HULL", "HULL", "dataflow/range/size/-/-", &hull_mode};
shadow::Counts g_ht_n{"HULLTRIS", "HULLTRIS", "dataflow/range/size/-/-", &hulltris_mode};
int g_hull_ref = 0;   // >0: inside a check's generated run (a nested hooked call runs the generated function)

void hull_at_exit() {
    if (hull_mode()) shadow::summary(g_hull_n, " (end)");
    if (hulltris_mode()) shadow::summary(g_ht_n, " (end)");
    if (sp::g_hooked) sp::report(" (end)");
}

// 0 ok, else the refusal reason (Counts::what's index)
int hh_refuse(const CallArgs& a) {
    if (kDataflowHull) return 1;
    auto* p = static_cast<const hh::Params*>(b3host::host_pointer(arg(a, 0), sizeof(hh::Params)));
    if (!p) return 2;
    auto* hA = static_cast<const hh::Hull*>(b3host::host_pointer(p->hullA, sizeof(hh::Hull)));
    auto* hB = static_cast<const hh::Hull*>(b3host::host_pointer(p->hullB, sizeof(hh::Hull)));
    if (!hA || !hB) return 2;
    if (hA->nverts > 22 || hB->nverts > 22 || hA->nedges > 60 || hB->nedges > 60 || hA->nplanes > 44 || hB->nplanes > 44) return 3;
    return 0;
}

void hh_check(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_hull_n;
    hh::Params* p = arr<hh::Params>(arg(a, 0), 1);
    b3asm::Q* pp = hullclip::qp(hullclip::kPingPong, 2u * hullclip::kPingPongN);
    b3asm::State& s = b3asm::state();
    // the state before and the native's results (static: one game thread calls)
    static b3asm::State s0, sn;
    static unsigned char p0[sizeof(hh::Params)], pn[sizeof(hh::Params)];
    static b3asm::Q pp0[2 * hullclip::kPingPongN], ppn[2 * hullclip::kPingPongN];
    const std::uint64_t te = shadow::nb()->time_event_;
    s0 = s;
    std::memcpy(p0, p, sizeof p0);
    std::memcpy(pp0, pp, sizeof pp0);
    CallResult rn = r;
    std::uint64_t cost_n;
    {
        const std::uint64_t c0 = shadow::nb()->cost();
        shadow::Counting counting;
        hh::do_collide_hull_to_hull(a, rn, next);
        cost_n = counting.counted() + (shadow::nb()->cost() - c0);
    }
    sn = s;
    std::memcpy(pn, p, sizeof pn);
    std::memcpy(ppn, pp, sizeof ppn);
    s = s0;
    std::memcpy(p, p0, sizeof p0);
    std::memcpy(pp, pp0, sizeof pp0);
    // the generated function: its result kept
    ++g_hull_ref;
    const std::uint64_t c1 = shadow::nb()->cost();
    next(a, r);
    const std::uint64_t cost_g = shadow::nb()->cost() - c1;
    --g_hull_ref;
    if (shadow::time_event_inside(c, te)) return;
    ++c.checks;
    bool bad = shadow::check_ret(c, rn, r);
    bad |= shadow::check_cost(c, cost_n, cost_g);
    bad |= shadow::check_state(c, sn, s);
    bad |= shadow::check_bytes(c, "params byte", arg(a, 0), pn, p, sizeof pn);
    bad |= shadow::check_bytes(c, "ping-pong byte", hullclip::kPingPong, ppn, pp, sizeof ppn);
    shadow::after_check(c, bad);
}

// the HullToHull row's function: B3NATIVE_HULL's entry (and B3NATIVE_HOT=...,HullToHull's)
void hh_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_hull_n;
    ++c.calls;
    if (g_hull_ref) [[unlikely]] { next(a, r); return; }
    if (const int why = hh_refuse(a)) [[unlikely]] {
        ++c.refused[why];
        next(a, r);
        return;
    }
    if (hull_mode() == 2) [[unlikely]] {
        if (detail::g_counting) { ++c.skipped; next(a, r); return; }
        hh_check(a, r, next);
        return;
    }
    ++c.native;
    if (sep::run(a, r, next)) return;   // CRASH60 WP-D HULLSEP (off by default)
    if (!sp::try_use(a, r, next)) hh::do_collide_hull_to_hull(a, r, next);   // SPEC-HULL's result when it holds
}

int ht_refuse(const CallArgs& a) {
    if (kDataflowHull) return 1;
    auto* hull = static_cast<const ht::HullP*>(b3host::host_pointer(arg(a, 0), sizeof(ht::HullP)));
    if (!hull || !b3host::host_pointer(arg(a, 1), sizeof(ht::Ctx))) return 2;
    auto* hd = static_cast<const ht::Hd*>(b3host::host_pointer(hull->field_0, sizeof(ht::Hd)));
    if (!hd) return 2;
    if (hd->field_19 > 44) return 3;
    return 0;
}

void ht_check(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_ht_n;
    const gaddr hull_a = arg(a, 0), ctx_a = arg(a, 1);
    unsigned char* hull = reinterpret_cast<unsigned char*>(arr<ht::HullP>(hull_a, 1));
    unsigned char* ctxw = reinterpret_cast<unsigned char*>(arr<ht::Ctx>(ctx_a, 1)) + 0x1360;
    constexpr std::uint32_t kCtxN = sizeof(ht::Ctx) - 0x1360;
    b3asm::State& s = b3asm::state();
    vu0aot::Core& core = platform::vu0_core();
    std::uint8_t* data = platform::vu0_data_bytes();
    static b3asm::State s0, sn;
    static vu0aot::Core c0, cn;
    static std::uint8_t d0[4096], dn[4096];
    static unsigned char h0[sizeof(ht::HullP)], hn[sizeof(ht::HullP)], x0[kCtxN], xn[kCtxN];
    const std::uint64_t te = shadow::nb()->time_event_;
    s0 = s;
    c0 = core;
    std::memcpy(d0, data, 4096);
    std::memcpy(h0, hull, sizeof h0);
    std::memcpy(x0, ctxw, kCtxN);
    CallResult rn = r;
    std::uint64_t cost_n;
    {
        const std::uint64_t cb = shadow::nb()->cost();
        shadow::Counting counting;
        ht::hull_tris(a, rn, next);
        cost_n = counting.counted() + (shadow::nb()->cost() - cb);
    }
    sn = s;
    cn = core;
    std::memcpy(dn, data, 4096);
    std::memcpy(hn, hull, sizeof hn);
    std::memcpy(xn, ctxw, kCtxN);
    s = s0;
    core = c0;
    std::memcpy(data, d0, 4096);
    std::memcpy(hull, h0, sizeof h0);
    std::memcpy(ctxw, x0, kCtxN);
    ++g_hull_ref;
    const std::uint64_t c1 = shadow::nb()->cost();
    next(a, r);
    const std::uint64_t cost_g = shadow::nb()->cost() - c1;
    --g_hull_ref;
    if (shadow::time_event_inside(c, te)) return;
    ++c.checks;
    bool bad = shadow::check_ret(c, rn, r);
    bad |= shadow::check_cost(c, cost_n, cost_g);
    bad |= shadow::check_state(c, sn, s);
    bad |= shadow::check_bytes(c, "hull byte", hull_a, hn, hull, sizeof hn);
    bad |= shadow::check_bytes(c, "context byte", ctx_a + 0x1360, xn, ctxw, kCtxN);
    if (std::memcmp(dn, data, 4096) != 0 || cn.mac != core.mac || cn.status != core.status || cn.clip != core.clip ||
        cn.P != core.P || cn.tpc != core.tpc || std::memcmp(&cn.stats, &core.stats, sizeof cn.stats) != 0) {
        ++c.vu0_bad;
        bad = true;
        shadow::detail(c, "VU0 data / settled state (MAC native, generated)", 0, cn.mac, core.mac);
    }
    shadow::after_check(c, bad);
}

// the HullTris row's function: B3NATIVE_HULLTRIS's entry (and B3NATIVE_HOT=...,HullTris's)
void ht_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_ht_n;
    ++c.calls;
    if (g_hull_ref) [[unlikely]] { next(a, r); return; }
    if (const int why = ht_refuse(a)) [[unlikely]] {
        ++c.refused[why];
        next(a, r);
        return;
    }
    if (hulltris_mode() == 2) [[unlikely]] {
        b3host::NativeBackend* b = shadow::nb();
        if (detail::g_counting || b->time_event_ < b->cost() || b->time_event_ - b->cost() < 200000u) {
            ++c.skipped;
            next(a, r);
            return;
        }
        ht_check(a, r, next);
        return;
    }
    ++c.native;
    ht::hull_tris(a, r, next);
}
}  // namespace

int hull_mode() {
    static const int m = shadow::env_mode("B3NATIVE_HULL");
    return m;
}
int hulltris_mode() {
    static const int m = shadow::env_mode("B3NATIVE_HULLTRIS");
    return m;
}
void hull_announce() {
    static const bool once = [] {
        if (hull_mode())
            std::printf("[b3native] HULL (B3NATIVE_HULL %d): DoCollideHullToHull 0x2B8920 as an exact host function "
                        "(BuildClippedEdgeList, ClipEdgesByHull / ClipEdgesByPlane, the exit-face ray inline)%s\n",
                        hull_mode(), hull_mode() == 2 ? "; the check: the generated function kept, every call compared" : "");
        if (hulltris_mode())
            std::printf("[b3native] HULLTRIS (B3NATIVE_HULLTRIS %d): func_002B7F70 0x2B7F70 (the hull vs the world triangles) as "
                        "an exact host function (func_00272EA0 dispatched)%s\n",
                        hulltris_mode(), hulltris_mode() == 2 ? "; the check: the generated function kept, every call compared "
                                                                "(virtual time runs ahead: not a hash run)" : "");
        std::atexit(hull_at_exit);
        return true;
    }();
    (void)once;
}

// respond.cpp: CollideBodyHulls / CollideHulls inline: DoCollideHullToHull run directly when B3NATIVE_HULL is 1 and its
// hook is the entry dispatch would run -- hh_entry's =1 path
bool hull_direct(gaddr params, CallResult& r) {
    if (hull_mode() != 1) return false;
    static HotDirect hd;
    const b3host::NativeOverride* n = hd.get(kHullToHull, &hh_entry);
    if (!n) return false;
    CallArgs a;
    a.gpr[0].w[0] = params;
    a.gpr[0].w[1] = (params & 0x80000000u) ? 0xFFFFFFFFu : 0u;
    a.n_gpr = 1;
    a.sp = b3host::backend().stack_pointer();
    if (hh_refuse(a)) return false;
    ++g_hull_n.calls;
    ++g_hull_n.native;
    if (!sep::run(a, r, nullptr) && !sp::try_use(a, r, nullptr)) hh::do_collide_hull_to_hull(a, r, nullptr);   // CRASH60 WP-D / CRASH-P WP-2 (as hh_entry)
    charge(n->cost);
    return true;
}

// B3NATIVE_HULLSEP (0 off, 1 skip, 3 check); acts only on B3NATIVE_HULL 1's native path
int hullsep_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_HULLSEP");
        const int v = e && *e ? std::atoi(e) : 0;
        if (const char* q = std::getenv("B3NATIVE_HULLSEP_PLANES"); q && *q) sep::g_planes = unsigned(std::atoi(q));
        return v == 1 || v == 3 ? v : 0;
    }();
    return m;
}
void hullsep_announce() {
    static const bool once = [] {
        std::printf("[b3native] HULLSEP (B3NATIVE_HULLSEP %d; non-exact): DoCollideHullToHull's clip skipped for pairs a box / plane "
                    "separation test proves apart (v0 0; charged BuildClippedEdgeList x2 + ClipEdgesByHull x2 + ClipEdgesByPlane x%u)%s%s\n",
                    hullsep_mode(), sep::g_planes, hullsep_mode() == 3 ? "; check: every call still run, \"separated but touching\" counted" : "",
                    hull_mode() != 1 ? "; IGNORED: it needs B3NATIVE_HULL 1" : "");
        return true;
    }();
    (void)once;
}
void hullsep_counters(std::uint64_t vblank) {
    static std::uint64_t lt = 0;
    const sep::Stats& t = sep::g_st;
    std::printf("[b3native] HULLSEP at VBlank %llu (B3NATIVE_HULLSEP %d, planes %u): tests %llu (+%llu), separated %llu (%.1f%%; by plane %llu, "
                "by box %llu), skipped %llu, separated but touching %llu; charged %llu a skip, measured %.0f a separated call (%llu)\n",
                (unsigned long long)vblank, hullsep_mode(), sep::g_planes, (unsigned long long)t.tests, (unsigned long long)(t.tests - lt),
                (unsigned long long)t.separated, t.tests ? 100.0 * double(t.separated) / double(t.tests) : 0.0,
                (unsigned long long)t.by_plane, (unsigned long long)t.by_box, (unsigned long long)t.skipped, (unsigned long long)t.touching,
                (unsigned long long)sep::estimate(hh::game_costs()), t.measured_n ? double(t.measured_sum) / double(t.measured_n) : 0.0,
                (unsigned long long)t.measured_n);
    lt = t.tests;
}

// B3NATIVE_SPEC_HULL (0 off, 1 on, 2 on with every hit checked live); used only with B3NATIVE_HULL=1
int spec_hull_mode() {   // CRASH60: also 3 (Jacobi, non-exact) / 4 (its check)
    static const int m = [] {
        const char *e = std::getenv("B3NATIVE_SPEC_HULL");
        const int v = e && *e ? std::atoi(e) : 0;
        return v >= 1 && v <= 4 ? v : 0;
    }();
    return m;
}
// the pass-through hook on CollideAndRespondPair (hot.cpp's install, after the natives' rows: above RESPOND's)
void spec_hull_hooks(HookTable& hooks, std::vector<Hook>& set) {
    if (spec_hull_mode() == 0) return;
    if (hull_mode() != 1) {
        std::printf("[b3native] SPEC_HULL (B3NATIVE_SPEC_HULL %d): ignored, it needs B3NATIVE_HULL 1 (HULL is %d)\n", spec_hull_mode(), hull_mode());
        return;
    }
    if (!hooks.has_row(sp::kCollidePair)) {
        std::printf("[b3native] SPEC_HULL: 001B7220 has no native row: not installed\n");
        return;
    }
    set.push_back(bind_hook(sp::kCollidePair, HookLayer::kPort, &sp::pair_hook, nullptr));
    sp::g_mode = spec_hull_mode();
    sp::g_hooked = true;
    if (const char* e = std::getenv("B3NATIVE_SPEC_HULL_EARLY"); e && *e && *e != '0') {   // FIRST-USE F9 (default 0: at the first contact)
        sp::init_once();
        std::printf("[b3native] FIRST-USE F9 SPEC_HULL started at the hook's install (B3NATIVE_SPEC_HULL_EARLY 1)\n");
    }
    std::printf("[b3native] SPEC_HULL (B3NATIVE_SPEC_HULL %d): the pair loop's hull tests (DoCollideHullToHull 0x2B8920) computed "
                "ahead on a helper thread from snapshots taken at CollideAndRespondPair's first call, used when the live "
                "inputs equal the snapshot byte for byte%s; %u job slots (%u KB)\n",
                sp::g_mode,
                sp::g_mode == 2   ? "; the check: every hit also run live and compared"
                : sp::g_mode == 3 ? "; CRASH60 Jacobi (NON-EXACT): a later pair's moved bodies (hulls equal, poses within "
                                    "B3NATIVE_SPEC_HULL_TOL) take the snapshot's result, positions moved along"
                : sp::g_mode == 4 ? "; CRASH60 Jacobi check: the stale results compared with the live native (which stands)"
                                  : "",
                sp::kMaxJobs,
                unsigned(sizeof(sp::Job) * sp::kMaxJobs / 1024u));
}

void register_hull2(std::vector<Fn>& out) {
    // zero tolerance: the generated statements in their order, so the check expects 0 differing words
    out.push_back({kHullToHull, "HullToHull", &hh_entry, false, 0.0f, 0.0f});
    out.push_back({kHullTris, "HullTris", &ht_entry, false, 0.0f, 0.0f});
    // HullToHull with the exact memo (the same address: one or the other)
    out.push_back({kHullToHull, "HullMemo", &hm::hull_memo, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
