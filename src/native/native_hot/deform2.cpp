// native_hot/deform2.cpp -- native mode, CRASH-P WP-3: the vehicle deformation of Crash Mode's pile-up (DeformImpact ->
// ImpactBody 3.44 ms a step over 2.2 calls in fn-time window 20, CreateDeformedHull 1.62 of it) as host functions.
//   ImpactBody            0x3DC730 hooked (CB3VehicleDeform::ImpactBody)
//   CreateDeformedHull    0x3D9C50 hooked too (its other callers), and inline in ImpactBody's native
//   DeformHullVerts       0x2BA0F0 inline (ImpactBody's)
//   func_003DC1A0         0x3DC1A0 inline (ImpactBody's: the clamp-box penetration)
//   RotateAndScaleCornerBonesToPointToRestOfCar 0x3E0B10 inline
//   GetVirtualBones       0x3E7110 inline
//   GetHullPoints         0x3D9E90 inline (CreateDeformedHull's; its 19 arguments no longer go through a guest frame)
//   MakeConvexHull        0x3D8D60 inline, with func_003D9360 0x3D9360 inline
//   FindPointNearestTo    0x3DA920 GetHullPoints' 8-12 calls straight into B3NATIVE_NEAREST's native
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
// MakeConvexHull's unit's classes (B3ConvexHullMaker.cpp)
#include "b3/GtMathPs2.h"
#include "b3/classes/CB3ConvexHull.h"
#include "b3/classes/CB3ConvexHullMaker.h"
#include "b3/classes/CB3ConvexHullVertex.h"
#include "b3/classes/CB3VehicleDeform.h"

#include <cstdio>
#include <cstdlib>

namespace b3native::hot::dfm {
// the plain row call_direct would take inline at A (null: the generated call runs, through dispatch)
template <b3host::gaddr A, auto Fn>
inline const b3host::NativeOverride* direct() {
#if defined(B3NM_CALLS) && B3NM_CALLS
    return b3host::direct_row<A, Fn>();
#else
    return nullptr;
#endif
}
// CreateDeformedHull's: its plain row, or this file's own hook on top with B3NATIVE_DEFORM 1
const b3host::NativeOverride* cdh_row();
}  // namespace b3native::hot::dfm

// the generated units' guest-ABI wrappers (defined in their own units)
void b3gen_002B96A0(b3host::gp<void> self);
bool b3gen_002BA0F0(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1);
void b3gen_003D9C50(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1);
void b3gen_003DC1A0(b3host::gp<void> a0);
void b3gen_003DE1F0(b3host::gp<void> self);
void b3gen_003E0B10(b3host::gp<void> self, bool a0);
void b3gen_003E0FE0(b3host::gp<void> a0);
int b3gen_003E18E0(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_003E19C0(b3host::gp<void> self, float a0, float a1);
void b3gen_003E1F80(b3host::gp<void> a0);
int b3gen_003E4AA0(b3host::gp<void> a0, float a1, float a2, float a3, b3host::gp<void> a4, b3host::gp<void> a5, b3host::gp<void> a6, b3host::gp<void> a7);
void b3gen_003E5CC0(b3host::gp<void> a0, float a1, float a2);
void b3gen_003E6C20(b3host::gp<void> a0, int a1, b3host::gp<void> a2);
void b3gen_003E6FD0(b3host::gp<void> ret, b3host::gp<void> self, bool a0, bool a1);
void b3gen_003E7110(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3);
void b3gen_003E7390(b3host::gp<void> ret, b3host::gp<void> a0, int a1);
void b3gen_003D8D60(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2);
void b3gen_003D9E90(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3, b3host::gp<void> a4, b3host::gp<void> a5, b3host::gp<void> a6, b3host::gp<void> a7, b3host::gp<void> a8, b3host::gp<void> a9, b3host::gp<void> a10, b3host::gp<void> a11, b3host::gp<void> a12, b3host::gp<void> a13, b3host::gp<void> a14, b3host::gp<void> a15, b3host::gp<void> a16, b3host::gp<void> a17);
void b3gen_003DA920(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3, int a4, b3host::gp<void> a5);

#include "b3/GtMathPs2.h"
#include "b3/GtMathPs2Trig.h"
#include "b3/GtMathPs2Quat.h"
#include "b3/_unclassified/GtRandom.h"
#include "b3/GtMath.h"
#include "b3/classes/CB3ConvexHull.h"
#include <cstddef>
#include <utility>

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/ImpactBody__16CB3VehicleDeformFv.cpp (namespace b3gen_ImpactBody__16CB3VehicleDeformFv): the
// generated statements, verbatim
namespace b3n_dfm_ib {
using namespace GtMathPs2;
// decomp2host T6: #pragma push
// decomp2host T6: #pragma inline_depth(6)   // [G] N262/N182: leaves retail's two out-of-line XAxisType(u_long128) (func_0023E3D0)

// [G] layout from the copy loops at 0x3DD9DC..0x3DDB10 (0x600 bytes: 6 words, 3 bytes, 0x78 bytes, two CGtV3d
// arrays, 0x78 bytes, 0x42 words)
class CB3ConvexHull {
public:
    bool DeformHullVerts(CGtV3d *, CGtMatrix3x4 *) const;
    int field_0;
    int field_4;
    int field_8;
    int field_C;
    int field_10;
    int field_14;                     // [G] flags: bit 1 = the deformed hull must be rebuilt
    unsigned char field_18;
    unsigned char field_19;
    unsigned char field_1A;
    signed char field_1C[0x78] __attribute__((aligned(4)));   // [G] starts at 0x1C: 0x1B is padding (retail copy skips it)
    CGtV3d field_A0[40];
    CGtV3d field_320[22];
    signed char field_480[0x78];
    int field_4F8[0x42];
};
class CB3ConvexHullVehicle : public CB3ConvexHull {
public:
    void Initialise();
};
struct UnkStruct_003DC730_40 {
    unsigned char pad_0[0x1060];
    CB3ConvexHull field_1060;
    unsigned char pad_1660[0x2C];
    b3host::gp<CGtV3d> field_168C;
    unsigned char pad_1690[0x26];
    unsigned char field_16B6;
};
struct UnkStruct_003DC730_10 { unsigned char pad_0[0x40]; b3host::gp<UnkStruct_003DC730_40> field_40; };
// [G] field_14: final bone matrices (+0x500), virtual-bone matrices (+0x700), per-bit damage (+0xF90), damage state
struct UnkStruct_003DC730_14 {
    unsigned char pad_0[0x500];
    CGtMatrix3x4 field_500[8];
    CGtMatrix3x4 field_700[8];
    unsigned char pad_900[0x690];
    ps2f field_F90[32];
    ps2f field_1010;
    unsigned char field_1014;
    unsigned char field_1015;
    unsigned char field_1016;
    unsigned char pad_1017[4];
    unsigned char field_101B;
};
// [G] field_18: default bone matrices (+0x70), bind matrices (+0x570), bone count/flag (+0xAC0)
struct UnkStruct_003DC730_18 {
    unsigned char pad_0[0x70];
    CGtMatrix3x4 field_70[20];
    CGtMatrix3x4 field_570[8];
    unsigned char pad_770[0x350];
    int field_AC0;
};
struct UnkStruct_003DC730_1C { unsigned char pad_0[0x220]; CB3ConvexHullVehicle field_220; };
// [G] func_003E6C20's output (E dnat order: GetClampBox(EVirtualBoneIndex, CGtAxisAlignedBox*))
struct UnkStruct_003DC730_box { CGtV3d field_0; CGtV3d field_10; };

class CB3VehicleDeform {
public:
    void ImpactBody();
    void SidewaysDeformation();
    void UpdateFlyingBits();
    void UpdateFlyingBitsBones(ps2f, ps2f);
    void UpdateAttachState();
    void RotateAndScaleCornerBonesToPointToRestOfCar(bool);
    void GetVirtualBones(CGtV3d, signed char *, signed char *, ps2f *);
    bool GetIKAngles(ps2f, ps2f, ps2f, ps2f *, ps2f *, ps2f *, ps2f *);
    CGtV3d GetWindscreenPos(bool, bool);
    int GetClosestBitToPoint(const CGtV3d *);
    void CreateDeformedHull(CB3ConvexHull *, CGtV3d *);

    CGtRandom field_0;
    unsigned char pad_8[8];
    b3host::gp<UnkStruct_003DC730_10> field_10;
    b3host::gp<UnkStruct_003DC730_14> field_14;
    b3host::gp<UnkStruct_003DC730_18> field_18;
    b3host::gp<UnkStruct_003DC730_1C> field_1C;
    unsigned char pad_20[0x18];
    int field_38;                       // [G] flag: lower damage thresholds
    unsigned char pad_3C[9];
    unsigned char field_45;             // [G] set when the deformed hull was rebuilt
    unsigned char field_46;             // [G] flag: run the IK pass
    unsigned char pad_47[0xF9];
    CGtV3d field_140;                   // [G] impact position
    CGtV3d field_150;                   // [G] impact direction
    unsigned char pad_160[0x18];
    ps2f field_178;
    ps2f field_17C;                    // [G] impact size
    ps2f field_180;
    signed char field_184;              // [G] EVirtualBoneIndex of the struck bone
    signed char field_185;
};

#define kaeOtherMainBone (&b3host::guest_global<int>(0x004A5250u))   // decomp2host T4: guest array
#define kaeVirtualToNormalBone (&b3host::guest_global<int>(0x004A5270u))   // decomp2host T4: guest array
#define D_01EB5B40 (&b3host::guest_global<CGtV3d>(0x01EB5B40u))   // decomp2host T4: guest array
ps2f func_0011E328(ps2f);
#define func_0011E328 (b3host::guest_fn<decltype(func_0011E328), 0x0011E328u>::call)   // decomp2host: guest call
  // [L] acosf (E_B3DEBUG map: LIBM.A wf_acos.o)
void func_003E5CC0(CB3VehicleDeform *self, ps2f, ps2f);
#define func_003E5CC0 (b3host::guest_fn_direct<decltype(func_003E5CC0), 0x003E5CC0u, &::b3gen_003E5CC0>::call)   // decomp2host: guest call
   // [L] DeformRoof(float, float) (E dnat file order)
void func_003E6C20(CB3VehicleDeform *self, int bone, UnkStruct_003DC730_box *box);
#define func_003E6C20 (b3host::guest_fn_direct<decltype(func_003E6C20), 0x003E6C20u, &::b3gen_003E6C20>::call)   // decomp2host: guest call
   // [L] GetClampBox
CGtMatrix3x4 func_003E7390(CB3VehicleDeform *self, int bone);
#define func_003E7390 (b3host::guest_fn_direct<decltype(func_003E7390), 0x003E7390u, &::b3gen_003E7390>::call)   // decomp2host: guest call
   // [L] GetVirtualBoneMatrix
void func_003DC1A0(CB3VehicleDeform *self);
void b3n_inl_003DC1A0(CB3VehicleDeform *self);   // inline (deform2.cpp)
#define func_003DC1A0 b3n_inl_003DC1A0   // (b3host::guest_fn_direct<decltype(func_003DC1A0), 0x003DC1A0u, &::b3gen_003DC1A0>::call) // decomp2host: guest call


// [L] N185 stand-ins: CGtV3d + and - on compiler-chosen registers (header bodies are the fixed $vf1/$vf2 forms)
static inline CGtV3d func_003DC730_inl1(const CGtV3d &a, const CGtV3d &b) { u_long128 r; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vadd.xyz %0, %1, %2 */ _o0 = b3asm::vadd<7>(_o1, _o1, _o2); b3asm::vf_out(r, _o0); } while (0); return CGtV3d(r); }
static inline CGtV3d func_003DC730_inl2(const CGtV3d &a, const CGtV3d &b) { u_long128 r; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vsub.xyz %0, %1, %2 */ _o0 = b3asm::vsub<7>(_o1, _o1, _o2); b3asm::vf_out(r, _o0); } while (0); return CGtV3d(r); }
// [L] N185 stand-in: ZAxisType negation as `vsub.z d, $vf0, s` (header op- is vmulx.z by -1; queued)
static inline ZAxisType func_003DC730_inl3(const ZAxisType &z) { u_long128 r; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(z.lVector); /* vsub.z %0, $vf0, %1 */ _o0 = b3asm::vsub<4>(b3asm::vf0(), b3asm::vf0(), _o1); b3asm::vf_out(r, _o0); } while (0); return ZAxisType(r); }
// [L] N185 stand-in for CGtV3d::NormaliseFast() (B3O0PCH map name; queued): func_001CB780_inl3's GPR/$vf1 form (proven)
static inline CGtV3d func_003DC730_inl4(const CGtV3d &v)
{
    XAxisType l = v.GetSquaredLength();
    u_long128 one;
    CGtV3d r;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; /* .set noreorder */ } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::gpr_in(l.lVector); /* qmtc2.i %0, $vf1 */ _eS.vf[1] = _o0; } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = {}; b3asm::Q _o2 = b3asm::gpr_in(*b3host::pcast<const u_long128>(&v.mData)); /* vrsqrt $Q, $vf0w, $vf1x */ _eS.q = b3asm::vrsqrt(b3asm::vf0().w[3], _eS.vf[1].w[0]); /* vaddw.x $vf1, $vf0, $vf0w */ _eS.vf[1] = b3asm::vadd<1>(_eS.vf[1], b3asm::vf0(), b3asm::bc<3>(b3asm::vf0())); /* qmfc2.i %1, $vf1 */ _o1 = _eS.vf[1]; /* vwaitq */ /* qmtc2.i %2, $vf1 */ _eS.vf[1] = _o2; /* vmulq.xyz $vf1, $vf1, $Q */ _eS.vf[1] = b3asm::vmul<7>(_eS.vf[1], _eS.vf[1], b3asm::splat(_eS.q)); /* qmfc2.i %0, $vf1 */ _o0 = _eS.vf[1]; /* qmtc2.i %1, $vf1 */ _eS.vf[1] = _o1; /* vmulq.x $vf1, $vf1, $Q */ _eS.vf[1] = b3asm::vmul<1>(_eS.vf[1], _eS.vf[1], b3asm::splat(_eS.q)); /* qmfc2.i %1, $vf1 */ _o1 = _eS.vf[1]; b3asm::gpr_out(r.mData, _o0); b3asm::gpr_out(one, _o1); } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; /* .set reorder */ } while (0);
    return r;
}
static inline ps2f func_003DC730_inl5(XAxisType x) { ps2f f; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; std::uint32_t _o0 = 0; b3asm::Q _o1 = b3asm::gpr_in(x.lVector); /* mtc1 %1, %0 */ _o0 = _o1.w[0]; b3asm::fpr_out(f, _o0); } while (0); return f; }
// [G] stand-in for GtMathPs2::AngleBetweenVectors(CGtV3d, CGtV3d) (B3O0PCH 0x152F30) with GtMath::ACosDeg: degrees
static inline ps2f func_003DC730_inl6(CGtV3d a, CGtV3d b)
{
    CGtV3d an = func_003DC730_inl4(a);
    CGtV3d bn = func_003DC730_inl4(b);
    return 57.29578f * func_0011E328(func_003DC730_inl5(CosAngleBetweenNormalisedVectors(an, bn)));
}
// [G] inlined; = CB3VehicleDeform::DistancesAlongLine(CGtV3d, CGtV3d, CGtV3d, float*, float*) by the E map's API
// (0x13C)
static inline void func_003DC730_inl7(CGtV3d p, CGtV3d a, CGtV3d b, ps2f *along, ps2f *rest)
{
    CGtV3d d = func_003DC730_inl2(p, a);
    CGtV3d l = func_003DC730_inl2(b, a);
    d.SetX(0.0f);
    l.SetX(0.0f);
    ps2f len = l.NormaliseGetLength();
    *along = DotProduct(d, l);
    *rest = len - *along;
}

// [G] N262 stand-in: Matrix3x4SetLookAt (header body) with its normalise one inline level deeper, so that a scoped
// inline_depth leaves exactly retail's one out-of-line XAxisType(u_long128) (func_0023E3D0) per call
static inline void func_003DC730_inl10(CGtV3d &v) { func_002EBED0_inl1(v); }
static inline CGtMatrix3x4 func_003DC730_inl11(CGtV3d at, CGtV3d up)
{
    CGtMatrix3x4 lReturnMatrix;
    lReturnMatrix.mAt = at;
    lReturnMatrix.mRight = CrossProduct(up, lReturnMatrix.mAt);
    func_003DC730_inl10(lReturnMatrix.mRight);
    lReturnMatrix.mUp = CrossProduct(lReturnMatrix.mAt, lReturnMatrix.mRight);
    return lReturnMatrix;
}
// [G] inlined CB3VehicleDeform::RotateBoneLookAt(EMainBodyBoneIndex, CGtV3d*) (E map API, 0x214): the bone's at row
// turned to the target, rows rebuilt by cross products, row lengths kept
static inline void func_003DC730_inl8(CB3VehicleDeform *self, int k, CGtV3d *target)
{
    CGtV3d pos = self->field_14->field_700[k].mPos;
    CGtV3d at = func_003DC730_inl2(*target, pos);
    ps2f lr = self->field_14->field_700[k].mRight.GetLength();
    ps2f la = self->field_14->field_700[k].mAt.GetLength();
    CGtV3d up = self->field_14->field_700[k].mUp;
    ps2f lu = up.NormaliseGetLength();
    at.Normalise();
    CGtMatrix3x4 m = func_003DC730_inl11(at, up);
    m.mPos = pos;
    self->field_14->field_700[k] = m;
    self->field_14->field_700[k].mRight = self->field_14->field_700[k].mRight * lr;
    self->field_14->field_700[k].mUp = self->field_14->field_700[k].mUp * lu;
    self->field_14->field_700[k].mAt = self->field_14->field_700[k].mAt * la;
}
// [G] inlined CB3VehicleDeform::RotateBoneLookAtOppositeBoneInY(EMainBodyBoneIndex) (E map API, 0x160): the opposite
// bone's position with the component along this bone's right row removed
static inline void func_003DC730_inl9(CB3VehicleDeform *self, int k)
{
    CGtV3d o = self->field_14->field_700[kaeOtherMainBone[k]].mPos;
    CGtV3d diff = func_003DC730_inl2(o, self->field_14->field_700[k].mPos);
    CGtV3d r = self->field_14->field_700[k].mRight;
    r.Normalise();
    XAxisType dot = DotProduct(diff, r);
    CGtV3d s = r * dot;
    o = func_003DC730_inl2(o, s);
    func_003DC730_inl8(self, k, &o);
}

// [G] inlined CB3VehicleDeform::IsRoofImpact() (E map: emitted right after ImpactBody): the roof bone above its clamp
// box, the impact from above, between 3/4 and 1/4 of the way from bone 1's z to bone 4's
static inline bool func_003DC730_inl12(CB3VehicleDeform *self)
{
    b3host::GuestLocal<UnkStruct_003DC730_box> b3_esc_box; UnkStruct_003DC730_box &box = *b3_esc_box; /* decomp2host T31: escapes into guest memory */
    func_003E6C20(self, 6, &box);
    CGtV3d pos = func_003E7390(self, 6).mPos;
    CGtV3d top = box.field_10;
    bool below = !(pos.Y() > top.Y());
    if (below) return false;
    CGtV3d dir = self->field_150;
    if (!(dir.Y() < -0.5f)) return false;
    ps2f zf = self->field_18->field_70[4].mPos.Z() * 0.75f + self->field_18->field_70[1].mPos.Z() * 0.25f;
    ps2f zr = self->field_18->field_70[4].mPos.Z() * 0.25f + self->field_18->field_70[1].mPos.Z() * 0.75f;
    if (self->field_140.Z() > zf) return false;
    if (self->field_140.Z() < zr) return false;
    return true;
}
// [L] N185 stand-in: YAxisType negation on compiler-chosen registers (header body is the fixed $vf1 GPR form)
static inline YAxisType func_003DC730_inl13(const YAxisType &y) { u_long128 r; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(y.lVector); /* vsub.y %0, $vf0, %1 */ _o0 = b3asm::vsub<2>(b3asm::vf0(), b3asm::vf0(), _o1); b3asm::vf_out(r, _o0); } while (0); return YAxisType(r); }
// [G] stand-in: retail passes &field_140 itself for the by-value CGtV3d (BRIEF: const void* link-name form)
void GetVirtualBones__16CB3VehicleDeformFQ29GtMathPs26CGtV3dPScPScPf(CB3VehicleDeform *, const void *, signed char *, signed char *, ps2f *);
void b3n_inl_GetVirtualBones(CB3VehicleDeform *, const void *, signed char *, signed char *, ps2f *);   // inline (deform2.cpp)
#define GetVirtualBones__16CB3VehicleDeformFQ29GtMathPs26CGtV3dPScPScPf b3n_inl_GetVirtualBones   // (b3host::guest_fn_direct<decltype(GetVirtualBones__16CB3VehicleDeformFQ29GtMathPs26CGtV3dPScPScPf), 0x003E7110u, &::b3gen_003E7110>::call) // decomp2host: guest call


// 0x003DC730
void CB3VehicleDeform::ImpactBody()
{
    if (field_17C < 0.0002f) return;
    if (field_18->field_AC0 != 0) {
        if (field_17C > 0.0f) {
            if (func_003DC730_inl12(this)) {
                func_003E5CC0(this, func_003DC730_inl13(field_150.Y()) * field_17C, func_003DC730_inl13(field_150.Y()) * 80.0f * field_180);
                UpdateFlyingBits();
            } else {
                field_14->field_101B = 1;
                GetVirtualBones__16CB3VehicleDeformFQ29GtMathPs26CGtV3dPScPScPf(this, &field_140, &field_184, &field_185, &field_178);
                int bone = kaeVirtualToNormalBone[field_184];
                int bone2 = kaeVirtualToNormalBone[field_185];
                int a, b, c;
                bool side;
                ps2f along, rest;
                if (bone == 4 || bone == 5) {
                    a = 3; b = 7; c = 6; side = true;
                } else if (bone == 1 || bone == 2) {
                    a = 0; b = 6; c = 7; side = false;
                } else {
                    a = 8; b = a; c = a;
                }
                if (a != 8) {
                    CGtV3d w = GetWindscreenPos(side, true);
                    ps2f al0, re0, al1, re1;
                    func_003DC730_inl7(w, field_18->field_70[bone].mPos, field_18->field_70[a].mPos, &al0, &re0);
                    func_003DC730_inl7(w, field_18->field_70[kaeOtherMainBone[bone]].mPos, field_18->field_70[a].mPos, &al1, &re1);
                    along = 0.5f * (al0 + al1);
                    rest = 0.5f * (re0 + re1);
                }
                SidewaysDeformation();
                if (field_46 && a != 8) {
                    CGtV3d mid = func_003DC730_inl1(field_14->field_700[bone].mPos, field_14->field_700[kaeOtherMainBone[bone]].mPos) * 0.5f;
                    CGtV3d d = func_003DC730_inl2(field_14->field_700[a].mPos, mid);
                    d.SetX(0.0f);
                    ps2f len = d.NormaliseGetLength();
                    CGtV3d down;
                    down.Set(0.0f, 0.0f, -1.0f);
                    if (a == 0) d = -d;
                    CGtV3d axis;
                    axis.Set(1.0f, 0.0f, 0.0f);
                    ps2f ang = func_003DC730_inl6(d, down);
                    if (a == 0) ang = -ang;
                    ps2f t0, t1;
                    if (GetIKAngles(along, rest, len, 0, 0, &t0, &t1)) {
                        CGtV3d perp;
                        perp.Set(0.0f, func_003DC730_inl3(d.Z()), d.Y());
                        CGtV3d mid2 = func_003DC730_inl1(field_14->field_700[bone].mPos, field_14->field_700[kaeOtherMainBone[bone]].mPos) * 0.5f;
                        CGtV3d np = func_003DC730_inl1(mid2, func_003DC730_inl1(d * t0, perp * t1));
                        CGtMatrix3x4 rot = CreateRotationMatrix3x4(axis, 0.017453292f * ang);
                        CGtV3d at = TransformVector(rot, func_003DC730_inl2(np, field_14->field_700[a].mPos));
                        at.Normalise();
                        field_14->field_700[a].mAt = at;
                        if (a == 3) {
                            field_14->field_700[b].mAt = at;
                            ps2f dz = field_14->field_700[b].mPos.Z() - field_14->field_700[a].mPos.Z();
                            if (dz > 0.0f) {
                                field_14->field_700[b].mPos.SetY(field_18->field_70[b].mPos.Y() + at.Y() * dz);
                                field_14->field_700[c].mPos.SetY(field_18->field_70[c].mPos.Y() + at.Y() * dz);
                            }
                        }
                    }
                }
                if (a != 8) {
                    // [G] inlined CB3VehicleDeform::SetFinalMatrix(EMainBodyBoneIndex) (E map API)
                    field_14->field_500[a] = field_18->field_570[a] * field_14->field_700[a];
                    field_14->field_500[b] = field_18->field_570[b] * field_14->field_700[b];
                    field_14->field_500[c] = field_18->field_570[c] * field_14->field_700[c];
                }
                if (!(bone != 4 && bone != 5 && bone != 1 && bone != 2)) {
                    // [G] inlined RotateBoneLookAtOppositeBoneInY(EMainBodyBoneIndex) + RotateBoneLookAt (E map APIs),
                    // twice
                    func_003DC730_inl9(this, bone);
                    func_003DC730_inl9(this, kaeOtherMainBone[bone]);
                }
                if (a != 8) RotateAndScaleCornerBonesToPointToRestOfCar(side);
                field_14->field_500[bone] = field_18->field_570[bone] * field_14->field_700[bone];
                field_14->field_500[bone2] = field_18->field_570[bone2] * field_14->field_700[bone2];
                field_14->field_500[kaeOtherMainBone[bone]] = field_18->field_570[kaeOtherMainBone[bone]] * field_14->field_700[kaeOtherMainBone[bone]];
                field_14->field_500[kaeOtherMainBone[bone2]] = field_18->field_570[kaeOtherMainBone[bone2]] * field_14->field_700[kaeOtherMainBone[bone2]];
                UpdateFlyingBits();
                UpdateFlyingBitsBones(field_17C, field_180);
            }
            if (field_10->field_40->field_1060.field_14 & 2) {
                field_45 = 1;
                field_10->field_40->field_1060.DeformHullVerts(D_01EB5B40, field_14->field_500);
                (CB3ConvexHull &)field_1C->field_220 = field_10->field_40->field_1060;
                field_1C->field_220.Initialise();
                CreateDeformedHull(&field_1C->field_220, D_01EB5B40);
            }
        }
        UnkStruct_003DC730_40 *p = field_10->field_40;
        unsigned char n = p->field_16B6;
        CGtV3d *pt = p->field_168C;
        unsigned char bit = 1;
        while (n--) {
            if (!(field_14->field_1016 & bit)) {
                b3host::GuestLocal<CGtV3d> b3_esc_v(b3host::copy_init, *pt); CGtV3d &v = *b3_esc_v; /* decomp2host T31: escapes into guest memory */
                if (field_14->field_F90[b3host::icast<unsigned char>(GetClosestBitToPoint(&v))] > 0.3f) field_14->field_1016 |= bit;
            }
            bit = bit + bit;
        }
        UpdateAttachState();
        func_003DC1A0(this);
    } else {
        ps2f r = 1.0f + 2.3283064e-10f * field_0.Random();
        r *= field_17C;                     // [C on this site] a separate *= keeps retail's mul.s + add.s (no madd)
        field_14->field_1010 += r;
        ps2f lo = field_38 ? ps2f(0.02f) : ps2f(0.1f);
        ps2f hi = field_38 ? ps2f(0.05f) : ps2f(0.25f);
        if (field_14->field_1010 > hi && field_14->field_1014 != 2) {
            field_14->field_1014 = 2;
            field_14->field_1015 |= 1;
        } else if (field_14->field_1010 > lo && field_14->field_1014 == 0) {
            field_14->field_1014 = 1;
        }
    }
}

}  // namespace b3n_dfm_ib
#undef kaeOtherMainBone
#undef kaeVirtualToNormalBone
#undef D_01EB5B40
#undef func_0011E328
#undef func_003E5CC0
#undef func_003E6C20
#undef func_003E7390
#undef func_003DC1A0
#undef GetVirtualBones__16CB3VehicleDeformFQ29GtMathPs26CGtV3dPScPScPf

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/DeformHullVerts__13CB3ConvexHullCFPQ29GtMathPs26CGtV3dPQ29GtMathPs212C_59f1e1ca.cpp (namespace
// b3gen_DeformHullVerts__13CB3ConvexHullCFPQ29GtMathPs26CGtV3dPQ29GtMathPs212C_59f1e1ca)
namespace b3n_dfm_dhv {
using namespace GtMathPs2;
struct UnkStruct_002BA0F0_w {       // 12 bytes per vertex: two bone weights, two bone indices [G]
    ps2f field_0[2];
    unsigned char field_8[2];
    unsigned char pad_A[2];
};
class CB3ConvexHull {
public:
    bool DeformHullVerts(CGtV3d *, CGtMatrix3x4 *) const;
    int field_0;
    int field_4;
    b3host::gp<CGtV3d> field_8;
    int field_C;
    b3host::gp<UnkStruct_002BA0F0_w> field_10;
    int field_14;
    unsigned char field_18;
};
// [L] N185 stand-in: CGtV3d::Zero() on a compiler-chosen register
static inline void func_002BA0F0_inl1(CGtV3d &v) { u_long128 r; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; /* vadd.xyz %0, $vf0, $vf0 */ _o0 = b3asm::vadd<7>(b3asm::vf0(), b3asm::vf0(), b3asm::vf0()); b3asm::vf_out(r, _o0); } while (0); v.mData = r; }
// [L] N185 stand-in: TransformPoint(const CGtMatrix3x4&, CGtV3d) with a compiler-chosen work register (retail $vf5
// here)
static inline CGtV3d func_002BA0F0_inl2(const CGtMatrix3x4 &m, CGtV3d v)
{
    u_long128 t, w;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; /* .set noreorder */ } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = {}; b3asm::Q _o2 = b3asm::vf_in(m.mRight.mData); b3asm::Q _o3 = b3asm::vf_in(v.mData); b3asm::Q _o4 = b3asm::gpr_in(m.mUp.mData); b3asm::Q _o5 = b3asm::gpr_in(m.mAt.mData); b3asm::Q _o6 = b3asm::gpr_in(m.mPos.mData); /* vmulax.xyz $ACC, %2, %3x */ _eS.acc = b3asm::vmul<7>(_eS.acc, _o2, b3asm::bc<0>(_o3)); /* qmtc2.i %4, %1 */ _o1 = _o4; /* vmadday.xyz $ACC, %1, %3y */ _eS.acc = b3asm::vmadd<7>(_eS.acc, _eS.acc, _o1, b3asm::bc<1>(_o3)); /* qmtc2.i %5, %1 */ _o1 = _o5; /* vmaddaz.xyz $ACC, %1, %3z */ _eS.acc = b3asm::vmadd<7>(_eS.acc, _eS.acc, _o1, b3asm::bc<2>(_o3)); /* qmtc2.i %6, %1 */ _o1 = _o6; /* vmaddw.xyz %1, %1, $vf0w */ _o1 = b3asm::vmadd<7>(_o1, _eS.acc, _o1, b3asm::bc<3>(b3asm::vf0())); /* qmfc2.i %0, %1 */ _o0 = _o1; b3asm::gpr_out(t, _o0); b3asm::vf_out(w, _o1); } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; /* .set reorder */ } while (0);
    return CGtV3d(t);
}
struct UnkStruct_002BA0F0_pad { int x[0x44]; UnkStruct_002BA0F0_pad() {} ~UnkStruct_002BA0F0_pad() {} };   // 17 dead 16-byte inline temp slots
// [L] N185 stand-in: CGtMatrix3x4::SetIdentity() (row order probe)
static inline void func_002BA0F0_inl4(CGtMatrix3x4 &m)
{
    { u_long128 q; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; /* vadd.xyz %0, $vf0, $vf0 */ _o0 = b3asm::vadd<7>(b3asm::vf0(), b3asm::vf0(), b3asm::vf0()); b3asm::vf_out(q, _o0); } while (0); m.mRight.mData = q; }
    { u_long128 q; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; /* vadd.xyz %0, $vf0, $vf0 */ _o0 = b3asm::vadd<7>(b3asm::vf0(), b3asm::vf0(), b3asm::vf0()); b3asm::vf_out(q, _o0); } while (0); m.mUp.mData = q; }
    { u_long128 q; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; /* vadd.xyz %0, $vf0, $vf0 */ _o0 = b3asm::vadd<7>(b3asm::vf0(), b3asm::vf0(), b3asm::vf0()); b3asm::vf_out(q, _o0); } while (0); m.mAt.mData = q; }
    { u_long128 q = m.mRight.mData; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(q); /* vaddw.x %0, $vf0, $vf0w */ _o0 = b3asm::vadd<1>(_o0, b3asm::vf0(), b3asm::bc<3>(b3asm::vf0())); b3asm::vf_out(q, _o0); } while (0); m.mRight.mData = q; }
    { u_long128 q = m.mUp.mData; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(q); /* vaddw.y %0, $vf0, $vf0w */ _o0 = b3asm::vadd<2>(_o0, b3asm::vf0(), b3asm::bc<3>(b3asm::vf0())); b3asm::vf_out(q, _o0); } while (0); m.mUp.mData = q; }
    { u_long128 q = m.mAt.mData; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(q); /* vaddw.z %0, $vf0, $vf0w */ _o0 = b3asm::vadd<4>(_o0, b3asm::vf0(), b3asm::bc<3>(b3asm::vf0())); b3asm::vf_out(q, _o0); } while (0); m.mAt.mData = q; }
    { u_long128 q; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; /* vadd.xyz %0, $vf0, $vf0 */ _o0 = b3asm::vadd<7>(b3asm::vf0(), b3asm::vf0(), b3asm::vf0()); b3asm::vf_out(q, _o0); } while (0); m.mPos.mData = q; }
}
// 0x002BA0F0
bool CB3ConvexHull::DeformHullVerts(CGtV3d *out, CGtMatrix3x4 *mats) const
{
    if (!(field_14 & 2))
        return false;
    CGtMatrix3x4 m;
    CGtMatrix3x4 acc;
    CGtMatrix3x4 ident;
    UnkStruct_002BA0F0_pad pad;
    func_002BA0F0_inl4(ident);
    for (unsigned char i = 0; i < field_18; i++) {
        func_002BA0F0_inl1(acc.mRight);
        func_002BA0F0_inl1(acc.mUp);
        func_002BA0F0_inl1(acc.mAt);
        func_002BA0F0_inl1(acc.mPos);
        const UnkStruct_002BA0F0_w &wt = field_10[i];
        ps2f sum __attribute__((uninitialized)); sum = 0.0f; /* decomp2host T8 */
        unsigned int j __attribute__((uninitialized)); j = 0; /* decomp2host T8 */
        goto test;
    top:
        {
            ps2f w __attribute__((uninitialized)); w = wt.field_0[j]; /* decomp2host T8 */
            sum += w;
            m = mats[wt.field_8[j]];
            acc.mRight += m.mRight * w;
            acc.mUp += m.mUp * w;
            acc.mAt += m.mAt * w;
            acc.mPos += m.mPos * w;
        }
        j++;
    test:
        if (j < 2) goto top;
        ps2f r __attribute__((uninitialized)); r = 1.0f - sum; /* decomp2host T8 */
        acc.mRight += ident.mRight * r;
        acc.mUp += ident.mUp * r;
        acc.mAt += ident.mAt * r;
        acc.mPos += ident.mPos * r;
        out[i] = func_002BA0F0_inl2(acc, field_8[i]);
    }
    return true;
}

}  // namespace b3n_dfm_dhv

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/func_003DC1A0.cpp (namespace b3gen_func_003DC1A0): the generated statements, verbatim
namespace b3n_dfm_dc1a0 {
using namespace GtMathPs2;

struct CGtAxisAlignedBox { CGtV3d mSup; CGtV3d mInf; };   // [L] Revenge layout (GetClampBox's output)
struct UnkStruct_003DC1A0_40 {              // the vehicle data block (essential params +0x40)
    unsigned char pad_0[0xD];
    signed char field_D;                    // wheel count
    unsigned char pad_E[0xD2];
    CGtV3d field_E0;                        // [G] rest positions of the corner bones (x used)
    unsigned char pad_F0[0x30];
    CGtV3d field_120;
    unsigned char pad_130[0x70];
    CGtV3d field_1A0;
    unsigned char pad_1B0[0x30];
    CGtV3d field_1E0;
};
class CB3VehicleEssentialParams {
public:
    unsigned char pad_0[0x40];
    b3host::gp<UnkStruct_003DC1A0_40> field_40;
};
class CB3VehicleParams {
public:
    unsigned char pad_0[0x700];
    CGtMatrix3x4 field_700[8];              // deform bone matrices (as Render's)
    unsigned char pad_900[0x678];
    ps2f field_F78[6];                     // per-wheel flags [G]
    unsigned char pad_F90[0x84];
    unsigned char field_1014;               // deform state
    unsigned char field_1015;
};
struct UnkStruct_003DC1A0_1C { unsigned char pad_0[0x215]; signed char field_215; };   // [G] the owner (crash state at +0x215)
class CB3VehicleDeform {
public:
    unsigned char pad_0[0x10];
    b3host::gp<CB3VehicleEssentialParams> field_10;
    b3host::gp<CB3VehicleParams> field_14;
    b3host::gp<UnkStruct_003DC1A0_40> field_18;
    b3host::gp<UnkStruct_003DC1A0_1C> field_1C;
    unsigned char pad_20[0x18];
    int field_38;
    unsigned char pad_3C[0x34];
    ps2f field_70;                         // total deformation, 0..1
};
void func_003E6C20(CB3VehicleDeform *self, int bone, CGtAxisAlignedBox *box);
#define func_003E6C20 (b3host::guest_fn_direct<decltype(func_003E6C20), 0x003E6C20u, &::b3gen_003E6C20>::call)   // decomp2host: guest call
   // [L] GetClampBox
#define D_004E07A8 (b3host::guest_global<ps2f>(0x004E07A8u))   // decomp2host T4: guest global
#define D_004E0CD0 (b3host::guest_global<ps2f>(0x004E0CD0u))   // decomp2host T4: guest global
#define D_004E0D4C (b3host::guest_global<ps2f>(0x004E0D4Cu))   // decomp2host T4: guest global
#define D_004E0C18 (b3host::guest_global<ps2f>(0x004E0C18u))   // decomp2host T4: guest global
#define D_004E0D48 (b3host::guest_global<ps2f>(0x004E0D48u))   // decomp2host T4: guest global
#define D_004E0C14 (b3host::guest_global<ps2f>(0x004E0C14u))   // decomp2host T4: guest global
#define D_004E09F4 (b3host::guest_global<ps2f>(0x004E09F4u))   // decomp2host T4: guest global
#define D_004E0D50 (b3host::guest_global<ps2f>(0x004E0D50u))   // decomp2host T4: guest global
#define D_004E0D40 (b3host::guest_global<ps2f>(0x004E0D40u))   // decomp2host T4: guest global
#define D_004E0D54 (b3host::guest_global<ps2f>(0x004E0D54u))   // decomp2host T4: guest global

// 0x003DC1A0
void func_003DC1A0(CB3VehicleDeform *self)
{
    b3host::GuestLocal<CGtAxisAlignedBox> b3_esc_b0; CGtAxisAlignedBox &b0 = *b3_esc_b0; /* decomp2host T31: escapes into guest memory */ b3host::GuestLocal<CGtAxisAlignedBox> b3_esc_b1; CGtAxisAlignedBox &b1 = *b3_esc_b1; /* decomp2host T31: escapes into guest memory */ b3host::GuestLocal<CGtAxisAlignedBox> b3_esc_b4; CGtAxisAlignedBox &b4 = *b3_esc_b4; /* decomp2host T31: escapes into guest memory */ b3host::GuestLocal<CGtAxisAlignedBox> b3_esc_b5; CGtAxisAlignedBox &b5 = *b3_esc_b5; /* decomp2host T31: escapes into guest memory */ b3host::GuestLocal<CGtAxisAlignedBox> b3_esc_b6; CGtAxisAlignedBox &b6 = *b3_esc_b6; /* decomp2host T31: escapes into guest memory */
    func_003E6C20(self, 0, &b0);
    func_003E6C20(self, 1, &b1);
    func_003E6C20(self, 4, &b4);
    func_003E6C20(self, 5, &b5);
    func_003E6C20(self, 6, &b6);
    ps2f d, r0 = 0.0f, r1 = 0.0f, r4 = 0.0f, r5 = 0.0f, r6 = 0.0f;
    d = b0.mSup.Z() - b0.mInf.Z();
    if (!(d <= 0.0f))
        r0 = b3host::ee_div(GtMath::Abs(b0.mSup.Z() - self->field_14->field_700[4].mPos.Z()), d);
    d = b1.mSup.Z() - b1.mInf.Z();
    if (!(d <= 0.0f))
        r1 = b3host::ee_div(GtMath::Abs(b1.mSup.Z() - self->field_14->field_700[5].mPos.Z()), d);
    d = b4.mInf.Z() - b4.mSup.Z();
    if (!(d <= 0.0f))
        r4 = b3host::ee_div(GtMath::Abs(b4.mInf.Z() - self->field_14->field_700[1].mPos.Z()), d);
    d = b5.mInf.Z() - b5.mSup.Z();
    if (!(d <= 0.0f))
        r5 = b3host::ee_div(GtMath::Abs(b5.mInf.Z() - self->field_14->field_700[2].mPos.Z()), d);
    d = b6.mSup.Y() - b6.mInf.Y();
    if (!(d <= 0.0f))
        r6 = b3host::ee_div(GtMath::Abs(b6.mSup.Y() - self->field_14->field_700[7].mPos.Y()), d);

    UnkStruct_003DC1A0_40 *dat = self->field_18;
    CB3VehicleParams *par = self->field_14;
    ps2f w = GtMath::Abs(dat->field_1A0.X() - dat->field_1E0.X());
    ps2f x12 = b3host::ee_div((par->field_700[4].mPos.X() - dat->field_1A0.X()), w);
    ps2f x11 = b3host::ee_div((par->field_700[5].mPos.X() - dat->field_1E0.X()), w);
    w = GtMath::Abs(dat->field_1A0.X() - dat->field_1E0.X());   // [C asm] computed again
    ps2f x10 = b3host::ee_div((par->field_700[1].mPos.X() - dat->field_E0.X()), w);
    ps2f x9 = b3host::ee_div((par->field_700[2].mPos.X() - dat->field_120.X()), w);
    ps2f k = D_004E07A8;
    self->field_70 = GtMath::Min(k * r1 + k * r0 + k * r4 + k * r5 + 0.5f * r6, 1.0f);

    if (self->field_14->field_1014 != 2) {
        ps2f s = 0.0f + (r0 + r1) + 3.0f * r6;
        if (!(s <= (self->field_38 ? ps2f(D_004E0CD0) : ps2f(0.25f)))) {
            self->field_14->field_1014 = 2;
            self->field_14->field_1015 |= 1;
        } else if (!(s <= (self->field_38 ? D_004E0D4C : D_004E0C18))) {
            self->field_14->field_1014 = 1;
        }
    }

    ps2f lo1 = D_004E0D48, hi1 = D_004E0C14;
    ps2f lo2 = lo1, hi2 = hi1;
    if (self->field_1C) {
        switch (self->field_1C->field_215) {
        case 1:
        case 2:
        case 3:
            hi1 = D_004E09F4;
            lo2 = D_004E0D50;
            hi2 = D_004E0D40;
            lo1 = D_004E0D54;
            break;
        }
    }
    if (!(r1 <= 0.5f) || !(x11 <= hi1) || x11 < lo1) {
        if (self->field_10->field_40->field_D > 0)
            self->field_14->field_F78[0] = 1.0f;
    }
    if (!(r0 <= 0.5f) || !(x12 <= hi1) || x12 < lo1) {
        if (self->field_10->field_40->field_D >= 2)
            self->field_14->field_F78[1] = 1.0f;
    }
    if (!(r5 <= 0.5f) || !(x9 <= hi2) || x9 < lo2) {
        if (self->field_10->field_40->field_D >= 3)
            self->field_14->field_F78[2] = 1.0f;
        if (self->field_10->field_40->field_D >= 5)
            self->field_14->field_F78[4] = 1.0f;
    }
    if (!(r4 <= 0.5f) || !(x10 <= hi2) || x10 < lo2) {
        if (self->field_10->field_40->field_D >= 4)
            self->field_14->field_F78[3] = 1.0f;
        if (self->field_10->field_40->field_D >= 6)
            self->field_14->field_F78[5] = 1.0f;
    }
}

}  // namespace b3n_dfm_dc1a0
#undef func_003E6C20
#undef D_004E07A8
#undef D_004E0CD0
#undef D_004E0D4C
#undef D_004E0C18
#undef D_004E0D48
#undef D_004E0C14
#undef D_004E09F4
#undef D_004E0D50
#undef D_004E0D40
#undef D_004E0D54

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/RotateAndScaleCornerBonesToPointToRestOfCar__16CB3VehicleDeformFb.cpp (namespace
// b3gen_RotateAndScaleCornerBonesToPointToRestOfCar__16CB3VehicleDeformFb): the generated statements, verbatim
namespace b3n_dfm_rsc {
using namespace GtMathPs2;

struct UnkStruct_003E0B10_14 {
    unsigned char pad_0[0x500];
    CGtMatrix3x4 field_500[8];
    CGtMatrix3x4 field_700[8];
};
struct UnkStruct_003E0B10_18 {
    unsigned char pad_0[0x70];
    CGtMatrix3x4 field_70[20];
    CGtMatrix3x4 field_570[8];
};
#define kaeOtherMainBone (&b3host::guest_global<int>(0x004A5250u))   // decomp2host T4: guest array

enum UnkEnum_003E0B10 { };
class CB3VehicleDeform {
public:
    CGtV3d GetWindscreenPos(bool, bool);
    void RotateAndScaleCornerBonesToPointToRestOfCar(bool);
    unsigned char pad_0[0x14];
    b3host::gp<UnkStruct_003E0B10_14> field_14;
    b3host::gp<UnkStruct_003E0B10_18> field_18;
};

// [L] N185: operator+(YAxisType, float) (as the header's operator-(YAxisType, float), `vaddx.y`)
static inline YAxisType func_003E0B10_inl1(const YAxisType &a, ps2f f)
{
    u_long128 s;
    u_long128 r = a.lVector;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(f); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(s, _o0); } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(r); b3asm::Q _o1 = b3asm::vf_in(s); /* vaddx.y %0, %0, %1x */ _o0 = b3asm::vadd<2>(_o0, _o0, b3asm::bc<0>(_o1)); b3asm::vf_out(r, _o0); } while (0);
    return YAxisType(r);
}
// [L] N185: CGtV3d subtract on compiler-chosen registers
static inline CGtV3d func_003E0B10_inl2(const CGtV3d &a, const CGtV3d &b) { u_long128 r; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vsub.xyz %0, %1, %2 */ _o0 = b3asm::vsub<7>(_o1, _o1, _o2); b3asm::vf_out(r, _o0); } while (0); return CGtV3d(r); }
// [L] N185: CGtMatrix3x4 product (no header API): each row of b through a's 3x3 (vmulax/vmadday/vmaddz), the position
// row with vmaddaz + vmaddw of a.mPos; rows out through GPRs
static inline CGtMatrix3x4 func_003E0B10_inl3(const CGtMatrix3x4 &a, const CGtMatrix3x4 &b)
{
    CGtMatrix3x4 r;
    u_long128 t, a1, a2;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(a.mUp.mData); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(a1, _o0); } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(a.mAt.mData); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(a2, _o0); } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mRight.mData); b3asm::Q _o2 = b3asm::vf_in(a1); b3asm::Q _o3 = b3asm::vf_in(a2); b3asm::Q _o4 = b3asm::vf_in(b.mRight.mData); /* vmulax.xyz $ACC, %1, %4x */ _eS.acc = b3asm::vmul<7>(_eS.acc, _o1, b3asm::bc<0>(_o4)); /* vmadday.xyz $ACC, %2, %4y */ _eS.acc = b3asm::vmadd<7>(_eS.acc, _eS.acc, _o2, b3asm::bc<1>(_o4)); /* vmaddz.xyz $vf1, %3, %4z */ _eS.vf[1] = b3asm::vmadd<7>(_eS.vf[1], _eS.acc, _o3, b3asm::bc<2>(_o4)); /* qmfc2.i %0, $vf1 */ _o0 = _eS.vf[1]; b3asm::gpr_out(t, _o0); } while (0);
    r.mRight.mData = t;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mRight.mData); b3asm::Q _o2 = b3asm::vf_in(a1); b3asm::Q _o3 = b3asm::vf_in(a2); b3asm::Q _o4 = b3asm::vf_in(b.mUp.mData); /* vmulax.xyz $ACC, %1, %4x */ _eS.acc = b3asm::vmul<7>(_eS.acc, _o1, b3asm::bc<0>(_o4)); /* vmadday.xyz $ACC, %2, %4y */ _eS.acc = b3asm::vmadd<7>(_eS.acc, _eS.acc, _o2, b3asm::bc<1>(_o4)); /* vmaddz.xyz $vf1, %3, %4z */ _eS.vf[1] = b3asm::vmadd<7>(_eS.vf[1], _eS.acc, _o3, b3asm::bc<2>(_o4)); /* qmfc2.i %0, $vf1 */ _o0 = _eS.vf[1]; b3asm::gpr_out(t, _o0); } while (0);
    r.mUp.mData = t;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mRight.mData); b3asm::Q _o2 = b3asm::vf_in(a1); b3asm::Q _o3 = b3asm::vf_in(a2); b3asm::Q _o4 = b3asm::vf_in(b.mAt.mData); /* vmulax.xyz $ACC, %1, %4x */ _eS.acc = b3asm::vmul<7>(_eS.acc, _o1, b3asm::bc<0>(_o4)); /* vmadday.xyz $ACC, %2, %4y */ _eS.acc = b3asm::vmadd<7>(_eS.acc, _eS.acc, _o2, b3asm::bc<1>(_o4)); /* vmaddz.xyz $vf1, %3, %4z */ _eS.vf[1] = b3asm::vmadd<7>(_eS.vf[1], _eS.acc, _o3, b3asm::bc<2>(_o4)); /* qmfc2.i %0, $vf1 */ _o0 = _eS.vf[1]; b3asm::gpr_out(t, _o0); } while (0);
    r.mAt.mData = t;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mRight.mData); b3asm::Q _o2 = b3asm::vf_in(a1); b3asm::Q _o3 = b3asm::vf_in(a2); b3asm::Q _o4 = b3asm::vf_in(b.mPos.mData); b3asm::Q _o5 = b3asm::gpr_in(a.mPos.mData); /* vmulax.xyz $ACC, %1, %4x */ _eS.acc = b3asm::vmul<7>(_eS.acc, _o1, b3asm::bc<0>(_o4)); /* vmadday.xyz $ACC, %2, %4y */ _eS.acc = b3asm::vmadd<7>(_eS.acc, _eS.acc, _o2, b3asm::bc<1>(_o4)); /* vmaddaz.xyz $ACC, %3, %4z */ _eS.acc = b3asm::vmadd<7>(_eS.acc, _eS.acc, _o3, b3asm::bc<2>(_o4)); /* qmtc2.i %5, $vf1 */ _eS.vf[1] = _o5; /* vmaddw.xyz $vf1, $vf1, $vf0w */ _eS.vf[1] = b3asm::vmadd<7>(_eS.vf[1], _eS.acc, _eS.vf[1], b3asm::bc<3>(b3asm::vf0())); /* qmfc2.i %0, $vf1 */ _o0 = _eS.vf[1]; b3asm::gpr_out(t, _o0); } while (0);
    r.mPos.mData = t;
    return r;
}
// [L] N185: CrossProduct with the result moved out .i (retail keeps qmfc2.ni + sq for the stored rows)
static inline CGtV3d func_003E0B10_inl4(CGtV3d a, CGtV3d b) {
    u_long128 t;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(b.mData); b3asm::Q _o2 = b3asm::vf_in(a.mData); /* vopmula.xyz $ACC, %2, %1 */ _eS.acc = b3asm::vopmula(_eS.acc, _o2, _o1); /* vopmsub.xyz %1, %1, %2 */ _o1 = b3asm::vopmsub(_o1, _eS.acc, _o1, _o2); /* qmfc2.i %0, %1 */ _o0 = _o1; b3asm::gpr_out(t, _o0); b3asm::vf_out(b.mData, _o1); } while (0);
    return CGtV3d(t);
}

// 0x003E0B10
void CB3VehicleDeform::RotateAndScaleCornerBonesToPointToRestOfCar(bool flag)
{
    UnkEnum_003E0B10 e;
    if (flag)
        e = (UnkEnum_003E0B10)4;
    else
        e = (UnkEnum_003E0B10)1;
    int idx = e;
    CGtV3d ws;
    ws = GetWindscreenPos(flag, false);
    for (int i = 0; i < 2; i++) {
        CGtV3d d;
        ps2f y;
        if ((flag && i == 0) || (!flag && i == 1)) {
            d = func_003E0B10_inl2(field_14->field_700[idx].mPos, ws);
            y = GetWindscreenPos(flag, true).Y() - field_18->field_70[idx].mPos.Y();
        } else {
            d = func_003E0B10_inl2(ws, field_14->field_700[idx].mPos);
            y = field_18->field_70[idx].mPos.Y() - GetWindscreenPos(flag, true).Y();
        }
        CGtV3d u = d;
        u.SetY(func_003E0B10_inl1(d.Y(), y));
        u.SetX(0.0f);
        XAxisType l = u.GetLength();
        if ((b3host::icast<b3host::ps2_ulong>(l.lVector) & 0x7F800000) <= 0x37800000)
            return;
        ps2f len = l;
        ps2f s = b3host::ee_div(len, (ps2f)func_003E0B10_inl2(field_18->field_70[idx].mPos, GetWindscreenPos(flag, true)).GetLength());  // [C] retail FPU form, not a VU lane op
        u.Normalise();
        CGtV3d n = u * s;
        if (s > 0.2f)
            field_14->field_700[idx].mRight = n;
        field_14->field_700[idx].mUp = func_003E0B10_inl4(field_14->field_700[idx].mAt, field_14->field_700[idx].mRight);
        field_14->field_700[idx].mUp.Normalise();
        field_14->field_700[idx].mAt = func_003E0B10_inl4(field_14->field_700[idx].mRight, field_14->field_700[idx].mUp);
        field_14->field_700[idx].mAt.Normalise();
        field_14->field_500[idx] = func_003E0B10_inl3(field_14->field_700[idx], field_18->field_570[idx]);
        idx = kaeOtherMainBone[idx];
    }
}




}  // namespace b3n_dfm_rsc
#undef kaeOtherMainBone

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/B3VehicleDeform_003E7110.cpp (namespace b3gen_B3VehicleDeform_003E7110): the generated
// statements, verbatim
namespace b3n_dfm_gvb {
using namespace GtMathPs2;

struct UnkStruct_003E7390_self;
CGtMatrix3x4 func_003E7390(UnkStruct_003E7390_self * self, int idx);
#define func_003E7390 (b3host::guest_fn_direct<decltype(func_003E7390), 0x003E7390u, &::b3gen_003E7390>::call)   // decomp2host: guest call
   // [G] GetVirtualBoneMatrix (E order)

class CB3VehicleDeform {
public:
    void GetVirtualBones(CGtV3d pos, signed char * a, signed char * b, ps2f * t);
};

static inline u_long128 func_003E7110_inl2(const XAxisType &l) { u_long128 a; ps2f f;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; std::uint32_t _o1 = 0; b3asm::Q _o2 = b3asm::gpr_in(l.lVector); /* qmtc2.i %2, $vf1 */ _eS.vf[1] = _o2; /* vrsqrt $Q, $vf0w, $vf1x */ _eS.q = b3asm::vrsqrt(b3asm::vf0().w[3], _eS.vf[1].w[0]); /* qmfc2.i %0, $vf1 */ _o0 = _eS.vf[1]; /* mtc1 %0, %1 */ _o1 = _o0.w[0]; /* sqrt.s %1, %1 */ _o1 = b3asm::sqrt_s(_o1); /* mfc1 %0, %1 */ b3asm::set32(_o0, _o1); /* qmtc2.i %0, $vf1 */ _eS.vf[1] = _o0; /* qmfc2.i %0, $vf1 */ _o0 = _eS.vf[1]; b3asm::gpr_out(a, _o0); b3asm::fpr_out(f, _o1); } while (0); return a; }
// [L] N185: CGtV3d::NormaliseGetLength()-style stand-in (B3O0PCH map, 196 bytes; header's body returns 1/length)
static inline XAxisType v272_nlen3(CGtV3d &v)
{
    XAxisType l = v.GetSquaredLength();
    u_long128 a;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; /* .set noreorder */ } while (0);
    a = func_003E7110_inl2(l);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(v.mData); /* vwaitq */ /* vmulq.xyz %0, %0, $Q */ _o0 = b3asm::vmul<7>(_o0, _o0, b3asm::splat(_eS.q)); b3asm::vf_out(v.mData, _o0); } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; /* .set reorder */ } while (0);
    return XAxisType(a);
}
// [L] N185: CGtV3d::operator-(const CGtV3d&) on compiler-chosen registers (N198's second vsub form) stand-in
static inline CGtV3d v272_sub(const CGtV3d &a, const CGtV3d &b) { u_long128 t; do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vsub.xyz %0, %1, %2 */ _o0 = b3asm::vsub<7>(_o1, _o1, _o2); b3asm::vf_out(t, _o0); } while (0); return CGtV3d(t); }
// [G] N140 frame pad (16 bytes, user ctor/dtor): retail keeps one more 16-byte slot below the caller's temporaries
struct UnkStruct_003E7110_pad { int x[4]; UnkStruct_003E7110_pad() {} ~UnkStruct_003E7110_pad() {} };
static inline CGtV3d v272_subp(const CGtV3d &a, const CGtV3d &b) { UnkStruct_003E7110_pad pad; return v272_sub(a, b); }

// 0x003E7110
void CB3VehicleDeform::GetVirtualBones(CGtV3d pos, signed char * a, signed char * b, ps2f * t)
{
    CGtV3d p = pos;
    CGtV3d p1;
    int best[2];
    int *pb = &best[1];
    best[0] = 7;
    *pb = 7;
    ps2f d1;
    ps2f d0 = 3.402823466e+38f;
    d1 = d0;
    for (int i = 0; i < 7; i++) {
        if (i != 6) {
            ps2f d = v272_sub(func_003E7390(b3host::pcast<UnkStruct_003E7390_self>(this), i).mPos, p).GetSquaredLength();
            if (d < d0) {
                *pb = best[0];
                d1 = d0;
                d0 = d;
                best[0] = i;
            } else if (d < d1) {
                d1 = d;
                *pb = i;
            }
        }
    }
    *a = best[0];
    *b = best[1];
    p1 = func_003E7390(b3host::pcast<UnkStruct_003E7390_self>(this), *a).mPos;
    auto &&b3_tmp_pp2 = func_003E7390(b3host::pcast<UnkStruct_003E7390_self>(this), *b); const CGtV3d *pp2 = &b3_tmp_pp2.mPos; /* decomp2host T38: the temporary lives as long as pp2 */
    CGtV3d dir = v272_subp(p1, *pp2);
    ps2f len = v272_nlen3(dir);
    ps2f t1 = DotProduct(v272_sub(p, p1), dir);
    ps2f t2 = DotProduct(v272_sub(p, *pp2), dir);
    if (t1 < 0.0f && t2 > 0.0f)
        *t = b3host::ee_div(t2, len);
    else if (t1 > 0.0f)
        *t = 1.0f;
    else
        *t = 0.0f;
}

}  // namespace b3n_dfm_gvb
#undef func_003E7390

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/CreateDeformedHull__16CB3VehicleDeformFP13CB3ConvexHullPQ29GtMathPs26CGtV3d.cpp (namespace
// b3gen_CreateDeformedHull__16CB3VehicleDeformFP13CB3ConvexHullPQ29GtMathPs26CGtV3d): the generated statements,
// verbatim
namespace b3n_dfm_cdh {

using namespace GtMathPs2;

// [G] the hull's arrays as this function reads them
struct UnkStruct_003D9C50_h {
    b3host::gp<unsigned char> field_0;     // 3 vertex indices per face
    b3host::gp<CGtPlane> field_4;          // one plane per face
    b3host::gp<CGtV3d> field_8;            // vertices
    unsigned char pad_C[0xC];
    unsigned char field_18;     // vertex count
    unsigned char field_19;     // face count
};

// [G] 0x20-byte vertex records handed to the hull maker (CB3ConvexHullVertex)
struct UnkStruct_003D9C50_v {
    CGtV3d field_0;
    unsigned char pad_10[0x10];
};

// [G] N140: dead 16-byte frame slots between the vertex records and the normal
struct UnkStruct_003D9C50_pad { int x[36]; UnkStruct_003D9C50_pad() {} ~UnkStruct_003D9C50_pad() {} };

class CB3VehicleDeform {
public:
    void CreateDeformedHull(CB3ConvexHull *hull, CGtV3d *pts);
    unsigned char pad_0[0x28];
    b3host::open_array<ps2f> field_28;
};

void GetHullPoints__16CB3VehicleDeformFPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dP13CB3ConvexHullPQ29GtMathPs26CGtV3d(
    CB3VehicleDeform *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *,
    CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CB3ConvexHull *, CGtV3d *);
void b3n_inl_GetHullPoints(CB3VehicleDeform *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *,
    CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CB3ConvexHull *, CGtV3d *);   // inline (deform2.cpp)
#define GetHullPoints__16CB3VehicleDeformFPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dP13CB3ConvexHullPQ29GtMathPs26CGtV3d b3n_inl_GetHullPoints   // (b3host::guest_fn_direct<decltype(GetHullPoints__16CB3VehicleDeformFPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dP13CB3ConvexHullPQ29GtMathPs26CGtV3d), 0x003D9E90u, &::b3gen_003D9E90>::call) // decomp2host: guest call

void MakeConvexHull__18CB3ConvexHullMakerFP13CB3ConvexHullPfP19CB3ConvexHullVertex(void *, CB3ConvexHull *, ps2f *, void *);
void b3n_inl_MakeConvexHull(void *, CB3ConvexHull *, ps2f *, void *);   // inline (deform2.cpp)
#define MakeConvexHull__18CB3ConvexHullMakerFP13CB3ConvexHullPfP19CB3ConvexHullVertex b3n_inl_MakeConvexHull   // (b3host::guest_fn_direct<decltype(MakeConvexHull__18CB3ConvexHullMakerFP13CB3ConvexHullPfP19CB3ConvexHullVertex), 0x003D8D60u, &::b3gen_003D8D60>::call) // decomp2host: guest call

#define mHullMaker__16CB3VehicleDeform (&b3host::guest_global<unsigned char>(0x004E2EF8u))   // decomp2host T4: guest array

// [L] N185: a x b with the result on a's register (retail's vopmula/vopmsub operand order), out through a GPR
static inline CGtV3d CreateDeformedHull_inl1(CGtV3d a, CGtV3d b) {
    u_long128 t;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vopmula.xyz $ACC, %1, %2 */ _eS.acc = b3asm::vopmula(_eS.acc, _o1, _o2); /* vopmsub.xyz %1, %2, %1 */ _o1 = b3asm::vopmsub(_o1, _eS.acc, _o2, _o1); /* qmfc2.ni %0, %1 */ _o0 = _o1; b3asm::gpr_out(t, _o0); b3asm::vf_out(a.mData, _o1); } while (0);
    return CGtV3d(t);
}
// [L] N185: XAxisType unary minus (missing from the header), compiler-chosen
static inline XAxisType CreateDeformedHull_inl2(XAxisType x) {
    u_long128 r;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(x.lVector); /* vsub.x %0, $vf0, %1 */ _o0 = b3asm::vsub<1>(b3asm::vf0(), b3asm::vf0(), _o1); b3asm::vf_out(r, _o0); } while (0);
    return XAxisType(r);
}
// [L] N185: Normalise on a compiler-chosen register (the header's hard-codes $vf1), result out through a GPR
static inline void CreateDeformedHull_inl3(CGtV3d &v) {
    XAxisType l = v.GetSquaredLength();
    u_long128 r;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::gpr_in(l.lVector); /* qmtc2.i %0, $vf1 */ _eS.vf[1] = _o0; } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(v.mData); /* vrsqrt $Q, $vf0w, $vf1x */ _eS.q = b3asm::vrsqrt(b3asm::vf0().w[3], _eS.vf[1].w[0]); /* vwaitq */ /* vmulq.xyz %1, %1, $Q */ _o1 = b3asm::vmul<7>(_o1, _o1, b3asm::splat(_eS.q)); /* qmfc2.i %0, %1 */ _o0 = _o1; b3asm::gpr_out(r, _o0); } while (0);
    v.mData = r;
}

// 0x003D9C50
void CB3VehicleDeform::CreateDeformedHull(CB3ConvexHull *hull, CGtV3d *pts)
{
    UnkStruct_003D9C50_h *h __attribute__((uninitialized)); h = b3host::pcast<UnkStruct_003D9C50_h>(hull); /* decomp2host T8 */
    b3host::GuestLocalArray<UnkStruct_003D9C50_v, (16)> b3_esc_v; UnkStruct_003D9C50_v (&v)[16] = *b3_esc_v; /* decomp2host T31: escapes into guest memory */
    UnkStruct_003D9C50_pad pad;
    int i;
    for (i = 0; i < h->field_18; i++) {
        h->field_8[i] = pts[i];
    }
    i = 0;
top:
    if (!(i < h->field_19)) goto out;
    {
        unsigned char *f __attribute__((uninitialized)); f = &h->field_0[i * 3]; /* decomp2host T8 */
        int i0 __attribute__((uninitialized)); i0 = f[0]; /* decomp2host T8 */
        CGtV3d &a = h->field_8[i0];
        CGtV3d e1 __attribute__((uninitialized)); e1 = h->field_8[f[1]]; /* decomp2host T8 */
        e1 -= a;
        CGtV3d e2 __attribute__((uninitialized)); e2 = h->field_8[f[2]]; /* decomp2host T8 */
        e2 -= a;
        CGtV3d n __attribute__((uninitialized)); n = CreateDeformedHull_inl1(e2, e1); /* decomp2host T8 */
        if (n.GetSquaredLength() < 2.3283064e-10f) {
            n.Set(0.0f, 0.0f, 1.0f);
        } else {
            CreateDeformedHull_inl3(n);
        }
        h->field_4[i].SetNormal(n);
        h->field_4[i].SetDistance(CreateDeformedHull_inl2(DotProduct(n, h->field_8[i0])));
        i++;
    }
    goto top;
out:
    GetHullPoints__16CB3VehicleDeformFPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dP13CB3ConvexHullPQ29GtMathPs26CGtV3d(
        this, &v[0].field_0, &v[1].field_0, &v[2].field_0, &v[3].field_0, &v[4].field_0, &v[5].field_0, &v[6].field_0,
        &v[7].field_0, &v[8].field_0, &v[9].field_0, &v[10].field_0, &v[11].field_0, &v[12].field_0, &v[13].field_0,
        &v[14].field_0, &v[15].field_0, hull, pts);
    MakeConvexHull__18CB3ConvexHullMakerFP13CB3ConvexHullPfP19CB3ConvexHullVertex(mHullMaker__16CB3VehicleDeform, hull, field_28, v);
}

}  // namespace b3n_dfm_cdh
#undef GetHullPoints__16CB3VehicleDeformFPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dP13CB3ConvexHullPQ29GtMathPs26CGtV3d
#undef MakeConvexHull__18CB3ConvexHullMakerFP13CB3ConvexHullPfP19CB3ConvexHullVertex
#undef mHullMaker__16CB3VehicleDeform

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/GetHullPoints__16CB3VehicleDeformFPQ29GtMathPs26CGtV3dPQ29GtMathPs26CG_c241a0b3.cpp (namespace
// b3gen_GetHullPoints__16CB3VehicleDeformFPQ29GtMathPs26CGtV3dPQ29GtMathPs26CG_c241a0b3)
namespace b3n_dfm_ghp {
using namespace GtMathPs2;

#define D_004CADB0 (b3host::guest_global<CGtV3d>(0x004CADB0u))   // decomp2host T4: guest global
#define D_004CADC0 (b3host::guest_global<CGtV3d>(0x004CADC0u))   // decomp2host T4: guest global
#define D_004CADD0 (b3host::guest_global<CGtV3d>(0x004CADD0u))   // decomp2host T4: guest global
#define D_004CADE0 (b3host::guest_global<CGtV3d>(0x004CADE0u))   // decomp2host T4: guest global

class CB3ConvexHull;
struct UnkStruct_003D9E90_dim { unsigned char pad_0[0xE80]; CGtV3d field_E80; CGtV3d field_E90; };   // [G] box max / min
struct UnkStruct_003D9E90_p { unsigned char pad_0[0x40]; b3host::gp<UnkStruct_003D9E90_dim> field_40; };
struct UnkStruct_003D9E90_d {               // [G] the deform data
    unsigned char pad_0[0x750];
    CGtV3d field_750;
    CGtV3d field_760;
    CGtV3d field_770;
    unsigned char pad_780[0x10];
    CGtV3d field_790;
    unsigned char pad_7A0[0x10];
    CGtV3d field_7B0;
    unsigned char pad_7C0[0x30];
    CGtV3d field_7F0;
    unsigned char pad_800[0x10];
    CGtV3d field_810;
    unsigned char pad_820[0x10];
    CGtV3d field_830;
    unsigned char pad_840[0x10];
    CGtV3d field_850;
    unsigned char pad_860[0x10];
    CGtV3d field_870;
};

class CB3VehicleDeform {
public:
    void GetHullPoints(CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *,
                       CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CGtV3d *, CB3ConvexHull *, CGtV3d *);
    CGtV3d GetWindscreenPos(bool, bool);

    unsigned char pad_0[0x10];
    b3host::gp<UnkStruct_003D9E90_p> field_10;
    b3host::gp<UnkStruct_003D9E90_d> field_14;
    unsigned char pad_18[0x10];
    ps2f field_28;
    ps2f field_2C;
    ps2f field_30;
    ps2f field_34;
};

void FindPointNearestTo__16CB3VehicleDeformFfffP13CB3ConvexHullPQ29GtMathPs26CGtV3d18EMainBodyBoneIndexPQ29GtMathPs26CGtV3d(CB3VehicleDeform *self, const CGtV3d *v, CB3ConvexHull *hull, CGtV3d *pts, int bone, CGtV3d *out);
void b3n_inl_FindPointNearestTo(CB3VehicleDeform *self, const CGtV3d *v, CB3ConvexHull *hull, CGtV3d *pts, int bone, CGtV3d *out);   // NEAREST direct (deform2.cpp)
#define FindPointNearestTo__16CB3VehicleDeformFfffP13CB3ConvexHullPQ29GtMathPs26CGtV3d18EMainBodyBoneIndexPQ29GtMathPs26CGtV3d b3n_inl_FindPointNearestTo   // (b3host::guest_fn_direct<decltype(FindPointNearestTo__16CB3VehicleDeformFfffP13CB3ConvexHullPQ29GtMathPs26CGtV3d18EMainBodyBoneIndexPQ29GtMathPs26CGtV3d), 0x003DA920u, &::b3gen_003DA920>::call) // decomp2host: guest call

#define FIND_NEAREST FindPointNearestTo__16CB3VehicleDeformFfffP13CB3ConvexHullPQ29GtMathPs26CGtV3d18EMainBodyBoneIndexPQ29GtMathPs26CGtV3d


void CB3VehicleDeform::GetHullPoints(CGtV3d *p1, CGtV3d *p2, CGtV3d *p3, CGtV3d *p4, CGtV3d *p5, CGtV3d *p6, CGtV3d *p7,
                                     CGtV3d *p8, CGtV3d *p9, CGtV3d *p10, CGtV3d *p11, CGtV3d *p12, CGtV3d *p13,
                                     CGtV3d *p14, CGtV3d *p15, CGtV3d *p16, CB3ConvexHull *hull, CGtV3d *pts)
{
    *p1 = field_14->field_830;
    *p9 = field_14->field_770;
    *p3 = field_14->field_870;
    *p11 = field_14->field_7B0;
    *p2 = *p1;
    *p10 = *p9;
    *p4 = *p3;
    *p12 = *p11;

    ps2f y[4];
    UnkStruct_003D9E90_d *d = field_14;
    y[0] = (*p1 - d->field_810 * 0.5f * field_28).Y();
    y[1] = (*p9 - d->field_750 * 0.5f * field_2C).Y();
    y[2] = (*p3 - d->field_850 * 0.5f * field_30).Y();
    y[3] = (*p11 - d->field_790 * 0.5f * field_34).Y();
    p1->SetY(y[0]);
    p9->SetY(y[1]);
    p3->SetY(y[2]);
    p11->SetY(y[3]);
    p2->SetY(y[0] + field_28);
    p10->SetY(y[1] + field_2C);
    p4->SetY(y[2] + field_30);
    p12->SetY(y[3] + field_34);

    FIND_NEAREST(this, &D_004CADB0, hull, pts, 8, p5);
    FIND_NEAREST(this, &D_004CADC0, hull, pts, 8, p6);
    FIND_NEAREST(this, &D_004CADD0, hull, pts, 8, p7);
    FIND_NEAREST(this, &D_004CADE0, hull, pts, 8, p8);
    CGtV3d top = field_14->field_7F0;
    p5->SetY(GtMath::Min(top.Y(), p5->Y()));
    p7->SetY(GtMath::Min(top.Y(), p7->Y()));

    ps2f len = field_10->field_40->field_E80.Z() - field_10->field_40->field_E90.Z();
    CGtV3d ws = GetWindscreenPos(true, false);
    ps2f zTop = b3host::ee_div((0.5f * (ps2f)ws.Z() - field_10->field_40->field_E90.Z()), len);
    CGtV3d ws2 = GetWindscreenPos(false, false);
    ps2f zBot = b3host::ee_div((0.5f * (ps2f)ws2.Z() - field_10->field_40->field_E90.Z()), len);
    b3host::ArenaLocal<CGtV3d> b3_esc_f13; CGtV3d &f13 = *b3_esc_f13; /* decomp2host --mode native (N5): an arena local (its address reaches guest code) */                             // [C] w lanes never written (stack garbage, as retail)
    b3host::ArenaLocal<CGtV3d> b3_esc_f14; CGtV3d &f14 = *b3_esc_f14; /* decomp2host --mode native (N5): an arena local (its address reaches guest code) */
    b3host::ArenaLocal<CGtV3d> b3_esc_f15; CGtV3d &f15 = *b3_esc_f15; /* decomp2host --mode native (N5): an arena local (its address reaches guest code) */
    b3host::ArenaLocal<CGtV3d> b3_esc_f16; CGtV3d &f16 = *b3_esc_f16; /* decomp2host --mode native (N5): an arena local (its address reaches guest code) */
    f13.SetX(1.0f);
    f13.SetY(1.0f);
    f13.SetZ(zTop);
    f14.SetX(0.0f);
    f14.SetY(1.0f);
    f14.SetZ(zTop);
    f15.SetX(1.0f);
    f15.SetY(1.0f);
    f15.SetZ(zBot);
    f16.SetX(0.0f);
    f16.SetY(1.0f);
    f16.SetZ(zBot);
    FIND_NEAREST(this, &f13, hull, pts, 7, p13);
    FIND_NEAREST(this, &f14, hull, pts, 7, p14);
    FIND_NEAREST(this, &f15, hull, pts, 6, p15);
    FIND_NEAREST(this, &f16, hull, pts, 6, p16);

    ps2f k = 0.05f;
    if ((*p13 - *p14).GetLength() < k || (*p15 - *p16).GetLength() < k) {
        FIND_NEAREST(this, &f13, hull, pts, 8, p13);
        FIND_NEAREST(this, &f14, hull, pts, 8, p14);
        FIND_NEAREST(this, &f15, hull, pts, 8, p15);
        FIND_NEAREST(this, &f16, hull, pts, 8, p16);
        ps2f h = field_10->field_40->field_E80.Y();
        p13->SetY(h);
        p14->SetY(h);
        p15->SetY(h);
        p16->SetY(h);
    }

    CGtV3d right = *p14 - *p16;
    (b3host::pcast<ps2f>(&right))[3] = (b3host::pcast<const ps2f>(p16))[3]; // [C] 0x3DA468 lqc2 vf1, 0(a0) (a0 = p16, from 0x720(sp))
    // vsub.xyz vf1, vf2, vf1 keeps p16's w; 0x3DA47C sqc2 vf1, 0x680(sp) -- `a - b` took p14's w
    CGtV3d c15 = *p15;
    CGtV3d left = *p13 - c15;
    if (left.GetLength() < 0.2f || right.GetLength() < 0.2f) {
        p13->SetZ(p13->Z() + 0.1f);
        p15->SetZ(p13->Z() - 0.1f);
        p14->SetZ(p13->Z() + 0.1f);
        p16->SetZ(p13->Z() - 0.1f);
        c15 = *p15;
        left = *p13 - c15;
        (b3host::pcast<ps2f>(&left))[3] = (b3host::pcast<const ps2f>(&c15))[3]; // [C] 0x3DA848 qmtc2 v1, vf2 (c15 = *p15)
        // keeps c15's w; 0x3DA858 sqc2 vf2, 0x690(sp) -- `a - b` took p13's w (the first `left` at 0x3DA48C keeps
        // p13's: no change)
        right = *p14 - *p16;
    }

    CGtV3d nLeft = left;
    nLeft.Normalise();
    if (DotProduct(nLeft, *p6 - *p13) < k || DotProduct(nLeft, *p6 - c15) < k) {
        *p6 = *p5;
        p6->SetY(p5->Y() * 0.4f + p13->Y() * 0.6f);
    }
    CGtV3d nRight = right;
    nRight.Normalise();
    // [C] retail tests p8 against nLeft first and nRight second (sp+0x80 = nLeft at 0x3DA658): kept as is.
    if (DotProduct(nLeft, *p8 - *p14) < k || DotProduct(nRight, *p8 - *p16) < k) {
        *p8 = *p7;
        p8->SetY(p7->Y() * 0.4f + p14->Y() * 0.6f);
    }
}

}  // namespace b3n_dfm_ghp
#undef D_004CADB0
#undef D_004CADC0
#undef D_004CADD0
#undef D_004CADE0
#undef FindPointNearestTo__16CB3VehicleDeformFfffP13CB3ConvexHullPQ29GtMathPs26CGtV3d18EMainBodyBoneIndexPQ29GtMathPs26CGtV3d
#undef FIND_NEAREST

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/func_003D9360.cpp (namespace b3gen_func_003D9360): the generated statements, verbatim
namespace b3n_dfm_d9360 {

using GtMathPs2::CGtV3d;
using GtMathPs2::XAxisType;
using GtMathPs2::ZAxisType;

// [G] the maker's vertex records (32 bytes; position first).
struct UnkStruct_003D9360_vtx {
    CGtV3d field_0;
    unsigned char pad_10[0x10];
};
// [L] CB3ConvexHullMaker: field_0 is its vertex array (CB3ConvexHullMaker.h).
struct UnkStruct_003D9360 {
    b3host::gp<UnkStruct_003D9360_vtx> field_0;
};

// [L] N185: stand-ins for missing GtMathPs2 lane operators (ZAxisType -/+ float, Z - Z, X - X, X + float, X + X), in
// the header's YAxisType style (scalar moved by its own statement; compiler-chosen registers).
/* decomp2host T5: helper dropped */
/* decomp2host T5: helper dropped */
/* decomp2host T5: helper dropped */
/* decomp2host T5: helper dropped */
/* decomp2host T5: helper dropped */
/* decomp2host T5: helper dropped */

// 0x003D9360
void func_003D9360(UnkStruct_003D9360 *self, CGtV3d *pts)
{
    ps2f m = -0.3f;
    int i;
    for (i = 0; i < 16; i++)
        m = GtMath::Max(m, self->field_0[i].field_0.Y());
    for (i = 0; i < 8; i++)
        m = GtMath::Max(m, pts[i].Y());
    ps2f c = 0.03f;
    pts[8] = self->field_0[12].field_0;
    pts[10] = self->field_0[13].field_0;
    pts[9] = self->field_0[14].field_0;
    pts[11] = self->field_0[15].field_0;
    pts[8].SetZ(GtMath::Min(pts[8].Z(), pts[0].Z() - c));
    pts[10].SetZ(GtMath::Min(pts[10].Z(), pts[2].Z() - c));
    pts[9].SetZ(GtMath::Max(pts[9].Z(), pts[1].Z() + c));
    pts[11].SetZ(GtMath::Max(pts[11].Z(), pts[3].Z() + c));
    pts[8].SetY(m);
    pts[9].SetY(m);
    pts[10].SetY(m);
    pts[11].SetY(m);
    {
        ZAxisType dz1 = pts[8].Z() - pts[0].Z();
        XAxisType dx0 = pts[0].X() - pts[8].X();
        ZAxisType dz2 = pts[1].Z() - pts[0].Z();
        XAxisType dx = pts[1].X() - pts[0].X();
        XAxisType ox = pts[8].X();
        pts[8].SetX(ox + (dx0 + b3host::ee_div(dx * dz1, dz2)));
    }
    {
        ZAxisType dz1 = pts[9].Z() - pts[0].Z();
        XAxisType dx0 = pts[0].X() - pts[9].X();
        ZAxisType dz2 = pts[1].Z() - pts[0].Z();
        XAxisType dx = pts[1].X() - pts[0].X();
        XAxisType ox = pts[9].X();
        pts[9].SetX(ox + (dx0 + b3host::ee_div(dx * dz1, dz2)));
    }
    {
        ZAxisType dz1 = pts[10].Z() - pts[2].Z();
        XAxisType dx0 = pts[2].X() - pts[10].X();
        ZAxisType dz2 = pts[3].Z() - pts[2].Z();
        XAxisType dx = pts[3].X() - pts[2].X();
        XAxisType ox = self->field_0[13].field_0.X();
        pts[10].SetX(ox + (dx0 + b3host::ee_div(dx * dz1, dz2)));
    }
    {
        ZAxisType dz1 = pts[11].Z() - pts[2].Z();
        XAxisType dx0 = pts[2].X() - pts[11].X();
        ZAxisType dz2 = pts[3].Z() - pts[2].Z();
        XAxisType dx = pts[3].X() - pts[2].X();
        XAxisType ox = self->field_0[15].field_0.X();
        pts[11].SetX(ox + (dx0 + b3host::ee_div(dx * dz1, dz2)));
    }
}


}  // namespace b3n_dfm_d9360

// ---------------------------------------------------------------------------------------------------------------------
// the units' guest calls: the generated call_direct definitions (an inlined callee's with its direct path first)
inline auto b3n_dfm_ib::CB3VehicleDeform::GetIKAngles(b3host::ps2f p0, b3host::ps2f p1, b3host::ps2f p2, b3host::ps2f* p3, b3host::ps2f* p4, b3host::ps2f* p5, b3host::ps2f* p6) -> decltype(GetIKAngles(p0, p1, p2, p3, p4, p5, p6)) { return b3host::call_direct<decltype(GetIKAngles(p0, p1, p2, p3, p4, p5, p6)), 0x003E4AA0u, &::b3gen_003E4AA0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1), b3host::stub_arg<decltype(p2)>(p2), b3host::stub_arg<decltype(p3)>(p3), b3host::stub_arg<decltype(p4)>(p4), b3host::stub_arg<decltype(p5)>(p5), b3host::stub_arg<decltype(p6)>(p6)); }   // GetIKAngles__16CB3VehicleDeformFfffPfPfPfPf
inline auto b3n_dfm_ib::CB3VehicleDeform::GetWindscreenPos(bool p0, bool p1) -> decltype(GetWindscreenPos(p0, p1)) { return b3host::call_direct<decltype(GetWindscreenPos(p0, p1)), 0x003E6FD0u, &::b3gen_003E6FD0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // GetWindscreenPos__16CB3VehicleDeformFbb
inline auto b3n_dfm_ib::CB3VehicleDeform::UpdateFlyingBits() -> decltype(UpdateFlyingBits()) { return b3host::call_direct<decltype(UpdateFlyingBits()), 0x003E1F80u, &::b3gen_003E1F80>(b3host::ptr_arg(this)); }   // UpdateFlyingBits__16CB3VehicleDeformFv
inline auto b3n_dfm_ib::CB3VehicleDeform::UpdateAttachState() -> decltype(UpdateAttachState()) { return b3host::call_direct<decltype(UpdateAttachState()), 0x003E0FE0u, &::b3gen_003E0FE0>(b3host::ptr_arg(this)); }   // UpdateAttachState__16CB3VehicleDeformFv
inline auto b3n_dfm_ib::CB3VehicleDeform::CreateDeformedHull(b3n_dfm_ib::CB3ConvexHull* p0, GtMathPs2::CGtV3d* p1) -> decltype(CreateDeformedHull(p0, p1)) { if (const b3host::NativeOverride* n_ = b3native::hot::dfm::cdh_row()) { reinterpret_cast<b3n_dfm_cdh::CB3VehicleDeform*>(this)->CreateDeformedHull(reinterpret_cast<::CB3ConvexHull*>(p0), p1); b3native::hot::charge(n_->cost); return; } return b3host::call_direct<decltype(CreateDeformedHull(p0, p1)), 0x003D9C50u, &::b3gen_003D9C50>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // CreateDeformedHull__16CB3VehicleDeformFP13CB3ConvexHullPQ29GtMathPs26CGtV3d
inline auto b3n_dfm_ib::CB3VehicleDeform::SidewaysDeformation() -> decltype(SidewaysDeformation()) { return b3host::call_direct<decltype(SidewaysDeformation()), 0x003DE1F0u, &::b3gen_003DE1F0>(b3host::ptr_arg(this)); }   // SidewaysDeformation__16CB3VehicleDeformFv
inline auto b3n_dfm_ib::CB3VehicleDeform::GetClosestBitToPoint(GtMathPs2::CGtV3d const* p0) -> decltype(GetClosestBitToPoint(p0)) { return b3host::call_direct<decltype(GetClosestBitToPoint(p0)), 0x003E18E0u, &::b3gen_003E18E0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // GetClosestBitToPoint__16CB3VehicleDeformFPCQ29GtMathPs26CGtV3d
inline auto b3n_dfm_ib::CB3VehicleDeform::UpdateFlyingBitsBones(b3host::ps2f p0, b3host::ps2f p1) -> decltype(UpdateFlyingBitsBones(p0, p1)) { return b3host::call_direct<decltype(UpdateFlyingBitsBones(p0, p1)), 0x003E19C0u, &::b3gen_003E19C0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // UpdateFlyingBitsBones__16CB3VehicleDeformFff
inline auto b3n_dfm_ib::CB3VehicleDeform::RotateAndScaleCornerBonesToPointToRestOfCar(bool p0) -> decltype(RotateAndScaleCornerBonesToPointToRestOfCar(p0)) { if (const b3host::NativeOverride* n_ = b3native::hot::dfm::direct<0x003E0B10u, &::b3gen_003E0B10>()) { reinterpret_cast<b3n_dfm_rsc::CB3VehicleDeform*>(this)->RotateAndScaleCornerBonesToPointToRestOfCar(p0); b3native::hot::charge(n_->cost); return; } return b3host::call_direct<decltype(RotateAndScaleCornerBonesToPointToRestOfCar(p0)), 0x003E0B10u, &::b3gen_003E0B10>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // RotateAndScaleCornerBonesToPointToRestOfCar__16CB3VehicleDeformFb
inline auto b3n_dfm_ib::CB3ConvexHullVehicle::Initialise() -> decltype(Initialise()) { return b3host::call_direct<decltype(Initialise()), 0x002B96A0u, &::b3gen_002B96A0>(b3host::ptr_arg(this)); }   // Initialise__20CB3ConvexHullVehicleFv
inline auto b3n_dfm_ib::CB3ConvexHull::DeformHullVerts(GtMathPs2::CGtV3d* p0, GtMathPs2::CGtMatrix3x4* p1) const -> decltype(DeformHullVerts(p0, p1)) { if (const b3host::NativeOverride* n_ = b3native::hot::dfm::direct<0x002BA0F0u, &::b3gen_002BA0F0>()) { const bool v_ = reinterpret_cast<const b3n_dfm_dhv::CB3ConvexHull*>(this)->DeformHullVerts(p0, p1); b3native::hot::charge(n_->cost); return v_; } return b3host::call_direct<decltype(DeformHullVerts(p0, p1)), 0x002BA0F0u, &::b3gen_002BA0F0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // DeformHullVerts__13CB3ConvexHullCFPQ29GtMathPs26CGtV3dPQ29GtMathPs212CGtMatrix3x4
inline auto b3n_dfm_rsc::CB3VehicleDeform::GetWindscreenPos(bool p0, bool p1) -> decltype(GetWindscreenPos(p0, p1)) { return b3host::call_direct<decltype(GetWindscreenPos(p0, p1)), 0x003E6FD0u, &::b3gen_003E6FD0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // GetWindscreenPos__16CB3VehicleDeformFbb
inline auto b3n_dfm_ghp::CB3VehicleDeform::GetWindscreenPos(bool p0, bool p1) -> decltype(GetWindscreenPos(p0, p1)) { return b3host::call_direct<decltype(GetWindscreenPos(p0, p1)), 0x003E6FD0u, &::b3gen_003E6FD0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // GetWindscreenPos__16CB3VehicleDeformFbb

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/B3ConvexHullMaker.cpp (no namespace): CB3ConvexHullMaker::MakeConvexHull 0x3D8D60, statement for
// statement (`this` written `self`)
void b3gen_003D9360(b3host::gp<void> a0, b3host::gp<void> a1);
namespace b3n_dfm_mch {
struct UnkStruct_003D8D60_1 {
    unsigned char pad_0[0xC0];
};
void func_003D9360_g(CB3ConvexHullMaker *, UnkStruct_003D8D60_1 *);   // the generated declaration (decltype only)
void b3n_inl_003D9360(CB3ConvexHullMaker *self, UnkStruct_003D8D60_1 *pts);
static void MakeConvexHull(CB3ConvexHullMaker* self, CB3ConvexHull* p0, ps2f* p1, CB3ConvexHullVertex* p2)
{
    b3host::GuestLocal<UnkStruct_003D8D60_1> b3_esc_local; UnkStruct_003D8D60_1 &local = *b3_esc_local; /* decomp2host T31: escapes into guest memory */  // [G] the frame's one local (size: up to the frame top)
    self->field_0 = b3host::pcast<CB3ConvexHullVertex>(p2);
    self->field_4 = b3host::pcast<CB3ConvexHull>(p0);
    self->GetBasePoints(b3host::pcast<GtMathPs2::CGtV3d>(&local), p1);
    b3n_inl_003D9360(self, &local);
    self->MakeVerticesIntoHull(b3host::pcast<GtMathPs2::CGtV3d>(&local));
}
void b3n_inl_003D9360(CB3ConvexHullMaker *self, UnkStruct_003D8D60_1 *pts) {
    if (const b3host::NativeOverride* n = b3native::hot::dfm::direct<0x003D9360u, &::b3gen_003D9360>()) {
        b3n_dfm_d9360::func_003D9360(reinterpret_cast<b3n_dfm_d9360::UnkStruct_003D9360*>(self), reinterpret_cast<GtMathPs2::CGtV3d*>(pts));
        b3native::hot::charge(n->cost);
        return;
    }
    b3host::guest_fn_direct<decltype(func_003D9360_g), 0x003D9360u, &::b3gen_003D9360>::call(self, pts);
}
}  // namespace b3n_dfm_mch

// ---------------------------------------------------------------------------------------------------------------------
// the inlined guest_fn_direct sites (their declarations replaced the units' macros above)
void b3n_dfm_ib::b3n_inl_003DC1A0(CB3VehicleDeform *self) {
    if (const b3host::NativeOverride* n = b3native::hot::dfm::direct<0x003DC1A0u, &::b3gen_003DC1A0>()) {
        b3n_dfm_dc1a0::func_003DC1A0(reinterpret_cast<b3n_dfm_dc1a0::CB3VehicleDeform*>(self));
        b3native::hot::charge(n->cost);
        return;
    }
    b3host::guest_fn_direct<decltype(b3n_dfm_ib::func_003DC1A0), 0x003DC1A0u, &::b3gen_003DC1A0>::call(self);
}
void b3n_dfm_ib::b3n_inl_GetVirtualBones(CB3VehicleDeform *self, const void *pos, signed char *a, signed char *b, ps2f *t) {
    if (const b3host::NativeOverride* n = b3native::hot::dfm::direct<0x003E7110u, &::b3gen_003E7110>()) {
        // the wrapper's by-value CGtV3d read from the address (b3gen_003E7110: *a0.cast<CGtV3d>())
        reinterpret_cast<b3n_dfm_gvb::CB3VehicleDeform*>(self)->GetVirtualBones(*static_cast<const GtMathPs2::CGtV3d*>(pos), a, b, t);
        b3native::hot::charge(n->cost);
        return;
    }
    b3host::guest_fn_direct<decltype(b3n_dfm_ib::GetVirtualBones__16CB3VehicleDeformFQ29GtMathPs26CGtV3dPScPScPf), 0x003E7110u,
                            &::b3gen_003E7110>::call(self, pos, a, b, t);
}
void b3n_dfm_cdh::b3n_inl_GetHullPoints(CB3VehicleDeform *self, CGtV3d *p1, CGtV3d *p2, CGtV3d *p3, CGtV3d *p4, CGtV3d *p5, CGtV3d *p6,
                                        CGtV3d *p7, CGtV3d *p8, CGtV3d *p9, CGtV3d *p10, CGtV3d *p11, CGtV3d *p12, CGtV3d *p13,
                                        CGtV3d *p14, CGtV3d *p15, CGtV3d *p16, CB3ConvexHull *hull, CGtV3d *pts) {
    if (const b3host::NativeOverride* n = b3native::hot::dfm::direct<0x003D9E90u, &::b3gen_003D9E90>()) {
        reinterpret_cast<b3n_dfm_ghp::CB3VehicleDeform*>(self)->GetHullPoints(p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14,
                                                                             p15, p16, reinterpret_cast<b3n_dfm_ghp::CB3ConvexHull*>(hull), pts);
        b3native::hot::charge(n->cost);
        return;
    }
    b3host::guest_fn_direct<decltype(b3n_dfm_cdh::GetHullPoints__16CB3VehicleDeformFPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3dP13CB3ConvexHullPQ29GtMathPs26CGtV3d),
                            0x003D9E90u, &::b3gen_003D9E90>::call(self, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10, p11, p12, p13, p14, p15, p16,
                                                                  hull, pts);
}
void b3n_dfm_cdh::b3n_inl_MakeConvexHull(void *maker, CB3ConvexHull *hull, ps2f *f, void *v) {
    if (const b3host::NativeOverride* n = b3native::hot::dfm::direct<0x003D8D60u, &::b3gen_003D8D60>()) {
        b3n_dfm_mch::MakeConvexHull(static_cast<CB3ConvexHullMaker*>(maker), hull, f, static_cast<CB3ConvexHullVertex*>(v));
        b3native::hot::charge(n->cost);
        return;
    }
    b3host::guest_fn_direct<decltype(b3n_dfm_cdh::MakeConvexHull__18CB3ConvexHullMakerFP13CB3ConvexHullPfP19CB3ConvexHullVertex), 0x003D8D60u,
                            &::b3gen_003D8D60>::call(maker, hull, f, v);
}
void b3n_dfm_ghp::b3n_inl_FindPointNearestTo(CB3VehicleDeform *self, const CGtV3d *v, CB3ConvexHull *hull, CGtV3d *pts, int bone, CGtV3d *out) {
    if (b3native::hot::nearest_direct(b3host::guest_address(self), b3host::guest_address(v), b3host::guest_address(hull),
                                      b3host::guest_address(pts), bone, b3host::guest_address(out)))
        return;
    b3host::guest_fn_direct<decltype(b3n_dfm_ghp::FindPointNearestTo__16CB3VehicleDeformFfffP13CB3ConvexHullPQ29GtMathPs26CGtV3d18EMainBodyBoneIndexPQ29GtMathPs26CGtV3d),
                            0x003DA920u, &::b3gen_003DA920>::call(self, v, hull, pts, bone, out);
}

// the hooked functions' guest-ABI wrappers, as the generated units' b3gen_003DC730 / b3gen_003D9C50 (native_entry reads
// them)
static void b3n_dfm_ib_wrapper(b3host::gp<void> self) { self.cast<b3n_dfm_ib::CB3VehicleDeform>()->ImpactBody(); }
static void b3n_dfm_cdh_wrapper(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1) {
    self.cast<b3n_dfm_cdh::CB3VehicleDeform>()->CreateDeformedHull(a0.cast<CB3ConvexHull>(), a1.cast<GtMathPs2::CGtV3d>());
}

namespace b3native::hot {
namespace {

constexpr gaddr kImpactBody = 0x003DC730u;
constexpr gaddr kCreateDeformedHull = 0x003D9C50u;
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflowDeform2 = true;
#else
constexpr bool kDataflowDeform2 = false;
#endif

shadow::Counts g_ib{"DEFORM", "DEFORM", "dataflow/-/-/-/-", &deform_mode};
shadow::Counts g_cdh{"DEFORM CreateDeformedHull", "DEFORM", "dataflow/-/-/-/-", &deform_mode};
int g_ref = 0;   // >0: inside a check's generated run (a nested hooked call runs the generated function)
unsigned g_every = 1;

void deform_at_exit() {
    shadow::summary(g_ib, " (end)");
    shadow::summary(g_cdh, " (end)");
}

// the natives: the call's registers unpacked as the generated rows' native_entry does (IncomingScope included)
inline void ib_native(const CallArgs& a, CallResult& r) { b3host::native_entry<&b3n_dfm_ib_wrapper>(a, r); }
inline void cdh_native(const CallArgs& a, CallResult& r) { b3host::native_entry<&b3n_dfm_cdh_wrapper>(a, r); }

template <class Native>
void entry(shadow::Counts& c, const CallArgs& a, CallResult& r, HookEntry next, Native native) {
    ++c.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    if (kDataflowDeform2) {
        ++c.refused[1];
        next(a, r);
        return;
    }
    if (deform_mode() == 2 && c.calls % g_every == 0) [[unlikely]] {   // a sampled call: checked when it can be
        if (!detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_ref, 400000u, [&](CallResult& rn) { native(a, rn); }))
            return;
        ++c.skipped;
    }
    ++c.native;
    native(a, r);
}

// 0x3DC730 CB3VehicleDeform::ImpactBody(this) (void)
void ib_entry(const CallArgs& a, CallResult& r, HookEntry next) { entry(g_ib, a, r, next, &ib_native); }
// 0x3D9C50 CB3VehicleDeform::CreateDeformedHull(this, hull, pts) (void)
void cdh_entry(const CallArgs& a, CallResult& r, HookEntry next) { entry(g_cdh, a, r, next, &cdh_native); }

}  // namespace

// CreateDeformedHull from ImpactBody's native: its plain row (DEFORM's hook not on it), or this file's own hook on top
// with B3NATIVE_DEFORM 1 (then the native body runs directly; cdh_entry's counts as its =1 path)
const b3host::NativeOverride* dfm::cdh_row() {
    if (const b3host::NativeOverride* n = dfm::direct<kCreateDeformedHull, &::b3gen_003D9C50>()) return n;
    if (deform_mode() != 1) return nullptr;
    static HotDirect hd;
    const b3host::NativeOverride* n = hd.get(kCreateDeformedHull, &cdh_entry);
    if (n) {
        ++g_cdh.calls;
        ++g_cdh.native;
    }
    return n;
}

int deform_mode() {
    static const int m = shadow::env_mode("B3NATIVE_DEFORM");
    return m;
}
void deform_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_DEFORM_CHECK_EVERY", 1);
        std::printf("[b3native] DEFORM (B3NATIVE_DEFORM %d): ImpactBody 0x3DC730 and CreateDeformedHull 0x3D9C50 as host functions "
                    "(DeformHullVerts, func_003DC1A0, RotateAndScaleCornerBones, GetVirtualBones, CreateDeformedHull, GetHullPoints, "
                    "MakeConvexHull, func_003D9360 inline; FindPointNearestTo straight into NEAREST's native when NEAREST is 1)%s%s\n",
                    deform_mode(), kDataflowDeform2 ? " (B3_DATAFLOW build: every call refused)" : "",
                    deform_mode() == 2 ? "; the check: whole guest RAM, the generated function kept" : "");
        if (deform_mode() == 2) std::printf("[b3native] DEFORM check: every %u-th call\n", g_every);
        std::atexit(deform_at_exit);
        return true;
    }();
    (void)once;
}

void register_deform2(std::vector<Fn>& out) {
    out.push_back({kImpactBody, "ImpactBody", &ib_entry, false, 0.0f, 0.0f});
    out.push_back({kCreateDeformedHull, "CreateDeformedHull", &cdh_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
