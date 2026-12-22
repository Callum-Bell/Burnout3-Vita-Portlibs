// native_hot/fxspawn.cpp -- native mode, P1 FX-SPAWN: the crash effects' two spawn bursts as exact host functions,
// their spawn callees inline.
//   FxPopcorn 0x25D430  func_0025D430
//   FxSparks  0x25D930 func_0025D930 (DoCrazySparksWithWorld's tail)
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3host/native_backend.h"
#include "b3host/host_thread.h"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// the direct callees' guest-ABI wrappers (defined in their own units; declared as the generated units declare them)
void b3gen_00263C40(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1, float a2, float a3, bool a4);
void b3gen_00365E80(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1, float a2, float a3);

#include "b3/GtMath.h"
#include "b3/GtMathPs2.h"
#include "b3/_unclassified/GtRandom.h"

namespace b3fxspawn {
using namespace GtMathPs2;
using b3host::gaddr;

// ---- the check's write log (=2): every guest store the native makes, its bytes before (orig) and after (nat) ----
struct Ent {
    unsigned char* p;
    unsigned n;
    unsigned char orig[32];
    unsigned char nat[32];
};
std::vector<Ent> g_log;
template <bool L> [[gnu::always_inline]] inline void note(void* p, unsigned n) {
    if constexpr (L) {
        Ent e;
        e.p = static_cast<unsigned char*>(p);
        e.n = n;
        std::memcpy(e.orig, p, n);
        std::memset(e.nat, 0, sizeof e.nat);
        g_log.push_back(e);
    } else {
        (void)p;
        (void)n;
    }
}

// the inlined callees' row costs (direct_row's, read by the hook before the call)
std::uint32_t g_cost_pop = 0, g_cost_spark = 0;

// ---- CV3dRandomiser.h (gen/native_nm/include/b3/_unclassified), B3_RANDOMISER_STATE 0x01D9D190 (both units) ----
#define gEffectsRandomiserScales (b3host::guest_global<GtMathPs2::CGtV4d>(0x01D9D190u))
static const GtMathPs2::CGtV4d kEffectsRandomiser2E23(8388608.0f, 8388608.0f, 8388608.0f, 8388608.0f);

struct CV3dRandomiser {
    CGtV3d mVecA;
    CGtV3d mVecB;
    CGtV3d RandomInterpolate(b3asm::State& _eS);
    CGtV3d RandomiseXYZ(b3asm::State& _eS);
};
// the header's statements, each with the thread's State handed in (`auto& _eS = b3asm::state();` hoisted)
inline CGtV3d CV3dRandomiser::RandomInterpolate(b3asm::State& _eS)
{
    u_long128 r, t, d, st, o;
    do { b3asm::Q _o0 = {}; /* vrnext.x %0, $R */ _eS.r = b3asm::r_next(_eS.r); _o0 = b3asm::fill<1>(_o0, _eS.r); b3asm::vf_out(r, _o0); } while (0);
    st = gEffectsRandomiserScales.mData;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(st); b3asm::Q _o2 = b3asm::vf_in(r); /* vmulx.x %0, %1, %2x */ _o0 = b3asm::vmul<1>(_o1, _o1, b3asm::bc<0>(_o2)); b3asm::vf_out(t, _o0); } while (0);
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(kEffectsRandomiser2E23.mData); b3asm::Q _o2 = b3asm::vf_in(t); /* vaddax.x $ACC, %1, %2x */ _eS.acc = b3asm::vadd<1>(_eS.acc, _o1, b3asm::bc<0>(_o2)); /* vmsubaw.x $ACC, %1, $vf0w */ _eS.acc = b3asm::vmsub<1>(_eS.acc, _eS.acc, _o1, b3asm::bc<3>(b3asm::vf0())); /* vmsubw.x %0, %2, $vf0w */ _o0 = b3asm::vmsub<1>(_o2, _eS.acc, _o2, b3asm::bc<3>(b3asm::vf0())); b3asm::vf_out(d, _o0); } while (0);
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(st); /* vmr32.xyzw %0, %1 */ _o0 = b3asm::vmr32<15>(_o0, _o1); b3asm::vf_out(st, _o0); } while (0);
    gEffectsRandomiserScales.mData = st;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(mVecA.mData); b3asm::Q _o2 = b3asm::vf_in(mVecB.mData); b3asm::Q _o3 = b3asm::vf_in(d); /* vaddax.xyz $ACC, %1, $vf0x */ _eS.acc = b3asm::vadd<7>(_eS.acc, _o1, b3asm::bc<0>(b3asm::vf0())); /* vmaddx.xyz %0, %2, %3x */ _o0 = b3asm::vmadd<7>(_o2, _eS.acc, _o2, b3asm::bc<0>(_o3)); b3asm::vf_out(o, _o0); } while (0);
    return GtMathPs2::CGtV3d(o);
}
inline CGtV3d CV3dRandomiser::RandomiseXYZ(b3asm::State& _eS)
{
    u_long128 r, t, d, st, o;
    do { b3asm::Q _o0 = {}; /* vrnext.x %0, $R */ _eS.r = b3asm::r_next(_eS.r); _o0 = b3asm::fill<1>(_o0, _eS.r); b3asm::vf_out(r, _o0); } while (0);
    do { b3asm::Q _o0 = b3asm::vf_in(r); /* vrnext.y %0, $R */ _eS.r = b3asm::r_next(_eS.r); _o0 = b3asm::fill<2>(_o0, _eS.r); b3asm::vf_out(r, _o0); } while (0);
    do { b3asm::Q _o0 = b3asm::vf_in(r); /* vrnext.z %0, $R */ _eS.r = b3asm::r_next(_eS.r); _o0 = b3asm::fill<4>(_o0, _eS.r); b3asm::vf_out(r, _o0); } while (0);
    st = gEffectsRandomiserScales.mData;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(st); b3asm::Q _o2 = b3asm::vf_in(r); /* vmul.xyz %0, %1, %2 */ _o0 = b3asm::vmul<7>(_o1, _o1, _o2); b3asm::vf_out(t, _o0); } while (0);
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(kEffectsRandomiser2E23.mData); b3asm::Q _o2 = b3asm::vf_in(t); /* vadda.xyz $ACC, %1, %2 */ _eS.acc = b3asm::vadd<7>(_eS.acc, _o1, _o2); /* vmsubaw.xyz $ACC, %1, $vf0w */ _eS.acc = b3asm::vmsub<7>(_eS.acc, _eS.acc, _o1, b3asm::bc<3>(b3asm::vf0())); /* vmsubw.xyz %0, %2, $vf0w */ _o0 = b3asm::vmsub<7>(_o2, _eS.acc, _o2, b3asm::bc<3>(b3asm::vf0())); b3asm::vf_out(d, _o0); } while (0);
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(st); /* vmr32.xyzw %0, %1 */ _o0 = b3asm::vmr32<15>(_o0, _o1); b3asm::vf_out(st, _o0); } while (0);
    gEffectsRandomiserScales.mData = st;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(mVecA.mData); b3asm::Q _o2 = b3asm::vf_in(mVecB.mData); b3asm::Q _o3 = b3asm::vf_in(d); /* vaddax.xyz $ACC, %1, $vf0x */ _eS.acc = b3asm::vadd<7>(_eS.acc, _o1, b3asm::bc<0>(b3asm::vf0())); /* vmadd.xyz %0, %2, %3 */ _o0 = b3asm::vmadd<7>(_o2, _eS.acc, _o2, _o3); b3asm::vf_out(o, _o0); } while (0);
    return GtMathPs2::CGtV3d(o);
}

// ---- SpawnBouncyPopcorn 0x365E80 (its unit, the escaped-local stand-ins dropped; the check's notes before the stores) ----
namespace pop {
static inline ps2f sqrtf(ps2f x) { return b3fp::sqrt(x); }   /* decomp2host T16: sqrt.s */
struct UnkStruct_00365E80_p { CGtV3dPlus field_0; CGtV3dPlus field_10; };
struct UnkStruct_00365E80_b { ps2f field_0[4]; UnkStruct_00365E80_p field_10[4]; };

class CB3PopcornArray {
public:
    template <bool L> void SpawnBouncyPopcorn(CGtV3d pos, CGtV3d vel, ps2f t, ps2f h);
    u_long128 field_0;
    ps2f field_10;
    ps2f field_14;
    ps2f field_18;
    b3host::gp<UnkStruct_00365E80_b> field_1C;
    b3host::gp<char> field_20;
    int field_24;
    int field_28;
};
static_assert(offsetof(CB3PopcornArray, field_1C) == 0x1C && offsetof(CB3PopcornArray, field_28) == 0x28);
static_assert(sizeof(UnkStruct_00365E80_p) == 32 && sizeof(UnkStruct_00365E80_b) == 0x90);

template <bool L>
inline void CB3PopcornArray::SpawnBouncyPopcorn(CGtV3d pos, CGtV3d vel, ps2f t, ps2f h)
{
    CGtV3d pc __attribute__((uninitialized)); pc = pos; /* decomp2host T8 */
    CGtV3d vc __attribute__((uninitialized)); vc = vel; /* decomp2host T8 */
    int i __attribute__((uninitialized)); i = field_28; /* decomp2host T8 */
    int q __attribute__((uninitialized)); q = i / 4; /* decomp2host T8 */
    int r __attribute__((uninitialized)); r = i & 3; /* decomp2host T8 */
    UnkStruct_00365E80_b *b __attribute__((uninitialized)); b = &field_1C[q]; /* decomp2host T8 */
    UnkStruct_00365E80_p *p __attribute__((uninitialized)); p = &b->field_10[r]; /* decomp2host T8 */
    note<L>(&field_28, 4u);
    note<L>(p, 32u);
    note<L>(&b->field_0[r], 4u);
    field_28++;
    if (field_28 == field_24) goto wrap;
back:
    ps2f vy __attribute__((uninitialized)); vy = vc.Y(); /* decomp2host T8 */
    if (vy < 0.0f && h <= 0.0f) vy = -vy;
    ps2f g __attribute__((uninitialized)); g = field_10; /* decomp2host T8 */
    ps2f d __attribute__((uninitialized)); d = vy * vy - g * h; /* decomp2host T8 */
    if (d <= 0.0f) {
        p->field_0.SetGtV3d(pc);
        (p->field_0).SetPlus(pc.Y());
        p->field_10.SetGtV3d(vc);
        (p->field_10).SetPlus(vc.Y());
        b->field_0[r] = t;
        return;
    } else {
        ps2f s __attribute__((uninitialized)); s = sqrtf(d); /* decomp2host T8 */
        ps2f tt __attribute__((uninitialized)); tt = field_14 * (s + vy); /* decomp2host T8 */
        ps2f gt __attribute__((uninitialized)); gt = g * tt; /* decomp2host T8 */
        ps2f nv __attribute__((uninitialized)); nv = field_18 * (vy + gt) - gt; /* decomp2host T8 */
        p->field_0.SetGtV3d(pc);
        (p->field_0).SetPlus(((((((pc.Y()) - (h))) - (nv * tt))) - (0.5f * field_10 * tt * tt)));
        p->field_10.SetGtV3d(vc);
        p->field_10.SetPlus(nv);
        b->field_0[r] = t;
    }
    return;
wrap:
    field_28 = 0;
    goto back;
}
}  // namespace pop

// ---- SpawnBouncySpark 0x263C40 (its unit; the N140 dead host frame pads dropped: host stack only) ----
namespace spk {
static inline ps2f sqrtf(ps2f x) { return b3fp::sqrt(x); }   /* decomp2host T16: sqrt.s */
struct UnkStruct_00263C40_p {
    CGtV3dPlus field_0;
    CGtV3dPlus field_10;
    void Set(CGtV3dPlus p, CGtV3dPlus v) { field_0 = p; field_10 = v; }
};
struct UnkStruct_00263C40_b { ps2f field_0[4]; UnkStruct_00263C40_p field_10[4]; };
struct UnkStruct_00263C40_slot { b3host::gp<unsigned char> field_0; int field_4; int field_8; ps2f field_C; };
struct UnkStruct_00263C40_ring {
    UnkStruct_00263C40_slot field_0[4];
    int field_40;
    ps2f field_44;
};
struct UnkStruct_00263C40_98 {
    unsigned char pad_0[0x50];
    ps2f field_50;
    ps2f field_54;
};
class CB3SparkArray {
public:
    template <bool L> void SpawnBouncySpark(CGtV3d pos, CGtV3d vel, ps2f t, ps2f h, bool b);
    UnkStruct_00263C40_ring field_0;
    unsigned char pad_48[0x50];
    b3host::gp<UnkStruct_00263C40_98> field_98;
};
static_assert(sizeof(UnkStruct_00263C40_p) == 32 && offsetof(UnkStruct_00263C40_ring, field_44) == 0x44);
static_assert(offsetof(CB3SparkArray, field_98) == 0x98);

static inline u_long128 SpawnBouncySpark_inl1(ps2f f) { u_long128 s; do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(f); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(s, _o0); } while (0); return s; }
static inline YAxisType SpawnBouncySpark_inl2(YAxisType a, ps2f f) {
    u_long128 r;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.lVector); b3asm::Q _o2 = b3asm::vf_in(SpawnBouncySpark_inl1(f)); /* vsubx.y %0, %1, %2x */ _o0 = b3asm::vsub<2>(_o1, _o1, b3asm::bc<0>(_o2)); b3asm::vf_out(r, _o0); } while (0);
    return YAxisType(r);
}
static inline void SpawnBouncySpark_inl3(CGtV3dPlus &p, CGtV3d v) { u_long128 a = v.mData; u_long128 m = p.mData; do { b3asm::Q _o0 = b3asm::vf_in(m); b3asm::Q _o1 = b3asm::vf_in(a); /* vadd.xyz %0, $vf0, %1 */ _o0 = b3asm::vadd<7>(_o0, b3asm::vf0(), _o1); b3asm::vf_out(m, _o0); } while (0); p.mData = m; }

template <bool L>
inline void CB3SparkArray::SpawnBouncySpark(CGtV3d pos, CGtV3d vel, ps2f t, ps2f h, bool b)
{
    CGtV3d pc = pos;
    CGtV3d vc = vel;
    UnkStruct_00263C40_ring *o;
    if (b) o = b3host::pcast<UnkStruct_00263C40_ring>((b3host::pcast<char>(this) + 0x4C));
    else o = &field_0;
    UnkStruct_00263C40_slot *s = &o->field_0[o->field_40];
    int c = s->field_8;
    UnkStruct_00263C40_b *u = b3host::pcast<UnkStruct_00263C40_b>((b3host::icast<unsigned int>((s->field_0 + (c / 4) * 0x90)) | 0x20000000));
    int r = c & 3;
    UnkStruct_00263C40_p *d = &u->field_10[r];
    note<L>(&s->field_8, 4u);
    note<L>(&o->field_40, 4u);
    note<L>(d, 32u);
    note<L>(&u->field_0[r], 4u);
    note<L>(&o->field_44, 4u);
    s->field_8++;
    if (s->field_8 == s->field_4) s->field_8 = 0;
    o->field_40++;
    o->field_40 &= 3;
    ps2f vy = vc.Y();
    if (vy < 0.0f && h <= 0.0f) vy = -vy;
    ps2f g = field_98->field_50;
    ps2f dd = vy * vy - 2.0f * g * h;
    CGtV3dPlus P;
    SpawnBouncySpark_inl3(P, pc);
    CGtV3dPlus V;
    SpawnBouncySpark_inl3(V, vc);
    ps2f tt;
    if (dd > 0.0f && (tt = vy + s->field_C * g, dd < tt * tt)) {
        ps2f sq = sqrtf(dd);
        ps2f tm = (b3host::ee_div(-1.0f, g)) * (sq + vy);
        ps2f gt = g * tm;
        ps2f nv = -field_98->field_54 * (vy + gt) - gt;
        P.SetPlus(SpawnBouncySpark_inl2(((pc.Y() - h) - nv * tm), 0.5f * g * tm * tm));
        V.SetPlus(nv);
    } else {
        P.SetPlus(pc.Y());
        V.SetPlus(vc.Y());
    }
    d->Set(P, V);
    u->field_0[r] = t;
    o->field_44 = t;
}
}  // namespace spk

// ---- func_0025D430 (its unit; the GuestLocals host locals, SpawnBouncyPopcorn inline) ----
namespace f430 {
// [L] Revenge's CScalarRandomiser (the unit's), the draw with the State handed in
struct CScalarRandomiser {
    CGtV3d mVec;
    XAxisType RandomInterpolate(b3asm::State& _eS);
};
inline XAxisType CScalarRandomiser::RandomInterpolate(b3asm::State& _eS)
{
    u_long128 r, o;
    do { b3asm::Q _o0 = {}; /* vrnext.x %0, $R */ _eS.r = b3asm::r_next(_eS.r); _o0 = b3asm::fill<1>(_o0, _eS.r); b3asm::vf_out(r, _o0); } while (0);
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(mVec.mData); b3asm::Q _o2 = b3asm::vf_in(r); /* vadday.x $ACC, $vf0, %1y */ _eS.acc = b3asm::vadd<1>(_eS.acc, b3asm::vf0(), b3asm::bc<1>(_o1)); /* vmaddx.x %0, %1, %2x */ _o0 = b3asm::vmadd<1>(_o1, _eS.acc, _o1, b3asm::bc<0>(_o2)); b3asm::vf_out(o, _o0); } while (0);
    return XAxisType(o);
}

struct UnkStruct_0025D430_params {
    int field_0;
    ps2f field_4;
    ps2f field_8;
};
#define D_004BC5F0 (&b3host::guest_global<UnkStruct_0025D430_params>(0x004BC5F0u))
#define D_004E19E0 (b3host::guest_global<ps2f>(0x004E19E0u))

struct UnkStruct_0025D430_mgr {
    unsigned char pad_0[0x20F0];
    unsigned char field_20F0[4][0x40];
    unsigned char pad_21F0[0x1D638];
    CGtRandom field_1F828;
    unsigned char pad_1F830[0x18];
    ps2f field_1F848;
};
static_assert(offsetof(UnkStruct_0025D430_mgr, field_1F828) == 0x1F828 && offsetof(UnkStruct_0025D430_mgr, field_1F848) == 0x1F848);
static_assert(sizeof(UnkStruct_0025D430_params) == 12);

[[gnu::always_inline]] inline void func_0025D430_inl1(b3asm::State& _eS, ps2f seed)
{
    u_long128 s;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(seed); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(s, _o0); } while (0);
    do { b3asm::Q _o0 = b3asm::vf_in(s); /* vrinit $R, %0x */ _eS.r = b3asm::r_init(_o0.w[0]); } while (0);
}
// 0x25D8D4: `vrnext.x $vf0, $R`, the dead draw (it advances R)
[[gnu::always_inline]] inline void func_0025D430_inl2(b3asm::State& _eS)
{
    do { /* vrnext.x $vf0, $R */ _eS.r = b3asm::r_next(_eS.r); } while (0);
}

template <bool L>
void run(UnkStruct_0025D430_mgr *self, const CGtV3d *pPos, const CGtV3d *pVelA, const CGtV3d *pVelB,
         const CGtV3d *lpVelocityC, const CGtV3d *pNormal, int leSpawnType, int lbIsCrashRelated,
         ps2f lrNumSparks, ps2f lrHeightAboveGround)
{
    (void)lbIsCrashRelated;
    b3asm::State& S = b3asm::state();
    note<L>(&D_004E19E0, 4u);
    note<L>(&self->field_1F828, 8u);
    note<L>(&gEffectsRandomiserScales, 16u);
    CGtV3d lPos = *pPos;
    CGtV3d lVelocityA = *pVelA;
    CGtV3d lVelocityB = *pVelB;
    CGtV3d lNormal = *pNormal;
    ps2f f = D_004E19E0 + lrNumSparks;
    int lnNumSparks = b3host::icast<int>(f);
    D_004E19E0 = f - (ps2f)lnNumSparks;
    UnkStruct_0025D430_params *lpSpawnParams = &D_004BC5F0[leSpawnType];
    void *lpArray = self->field_20F0[lpSpawnParams->field_0];
    pop::CB3PopcornArray *lpPop = static_cast<pop::CB3PopcornArray *>(lpArray);
    ps2f lrMax, lrMin;
    if (leSpawnType == 2) {
        lrMax = 1.0f;
        lrMin = 0.95f;
    } else {
        lrMin = 0.25f;
        lrMax = 0.5f;
    }
    CGtV3d lNormalScaled = lNormal * 1.2f;
    ps2f lrLength;
    if (leSpawnType == 3)
        lrLength = lpVelocityC->GetLength();
    else
        lrLength = lVelocityA.GetLength();
    func_0025D430_inl1(S, self->field_1F828.RandomReal());
    ps2f lrVelScale = 0.05f * lrLength;
    CGtV3d lJitter(0.25f, 0.25f, 0.25f);
    CV3dRandomiser lPosRandomiser;
    lPosRandomiser.mVecA = lPos + lJitter;
    lPosRandomiser.mVecB = lPosRandomiser.mVecA - (lPos - lJitter);
    CGtV3d lBoxMin(-lpSpawnParams->field_4, 0.25f, -lpSpawnParams->field_4);
    CGtV3d lBoxMax(lpSpawnParams->field_4, 0.25f + lpSpawnParams->field_8, lpSpawnParams->field_4);
    CV3dRandomiser lVelRandomiser;
    lVelRandomiser.mVecA = lBoxMax * lrVelScale;
    lVelRandomiser.mVecB = lVelRandomiser.mVecA - lBoxMin * lrVelScale;
    CV3dRandomiser lVelInheritanceRandomiser;
    lVelInheritanceRandomiser.mVecA = lVelocityB;
    lVelInheritanceRandomiser.mVecB = lVelocityB - lVelocityA;
    (b3host::pcast<ps2f>(&lVelInheritanceRandomiser.mVecB))[3] = (b3host::pcast<const ps2f>(&lVelocityA))[3];
    CScalarRandomiser lVelInheritanceScaleRandomiser;
    std::memset(static_cast<void *>(&lVelInheritanceScaleRandomiser), 0, sizeof lVelInheritanceScaleRandomiser);   // z / w: the generated build's zero-init
    lVelInheritanceScaleRandomiser.mVec.SetY(lrMin + lrMin - lrMax);
    lVelInheritanceScaleRandomiser.mVec.SetX(lrMax - lrMin);
    while (lnNumSparks-- > 0) {
        CGtV3d lInherit = lVelInheritanceRandomiser.RandomInterpolate(S);
        CGtV3d lRandomisedVelocity(lInherit * lVelInheritanceScaleRandomiser.RandomInterpolate(S));
        lRandomisedVelocity += lVelRandomiser.RandomiseXYZ(S);
        ps2f d = DotProduct(lNormalScaled, lRandomisedVelocity);
        if (d < 0.0f)
            lRandomisedVelocity -= lNormalScaled * d;
        CGtV3d lSpawnPos(lPosRandomiser.RandomiseXYZ(S));
        func_0025D430_inl2(S);
        // SpawnBouncyPopcorn(lpArray, &lSpawnPos, &lRandomisedVelocity, field_1F848, height), then its row's cost
        lpPop->SpawnBouncyPopcorn<L>(lSpawnPos, lRandomisedVelocity, self->field_1F848, lrHeightAboveGround);
        b3native::hot::charge(g_cost_pop);
    }
}
#undef D_004BC5F0
#undef D_004E19E0
}  // namespace f430

// ---- func_0025D930 (its unit; the GuestLocals host locals, SpawnBouncySpark / SpawnBouncyPopcorn inline) ----
namespace f930 {
struct UnkStruct_0025D930_mgr {
    unsigned char pad_0[0x20F0];
    unsigned char field_20F0[0x100];
    unsigned char field_21F0[0x1D638];
    CGtRandom field_1F828;
    unsigned char pad_1F830[0x18];
    ps2f field_1F848;
};
static_assert(offsetof(UnkStruct_0025D930_mgr, field_1F828) == 0x1F828 && offsetof(UnkStruct_0025D930_mgr, field_1F848) == 0x1F848);
#define D_004E19DC (b3host::guest_global<ps2f>(0x004E19DCu))
static inline ps2f sqrtf(ps2f x) { return b3fp::sqrt(x); }   /* decomp2host T16: sqrt.s */

[[gnu::always_inline]] inline void func_0025D930_inl1(b3asm::State& _eS, ps2f seed)
{
    u_long128 s;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(seed); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(s, _o0); } while (0);
    do { b3asm::Q _o0 = b3asm::vf_in(s); /* vrinit $R, %0x */ _eS.r = b3asm::r_init(_o0.w[0]); } while (0);
}

template <bool L>
void run(ps2f rate, ps2f h, UnkStruct_0025D930_mgr *self, const CGtV3d *pos, const CGtV3d *dir, const CGtV3d *vel, bool b)
{
    b3asm::State& S = b3asm::state();
    note<L>(&D_004E19DC, 4u);
    note<L>(&self->field_1F828, 8u);
    note<L>(&gEffectsRandomiserScales, 16u);
    spk::CB3SparkArray *spark = reinterpret_cast<spk::CB3SparkArray *>(self->field_21F0);
    pop::CB3PopcornArray *popc = reinterpret_cast<pop::CB3PopcornArray *>(self->field_20F0);
    CGtV3d lvel = *vel;
    CGtV3d ldir = *dir;
    CGtV3d lpos = *pos;
    ps2f lenSq = lvel.GetSquaredLength();
    ps2f scale;
    if (lenSq <= (ps2f)2500)
        scale = 0.02f * sqrtf(lenSq);
    else
        scale = 1.0f;
    func_0025D930_inl1(S, self->field_1F828.RandomReal());
    CGtV3d lSparkMin = CGtV3d(-3.0f, 0.5f, -3.0f) * scale;
    CGtV3d lSparkMax = CGtV3d(3.0f, 13.0f, 3.0f) * scale;
    CGtV3d lPopMin = CGtV3d(-8.0f, 0.25f, -8.0f) * scale;
    CGtV3d lPopMax = CGtV3d(8.0f, 8.25f, 8.0f) * scale;
    CGtV3d lJitter(0.25f, 0.25f, 0.25f);
    CV3dRandomiser lSpark;
    lSpark.mVecA = lSparkMax;
    lSpark.mVecB = lSparkMax - lSparkMin;
    CV3dRandomiser lPop;
    lPop.mVecA = lPopMax;
    lPop.mVecB = lPopMax - lPopMin;
    CV3dRandomiser lVel;
    lVel.mVecA = lvel * 0.5f;
    lVel.mVecB = lVel.mVecA - lvel * 0.25f;
    CV3dRandomiser lJit;
    lJit.mVecA = lJitter;
    lJit.mVecB = lJitter - (-lJitter);
    for (;;) {
        int n;
        if (b) {
            ps2f f = D_004E19DC + rate * 7.0f;
            n = b3host::icast<int>(f);
            D_004E19DC = f - (ps2f)n;
        } else {
            ps2f f = D_004E19DC + rate;
            n = b3host::icast<int>(f);
            D_004E19DC = f - (ps2f)n;
        }
        if (n > 0) {
            ps2f lh = h;
            CGtV3d lcur = lpos;
            CGtV3d lstep = ldir * (b3host::ee_div(1.0f, (ps2f)n));
            do {
                CGtV3d a = lVel.RandomInterpolate(S);
                CGtV3d v(a + lSpark.RandomiseXYZ(S));
                CGtV3d o = lJit.RandomiseXYZ(S);
                CGtV3d p(lcur + o);
                // SpawnBouncySpark(field_21F0, &p, &v, field_1F848, lh, b), then its row's cost
                spark->SpawnBouncySpark<L>(p, v, self->field_1F848, lh, b);
                b3native::hot::charge(g_cost_spark);
                if (self->field_1F828.Random() & 1) {
                    CGtV3d a2 = lVel.RandomInterpolate(S);
                    CGtV3d b2 = lPop.RandomiseXYZ(S);
                    v = a2 + b2;
                    // SpawnBouncyPopcorn(field_20F0, &p, &v, field_1F848, lh), then its row's cost
                    popc->SpawnBouncyPopcorn<L>(p, v, self->field_1F848, lh);
                    b3native::hot::charge(g_cost_pop);
                }
                lcur += lstep;
                lh += (ps2f)lstep.Y();
            } while (--n != 0);
        }
        if (!b)
            break;
        b = false;
    }
}
#undef D_004E19DC
}  // namespace f930
#undef gEffectsRandomiserScales

// the generated wrappers' signatures (b3gen_0025D430 / b3gen_0025D930) for native_entry: the same parameter reads
template <bool L>
void entry430(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3, b3host::gp<void> a4,
              b3host::gp<void> a5, int a6, int a7, float a8, float a9) {
    f430::run<L>(a0.cast<f430::UnkStruct_0025D430_mgr>(), a1.cast<const CGtV3d>(), a2.cast<const CGtV3d>(), a3.cast<const CGtV3d>(),
                 a4.cast<const CGtV3d>(), a5.cast<const CGtV3d>(), a6, a7, ps2f(a8), ps2f(a9));
}
template <bool L>
void entry930(float a0, float a1, b3host::gp<void> a2, b3host::gp<void> a3, b3host::gp<void> a4, b3host::gp<void> a5, bool a6) {
    f930::run<L>(ps2f(a0), ps2f(a1), a2.cast<f930::UnkStruct_0025D930_mgr>(), a3.cast<const CGtV3d>(), a4.cast<const CGtV3d>(),
                 a5.cast<const CGtV3d>(), a6);
}

}  // namespace b3fxspawn

namespace b3native::hot {
namespace {

constexpr gaddr kFxPopcorn = 0x0025D430u;
constexpr gaddr kFxSparks = 0x0025D930u;
constexpr gaddr kParams = 0x004BC5F0u;            // D_004BC5F0[4]: 12 bytes each, +0 the popcorn array index
constexpr std::uint32_t kMgrBytes = 0x1F84Cu;     // the manager up to field_1F848
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif

enum class Why : int { kOk, kBusy, kThread, kRange, kType, kRow, kDataflow, kN };

struct Counts {
    std::uint64_t calls[2] = {}, native[2] = {}, refused[2][static_cast<int>(Why::kN)] = {};
    std::uint64_t checks[2] = {}, differ = 0, regs_bad = 0, ram_bad = 0, cost_bad = 0, cost_unchecked = 0, nested = 0;
    std::size_t log_max = 0;
    unsigned printed = 0;
};
Counts g_n;
bool g_busy = false;
const b3host::HostThread* g_owner = nullptr;

// g_busy cleared however the call leaves (a HostError / NativeFault recovered by the run)
struct BusyGuard {
    BusyGuard() { g_busy = true; }
    ~BusyGuard() { g_busy = false; }
    BusyGuard(const BusyGuard&) = delete;
    BusyGuard& operator=(const BusyGuard&) = delete;
};
// the check's native run: charges counted, not charged (hot.h charge), cleared however it leaves
struct CountGuard {
    CountGuard() {
        detail::g_counting = true;
        detail::g_counted = 0;
    }
    ~CountGuard() { detail::g_counting = false; }
    CountGuard(const CountGuard&) = delete;
    CountGuard& operator=(const CountGuard&) = delete;
};

// a callee's row as call_direct would take it (the plain generated entry, unobserved), else null
template <gaddr A, auto Fn> const b3host::NativeOverride* callee_row() {
#if defined(B3NM_CALLS) && B3NM_CALLS && defined(B3NM_MEM) && B3NM_MEM
    return b3host::direct_row<A, Fn>();
#else
    // no B3NM_CALLS: the generated sites dispatch (call_guest); no B3NM_MEM: the escaped GuestLocal<CGtV3d> go through
    // PtrArg's bounce window on the guest stack (main RAM below sp), stores the native does not make.
    return nullptr;
#endif
}

Why take_common(gaddr self) {
    if constexpr (kDataflow) return Why::kDataflow;
    if (g_busy) return Why::kBusy;
    const b3host::HostThread* t = b3host::host_thread();
    if (g_owner == nullptr) g_owner = t;
    if (t != g_owner) return Why::kThread;
    if (b3host::host_pointer(self, kMgrBytes) == nullptr) return Why::kRange;
    return Why::kOk;
}
Why take430(const CallArgs& a) {
    const Why w = take_common(arg(a, 0));
    if (w != Why::kOk) return w;
    const std::int32_t type = iarg(a, 6);
    if (type < 0 || type > 3) return Why::kType;
    const std::int32_t idx = static_cast<std::int32_t>(ldw(kParams + 12u * static_cast<std::uint32_t>(type)));
    if (idx < 0 || idx > 3) return Why::kType;
    const b3host::NativeOverride* n = callee_row<0x00365E80u, &::b3gen_00365E80>();
    if (n == nullptr) return Why::kRow;
    b3fxspawn::g_cost_pop = n->cost;
    return Why::kOk;
}
Why take930(const CallArgs& a) {
    const Why w = take_common(arg(a, 0));
    if (w != Why::kOk) return w;
    const b3host::NativeOverride* ns = callee_row<0x00263C40u, &::b3gen_00263C40>();
    const b3host::NativeOverride* np = callee_row<0x00365E80u, &::b3gen_00365E80>();
    if (ns == nullptr || np == nullptr) return Why::kRow;
    b3fxspawn::g_cost_spark = ns->cost;
    b3fxspawn::g_cost_pop = np->cost;
    return Why::kOk;
}

void summary(const char* when) {
    const Counts& c = g_n;
    for (int k = 0; k < 2; ++k) {
        const std::uint64_t* rf = c.refused[k];
        std::printf("[b3native] FX-SPAWN (B3NATIVE_FXSPAWN %d)%s: %s: %llu calls, %llu native; refused: %llu busy, %llu thread, "
                    "%llu range, %llu type, %llu callee row, %llu dataflow\n",
                    fxspawn_mode(), when, k == 0 ? "FxPopcorn 25D430" : "FxSparks 25D930", (unsigned long long)c.calls[k],
                    (unsigned long long)c.native[k], (unsigned long long)rf[1], (unsigned long long)rf[2], (unsigned long long)rf[3],
                    (unsigned long long)rf[4], (unsigned long long)rf[5], (unsigned long long)rf[6]);
    }
    if (fxspawn_mode() == 2)
        std::printf("[b3native] FX-SPAWN check%s: %llu + %llu calls compared (25D430 + 25D930), %llu differ (State %llu, guest "
                    "stores %llu, charges %llu); charges unchecked (a time event inside) %llu, nested (HOT_CHECK) %llu, "
                    "largest write log %llu\n",
                    when, (unsigned long long)c.checks[0], (unsigned long long)c.checks[1], (unsigned long long)c.differ,
                    (unsigned long long)c.regs_bad, (unsigned long long)c.ram_bad, (unsigned long long)c.cost_bad,
                    (unsigned long long)c.cost_unchecked, (unsigned long long)c.nested, (unsigned long long)c.log_max);
    std::fflush(stdout);
}
void at_exit_summary() { summary(" (end)"); }

// the first difference between two b3asm::State, or nullptr
const char* state_differ(const b3asm::State& a, const b3asm::State& b, unsigned& at) {
    for (unsigned k = 0; k < 32; ++k)
        for (unsigned l = 0; l < 4; ++l)
            if (a.vf[k].w[l] != b.vf[k].w[l]) { at = k * 4 + l; return "vf (reg*4+lane)"; }
    for (unsigned l = 0; l < 4; ++l)
        if (a.acc.w[l] != b.acc.w[l]) { at = l; return "ACC lane"; }
    at = 0;
    if (a.q != b.q) return "Q";
    if (a.i != b.i) return "I";
    if (a.r != b.r) return "R";
    for (unsigned k = 0; k < 16; ++k)
        if (a.vi[k] != b.vi[k]) { at = k; return "vi"; }
    for (unsigned k = 0; k < 32; ++k)
        for (unsigned l = 0; l < 4; ++l)
            if (a.gpr[k].w[l] != b.gpr[k].w[l]) { at = k * 4 + l; return "gpr (reg*4+word)"; }
    for (unsigned k = 0; k < 32; ++k)
        if (a.fpr[k] != b.fpr[k]) { at = k; return "fpr"; }
    if (a.sa != b.sa) return "SA";
    if (a.lo != b.lo || a.hi != b.hi || a.lo1 != b.lo1 || a.hi1 != b.hi1) return "LO / HI";
    if (a.cmsar0 != b.cmsar0) return "CMSAR0";
    return nullptr;
}
void detail_line(int k, const char* what, std::uint64_t at, std::uint64_t nv, std::uint64_t gv) {
    if (g_n.printed >= 12) return;
    ++g_n.printed;
    std::printf("[b3native] FX-SPAWN check: call %llu of %s differs: %s %llX native %llX generated %llX\n",
                (unsigned long long)g_n.calls[k], k == 0 ? "25D430" : "25D930", what, (unsigned long long)at,
                (unsigned long long)nv, (unsigned long long)gv);
}

// =2: the native on the real state with its write log, undone; the generated function run and kept; compared
void check(int k, const CallArgs& a, CallResult& r, HookEntry next) {
    auto* nb = static_cast<b3host::NativeBackend*>(&b3host::backend());
    b3asm::State& vs = b3asm::state();
    static b3asm::State s0, sn;   // off the game thread's stack (one thread: take_common)
    s0 = vs;
    std::vector<b3fxspawn::Ent>& log = b3fxspawn::g_log;
    log.clear();
    std::uint64_t cost_n = 0;
    {
        BusyGuard busy;
        CountGuard counting;
        CallResult rn = r;
        if (k == 0) b3host::native_entry<&b3fxspawn::entry430<true>>(a, rn);
        else b3host::native_entry<&b3fxspawn::entry930<true>>(a, rn);
        cost_n = detail::g_counted;
    }
    detail::g_counted = 0;
    sn = vs;
    for (b3fxspawn::Ent& e : log) std::memcpy(e.nat, e.p, e.n);
    for (auto it = log.rbegin(); it != log.rend(); ++it) std::memcpy(it->p, it->orig, it->n);
    vs = s0;
    if (log.size() > g_n.log_max) g_n.log_max = log.size();
    // the generated function: its effects kept
    const std::uint64_t te = nb->time_event_;
    const std::uint64_t c1 = nb->cost();
    {
        BusyGuard busy;
        next(a, r);
    }
    const std::uint64_t cost_g = nb->cost() - c1;
    ++g_n.checks[k];
    bool bad = false;
    unsigned at = 0;
    if (const char* w = state_differ(sn, vs, at)) {
        ++g_n.regs_bad;
        bad = true;
        detail_line(k, w, at, w[0] == 'R' ? sn.r : 0, w[0] == 'R' ? vs.r : 0);
    }
    bool ram = false;
    for (std::size_t i = 0; i < log.size(); ++i) {
        const b3fxspawn::Ent& e = log[i];
        if (std::memcmp(e.p, e.nat, e.n) == 0) continue;
        if (!ram) {
            std::uint32_t x = 0, y = 0;
            std::memcpy(&x, e.nat, 4);
            std::memcpy(&y, e.p, 4);
            detail_line(k, "guest store (log entry, first word)", i, x, y);
        }
        ram = true;
    }
    if (ram) {
        ++g_n.ram_bad;
        bad = true;
    }
    if (nb->time_event_ != te) {
        ++g_n.cost_unchecked;   // a time event inside: the delta holds the handler's guest work too
    } else if (cost_g != cost_n) {
        ++g_n.cost_bad;
        bad = true;
        detail_line(k, "callees' charges", 0, cost_n, cost_g);
    }
    if (bad) ++g_n.differ;
    const std::uint64_t n = g_n.checks[0] + g_n.checks[1];
    if (n >= 16 && (n & (n - 1)) == 0) summary("");
}

void fx_common(int k, const CallArgs& a, CallResult& r, HookEntry next) {
    ++g_n.calls[k];
    const Why why = k == 0 ? take430(a) : take930(a);
    if (why != Why::kOk) {
        ++g_n.refused[k][static_cast<int>(why)];
        next(a, r);
        return;
    }
    if (fxspawn_mode() == 2) [[unlikely]] {
        if (!detail::g_counting) {
            check(k, a, r, next);
            return;
        }
        ++g_n.nested;   // inside B3NATIVE_HOT_CHECK's native run: the native, as =1
    }
    {
        BusyGuard busy;
        // the row's own entry around the native body: the native chain, watch / oracle hooks, the parameters as the
        // generated wrapper reads them (IncomingScope)
        if (k == 0) b3host::traced_entry<kFxPopcorn, &b3host::native_entry<&b3fxspawn::entry430<false>>>(a, r);
        else b3host::traced_entry<kFxSparks, &b3host::native_entry<&b3fxspawn::entry930<false>>>(a, r);
    }
    ++g_n.native[k];
}
void fx_popcorn(const CallArgs& a, CallResult& r, HookEntry next) { fx_common(0, a, r, next); }
void fx_sparks(const CallArgs& a, CallResult& r, HookEntry next) { fx_common(1, a, r, next); }

}  // namespace

int fxspawn_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_FXSPAWN");
        const int v = e && *e ? std::atoi(e) : 0;
        return v == 1 || v == 2 ? v : 0;
    }();
    return m;
}

void fxspawn_announce() {
    static const bool once = [] {
        std::printf("[b3native] FX-SPAWN (B3NATIVE_FXSPAWN %d): func_0025D430 / func_0025D930 with SpawnBouncyPopcorn / "
                    "SpawnBouncySpark inline as exact host functions%s%s\n",
                    fxspawn_mode(), kDataflow ? " (B3_DATAFLOW build: every call refused)" : "",
                    fxspawn_mode() == 2 ? "; the check: the generated functions kept, every call compared" : "");
        std::atexit(at_exit_summary);
        return true;
    }();
    (void)once;
}

void register_fxspawn(std::vector<Fn>& out) {
    // zero tolerance: the generated statements in their order (B3NATIVE_HOT_CHECK expects 0 words)
    out.push_back({kFxPopcorn, "FxPopcorn", &fx_popcorn, false, 0.0f, 0.0f});
    out.push_back({kFxSparks, "FxSparks", &fx_sparks, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
