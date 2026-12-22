// native_hot/rigvis.cpp -- native mode, CRASH-CPU cut 1: the crash camera's shot search, its rig visibility test, as an
// exact host function.
//   RigVis 0x354FD0  func_00354FD0
//   func_00353E10  0x353E10 inline (the frustum's score: IsCrashMode, func_00353C30, then the sphere tree walk)
//   ForAllSpheresResult 0x35C3E0  inline: the generated unit's walk
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3/GtMathPs2.h"

#include <cstdio>
#include <cstdlib>

// the generated units' guest-ABI wrappers (defined in their own units; declared as the generated units declare them)
void b3gen_00349980(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3, float a4, float a5);
float b3gen_00353C00(int a0, int a1);
float b3gen_00353E10(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2);
int b3gen_00131E40(b3host::gp<void> a0);
float b3gen_00353C30(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3);
void b3gen_0035C3E0(b3host::gp<void> self, b3host::gp<void> a0, unsigned int a1, b3host::gp<void> a2);
b3host::gp<void> b3gen_0019B6C0(b3host::gp<void> a0);
int b3gen_002BF0F0(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2);
void b3gen_0035BD80(b3host::gp<void> self, b3host::gp<void> a0, int a1);
b3host::gp<void> b3gen_0035C3D0(b3host::gp<void> self);
int b3gen_00353FA0(b3host::gp<void> a0, int a1, b3host::gp<void> a2, b3host::gp<void> a3);

namespace b3native::hot::rigvis {
constexpr gaddr kRigVis = 0x00354FD0u;
constexpr gaddr kFrustumScore = 0x00353E10u;
constexpr gaddr kForAllSpheres = 0x0035C3E0u;
constexpr gaddr kIntersectSphere = 0x002BF0F0u;
constexpr gaddr kLeafCallback = 0x00353FA0u;
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif

struct Stats {
    std::uint64_t calls = 0, native = 0, refused = 0, walks = 0, walks_gen = 0, spheres = 0, sph_direct = 0, leaves = 0,
                  leaf_direct = 0, deep = 0;
};
Stats g_st, g_last;

// a callee's row as call_direct would take it (the plain generated entry, unobserved), else null
template <gaddr A, auto Fn> inline const b3host::NativeOverride* callee_row() {
#if defined(B3NM_CALLS) && B3NM_CALLS && defined(B3NM_MEM) && B3NM_MEM
    return b3host::direct_row<A, Fn>();
#else
    return nullptr;
#endif
}
}  // namespace b3native::hot::rigvis

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/GtSphereTree_0035C3E0.cpp (namespace b3gen_GtSphereTree_0035C3E0): the types and the walk's
// statements, verbatim; the IntersectSphere and callback calls through `sphere_test` / `leaf` (below)
namespace b3n_rv_tree {
class CGtFrustum;
struct CGtIntersectionResult {
    u_long128 field_0;
    u_long128 field_10;
    ps2f field_20;
};
extern "C" void *__ct__Q29GtMathPs26CGtV3dFv(void *);
#define __ct__Q29GtMathPs26CGtV3dFv (b3host::guest_fn_direct<decltype(__ct__Q29GtMathPs26CGtV3dFv), 0x0019B6C0u, &::b3gen_0019B6C0>::call)
extern "C" void __ct__21CGtIntersectionResultFv(CGtIntersectionResult *);
#define __ct__21CGtIntersectionResultFv (b3host::guest_fn_direct<decltype(__ct__21CGtIntersectionResultFv), 0x0035C3D0u, &::b3gen_0035C3D0>::call)
struct UnkStruct_0035C3E0_sph { u_long128 field_0; };
struct UnkStruct_0035C3E0_n { b3host::gp<UnkStruct_0035C3E0_n> field_0; b3host::gp<UnkStruct_0035C3E0_n> field_4; };
struct CGtSphereTreeSphere {
    UnkStruct_0035C3E0_sph field_0;
    unsigned char pad_10[0x14];
    int field_24;
    UnkStruct_0035C3E0_n field_28;
};
enum EGtIntersectionResult { UnkEnum_0035C3E0_0, UnkEnum_0035C3E0_1 };
extern "C" EGtIntersectionResult IntersectSphere__14GtIntersectionFQ29GtMathPs29CGtSphereRC10CGtFrustumP21CGtIntersectionResult(
    UnkStruct_0035C3E0_sph, const CGtFrustum &, CGtIntersectionResult *);
#define IntersectSphere__14GtIntersectionFQ29GtMathPs29CGtSphereRC10CGtFrustumP21CGtIntersectionResult (b3host::guest_fn_direct<decltype(IntersectSphere__14GtIntersectionFQ29GtMathPs29CGtSphereRC10CGtFrustumP21CGtIntersectionResult), 0x002BF0F0u, &::b3gen_002BF0F0>::call)
class CGtSphereTree {
public:
    b3host::gp<UnkStruct_0035C3E0_n> field_0;
    b3host::gp<UnkStruct_0035C3E0_n> field_4;
    UnkStruct_0035C3E0_n field_8;
    unsigned char pad_10[0x3C];
    b3host::gp<const CGtFrustum> field_4C;
    unsigned char pad_50[0x4];
    b3host::gfn<bool(const CGtSphereTreeSphere *, EGtIntersectionResult, const CGtIntersectionResult &, void *)> field_54;
    b3host::gp<void> field_58;
};
static_assert(offsetof(CGtSphereTree, field_4C) == 0x4C && offsetof(CGtSphereTree, field_58) == 0x58, "rigvis: tree layout");

// IntersectSphere(sc, *t->field_4C, &res): straight into its wrapper when call_direct would take its plain row
inline EGtIntersectionResult sphere_test(CGtSphereTree *t, UnkStruct_0035C3E0_sph &sc, CGtIntersectionResult &res) {
    using namespace b3native::hot;
    ++rigvis::g_st.spheres;
    if (const b3host::NativeOverride *n = rigvis::callee_row<rigvis::kIntersectSphere, &::b3gen_002BF0F0>()) {
        ++rigvis::g_st.sph_direct;
        const int v = ::b3gen_002BF0F0(b3host::gp<void>(&sc), t->field_4C.cast<void>(), b3host::gp<void>(&res));
        charge(n->cost);
        return static_cast<EGtIntersectionResult>(v);
    }
    return IntersectSphere__14GtIntersectionFQ29GtMathPs29CGtSphereRC10CGtFrustumP21CGtIntersectionResult(sc, *t->field_4C, &res);
}
// t->field_54(s, r, res, t->field_58): func_00353FA0 straight into its wrapper when it is the callback and call_guest's
// dispatch would run its plain row; else the generated gfn call
inline void leaf(CGtSphereTree *t, const CGtSphereTreeSphere *s, EGtIntersectionResult r, CGtIntersectionResult &res) {
    using namespace b3native::hot;
    ++rigvis::g_st.leaves;
    if (t->field_54.raw == rigvis::kLeafCallback)
        if (const b3host::NativeOverride *n = rigvis::callee_row<rigvis::kLeafCallback, &::b3gen_00353FA0>()) {
            ++rigvis::g_st.leaf_direct;
            (void)::b3gen_00353FA0(b3host::gp<void>(const_cast<CGtSphereTreeSphere *>(s)), static_cast<int>(r), b3host::gp<void>(&res),
                                   t->field_58);
            charge(n->cost);
            return;
        }
    t->field_54(s, r, res, t->field_58);
}
// the generated unit's RecursiveFrustumTestResult levels 1..8 (func_0035C3E0_rc1..rc8): D 1..6 plain, 7 with the
// result's two CGtV3d constructors out of line, 8 with CGtIntersectionResult's; level 8's children by the call
template <int D>
void level(CGtSphereTree *t, const CGtSphereTreeSphere *s, EGtIntersectionResult r) {
    b3host::GuestLocal<CGtIntersectionResult> b3_esc_res; CGtIntersectionResult &res = *b3_esc_res;
    if constexpr (D == 8) {
        __ct__21CGtIntersectionResultFv(&res);
    } else if constexpr (D == 7) {
        __ct__Q29GtMathPs26CGtV3dFv(&res.field_0);
        __ct__Q29GtMathPs26CGtV3dFv(&res.field_10);
    }
    if (r == 1) {
        b3host::GuestLocal<UnkStruct_0035C3E0_sph> b3_esc_sc(b3host::copy_init, s->field_0); UnkStruct_0035C3E0_sph &sc = *b3_esc_sc;
        r = sphere_test(t, sc, res);
        if (r == 0) return;
    }
    if (s->field_24 == 0) {
        leaf(t, s, r, res);
    } else {
        UnkStruct_0035C3E0_n *n = s->field_28.field_0;
        while (n != &s->field_28) {
            const CGtSphereTreeSphere *c = b3host::pcast<const CGtSphereTreeSphere>((b3host::pcast<char>(n) - 0x14));
            n = n->field_0;
            if constexpr (D == 8) {
                ++b3native::hot::rigvis::g_st.deep;
                b3host::call_direct<void, 0x0035BD80u, &::b3gen_0035BD80>(b3host::ptr_arg(t), b3host::stub_arg<const CGtSphereTreeSphere *>(c),
                                                                       b3host::stub_arg<EGtIntersectionResult>(r));
            } else {
                level<D + 1>(t, c, r);
            }
        }
    }
}
// CGtSphereTree::ForAllSpheresResult(f, cb, ud) 0x35C3E0
void for_all_spheres(CGtSphereTree *self, const CGtFrustum &f,
                     b3host::gfn<bool(const CGtSphereTreeSphere *, EGtIntersectionResult, const CGtIntersectionResult &, void *)> cb, void *ud) {
    CGtSphereTree *t = self;
    self->field_4C = &f;
    self->field_54 = cb;
    self->field_58 = ud;
    UnkStruct_0035C3E0_n *n = self->field_0;
    while (n != b3host::pcast<UnkStruct_0035C3E0_n>(self)) {
        const CGtSphereTreeSphere *c = b3host::pcast<const CGtSphereTreeSphere>((b3host::pcast<char>(n) - 0x14));
        level<1>(t, c, (EGtIntersectionResult)1);
        n = n->field_0;
    }
    const CGtSphereTreeSphere *s;
    for (UnkStruct_0035C3E0_n *m = self->field_8.field_0; m != &self->field_8; m = m->field_0) {
        s = b3host::pcast<const CGtSphereTreeSphere>((b3host::pcast<char>(m) - 0x14));
        b3host::GuestLocal<CGtIntersectionResult> b3_esc_res; CGtIntersectionResult &res = *b3_esc_res;
        b3host::GuestLocal<UnkStruct_0035C3E0_sph> b3_esc_sc(b3host::copy_init, s->field_0); UnkStruct_0035C3E0_sph &sc = *b3_esc_sc;
        EGtIntersectionResult r = sphere_test(self, sc, res);
        if (r != 0) leaf(self, s, r, res);
    }
}
#undef __ct__Q29GtMathPs26CGtV3dFv
#undef __ct__21CGtIntersectionResultFv
#undef IntersectSphere__14GtIntersectionFQ29GtMathPs29CGtSphereRC10CGtFrustumP21CGtIntersectionResult
}  // namespace b3n_rv_tree

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/func_00353E10.cpp (namespace b3gen_func_00353E10): verbatim, ForAllSpheresResult inline
namespace b3n_rv_score {
struct UnkStruct_00353E10;
struct UnkStruct_00353E10_1;
struct UnkStruct_00353E10_4;
struct UnkStruct_00353E10_5;
struct UnkStruct_00353E10_a1;
struct UnkStruct_00353E10_a2;
struct UnkStruct_D_004EE040;
struct UnkStruct_func_00353FA0;
struct UnkStruct_00353E10_a2 {
    u_long128 field_0;
};
struct UnkStruct_00353E10_1 {
    u_long128 field_0;
    int field_10;
    ps2f field_14;
    unsigned char field_18;
    unsigned char pad_19[0x7];
};
struct UnkStruct_00353E10_a1 {
    unsigned char pad_0[0x10];
    GtMathPs2::CGtV3d field_10;
};
struct UnkStruct_00353E10_4 {
    unsigned char pad_0[0x204];
    b3host::gp<UnkStruct_00353E10_5> field_204;
};
struct UnkStruct_00353E10_5 {
    unsigned char pad_0[0x30];
    u_long128 field_30;
};
struct UnkStruct_D_004EE040 {
    unsigned char pad_0[0x10];
};
struct UnkStruct_func_00353FA0 {
    unsigned char pad_0[0x10];
};
struct UnkStruct_00353E10 {
    unsigned char pad_0[0x1000];
    b3host::gp<UnkStruct_00353E10_4> field_1000;
    unsigned char pad_1004[0x44];
    unsigned char field_1048;
};
#define D_004EE040 (b3host::guest_global<UnkStruct_D_004EE040>(0x004EE040u))
#define func_00353FA0 (b3host::guest_global<UnkStruct_func_00353FA0>(0x00353FA0u))
extern "C" void ForAllSpheresResult__13CGtSphereTreeFRC10CGtFrustumPFPC19CGtSphereTreeSphere21EGtIntersectionResultRC21CGtIntersectionResultPv_bPv(void *, const void *, const void *, void*);
#define ForAllSpheresResult__13CGtSphereTreeFRC10CGtFrustumPFPC19CGtSphereTreeSphere21EGtIntersectionResultRC21CGtIntersectionResultPv_bPv (b3host::guest_fn_direct<decltype(ForAllSpheresResult__13CGtSphereTreeFRC10CGtFrustumPFPC19CGtSphereTreeSphere21EGtIntersectionResultRC21CGtIntersectionResultPv_bPv), 0x0035C3E0u, &::b3gen_0035C3E0>::call)
extern "C" int func_00131E40(void *);
#define func_00131E40 (b3host::guest_fn_direct<decltype(func_00131E40), 0x00131E40u, &::b3gen_00131E40>::call)
extern "C" ps2f func_00353C30(UnkStruct_00353E10 *, void *, void *, void *);
#define func_00353C30 (b3host::guest_fn_direct<decltype(func_00353C30), 0x00353C30u, &::b3gen_00353C30>::call)

struct UnkStruct_00353E10_pad { int x[4]; UnkStruct_00353E10_pad() {} ~UnkStruct_00353E10_pad() {} };

// 0x00353E10
ps2f frustum_score(UnkStruct_00353E10 * self, UnkStruct_00353E10_a1 * p0, const UnkStruct_00353E10_a2 * p1)
{
    u_long128 q;
    b3host::GuestLocal<GtMathPs2::CGtV3d> b3_esc_neg; GtMathPs2::CGtV3d &neg = *b3_esc_neg;
    b3host::ArenaLocal<UnkStruct_00353E10_1> b3_esc_local; UnkStruct_00353E10_1 &local = *b3_esc_local;
    UnkStruct_00353E10_pad pad;
    q = p1->field_0;
    ps2f v1 = 0.0f;
    if (func_00131E40(&D_004EE040) != 0) {
        neg = -p0->field_10;
        v1 = func_00353C30(self, &q, &self->field_1000->field_204->field_30, &neg);
    }
    if (0.0f == v1) {
        local.field_14 = 0.0f;
        local.field_0 = self->field_1000->field_204->field_30;
        local.field_10 = b3host::icast<int>(self->field_1000);
        if (func_00131E40(&D_004EE040) == 0 && self->field_1048 != 0) {
            local.field_18 = 1;
        } else {
            local.field_18 = 0;
        }
        // ForAllSpheresResult(self, p0, &func_00353FA0, &local): inline when call_direct would take its plain row
        if (const b3host::NativeOverride *n = b3native::hot::rigvis::callee_row<b3native::hot::rigvis::kForAllSpheres, &::b3gen_0035C3E0>()) {
            ++b3native::hot::rigvis::g_st.walks;
            b3n_rv_tree::for_all_spheres(
                b3host::pcast<b3n_rv_tree::CGtSphereTree>(self), *b3host::pcast<const b3n_rv_tree::CGtFrustum>(p0),
                b3host::gfn<bool(const b3n_rv_tree::CGtSphereTreeSphere *, b3n_rv_tree::EGtIntersectionResult,
                                 const b3n_rv_tree::CGtIntersectionResult &, void *)>::from_raw(0x00353FA0u),
                b3host::pcast<void>(&local));
            b3native::hot::charge(n->cost);
        } else {
            ++b3native::hot::rigvis::g_st.walks_gen;
            ForAllSpheresResult__13CGtSphereTreeFRC10CGtFrustumPFPC19CGtSphereTreeSphere21EGtIntersectionResultRC21CGtIntersectionResultPv_bPv(self, p0, b3host::pcast<const void>(&func_00353FA0), b3host::pcast<void>(&local));
        }
        v1 = v1 + local.field_14;
    }
    return v1;
}
#undef D_004EE040
#undef func_00353FA0
#undef ForAllSpheresResult__13CGtSphereTreeFRC10CGtFrustumPFPC19CGtSphereTreeSphere21EGtIntersectionResultRC21CGtIntersectionResultPv_bPv
#undef func_00131E40
#undef func_00353C30
}  // namespace b3n_rv_score

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/func_00354FD0.cpp (namespace b3gen_func_00354FD0): verbatim, func_00353E10 inline
namespace b3n_rv_rig {
using namespace GtMathPs2;
class CGtFrustum;
struct UnkStruct_00354FD0;
struct UnkStruct_00354FD0_4;
struct UnkStruct_00354FD0_5;
struct UnkStruct_00354FD0_6;
struct UnkStruct_00354FD0_a1;
struct UnkStruct_D_004E0D60;
struct UnkStruct_00354FD0_a1 {
    unsigned char pad_0[0xB8];
    ps2f field_B8;
};
struct UnkStruct_D_004E0D60 {
    ps2f field_0;
};
struct UnkStruct_00354FD0_4 {
    unsigned char pad_0[0x30];
    b3host::gp<UnkStruct_00354FD0_5> field_30;
};
struct UnkStruct_00354FD0_5 {
    unsigned char pad_0[0x58];
    b3host::gp<UnkStruct_00354FD0_6> field_58;
    unsigned char pad_5C[0x18];
    ps2f field_74;
    unsigned char pad_78[0xC];
    ps2f field_84;
    ps2f field_88;
};
struct UnkStruct_00354FD0_6 {
    unsigned char pad_0[0x68];
    ps2f field_68;
    ps2f field_6C;
};
struct UnkStruct_00354FD0 {
    unsigned char pad_0[0x8];
    int field_8;
    unsigned char pad_C[0x8];
    b3host::gp<UnkStruct_00354FD0_4> field_14;
};
struct UnkStruct_00354FD0_fr { unsigned char pad_0[0x60]; };
extern "C" void ConstructPerspective__17CGtFrustumBuilderFP10CGtFrustumRCQ29GtMathPs212CGtMatrix3x4RCQ29GtMathPs26CGtV2dRCQ29GtMathPs26CGtV2dff(void *, void *, void *, void *, ps2f, ps2f);
#define ConstructPerspective__17CGtFrustumBuilderFP10CGtFrustumRCQ29GtMathPs212CGtMatrix3x4RCQ29GtMathPs26CGtV2dRCQ29GtMathPs26CGtV2dff (b3host::guest_fn_direct<decltype(ConstructPerspective__17CGtFrustumBuilderFP10CGtFrustumRCQ29GtMathPs212CGtMatrix3x4RCQ29GtMathPs26CGtV2dRCQ29GtMathPs26CGtV2dff), 0x00349980u, &::b3gen_00349980>::call)
static inline ps2f tanf(ps2f p0) { return b3host::call_guest<ps2f>(0x0011E220u, p0); }
extern "C" ps2f func_00353C00(int, void *, void *);
#define func_00353C00 (b3host::guest_fn_direct<decltype(func_00353C00), 0x00353C00u, &::b3gen_00353C00>::call)
extern "C" ps2f func_00353E10(int, void *, void *, ps2f);
#define func_00353E10 (b3host::guest_fn_direct<decltype(func_00353E10), 0x00353E10u, &::b3gen_00353E10>::call)

// 0x00354FD0
ps2f rig_score(UnkStruct_00354FD0 * self, UnkStruct_00354FD0_a1 * p0, int p1, int p2)
{
    b3host::GuestLocal<CGtV2d> b3_esc_b; CGtV2d &b = *b3_esc_b;
    b3host::GuestLocal<CGtV2d> b3_esc_a; CGtV2d &a = *b3_esc_a;
    b3host::GuestLocal<UnkStruct_00354FD0_fr> b3_esc_fr; UnkStruct_00354FD0_fr &fr = *b3_esc_fr;
    b.marValues[0] = 0;
    b.marValues[1] = 0;
    if (p1 == 0) {
        UnkStruct_00354FD0_6 * t2 = self->field_14->field_30->field_58;
        a.SetX(t2->field_68);
        a.SetY(t2->field_6C);
        a.SetY(0.75f * a.Y());
    } else {
        a.marValues[0] = tanf(0.017453292f * (0.5f * p0->field_B8));
        a.marValues[1] = 0.75f * (b3host::ee_div(a.marValues[0], self->field_14->field_30->field_74));
    }
    ConstructPerspective__17CGtFrustumBuilderFP10CGtFrustumRCQ29GtMathPs212CGtMatrix3x4RCQ29GtMathPs26CGtV2dRCQ29GtMathPs26CGtV2dff(b3host::pcast<CGtFrustum>(&fr), (b3host::pcast<char>(p0) + 0x40), &a, &b, self->field_14->field_30->field_84, self->field_14->field_30->field_88);
    ps2f r;
    if (p2 != 0) {
        r = func_00353C00(self->field_8, &fr, (b3host::pcast<char>(p0) + 0x70));
    } else if (const b3host::NativeOverride *n = b3native::hot::rigvis::callee_row<b3native::hot::rigvis::kFrustumScore, &::b3gen_00353E10>()) {
        // func_00353E10(self->field_8, &fr, p0 + 0x70, a.X()) inline (its fourth argument is not read)
        r = b3n_rv_score::frustum_score(b3host::gp<b3n_rv_score::UnkStruct_00353E10>::from_raw(static_cast<b3host::gaddr>(self->field_8)).get(),
                                        b3host::pcast<b3n_rv_score::UnkStruct_00353E10_a1>(&fr),
                                        b3host::pcast<const b3n_rv_score::UnkStruct_00353E10_a2>((b3host::pcast<char>(p0) + 0x70)));
        b3native::hot::charge(n->cost);
    } else {
        r = func_00353E10(self->field_8, &fr, (b3host::pcast<char>(p0) + 0x70), a.X());
    }
    return r;
}
#undef ConstructPerspective__17CGtFrustumBuilderFP10CGtFrustumRCQ29GtMathPs212CGtMatrix3x4RCQ29GtMathPs26CGtV2dRCQ29GtMathPs26CGtV2dff
#undef func_00353C00
#undef func_00353E10
// the guest-ABI wrapper (as b3gen_00354FD0): native_entry reads the call's registers into it
float rig_wrapper(b3host::gp<void> a0, b3host::gp<void> a1, int a2, int a3) {
    return static_cast<float>(rig_score(a0.cast<UnkStruct_00354FD0>(), a1.cast<UnkStruct_00354FD0_a1>(), a2, a3));
}
}  // namespace b3n_rv_rig

namespace b3native::hot {
namespace {
using namespace rigvis;
int g_mode = -1;
unsigned g_every = 16;
int g_ref = 0;   // inside the check's generated run
shadow::Counts g_counts{"RIGVIS", "RIGVIS", "dataflow/-/-/-/-", &rigvis_mode};

inline void rig_native(const CallArgs& a, CallResult& r) { b3host::native_entry<&b3n_rv_rig::rig_wrapper>(a, r); }

// 0x354FD0 func_00354FD0(director, rig, p1, p2) -> f0
void rig_entry(const CallArgs& a, CallResult& r, HookEntry next) {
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
    if (g_mode == 2 && c.calls % g_every == 0) [[unlikely]] {
        if (!detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_ref, 300000u, [&](CallResult& rn) { rig_native(a, rn); }))
            return;
        ++c.skipped;
    }
    ++c.native;
    ++g_st.native;
    rig_native(a, r);
}
}  // namespace

int rigvis_mode() {
    if (g_mode < 0) g_mode = shadow::env_mode("B3NATIVE_RIGVIS");
    return g_mode;
}
void rigvis_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_RIGVIS_CHECK_EVERY", 16);
        std::printf("[b3native] RIGVIS (B3NATIVE_RIGVIS %d; CRASH-CPU cut 1): the crash camera's rig score func_00354FD0 0x354FD0 as a host "
                    "function (func_00353E10 and ForAllSpheresResult inline, IntersectSphere / func_00353FA0 straight into their "
                    "generated wrappers when plain)%s%s\n",
                    rigvis_mode(), kDataflow ? " (B3_DATAFLOW build: every call refused)" : "",
                    rigvis_mode() == 2 ? "; the check: whole guest RAM, the generated function kept" : "");
        if (rigvis_mode() == 2) std::printf("[b3native] RIGVIS check: every %u-th call\n", g_every);
        return true;
    }();
    (void)once;
}
void rigvis_counters(std::uint64_t vblank) {
    const Stats& s = g_st;
    const Stats& l = g_last;
    if (s.calls == l.calls && s.calls != 0) return;   // nothing new (crash steps only): no line
    std::printf("[b3native] RIGVIS at VBlank %llu (B3NATIVE_RIGVIS %d): calls %llu (+%llu), native %llu, refused %llu; walks inline %llu "
                "(+%llu) / generated %llu, spheres %llu (+%llu; direct %llu), leaves %llu (+%llu; direct %llu), past level 8 %llu; "
                "RAM check %llu, differ %llu, not checked %llu\n",
                (unsigned long long)vblank, g_mode, (unsigned long long)s.calls, (unsigned long long)(s.calls - l.calls),
                (unsigned long long)s.native, (unsigned long long)s.refused, (unsigned long long)s.walks,
                (unsigned long long)(s.walks - l.walks), (unsigned long long)s.walks_gen, (unsigned long long)s.spheres,
                (unsigned long long)(s.spheres - l.spheres), (unsigned long long)s.sph_direct, (unsigned long long)s.leaves,
                (unsigned long long)(s.leaves - l.leaves), (unsigned long long)s.leaf_direct, (unsigned long long)s.deep,
                (unsigned long long)g_counts.checks, (unsigned long long)g_counts.differ, (unsigned long long)g_counts.skipped);
    g_last = s;
}
void register_rigvis(std::vector<Fn>& out) {
    out.push_back({kRigVis, "RigVis", &rig_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
