// native_hot/respond.cpp -- native mode, CRASH-P WP-4: Crash Mode's pile-up pair loop (CB3PhysicsManager::Update :215,
// 49 calls a step in fn-time window 20, 9.8 ms with its callees) as one host function.
//   CollideAndRespondPair     0x1B7220 the hooked function (its row's cost stays with dispatch)
//   BodyBodyResponse          0x1B4BF0 inline (CollideAndRespondPair's four sites, VehicleTrafficResponse's one)
//   WorldSafeBodyTranslations 0x1B3B40  inline (BodyBodyResponse's)
//   VehicleTrafficResponse    0x1B5AA0 inline
//   CollideBodyHulls          0x2B9520 inline (BodyBodyResponse's)
//   CollideHulls              0x2B9400 inline (VehicleTrafficResponse's)
//   DoCollideHullToHull       0x2B8920 straight into B3NATIVE_HULL's native
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"

#include <cstdio>
#include <cstdlib>

namespace b3native::hot::rsp {
// the plain row call_direct would take inline at A (null: the generated call_direct runs, through dispatch)
template <b3host::gaddr A, auto Fn>
inline const b3host::NativeOverride* direct() {
#if defined(B3NM_CALLS) && B3NM_CALLS
    return b3host::direct_row<A, Fn>();
#else
    return nullptr;
#endif
}
}  // namespace b3native::hot::rsp

// the generated units' guest-ABI wrappers (defined in their own units)
int b3gen_00131E40(b3host::gp<void> a0);
void b3gen_00156EF0(b3host::gp<void> a0);
void b3gen_001ADC70(b3host::gp<void> self, b3host::gp<void> a0);
int b3gen_001B4530(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_001B4BF0(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_001B5730(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_001B5AA0(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_001B6380(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_001CBCE0(b3host::gp<void> a0);
bool b3gen_002F0440(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3, b3host::gp<void> a4, b3host::gp<void> a5, b3host::gp<void> a6, b3host::gp<void> a7);
void b3gen_003CCC60(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, float a3, float a4);
void b3gen_003CD380(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2);
void b3gen_003DB450(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3, b3host::ps2_ulong a4, int a5, int a6, int a7, b3host::gp<void> a8, b3host::gp<void> a9, float a10, bool a11);
void b3gen_001AF450(b3host::gp<void> self, b3host::gp<void> a0, int a1, b3host::gp<void> a2, b3host::gp<void> a3);
void b3gen_001B3B40(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2);
int b3gen_001BA950(b3host::gp<void> self, b3host::gp<void> a0);
int b3gen_001BAA30(b3host::gp<void> self);
int b3gen_002B9520(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, bool a3);
void b3gen_001AE500(b3host::gp<void> self, b3host::gp<void> a0, int a1);
void b3gen_001B41D0(b3host::gp<void> self, b3host::gp<void> a0, int a1, int a2, bool a3, bool a4, bool a5);
float b3gen_001BA4C0(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3, b3host::gp<void> a4, b3host::gp<void> a5, b3host::gp<void> a6, b3host::gp<void> a7);
void b3gen_001BEBD0(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1);
int b3gen_002B9400(b3host::gp<void> a0);
bool b3gen_002B8920(b3host::gp<void> a0);

#include "b3/GtMathPs2.h"
#include "b3host/split_array.h"
#include "b3/GtMath.h"
#include "b3/GtMathPs2Quat.h"
#include <cstddef>
#include <utility>

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/CollideAndRespondPair__17CB3PhysicsManagerFP16CB3CollidingPair.cpp (namespace
// b3gen_CollideAndRespondPair__17CB3PhysicsManagerFP16CB3CollidingPair): the generated statements, verbatim
namespace b3n_rsp_car {
using namespace GtMathPs2;

struct UnkStruct_001B7220_params {   // [G] CB3VehicleParams (field_CC4)
    unsigned char pad_0[0x300];
    unsigned char field_300[0x70];   // the CB3VehicleDeform (Impact's this)
    ps2f field_370;                 // damage [G]
    unsigned char pad_374[0x1023 - 0x374];
    unsigned char field_1023;
    b3host::gp<void> field_1024;
};
struct UnkStruct_001B7220_car { unsigned char pad_0[0x10C0]; unsigned char field_10C0[0x8A0]; b3host::ps2_ulong field_1960; };
class CB3VehiclePhysics {
public:
    unsigned char pad_0[0x70];
    CGtMatrix3x4 field_70;
    unsigned char pad_B0[0x160];
    unsigned char field_210;         // [G] detached / free body
    unsigned char pad_211[0xAAF];
    b3host::gp<void> field_CC0;                // CB3VehicleEssentialParams*
    b3host::gp<UnkStruct_001B7220_params> field_CC4;
    unsigned char pad_CC8[0x13B8 - 0xCC8];
    unsigned char field_13B8;
    unsigned char pad_13B9[0x13F4 - 0x13B9];
    b3host::gp<UnkStruct_001B7220_car> field_13F4;
    unsigned char pad_13F8[0x2420 - 0x13F8];
    int field_2420;                  // traffic category [G]
    b3host::gp<CB3VehiclePhysics> field_2424;  // linked trailer [G]
    unsigned char pad_2428[2];
    unsigned char field_242A;        // id table index
    unsigned char pad_242B;
    unsigned char field_242C;
};
class CB3ActiveBody {
public:
    signed char field_0;             // body type
    unsigned char pad_1[3];
    b3host::gp<CGtMatrix3x4> field_4;
    b3host::gp<void> field_8;                  // box [G]
    b3host::gp<CB3VehiclePhysics> field_C;
};
class CB3CollidingPair {
public:
    CGtV3d field_0;          // contact point
    CGtV3d field_10;         // contact normal
    ps2f field_20;          // impulse
    b3host::gp<CB3ActiveBody> field_24;
    b3host::gp<CB3ActiveBody> field_28;
    unsigned char field_2C;  // colliding
    unsigned char field_2D;
    unsigned char pad_2E[2];
};
class CB3Score { public: void HandlePropHit(); };
class UnkStruct_001B7220_logic {   // [G] the race logic (D_0051BA88->field_1B4); slot +0xB0 unnamed
public:
    b3host::gaddr b3_vptr; /* decomp2host T13: MWCC vptr */ void vfunc_8();  void vfunc_C();  void vfunc_10(); void vfunc_14();
    void vfunc_18(); void vfunc_1C(); void vfunc_20(); void vfunc_24();
    void vfunc_28(); void vfunc_2C(); void vfunc_30(); void vfunc_34();
    void vfunc_38(); void vfunc_3C(); void vfunc_40(); void vfunc_44();
    void vfunc_48(); void vfunc_4C(); void vfunc_50(); void vfunc_54();
    void vfunc_58(); void vfunc_5C(); void vfunc_60(); void vfunc_64();
    void vfunc_68(); void vfunc_6C(); void vfunc_70(); void vfunc_74();
    void vfunc_78(); void vfunc_7C(); void vfunc_80(); void vfunc_84();
    void vfunc_88(); void vfunc_8C(); void vfunc_90(); void vfunc_94();
    void vfunc_98(); void vfunc_9C(); void vfunc_A0(); void vfunc_A4();
    void vfunc_A8(); void vfunc_AC();
    bool vfunc_B0();
};
struct UnkStruct_D_0051BA88 {
    struct b3anon_1373 { unsigned char pad_0[0x1B4]; b3host::gp<UnkStruct_001B7220_logic> field_1B4; }; b3host::gp<b3anon_1373> field_0;
    unsigned char pad_4[0xC];
};
class CB3PhysicsManager {
public:
    void CollideAndRespondPair(CB3CollidingPair * p0);
    void VehicleTrafficResponse(CB3CollidingPair *);
    void BodyTrafficResponse(CB3CollidingPair *);
    void RaceCarRaceCarResponse(CB3CollidingPair *);
    void BodyBodyResponse(CB3CollidingPair *);
    bool DynamisePropBody(CB3ActiveBody *);
};
struct UnkStruct_D_004EE040 { unsigned char pad_0[0x10]; };
#define D_004EE040 (b3host::guest_global<UnkStruct_D_004EE040>(0x004EE040u))   // decomp2host T4: guest global
#define D_0051BA88 (b3host::guest_global<UnkStruct_D_0051BA88>(0x0051BA88u))   // decomp2host T4: guest global
#define D_0055B7D0 (&b3host::guest_global<b3host::ps2_ulong>(0x0055B7D0u))   // decomp2host T4: guest array
#define D_0055E948 (&b3host::guest_global<unsigned char>(0x0055E948u))   // decomp2host T4: guest array
#define D_0064CE40 (&b3host::guest_global<unsigned char>(0x0064CE40u))   // decomp2host T4: guest array
bool func_00131E40(void *);
#define func_00131E40 (b3host::guest_fn_direct<decltype(func_00131E40), 0x00131E40u, &::b3gen_00131E40>::call)   // decomp2host: guest call
   // [G] bool: retail andi 0xFF
bool func_002F0440(void *, const CGtMatrix3x4 *, void *, const CGtMatrix3x4 *, const CGtMatrix3x4 *, void *, void *, void *);
#define func_002F0440 (b3host::guest_fn_direct<decltype(func_002F0440), 0x002F0440u, &::b3gen_002F0440>::call)   // decomp2host: guest call

void func_001CBCE0(CB3VehiclePhysics *);
#define func_001CBCE0 (b3host::guest_fn_direct<decltype(func_001CBCE0), 0x001CBCE0u, &::b3gen_001CBCE0>::call)   // decomp2host: guest call

void func_003CD380(void *, CB3VehiclePhysics *, CB3VehiclePhysics *);
#define func_003CD380 (b3host::guest_fn_direct<decltype(func_003CD380), 0x003CD380u, &::b3gen_003CD380>::call)   // decomp2host: guest call

void func_003CCC60(void *, CB3VehiclePhysics *, CB3VehiclePhysics *, ps2f, ps2f);
#define func_003CCC60 (b3host::guest_fn_direct<decltype(func_003CCC60), 0x003CCC60u, &::b3gen_003CCC60>::call)   // decomp2host: guest call

void HandleCrashingVehicleVehicleCollision__22CB3CrashActionDirectorFP16CB3CollidingPair(void *, CB3CollidingPair *);
#define HandleCrashingVehicleVehicleCollision__22CB3CrashActionDirectorFP16CB3CollidingPair (b3host::guest_fn_direct<decltype(HandleCrashingVehicleVehicleCollision__22CB3CrashActionDirectorFP16CB3CollidingPair), 0x001ADC70u, &::b3gen_001ADC70>::call)   // decomp2host: guest call

void Impact__16CB3VehicleDeformFP17CB3VehiclePhysicsP25CB3VehicleEssentialParamsP16CB3VehicleParams25ETrafficVehicleCategories17EB3ActiveBodyType13EB3ImpactTypeQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3df(
    void *, void *, void *, void *, b3host::ps2_ulong, int, int, int, const CGtV3d &, const CGtV3d &, int, ps2f);
#define Impact__16CB3VehicleDeformFP17CB3VehiclePhysicsP25CB3VehicleEssentialParamsP16CB3VehicleParams25ETrafficVehicleCategories17EB3ActiveBodyType13EB3ImpactTypeQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3df (b3host::guest_fn_direct<decltype(Impact__16CB3VehicleDeformFP17CB3VehiclePhysicsP25CB3VehicleEssentialParamsP16CB3VehicleParams25ETrafficVehicleCategories17EB3ActiveBodyType13EB3ImpactTypeQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3df), 0x003DB450u, &::b3gen_003DB450>::call)   // decomp2host: guest call


// [G] body type 4, 6 or 7 (sltiu 4 + 0xD mask)
static inline bool func_001B7220_inl1(int t) { return t == 4 || t == 6 || t == 7; }
// [G] a vehicle body: type 0..2 or 4/6/7
static inline bool func_001B7220_inl2(CB3ActiveBody * b)
{
    bool r = true;
    if (!(b3host::icast<unsigned int>(b->field_0) < 3)) {
        if (!func_001B7220_inl1(b->field_0)) r = false;
    }
    return r;
}
// [G] a car or traffic body: type 0..2 or 4
static inline bool func_001B7220_inl3(CB3ActiveBody * b)
{
    bool r = true;
    if (!(b3host::icast<unsigned int>(b->field_0) < 3) && b->field_0 != 4) r = false;
    return r;
}
static inline void func_001B7220_inl4(CB3CollidingPair * p)
{
    CB3ActiveBody * t = p->field_24;
    p->field_24 = p->field_28;
    p->field_28 = t;
}
// [G] traffic crash bookkeeping for one vehicle of the pair (the other race car or none), and its trailer
static inline void func_001B7220_inl6(CB3VehiclePhysics * v, CB3VehiclePhysics * other, bool lbReport)
{
    if (lbReport) func_003CD380(D_0064CE40, v, other);
    v->field_13B8 = 0;
    if (v->field_242C && !v->field_CC4->field_1023 && v->field_CC4->field_1024) func_001CBCE0(v);
    CB3VehiclePhysics * t = v->field_2424;
    if (t != 0) {
        t->field_13B8 = 0;
        if (t->field_242C && !t->field_CC4->field_1023 && t->field_CC4->field_1024) func_001CBCE0(t);
    }
}
static inline void func_001B7220_inl5(CB3VehiclePhysics * v, CB3ActiveBody * other, bool lbReport)
{
    if (b3host::icast<unsigned int>(other->field_0) < 3) func_001B7220_inl6(v, other->field_C, lbReport);
    else func_001B7220_inl6(v, 0, lbReport);
}

// 0x001B7220
void CB3PhysicsManager::CollideAndRespondPair(CB3CollidingPair * p0)
{
    p0->field_2C = 0;
    p0->field_0.Zero();
    p0->field_10.Zero();
    p0->field_20 = 0.0f;
    p0->field_2D = 0;
    CB3ActiveBody * a = p0->field_24;
    CB3ActiveBody * b = p0->field_28;
    int ta = a->field_0;
    int tb = b->field_0;
    if (ta == 8) return;
    if (tb == 8) return;

    if ((func_001B7220_inl2(a) && tb == 3) || (func_001B7220_inl2(b) && ta == 3)) {
        if (ta == 3) func_001B7220_inl4(p0);
        if (func_001B7220_inl3(p0->field_24)) VehicleTrafficResponse(p0);
        else BodyTrafficResponse(p0);
    } else if (b3host::icast<unsigned int>(a->field_0) < 3 && b3host::icast<unsigned int>(b->field_0) < 3) {
        if (a->field_C->field_210 == 0 && b->field_C->field_210 == 0) {
            RaceCarRaceCarResponse(p0);
        } else {
            if (b->field_C->field_210 == 0) func_001B7220_inl4(p0);
            BodyBodyResponse(p0);
        }
    } else if ((func_001B7220_inl2(a) && tb == 5) || (func_001B7220_inl2(b) && ta == 5)) {
        if (ta == 5) func_001B7220_inl4(p0);
        CB3VehiclePhysics * v = p0->field_24->field_C;
        if (func_002F0440(p0->field_28->field_8, p0->field_28->field_4, p0->field_24->field_8, p0->field_24->field_4, &v->field_70, 0, 0, 0)) {
            if (b3host::icast<unsigned int>(p0->field_24->field_0) < 3) (b3host::pcast<CB3Score>(v->field_13F4->field_10C0))->HandlePropHit();
            if (DynamisePropBody(p0->field_28) && p0->field_24->field_0 < 8) BodyBodyResponse(p0);
        }
    } else if (func_001B7220_inl2(a) && func_001B7220_inl2(b)) {
        if (b3host::icast<unsigned int>(b->field_0) < 3) func_001B7220_inl4(p0);
        BodyBodyResponse(p0);
    }

    if (p0->field_2C && func_001B7220_inl3(p0->field_24) && func_001B7220_inl3(p0->field_28)
        && p0->field_24->field_C->field_210 && p0->field_28->field_C->field_210) {
        bool lbReport = func_00131E40(&D_004EE040);
        bool lbDamage;
        if (lbReport) lbDamage = D_0051BA88.field_0->field_1B4->vfunc_B0();
        else lbDamage = false;
        b3host::GuestLocal<CGtV3d> b3_esc_lDir(b3host::copy_init, p0->field_24->field_4->mPos - p0->field_28->field_4->mPos); CGtV3d &lDir = *b3_esc_lDir; /* decomp2host T31: escapes into guest memory */
        lDir.Normalise();
        ps2f lrBefore;
        ps2f lrDamageA;
        ps2f lrDamageB;

        CB3VehiclePhysics * va = p0->field_24->field_C;
        void * ess = va->field_CC0;
        UnkStruct_001B7220_params * prm = va->field_CC4;
        b3host::ps2_ulong id;
        int cat;
        if (p0->field_24->field_0 == 4) {
            id = D_0055B7D0[va->field_242A];
            cat = va->field_2420;
            func_001B7220_inl5(va, p0->field_28, lbReport);
        } else {
            cat = 1;
            id = va->field_13F4->field_1960;
        }
        if (lbDamage) lrBefore = prm->field_370;
        Impact__16CB3VehicleDeformFP17CB3VehiclePhysicsP25CB3VehicleEssentialParamsP16CB3VehicleParams25ETrafficVehicleCategories17EB3ActiveBodyType13EB3ImpactTypeQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3df(
            prm->field_300, va, ess, prm, id, cat, p0->field_24->field_0, 0, p0->field_0, lDir, 0, p0->field_20);
        if (lbDamage) {
            lrDamageA = prm->field_370 - lrBefore;
            if (lrDamageA < 0.0f) lrDamageA = 0.0f;
        }

        CB3VehiclePhysics * vb = p0->field_28->field_C;
        ess = vb->field_CC0;
        prm = vb->field_CC4;
        if (p0->field_28->field_0 == 4) {
            id = D_0055B7D0[vb->field_242A];
            cat = vb->field_2420;
            func_001B7220_inl5(vb, p0->field_24, lbReport);
        } else {
            cat = 1;
            id = vb->field_13F4->field_1960;
        }
        if (lbDamage) lrBefore = prm->field_370;
        b3host::GuestLocal<CGtV3d> b3_esc_lRev(b3host::copy_init, -lDir); CGtV3d &lRev = *b3_esc_lRev; /* decomp2host T31: escapes into guest memory */
        Impact__16CB3VehicleDeformFP17CB3VehiclePhysicsP25CB3VehicleEssentialParamsP16CB3VehicleParams25ETrafficVehicleCategories17EB3ActiveBodyType13EB3ImpactTypeQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3df(
            prm->field_300, vb, ess, prm, id, cat, p0->field_28->field_0, 0, p0->field_0, lRev, 0, p0->field_20);
        if (lbDamage) {
            lrDamageB = prm->field_370 - lrBefore;
            if (lrDamageB < 0.0f) lrDamageB = 0.0f;
            func_003CCC60(D_0064CE40, va, vb, lrDamageA, lrDamageB);
        }
        HandleCrashingVehicleVehicleCollision__22CB3CrashActionDirectorFP16CB3CollidingPair(D_0055E948, p0);
    }
}

}  // namespace b3n_rsp_car
#undef D_004EE040
#undef D_0051BA88
#undef D_0055B7D0
#undef D_0055E948
#undef D_0064CE40
#undef func_00131E40
#undef func_002F0440
#undef func_001CBCE0
#undef func_003CD380
#undef func_003CCC60
#undef HandleCrashingVehicleVehicleCollision__22CB3CrashActionDirectorFP16CB3CollidingPair
#undef Impact__16CB3VehicleDeformFP17CB3VehiclePhysicsP25CB3VehicleEssentialParamsP16CB3VehicleParams25ETrafficVehicleCategories17EB3ActiveBodyType13EB3ImpactTypeQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3df

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/BodyBodyResponse__17CB3PhysicsManagerFP16CB3CollidingPair.cpp (namespace
// b3gen_BodyBodyResponse__17CB3PhysicsManagerFP16CB3CollidingPair): the generated statements, verbatim
namespace b3n_rsp_bbr {
using namespace GtMathPs2;

static inline ps2f fabsf(ps2f p0) { return b3host::call_guest<ps2f>(0x0011DF70u, p0); }   /* decomp2host T16b: retail libm */

// [G] the 32-byte box at body+0x1D0 (min/max, as func_002F0640's CGtAxisAlignedBox)
struct UnkStruct_001B4BF0_box { CGtV3d field_0; CGtV3d field_10; };
// [G] per-body block of the hull-collide parameters (0xF0 bytes) -- as BodyTrafficResponse's archive
struct UnkStruct_001B5730_hb {
    b3host::gp<void> field_0;
    unsigned char pad_4[0x2C];
    CGtMatrix3x4 field_30;
    CGtMatrix3x4 field_70;
    unsigned char pad_B0[0x40];
};
struct CB3HullCollideParams {
    UnkStruct_001B5730_hb field_0;
    UnkStruct_001B5730_hb field_F0;
    int field_1E0;
    int field_1E4;          // set when the separation in field_0/field_F0 .field_30.mPos is valid
    unsigned char pad_1E8[8];
    CGtV3d field_1F0;       // contact normal
    CGtV3d field_200;       // contact point
};
// [G] race-car object at body+0x13F4 (fields used by the slam-invulnerability test)
struct UnkStruct_001B4BF0_car {
    unsigned char pad_0[0x10CC];
    ps2f field_10CC;       // time [G]
    unsigned char pad_10D0[0x1598 - 0x10D0];
    ps2f field_1598[4];    // per-opponent time [G], indexed by the other car's field_19AC
    unsigned char pad_15A8[0x15C6 - 0x15A8];
    unsigned char field_15C6;
    unsigned char pad_15C7[5];
    b3host::gp<UnkStruct_001B4BF0_car> field_15CC;
};
struct UnkStruct_001B4BF0_body {
    b3host::gp<void> field_0;         // vtable (type-6 bodies: vfunc_10 at +0x10)
    unsigned char pad_4[0x3C];
    CGtV3d field_40[3];     // inverse inertia rows [G]
    CGtMatrix3x4 field_70;
    CGtV3d field_B0;        // velocity [G]
    unsigned char pad_C0[0x10];
    CGtV3d field_D0;        // angular velocity [G]
    unsigned char pad_E0[0x30];
    CGtV3d field_110;       // impulse accumulator [G]
    CGtV3d field_120;       // angular impulse accumulator [G]
    CGtV3d field_130;       // position correction [G]
    unsigned char pad_140[0x174 - 0x140];
    unsigned char field_174;
    unsigned char pad_175[0x1D0 - 0x175];
    UnkStruct_001B4BF0_box field_1D0;
    ps2f field_1F0;        // mass [G]
    unsigned char pad_1F4[0x10];
    b3host::gp<CGtMatrix3x4> field_204;
    unsigned char pad_208[4];
    unsigned char field_20C;
    unsigned char pad_20D[3];
    unsigned char field_210;
    unsigned char field_211;
    unsigned char pad_212[6];
    signed char field_218;
    unsigned char pad_219[0x1353 - 0x219];
    unsigned char field_1353;
    unsigned char pad_1354[0x13F4 - 0x1354];
    b3host::gp<UnkStruct_001B4BF0_car> field_13F4;
    unsigned char pad_13F8[0x2424 - 0x13F8];
    b3host::gp<UnkStruct_001B4BF0_body> field_2424;   // linked body (type 4) [G]
};
class CB3ActiveBody {
public:
    signed char field_0;
    unsigned char pad_1[0xB];
    b3host::gp<UnkStruct_001B4BF0_body> field_C;
    int GetInteractionTypeAgainst(CB3ActiveBody * p0) const;
    int GetNetworkCollBodyType() const;
};
class CB3CollidingPair {
public:
    CGtV3d field_0;
    CGtV3d field_10;
    ps2f field_20;
    b3host::gp<CB3ActiveBody> field_24;
    b3host::gp<CB3ActiveBody> field_28;
    unsigned char field_2C;
};
// [G] 16 bytes at sp+0x3C0: two bytes cleared, +8 cleared, +0xC = the other car
class CB3CrashStartInfo {
public:
    unsigned char field_0;
    unsigned char field_1;
    unsigned char pad_2[6];
    int field_8;
    b3host::gp<UnkStruct_001B4BF0_car> field_C;
};
class CB3PhysicsManager {
public:
    void BodyBodyResponse(CB3CollidingPair * p0);
    void WorldSafeBodyTranslations(CB3CollidingPair * p0, CGtV3d * p1, CGtV3d * p2);
};
#define D_004EB903 (b3host::guest_global<unsigned char>(0x004EB903u))   // decomp2host T4: guest global
#define kaabCanFatal (&b3host::guest_global<unsigned char[7]>(0x004B7B80u))   // decomp2host T4: guest array
#define krRacecarRacecarRestitution (b3host::guest_global<ps2f>(0x004E2708u))   // decomp2host T4: guest global
#define krSlamRaceCarInvulTime (b3host::guest_global<ps2f>(0x004E1664u))   // decomp2host T4: guest global
#define D_004E1640 (b3host::guest_global<ps2f>(0x004E1640u))   // decomp2host T4: guest global
#define D_004E1644 (b3host::guest_global<ps2f>(0x004E1644u))   // decomp2host T4: guest global
#define D_0055E948 (&b3host::guest_global<unsigned char>(0x0055E948u))   // decomp2host T4: guest array
bool func_002F0440(void * p0, const CGtMatrix3x4 * a, void * p2, const CGtMatrix3x4 * m, const CGtMatrix3x4 * b,
    void * p5, CGtV3d * o1, CGtV3d * o2);
#define func_002F0440 (b3host::guest_fn_direct<decltype(func_002F0440), 0x002F0440u, &::b3gen_002F0440>::call)   // decomp2host: guest call

unsigned char CollideBodyHulls__20CB3ConvexHullCollideFP20CB3HullCollideParamsP16CB3CollidingBodyP16CB3CollidingBodyb(
    CB3HullCollideParams *, UnkStruct_001B4BF0_body *, UnkStruct_001B4BF0_body *, bool);
unsigned char b3n_inl_CollideBodyHulls(CB3HullCollideParams *, UnkStruct_001B4BF0_body *, UnkStruct_001B4BF0_body *, bool);   // inline (respond.cpp)
#define CollideBodyHulls__20CB3ConvexHullCollideFP20CB3HullCollideParamsP16CB3CollidingBodyP16CB3CollidingBodyb b3n_inl_CollideBodyHulls   // (b3host::guest_fn_direct<decltype(CollideBodyHulls__20CB3ConvexHullCollideFP20CB3HullCollideParamsP16CB3CollidingBodyP16CB3CollidingBodyb), 0x002B9520u, &::b3gen_002B9520>::call) // decomp2host: guest call

void StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo(
    void *, UnkStruct_001B4BF0_body *, int, CB3CollidingPair *, CB3CrashStartInfo *);
#define StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo (b3host::guest_fn_direct<decltype(StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo), 0x001AF450u, &::b3gen_001AF450>::call)   // decomp2host: guest call


// [G] local stand-ins (header gaps): in-place Normalise (retail `vmulq.xyz $vf4,$vf4,$Q`)
static inline void func_001B4BF0_inl1(CGtV3d &v)
{
    XAxisType l = v.GetSquaredLength();
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::gpr_in(l.lVector); /* qmtc2 %0, $vf1 */ _eS.vf[1] = _o0; } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(v.mData); /* .set noreorder */ /* vrsqrt $Q, $vf0w, $vf1x */ _eS.q = b3asm::vrsqrt(b3asm::vf0().w[3], _eS.vf[1].w[0]); /* vwaitq */ /* vmulq.xyz %0, %0, $Q */ _o0 = b3asm::vmul<7>(_o0, _o0, b3asm::splat(_eS.q)); /* .set reorder */ b3asm::vf_out(v.mData, _o0); } while (0);
}
// [G] apply an impulse at a world point (as BodyTrafficResponse's func_001B5730_inl2)
static inline void func_001B4BF0_inl3(UnkStruct_001B4BF0_body *o, CGtV3d p, CGtV3d i)
{
    o->field_110 += i;
    o->field_120 += CrossProduct(p - o->field_204->mPos, i);
}
// [G] effective-mass term of one body: (I^-1 (r x n)) x r
static inline CGtV3d func_001B4BF0_inl4(const UnkStruct_001B4BF0_body *o, CGtV3d p, const CGtV3d &n)
{
    CGtV3d r = p - o->field_204->mPos;
    return CrossProduct(TransformVector(*b3host::pcast<const CGtMatrix3x3>(o->field_40), CrossProduct(r, n)), r);
}

// 0x001B4BF0
void CB3PhysicsManager::BodyBodyResponse(CB3CollidingPair * p0)
{
    b3host::GuestLocal<CB3HullCollideParams> b3_esc_prm; CB3HullCollideParams &prm = *b3_esc_prm; /* decomp2host T31: escapes into guest memory */
    UnkStruct_001B4BF0_body * b = p0->field_28->field_C;
    UnkStruct_001B4BF0_body * a = p0->field_24->field_C;
    int ta = p0->field_24->GetInteractionTypeAgainst(p0->field_28);
    int tb = p0->field_28->GetInteractionTypeAgainst(p0->field_24);
    p0->field_2C = 0;
    if (ta == 2 && tb == 2)
        return;
    if (p0->field_24->field_0 == 4 && p0->field_28->field_0 == 4 && a->field_2424 == b)
        return;
    if (D_004EB903 != 0 && a->field_20C == 1 && b->field_20C == 1) {
        b3host::GuestLocal<UnkStruct_001B4BF0_box> b3_esc_boxA(b3host::copy_init, a->field_1D0); UnkStruct_001B4BF0_box &boxA = *b3_esc_boxA; /* decomp2host T31: escapes into guest memory */
        b3host::GuestLocal<UnkStruct_001B4BF0_box> b3_esc_boxB(b3host::copy_init, b->field_1D0); UnkStruct_001B4BF0_box &boxB = *b3_esc_boxB; /* decomp2host T31: escapes into guest memory */
        b3host::ArenaLocal<ps2f> b3_esc_depth; ps2f &depth = *b3_esc_depth; /* decomp2host --mode native (N5): an arena local (its address reaches guest code) */
        b3host::GuestLocal<CGtV3d> b3_esc_point; CGtV3d &point = *b3_esc_point; /* decomp2host T31: escapes into guest memory */
        b3host::GuestLocal<CGtV3d> b3_esc_normal; CGtV3d &normal = *b3_esc_normal; /* decomp2host T31: escapes into guest memory */
        p0->field_2C = func_002F0440(&boxA, a->field_204, &boxB, b->field_204, &b->field_70, &depth, &point, &normal);
        if (p0->field_2C) {
            prm.field_1E4 = 1;
            prm.field_0.field_30.mPos = a->field_204->mPos + normal * depth * 0.5f;
            prm.field_F0.field_30.mPos = b->field_204->mPos - normal * depth * 0.5f;
            prm.field_1F0 = -normal;
            prm.field_200 = point;
        }
    } else {
        p0->field_2C = CollideBodyHulls__20CB3ConvexHullCollideFP20CB3HullCollideParamsP16CB3CollidingBodyP16CB3CollidingBodyb(&prm, a, b, true);
    }
    if (p0->field_2C == 0)
        return;
    if (b3host::icast<unsigned int>(p0->field_24->field_0) < 3 && p0->field_24->field_C->field_210 == 0)
        ta = 2;
    a->field_211 = 1;
    b->field_211 = 1;
    if (prm.field_1E4 != 0) {
        b3host::GuestLocal<CGtV3d> b3_esc_da(b3host::copy_init, prm.field_0.field_30.mPos - a->field_204->mPos); CGtV3d &da = *b3_esc_da; /* decomp2host T31: escapes into guest memory */
        b3host::GuestLocal<CGtV3d> b3_esc_db(b3host::copy_init, prm.field_F0.field_30.mPos - b->field_204->mPos); CGtV3d &db = *b3_esc_db; /* decomp2host T31: escapes into guest memory */
        if (ta == 2) {
            b->field_130 += db - da;
        } else if (tb == 2) {
            a->field_130 += da - db;
        } else {
            WorldSafeBodyTranslations(p0, &da, &db);
            if (p0->field_24->field_0 == 4 && a->field_2424 != 0) {
                ps2f m = a->field_1F0 + a->field_2424->field_1F0;
                ps2f f = b3host::ee_div(m, (m + b->field_1F0));
                da -= db;
                a->field_130 += da * (1.0f - f);
                a->field_2424->field_130 += da * (1.0f - f);
                b->field_130 += da * -f;
            } else if (p0->field_28->field_0 == 4 && b->field_2424 != 0) {
                ps2f f = b3host::ee_div(a->field_1F0, (a->field_1F0 + (b->field_1F0 + b->field_2424->field_1F0)));
                da -= db;
                a->field_130 += da * (1.0f - f);
                b->field_130 += da * -f;
                b->field_2424->field_130 += da * -f;
            } else {
                ps2f f = b3host::ee_div(a->field_1F0, (a->field_1F0 + b->field_1F0));
                da -= db;
                a->field_130 += da * (1.0f - f);
                b->field_130 += da * -f;
            }
        }
    }
    CGtV3d point = prm.field_200;
    CGtV3d normal = prm.field_1F0;
    CGtV3d rel = (CrossProduct(b->field_D0, point - b->field_204->mPos) + b->field_B0)
               - (CrossProduct(a->field_D0, point - a->field_204->mPos) + a->field_B0);
    if (rel.GetSquaredLength() >= 2.3283064e-10f) {
        CGtV3d dir = rel;
        func_001B4BF0_inl1(dir);
        normal += dir * -0.9f;
        func_001B4BF0_inl1(normal);
    }
    ps2f num = DotProduct(normal, rel) * -(1.0f + krRacecarRacecarRestitution);
    CGtV3d ka = func_001B4BF0_inl4(a, point, normal);
    CGtV3d kb = func_001B4BF0_inl4(b, point, normal);
    ps2f j = b3host::ee_div(num, (DotProduct(ka + kb, normal) + (b3host::ee_div(1.0f, a->field_1F0) + b3host::ee_div(1.0f, b->field_1F0))));
    CGtV3d imp = normal * -fabsf(j);
    p0->field_0 = point;
    p0->field_10 = normal;
    if (j > 0.0f) {
        if (ta == 2) {
            func_001B4BF0_inl3(b, point, imp * -1.0f);
        } else if (tb == 2) {
            func_001B4BF0_inl3(a, point, imp);
        } else {
            func_001B4BF0_inl3(a, point, imp);
            func_001B4BF0_inl3(b, point, -imp);
        }
        p0->field_20 = j;
    } else {
        p0->field_20 = 0.0f;
    }
    ps2f limit = D_004E1640;
    if (b3host::icast<unsigned int>(p0->field_24->field_0) < 3 && p0->field_24->field_C->field_210 == 0 && p0->field_24->field_0 != 2
        && b3host::icast<unsigned int>(p0->field_28->field_0) < 3 && p0->field_28->field_C->field_210 != 0 && p0->field_28->field_0 == 2)
        limit = D_004E1644;
    if (b3host::icast<unsigned int>(p0->field_24->field_0) < 3 && p0->field_24->field_C->field_210 == 0 && p0->field_20 > limit) {
        if (kaabCanFatal[p0->field_24->GetNetworkCollBodyType()][p0->field_28->GetNetworkCollBodyType()]) {
            CB3CrashStartInfo info;
            info.field_1 = 0;
            info.field_0 = 0;
            bool start = true;
            info.field_8 = 0;
            info.field_C = 0;
            CB3CrashStartInfo * pinfo = 0;
            if (b3host::icast<unsigned int>(p0->field_28->field_0) < 3) {
                UnkStruct_001B4BF0_car * ca = a->field_13F4;
                UnkStruct_001B4BF0_car * cb = b->field_13F4;
                ps2f dt = 1000.0f;
                pinfo = &info;
                info.field_C = cb;
                if (p0->field_24->field_0 == 2 || p0->field_28->field_0 != 2) {
                    if (cb->field_15C6 != 0 && cb->field_15CC == ca) {
                        dt = ca->field_10CC - *b3host::pcast<ps2f>((b3host::pcast<char>(cb) + 0x13FC));
                    } else {
                        ps2f t = *b3host::pcast<ps2f>(b3host::split::flat(b3host::guest_address(ca) + 0x1598u, 4, 6, std::size_t(*(b3host::pcast<signed char>(cb) + 0x19AC))));   /* split_arrays: sc.4D8 */
                        if (t > 0.0f)
                            dt = ca->field_10CC - t;
                    }
                    if (dt < krSlamRaceCarInvulTime)
                        start = false;
                }
            }
            if (p0->field_28->field_0 == 3 && (p0->field_28->field_C->field_174 & 8))
                start = false;
            if (p0->field_28->field_0 == 4 && (p0->field_24->field_C->field_1353 & 0x10) == 0x10)
                start = false;
            if (start == true)
                StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo(
                    D_0055E948, p0->field_24->field_C, p0->field_28->field_C->field_218, p0, pinfo);
        }
    }
    if (p0->field_24->field_0 == 6) {
        UnkStruct_001B4BF0_body * o = p0->field_24->field_C;
        if (o->field_210 == 0 && p0->field_28->field_C->field_210 != 0)
            (b3host::gfn<void(void *, int, int)>::from_raw(b3host::icast<unsigned int>((b3host::pcast<b3host::gp<void>>(o->field_0))[4])))(o, p0->field_28->field_C->field_218, 0);
    }
    if (p0->field_28->field_0 == 6) {
        UnkStruct_001B4BF0_body * o = p0->field_28->field_C;
        if (o->field_210 == 0 && p0->field_24->field_C->field_210 != 0)
            (b3host::gfn<void(void *, int, int)>::from_raw(b3host::icast<unsigned int>((b3host::pcast<b3host::gp<void>>(o->field_0))[4])))(o, p0->field_24->field_C->field_218, 0);
    }
}

}  // namespace b3n_rsp_bbr
#undef D_004EB903
#undef kaabCanFatal
#undef krRacecarRacecarRestitution
#undef krSlamRaceCarInvulTime
#undef D_004E1640
#undef D_004E1644
#undef D_0055E948
#undef func_002F0440
#undef CollideBodyHulls__20CB3ConvexHullCollideFP20CB3HullCollideParamsP16CB3CollidingBodyP16CB3CollidingBodyb
#undef StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/WorldSafeBodyTranslations__17CB3PhysicsManagerFP16CB3CollidingPairPQ29_7de97877.cpp (namespace
// b3gen_WorldSafeBodyTranslations__17CB3PhysicsManagerFP16CB3CollidingPairPQ29_7de97877)
namespace b3n_rsp_wsbt {
// [G] N182: scoped optimiser pragma found by the pragma sweep (psweep_all.py)
// decomp2host T6: #pragma push
// decomp2host T6: #pragma inline_depth(5)
using namespace GtMathPs2;

struct UnkStruct_001B3B40_3 {
    unsigned char pad_0[0xC0];
    CGtV3d field_C0;
    unsigned char pad_D0[0xA0];
    CGtV3d field_170;
    unsigned char pad_180[0x92];
    unsigned char field_212;
};
struct UnkStruct_001B3B40_1 {
    unsigned char pad_0[0xC];
    b3host::gp<UnkStruct_001B3B40_3> field_C;
};
class CB3CollidingPair {
public:
    unsigned char pad_0[0x24];
    b3host::gp<UnkStruct_001B3B40_1> field_24;
    b3host::gp<UnkStruct_001B3B40_1> field_28;
};
class CB3PhysicsManager {
public:
    void WorldSafeBodyTranslations(CB3CollidingPair* p0, CGtV3d* p1, CGtV3d* p2);
};
// [L] N185 stand-in: CGtV3d::operator*(float)'s earlier hard-coded body (GtMathPs2.h comment: `qmtc2 %1,$vf1; qmtc2.ni
// %2,$vf2; vmulx.xyz $vf1,$vf1,$vf2x`) -- retail reloads the vector (lqc2 into $vf1) for this product.
static inline CGtV3d func_001B3B40_inl4(const CGtV3d& v, ps2f s)
{
    u_long128 t;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(v.mData); b3asm::Q _o2 = b3asm::gpr_in(s); /* qmtc2 %1, $vf1 */ _eS.vf[1] = _o1; /* qmtc2.ni %2, $vf2 */ _eS.vf[2] = _o2; /* vmulx.xyz $vf1, $vf1, $vf2x */ _eS.vf[1] = b3asm::vmul<7>(_eS.vf[1], _eS.vf[1], b3asm::bc<0>(_eS.vf[2])); /* qmfc2 %0, $vf1 */ _o0 = _eS.vf[1]; b3asm::gpr_out(t, _o0); } while (0);
    return CGtV3d(t);
}

static inline bool func_001B3B40_inl2(CGtV3d v) { bool r = true; if (!(v.GetSquaredLength() < 2.3283064e-10f)) r = false; return r; }
static inline void func_001B3B40_inl1(CGtV3d* p,  UnkStruct_001B3B40_3* b)
{
    u_long128 v = p->mData;
    if (!func_001B3B40_inl2(CGtV3d(v))) {
        ps2f d = DotProduct(CGtV3d(v), b->field_170);
        if (d < -0.1f) {
            ps2f len = CGtV3d(v).GetLength();
            CGtV3d dir;
            CGtV3d t = CGtV3d(v); t -= func_001B3B40_inl4(b->field_170, d);
            if (!func_001B3B40_inl2(t)) { dir = t; dir.Normalise(); }
            else dir = -b->field_C0;
            *p = dir * len;
        }
    }
}
void CB3PhysicsManager::WorldSafeBodyTranslations(CB3CollidingPair* p0, CGtV3d* p1, CGtV3d* p2)
{
    UnkStruct_001B3B40_3 * b0 = p0->field_24->field_C;
    UnkStruct_001B3B40_3 * b1 = p0->field_28->field_C;
    if (b0->field_212 != 0) func_001B3B40_inl1(p1, b0);
    if (b1->field_212 != 0) func_001B3B40_inl1(p2, b1);
}

// decomp2host T6: #pragma pop

}  // namespace b3n_rsp_wsbt

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/VehicleTrafficResponse__17CB3PhysicsManagerFP16CB3CollidingPair.cpp (namespace
// b3gen_VehicleTrafficResponse__17CB3PhysicsManagerFP16CB3CollidingPair): the generated statements, verbatim
namespace b3n_rsp_vtr {
using namespace GtMathPs2;


// [G] per-body block of the hull-collide parameters (0xF0 bytes): hull, world matrix, inverse matrix
struct UnkStruct_001B5730_hb {
    b3host::gp<void> field_0;
    unsigned char pad_4[0x2C];
    CGtMatrix3x4 field_30;
    CGtMatrix3x4 field_70;
    unsigned char pad_B0[0x40];
};
struct CB3HullCollideParams {
    UnkStruct_001B5730_hb field_0;
    UnkStruct_001B5730_hb field_F0;
    int field_1E0;
    int field_1E4;
    unsigned char pad_1E8[8];
    CGtV3d field_1F0;
    CGtV3d field_200;
};
struct UnkStruct_001B5AA0_car {   // [G] race-car object at body+0x13F4
    unsigned char pad_0[0x19AC];
    signed char field_19AC;        // player/car index [G] (StartRaceCarCrashing's int)
};
class CB3RaceCarPhysics {          // the vehicle (body A's object) [G]
public:
    void ApplyNonSpinoutPositionedForce(CGtV3d p0, CGtV3d p1);

    unsigned char pad_0[0x70];
    CGtMatrix3x4 field_70;         // inverse world matrix
    CGtV4d field_B0;               // velocity, w = speed [G]
    unsigned char pad_C0[0x70];
    CGtV3d field_130;              // position correction [G]
    unsigned char pad_140[0x90];
    CGtV3d field_1D0;              // [C] x = half width, z = back of the box
    CGtV3d field_1E0;              // [C] z = front of the box
    ps2f field_1F0;               // mass [G]
    unsigned char pad_1F4[0x10];
    b3host::gp<CGtMatrix3x4> field_204;
    unsigned char pad_208[8];
    unsigned char field_210;       // crashing [G]
    unsigned char field_211;
    unsigned char field_212;       // pinned [G]
    unsigned char pad_213[2];
    signed char field_215;
    unsigned char pad_216[2];
    signed char field_218;
    unsigned char pad_219[7];
    unsigned char field_220[0x1133];   // [C] its convex hull (&field_220 into the hull params) [G size]
    unsigned char field_1353;      // [C] flags: 2 = ignore traffic (race cars), 0x10
    unsigned char pad_1354[0xA0];
    b3host::gp<UnkStruct_001B5AA0_car> field_13F4;
    unsigned char pad_13F8[0x134];
    ps2f field_152C;
    unsigned char pad_1530[4];
    ps2f field_1534;              // [C] crash-speed scale
};
struct UnkStruct_001B5AA0_tv {     // the traffic body's object [G]
    unsigned char pad_0[0x90];
    CGtV3d field_90;               // [C] heading (scaled by field_C4 = speed)
    unsigned char pad_A0[0x10];
    b3host::gp<unsigned char> field_B0;      // [C] deform data: hull at +0x1060 (BodyTrafficResponse draft)
    unsigned char pad_B4[0x10];
    ps2f field_C4;                // [C] speed
    unsigned char pad_C8[0xAC];
    unsigned char field_174;       // [C] flags: 8 = never fatal
    unsigned char pad_175[0x93];
    b3host::gp<void> field_208;              // [C] hull
    unsigned char pad_20C[5];
    unsigned char field_211;
};
class CB3ActiveBody {
public:
    signed char field_0;           // body type
    unsigned char pad_1[3];
    b3host::gp<CGtMatrix3x4> field_4;        // world matrix
    b3host::gp<CGtV3d> field_8;              // [C] box: [0].x half width, [0].z back, [1].z front
    b3host::gp<void> field_C;
    int GetNetworkCollBodyType() const;
};
class CB3CollidingPair {
public:
    CGtV3d field_0;                // contact point
    CGtV3d field_10;               // contact normal
    ps2f field_20;                // impulse
    b3host::gp<CB3ActiveBody> field_24;
    b3host::gp<CB3ActiveBody> field_28;
    unsigned char field_2C;        // colliding
};
class CB3CrashStartInfo {          // as the BodyBodyResponse draft
public:
    unsigned char field_0;
    unsigned char field_1;
    unsigned char pad_2[6];
    b3host::gp<void> field_8;                // [C] here the traffic object
    b3host::gp<void> field_C;
};
class UnkStruct_001B5AA0_logic {   // [C] the race-logic object (D_0051BA88->field_1B4)
public:
    b3host::gaddr b3_vptr; /* decomp2host T13: MWCC vptr */ void vfunc_8();  void vfunc_C();  void vfunc_10(); void vfunc_14();
    void vfunc_18(); void vfunc_1C(); void vfunc_20(); void vfunc_24();
    void vfunc_28(); void vfunc_2C(); void vfunc_30(); void vfunc_34();
    void vfunc_38(); void vfunc_3C(); void vfunc_40(); void vfunc_44();
    void vfunc_48(); void vfunc_4C(); void vfunc_50(); void vfunc_54();
    void vfunc_58();
    void vfunc_5C(CB3RaceCarPhysics *, UnkStruct_001B5AA0_tv *);
};
struct UnkStruct_D_0051BA88 {
    struct b3anon_193d { unsigned char pad_0[0x1B4]; b3host::gp<UnkStruct_001B5AA0_logic> field_1B4; }; b3host::gp<b3anon_193d> field_0;
    unsigned char pad_4[0xC];
};
struct UnkStruct_D_0064ED5C { signed char field_0; unsigned char pad_1[0xF]; };
class CB3PhysicsManager {
public:
    void VehicleTrafficResponse(CB3CollidingPair * p0);
    void BodyBodyResponse(CB3CollidingPair * p0);
    void CrashTrafficBody(CB3ActiveBody * p0, int p1, int p2, bool p3, bool p4, bool p5);
};
#define D_0051BA88 (b3host::guest_global<UnkStruct_D_0051BA88>(0x0051BA88u))   // decomp2host T4: guest global
#define D_0064ED5C (b3host::guest_global<UnkStruct_D_0064ED5C>(0x0064ED5Cu))   // decomp2host T4: guest global
#define kaabCanFatal (&b3host::guest_global<unsigned char[7]>(0x004B7B80u))   // decomp2host T4: guest array
#define D_0055E948 (&b3host::guest_global<unsigned char>(0x0055E948u))   // decomp2host T4: guest array
#define D_004EE040 (&b3host::guest_global<unsigned char>(0x004EE040u))   // decomp2host T4: guest array
// [C] names: research/retail_data_names.csv (medium/high); as RaceCarRaceCarResponse's draft notes, not every value
// fits its name (krRaceCarSlamShuntRestitution 0.1 is used as the contact-point lift here too) [G]
#define krRaceCarSlamShuntRestitution (b3host::guest_global<ps2f>(0x004E1630u))   // decomp2host T4: guest global
#define krRaceCarCollisionHeight (b3host::guest_global<ps2f>(0x004E1634u))   // decomp2host T4: guest global
#define krRaceCarTrafficCrashSpeed (b3host::guest_global<ps2f>(0x004E1638u))   // decomp2host T4: guest global
#define krNonFatalBounce (b3host::guest_global<ps2f>(0x004E1658u))   // decomp2host T4: guest global
#define krMaxBounceMass (b3host::guest_global<ps2f>(0x004E165Cu))   // decomp2host T4: guest global
#define krImpulseBodgeEffectsFactor (b3host::guest_global<ps2f>(0x004E1660u))   // decomp2host T4: guest global
#define D_004E0D6C (b3host::guest_global<ps2f>(0x004E0D6Cu))   // decomp2host T4: guest global
int CollideHulls__20CB3ConvexHullCollideFP20CB3HullCollideParams(CB3HullCollideParams *);
int b3n_inl_CollideHulls(CB3HullCollideParams *);   // inline (respond.cpp)
#define CollideHulls__20CB3ConvexHullCollideFP20CB3HullCollideParams b3n_inl_CollideHulls   // (b3host::guest_fn_direct<decltype(CollideHulls__20CB3ConvexHullCollideFP20CB3HullCollideParams), 0x002B9400u, &::b3gen_002B9400>::call) // decomp2host: guest call

void StartTrafficCrashing__22CB3CrashActionDirectorFP17CB3TrafficPhysicsi(void *, CB3RaceCarPhysics *, int);
#define StartTrafficCrashing__22CB3CrashActionDirectorFP17CB3TrafficPhysicsi (b3host::guest_fn_direct<decltype(StartTrafficCrashing__22CB3CrashActionDirectorFP17CB3TrafficPhysicsi), 0x001AE500u, &::b3gen_001AE500>::call)   // decomp2host: guest call

void StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo(
    void *, CB3RaceCarPhysics *, int, CB3CollidingPair *, CB3CrashStartInfo *);
#define StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo (b3host::guest_fn_direct<decltype(StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo), 0x001AF450u, &::b3gen_001AF450>::call)   // decomp2host: guest call

int func_00131E40(void *);
#define func_00131E40 (b3host::guest_fn_direct<decltype(func_00131E40), 0x00131E40u, &::b3gen_00131E40>::call)   // decomp2host: guest call
   // [G] a game-mode test on gGame (as its other callers)
// [L] _ShortestVectorBetween2DLines (archived func_001BA4C0): distance between two 2D segments, closest points,
// parameters
ps2f func_001BA4C0(const CGtV2d &, const CGtV2d &, const CGtV2d &, const CGtV2d &, CGtV2d *, CGtV2d *, ps2f *, ps2f *);
#define func_001BA4C0 (b3host::guest_fn_direct<decltype(func_001BA4C0), 0x001BA4C0u, &::b3gen_001BA4C0>::call)   // decomp2host: guest call


// [G] orthonormal inverse of src into dst (BodyTrafficResponse's func_001B5730_inv: the header Invert on a copy)
static inline void func_001B5AA0_inl1(CGtMatrix3x4 &r, const CGtMatrix3x4 &m)
{
    r = m;
    r.Invert();
}
// [L] the body's hull for the hull collision (BodyTrafficResponse's fetch): traffic deform hull, or the object's own
static inline void *func_001B5AA0_inl2(const CB3ActiveBody *b)
{
    void * h = 0;
    if (b->field_0 == 3) {
        unsigned char * x = (b3host::pcast<UnkStruct_001B5AA0_tv>(b->field_C))->field_B0;
        if (x != 0) h = x + 0x1060;
    } else if (b3host::icast<unsigned int>(b->field_0) <= 2 || b->field_0 == 4 || b->field_0 == 6 || b->field_0 == 7) {
        h = (b3host::pcast<UnkStruct_001B5AA0_tv>(b->field_C))->field_208;
    }
    return h;
}
// [G] the ends of a box's length segment in the ground plane (x and z lanes): pos + at * (front z + half width) and pos
// + at * (back z - half width); retail evaluates the offset once per lane
static inline CGtV2d func_001B5AA0_inl3(const CGtMatrix3x4 *m, const CGtV3d &lo, const CGtV3d &hi)
{
    CGtV2d p;
    p.marValues[0] = m->mPos.X() + m->mAt.X() * (hi.Z() + lo.X());
    p.marValues[1] = m->mPos.Z() + m->mAt.Z() * (hi.Z() + lo.X());
    return p;
}
static inline CGtV2d func_001B5AA0_inl6(const CGtMatrix3x4 *m, const CGtV3d &lo)
{
    CGtV2d p;
    p.marValues[0] = m->mPos.X() + m->mAt.X() * (lo.Z() - lo.X());
    p.marValues[1] = m->mPos.Z() + m->mAt.Z() * (lo.Z() - lo.X());
    return p;
}

// 0x001B5AA0
void CB3PhysicsManager::VehicleTrafficResponse(CB3CollidingPair * lpPair)
{
    b3host::GuestLocal<CB3HullCollideParams> b3_esc_lCollideParams; CB3HullCollideParams &lCollideParams = *b3_esc_lCollideParams; /* decomp2host T31: escapes into guest memory */
    CB3ActiveBody * b = lpPair->field_28;
    UnkStruct_001B5AA0_tv * lpTraffic = b3host::pcast<UnkStruct_001B5AA0_tv>(b->field_C);
    CB3RaceCarPhysics * lpCar = b3host::pcast<CB3RaceCarPhysics>(lpPair->field_24->field_C);
    UnkStruct_001B5AA0_logic * logic = D_0051BA88.field_0->field_1B4;
    bool lbRespond = false;
    if (b3host::icast<unsigned int>(lpPair->field_24->field_0) < 3 && (lpCar->field_1353 & 2) == 2)
        return;
    if (lpCar->field_210 == 0)
        lbRespond = true;
    if (lbRespond) {
        ps2f dy = lpPair->field_24->field_4->mPos.Y() - lpPair->field_28->field_4->mPos.Y();
        if (!(GtMath::Abs(dy) <= 2.0f))
            return;
    }
    lpPair->field_20 = 0.0f;
    lCollideParams.field_0.field_0 = lpCar->field_220;
    lCollideParams.field_0.field_30 = *lpCar->field_204;
    lCollideParams.field_0.field_70 = lpCar->field_70;
    lCollideParams.field_F0.field_30 = *lpPair->field_28->field_4;
    func_001B5AA0_inl1(lCollideParams.field_F0.field_70, *lpPair->field_28->field_4);
    lCollideParams.field_F0.field_0 = func_001B5AA0_inl2(lpPair->field_28);
    lCollideParams.field_1E0 = 1;
    bool lbFatal = false;
    if (CollideHulls__20CB3ConvexHullCollideFP20CB3HullCollideParams(&lCollideParams)) {
        if (kaabCanFatal[b->GetNetworkCollBodyType()][lpPair->field_24->GetNetworkCollBodyType()])
            lbFatal = true;
    }
    if (lpPair->field_28->field_0 == 3 && ((b3host::pcast<UnkStruct_001B5AA0_tv>(lpPair->field_28->field_C))->field_174 & 8))
        lbFatal = false;
    if (lbRespond) {
        // the two boxes' length segments in the ground plane, each lengthened by its half width
        b3host::GuestLocal<CGtV2d> b3_esc_lFrontA(b3host::copy_init, func_001B5AA0_inl3(lpCar->field_204, lpCar->field_1D0, lpCar->field_1E0)); CGtV2d &lFrontA = *b3_esc_lFrontA; /* decomp2host T31: escapes into guest memory */
        b3host::GuestLocal<CGtV2d> b3_esc_lBackA(b3host::copy_init, func_001B5AA0_inl6(lpCar->field_204, lpCar->field_1D0)); CGtV2d &lBackA = *b3_esc_lBackA; /* decomp2host T31: escapes into guest memory */
        b3host::GuestLocal<CGtV2d> b3_esc_lFrontB(b3host::copy_init, func_001B5AA0_inl3(b->field_4, b->field_8[0], b->field_8[1])); CGtV2d &lFrontB = *b3_esc_lFrontB; /* decomp2host T31: escapes into guest memory */
        b3host::GuestLocal<CGtV2d> b3_esc_lBackB(b3host::copy_init, func_001B5AA0_inl6(b->field_4, b->field_8[0])); CGtV2d &lBackB = *b3_esc_lBackB; /* decomp2host T31: escapes into guest memory */
        b3host::GuestLocal<CGtV2d> b3_esc_lPointA; CGtV2d &lPointA = *b3_esc_lPointA; /* decomp2host T31: escapes into guest memory */ b3host::GuestLocal<CGtV2d> b3_esc_lPointB; CGtV2d &lPointB = *b3_esc_lPointB; /* decomp2host T31: escapes into guest memory */
        b3host::ArenaLocal<ps2f> b3_esc_lrParam1; ps2f &lrParam1 = *b3_esc_lrParam1; /* decomp2host --mode native (N5): an arena local (its address reaches guest code) */ b3host::ArenaLocal<ps2f> b3_esc_lrParam2; ps2f &lrParam2 = *b3_esc_lrParam2; /* decomp2host --mode native (N5): an arena local (its address reaches guest code) */
        ps2f lrDist = func_001BA4C0(lFrontA, lBackA, lFrontB, lBackB, &lPointA, &lPointB, &lrParam1, &lrParam2);
        ps2f lrGap = lrDist - (ps2f)(lpCar->field_1D0.X() + b->field_8[0].X());
        if (!(lrGap <= 0.0f))
            return;
        CGtV2d n = lPointA - lPointB;
        n *= GtMath::InvSqrt(0.0f + n.marValues[1] * n.marValues[1] + n.marValues[0] * n.marValues[0]);
        ps2f lrNz = n.marValues[1];
        b3host::GuestLocal<CGtV3d> b3_esc_lNormal; CGtV3d &lNormal = *b3_esc_lNormal; /* decomp2host T31: escapes into guest memory */
        lNormal.SetX(n.marValues[0]);
        lNormal.SetY(0.0f);
        lNormal.SetZ(lrNz);
        lpPair->field_2C = 1;
        lpPair->field_10 = lNormal;
        if (lbFatal) {
            bool lbTest = (lpCar->field_1353 & 0x10) != 0x10;
            if (lbTest)
                lbTest = lpCar->field_152C < 0.0f;
            if (lbTest == true) {
                // the closing speed decides whether the fatal crash stands
                CGtV3d lRel = lpTraffic->field_90 * lpTraffic->field_C4 - (lpCar->field_204->mAt * lpCar->field_B0.W());
                ps2f lrMph = D_004E0D6C;
                ps2f lrSpeed = GtMath::Abs(lrMph * (ps2f)DotProduct(lRel, lpPair->field_10));
                lpPair->field_20 = krImpulseBodgeEffectsFactor * (0.5f * (lrSpeed * (lpCar->field_1F0 + lpCar->field_1F0)));
                ps2f lrLimit;
                if (func_00131E40(D_004EE040)) {
                    lrSpeed = (lRel.GetLength() * lrMph);
                    lrLimit = lpCar->field_1534 * krRaceCarTrafficCrashSpeed;
                } else {
                    lrLimit = lpCar->field_1534 * krRaceCarCollisionHeight;
                }
                if (!(lrSpeed <= lrLimit))
                    lbRespond = false;
            }
        }
        if (lpCar->field_212 && lpCar->field_215 != 3) {
            lbRespond = false;
            lbFatal = true;
        }
        if (lbRespond) {
            lpCar->field_130 += lNormal * -lrGap;
            b3host::GuestLocal<CGtV3d> b3_esc_lContact; CGtV3d &lContact = *b3_esc_lContact; /* decomp2host T31: escapes into guest memory */
            lContact.SetX(lPointA.marValues[0] - (lpCar->field_1D0.X() * n.marValues[0]));
            lContact.SetY(lpCar->field_204->mPos.Y() + krRaceCarSlamShuntRestitution);
            lContact.SetZ(lPointA.marValues[1] - (lpCar->field_1D0.X() * lrNz));
            lNormal = lNormal * (krNonFatalBounce * GtMath::Min(lpCar->field_1F0, krMaxBounceMass));
            lpCar->ApplyNonSpinoutPositionedForce(lContact, lNormal);
            logic->vfunc_5C(lpCar, lpTraffic);
            lpPair->field_0 = lContact;
            return;
        }
    }
    if (!lbFatal)
        return;
    lpPair->field_2C = 1;
    lpCar->field_211 = 1;
    int lnPlayer = D_0064ED5C.field_0;
    if (b3host::icast<unsigned int>(lpPair->field_24->field_0) < 3) {
        b3host::GuestLocal<CB3CrashStartInfo> b3_esc_info; CB3CrashStartInfo &info = *b3_esc_info; /* decomp2host T31: escapes into guest memory */
        info.field_1 = 1;
        info.field_8 = lpTraffic;
        info.field_0 = 0;
        info.field_C = 0;
        StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo(
            D_0055E948, lpCar, lpCar->field_13F4->field_19AC, lpPair, &info);
    } else {
        StartTrafficCrashing__22CB3CrashActionDirectorFP17CB3TrafficPhysicsi(D_0055E948, lpCar, lpCar->field_218);
    }
    CrashTrafficBody(b, lnPlayer, lpCar->field_218, true, true, true);
    (b3host::pcast<UnkStruct_001B5AA0_tv>(b->field_C))->field_211 = 1;
    BodyBodyResponse(lpPair);
}

}  // namespace b3n_rsp_vtr
#undef D_0051BA88
#undef D_0064ED5C
#undef kaabCanFatal
#undef D_0055E948
#undef D_004EE040
#undef krRaceCarSlamShuntRestitution
#undef krRaceCarCollisionHeight
#undef krRaceCarTrafficCrashSpeed
#undef krNonFatalBounce
#undef krMaxBounceMass
#undef krImpulseBodgeEffectsFactor
#undef D_004E0D6C
#undef CollideHulls__20CB3ConvexHullCollideFP20CB3HullCollideParams
#undef StartTrafficCrashing__22CB3CrashActionDirectorFP17CB3TrafficPhysicsi
#undef StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo
#undef func_00131E40
#undef func_001BA4C0

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/CollideBodyHulls__20CB3ConvexHullCollideFP20CB3HullCollideParamsP16CB3_80dcaf98.cpp (namespace
// b3gen_CollideBodyHulls__20CB3ConvexHullCollideFP20CB3HullCollideParamsP16CB3_80dcaf98)
namespace b3n_rsp_cbh {
using namespace GtMathPs2;
struct UnkStruct_2B9520_t { CGtV3d f0; CGtV3d f10; CGtV3d f20; CGtV3d f30; };
struct CB3CollidingBody {
    unsigned char pad_0[0x70];
    u_long128 field_70; u_long128 field_80; u_long128 field_90; u_long128 field_A0;
    unsigned char pad_B0[0x154];
    b3host::gp<UnkStruct_2B9520_t> field_204;
    int field_208;
};
struct CB3HullCollideParams {
    int field_0;
    unsigned char pad_4[0x2C];
    u_long128 field_30; u_long128 field_40; u_long128 field_50; u_long128 field_60;
    u_long128 field_70; u_long128 field_80; u_long128 field_90; u_long128 field_A0;
    unsigned char pad_B0[0x40];
    int field_F0;
    unsigned char pad_F4[0x2C];
    u_long128 field_120; u_long128 field_130; u_long128 field_140; u_long128 field_150;
    u_long128 field_160; u_long128 field_170; u_long128 field_180; u_long128 field_190;
    unsigned char pad_1A0[0x40];
    int field_1E0;
    int field_1E4;
};
class CB3ConvexHullCollide { public:
static bool DoCollideHullToHull(CB3HullCollideParams *p);
static int CollideBodyHulls(CB3HullCollideParams *p, CB3CollidingBody *a, CB3CollidingBody *b, bool c);
};
/* decomp2host T5: helper dropped */
// 0x002B9520
int CB3ConvexHullCollide::CollideBodyHulls(CB3HullCollideParams *p, CB3CollidingBody *a, CB3CollidingBody *b, bool c)
{
    p->field_1E4 = 0;
    p->field_1E0 = c;
    p->field_0 = a->field_208;
    UnkStruct_2B9520_t *t = a->field_204;
    p->field_30 = t->f0.mData;
    p->field_40 = t->f10.mData;
    p->field_50 = t->f20.mData;
    p->field_60 = t->f30.mData;
    p->field_70 = a->field_70;
    p->field_80 = a->field_80;
    p->field_90 = a->field_90;
    p->field_A0 = a->field_A0;
    p->field_F0 = b->field_208;
    UnkStruct_2B9520_t *u = b->field_204;
    p->field_120 = u->f0.mData;
    p->field_130 = u->f10.mData;
    p->field_140 = u->f20.mData;
    p->field_150 = u->f30.mData;
    p->field_160 = b->field_70;
    p->field_170 = b->field_80;
    p->field_180 = b->field_90;
    p->field_190 = b->field_A0;
    CGtV3d d = CGtV3d(p->field_60) - CGtV3d(p->field_150);
    ps2f l = d.GetSquaredLength();
    int r = 0;
    if (!(l < 0.0009f)) r = DoCollideHullToHull(p);
    return r;
}



}  // namespace b3n_rsp_cbh

// ---------------------------------------------------------------------------------------------------------------------
// gen/native_nm/units/B3ConvexHullCollide_002B9400.cpp (namespace b3gen_B3ConvexHullCollide_002B9400): the generated
// statements, verbatim
namespace b3n_rsp_ch {
using namespace GtMathPs2;
struct CB3HullCollideParams {
    unsigned char pad_0[0x60];
    CGtV3d field_60;
    unsigned char pad_70[0xE0];
    CGtV3d field_150;
};
class CB3ConvexHullCollide { public:
static int DoCollideHullToHull(CB3HullCollideParams *p);
static int CollideHulls(CB3HullCollideParams *p);
};
// 0x002B9400
int CB3ConvexHullCollide::CollideHulls(CB3HullCollideParams *p)
{
    CGtV3d d = p->field_60 - p->field_150;
    if (d.GetSquaredLength() < 0.0009f) return 0;
    return DoCollideHullToHull(p) & 255;
}

}  // namespace b3n_rsp_ch

// ---------------------------------------------------------------------------------------------------------------------
// the units' guest calls: the generated call_direct definitions (an inlined callee's with its direct path first)
inline auto b3n_rsp_car::CB3PhysicsManager::BodyBodyResponse(b3n_rsp_car::CB3CollidingPair* p0) -> decltype(BodyBodyResponse(p0)) { if (const b3host::NativeOverride* n_ = b3native::hot::rsp::direct<0x001B4BF0u, &::b3gen_001B4BF0>()) { reinterpret_cast<b3n_rsp_bbr::CB3PhysicsManager*>(this)->BodyBodyResponse(reinterpret_cast<b3n_rsp_bbr::CB3CollidingPair*>(p0)); b3native::hot::charge(n_->cost); return; } return b3host::call_direct<decltype(BodyBodyResponse(p0)), 0x001B4BF0u, &::b3gen_001B4BF0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // BodyBodyResponse__17CB3PhysicsManagerFP16CB3CollidingPair
inline auto b3n_rsp_car::CB3PhysicsManager::DynamisePropBody(b3n_rsp_car::CB3ActiveBody* p0) -> decltype(DynamisePropBody(p0)) { return b3host::call_direct<decltype(DynamisePropBody(p0)), 0x001B4530u, &::b3gen_001B4530>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // DynamisePropBody__17CB3PhysicsManagerFP13CB3ActiveBody
inline auto b3n_rsp_car::CB3PhysicsManager::BodyTrafficResponse(b3n_rsp_car::CB3CollidingPair* p0) -> decltype(BodyTrafficResponse(p0)) { return b3host::call_direct<decltype(BodyTrafficResponse(p0)), 0x001B5730u, &::b3gen_001B5730>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // BodyTrafficResponse__17CB3PhysicsManagerFP16CB3CollidingPair
inline auto b3n_rsp_car::CB3PhysicsManager::RaceCarRaceCarResponse(b3n_rsp_car::CB3CollidingPair* p0) -> decltype(RaceCarRaceCarResponse(p0)) { return b3host::call_direct<decltype(RaceCarRaceCarResponse(p0)), 0x001B6380u, &::b3gen_001B6380>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // RaceCarRaceCarResponse__17CB3PhysicsManagerFP16CB3CollidingPair
inline auto b3n_rsp_car::CB3PhysicsManager::VehicleTrafficResponse(b3n_rsp_car::CB3CollidingPair* p0) -> decltype(VehicleTrafficResponse(p0)) { if (const b3host::NativeOverride* n_ = b3native::hot::rsp::direct<0x001B5AA0u, &::b3gen_001B5AA0>()) { reinterpret_cast<b3n_rsp_vtr::CB3PhysicsManager*>(this)->VehicleTrafficResponse(reinterpret_cast<b3n_rsp_vtr::CB3CollidingPair*>(p0)); b3native::hot::charge(n_->cost); return; } return b3host::call_direct<decltype(VehicleTrafficResponse(p0)), 0x001B5AA0u, &::b3gen_001B5AA0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // VehicleTrafficResponse__17CB3PhysicsManagerFP16CB3CollidingPair
inline auto b3n_rsp_car::UnkStruct_001B7220_logic::vfunc_B0() -> decltype(vfunc_B0()) { return b3host::vcall_this<decltype(vfunc_B0())>(this, offsetof(b3n_rsp_car::UnkStruct_001B7220_logic, b3_vptr), 0xB0u); }   // T13 virtual, slot 0xB0
inline auto b3n_rsp_car::CB3Score::HandlePropHit() -> decltype(HandlePropHit()) { return b3host::call_direct<decltype(HandlePropHit()), 0x00156EF0u, &::b3gen_00156EF0>(b3host::ptr_arg(this)); }   // HandlePropHit__8CB3ScoreFv
inline auto b3n_rsp_bbr::CB3PhysicsManager::WorldSafeBodyTranslations(b3n_rsp_bbr::CB3CollidingPair* p0, GtMathPs2::CGtV3d* p1, GtMathPs2::CGtV3d* p2) -> decltype(WorldSafeBodyTranslations(p0, p1, p2)) { if (const b3host::NativeOverride* n_ = b3native::hot::rsp::direct<0x001B3B40u, &::b3gen_001B3B40>()) { reinterpret_cast<b3n_rsp_wsbt::CB3PhysicsManager*>(this)->WorldSafeBodyTranslations(reinterpret_cast<b3n_rsp_wsbt::CB3CollidingPair*>(p0), p1, p2); b3native::hot::charge(n_->cost); return; } return b3host::call_direct<decltype(WorldSafeBodyTranslations(p0, p1, p2)), 0x001B3B40u, &::b3gen_001B3B40>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1), b3host::stub_arg<decltype(p2)>(p2)); }   // WorldSafeBodyTranslations__17CB3PhysicsManagerFP16CB3CollidingPairPQ29GtMathPs26CGtV3dPQ29GtMathPs26CGtV3d
inline auto b3n_rsp_bbr::CB3ActiveBody::GetNetworkCollBodyType() const -> decltype(GetNetworkCollBodyType()) { return b3host::call_direct<decltype(GetNetworkCollBodyType()), 0x001BAA30u, &::b3gen_001BAA30>(b3host::ptr_arg(this)); }   // GetNetworkCollBodyType__13CB3ActiveBodyCFv
inline auto b3n_rsp_bbr::CB3ActiveBody::GetInteractionTypeAgainst(b3n_rsp_bbr::CB3ActiveBody* p0) const -> decltype(GetInteractionTypeAgainst(p0)) { return b3host::call_direct<decltype(GetInteractionTypeAgainst(p0)), 0x001BA950u, &::b3gen_001BA950>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // GetInteractionTypeAgainst__13CB3ActiveBodyCFP13CB3ActiveBody
inline auto b3n_rsp_vtr::CB3PhysicsManager::BodyBodyResponse(b3n_rsp_vtr::CB3CollidingPair* p0) -> decltype(BodyBodyResponse(p0)) { if (const b3host::NativeOverride* n_ = b3native::hot::rsp::direct<0x001B4BF0u, &::b3gen_001B4BF0>()) { reinterpret_cast<b3n_rsp_bbr::CB3PhysicsManager*>(this)->BodyBodyResponse(reinterpret_cast<b3n_rsp_bbr::CB3CollidingPair*>(p0)); b3native::hot::charge(n_->cost); return; } return b3host::call_direct<decltype(BodyBodyResponse(p0)), 0x001B4BF0u, &::b3gen_001B4BF0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // BodyBodyResponse__17CB3PhysicsManagerFP16CB3CollidingPair
inline auto b3n_rsp_vtr::CB3PhysicsManager::CrashTrafficBody(b3n_rsp_vtr::CB3ActiveBody* p0, int p1, int p2, bool p3, bool p4, bool p5) -> decltype(CrashTrafficBody(p0, p1, p2, p3, p4, p5)) { return b3host::call_direct<decltype(CrashTrafficBody(p0, p1, p2, p3, p4, p5)), 0x001B41D0u, &::b3gen_001B41D0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1), b3host::stub_arg<decltype(p2)>(p2), b3host::stub_arg<decltype(p3)>(p3), b3host::stub_arg<decltype(p4)>(p4), b3host::stub_arg<decltype(p5)>(p5)); }   // CrashTrafficBody__17CB3PhysicsManagerFP13CB3ActiveBodyiibbb
inline auto b3n_rsp_vtr::CB3RaceCarPhysics::ApplyNonSpinoutPositionedForce(GtMathPs2::CGtV3d p0, GtMathPs2::CGtV3d p1) -> decltype(ApplyNonSpinoutPositionedForce(p0, p1)) { return b3host::call_direct<decltype(ApplyNonSpinoutPositionedForce(p0, p1)), 0x001BEBD0u, &::b3gen_001BEBD0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // ApplyNonSpinoutPositionedForce__17CB3RaceCarPhysicsFQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3d
inline auto b3n_rsp_vtr::UnkStruct_001B5AA0_logic::vfunc_5C(b3n_rsp_vtr::CB3RaceCarPhysics* p0, b3n_rsp_vtr::UnkStruct_001B5AA0_tv* p1) -> decltype(vfunc_5C(p0, p1)) { return b3host::vcall_this<decltype(vfunc_5C(p0, p1))>(this, offsetof(b3n_rsp_vtr::UnkStruct_001B5AA0_logic, b3_vptr), 0x5Cu, b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // T13 virtual, slot 0x5C
inline auto b3n_rsp_vtr::CB3ActiveBody::GetNetworkCollBodyType() const -> decltype(GetNetworkCollBodyType()) { return b3host::call_direct<decltype(GetNetworkCollBodyType()), 0x001BAA30u, &::b3gen_001BAA30>(b3host::ptr_arg(this)); }   // GetNetworkCollBodyType__13CB3ActiveBodyCFv
inline auto b3n_rsp_cbh::CB3ConvexHullCollide::DoCollideHullToHull(b3n_rsp_cbh::CB3HullCollideParams* p0) -> decltype(DoCollideHullToHull(p0)) { { b3host::CallResult r_; if (b3native::hot::hull_direct(b3host::guest_address(p0), r_)) return b3host::detail::convert_result<decltype(DoCollideHullToHull(p0))>(r_); } return b3host::call_direct<decltype(DoCollideHullToHull(p0)), 0x002B8920u, &::b3gen_002B8920>(b3host::stub_arg<decltype(p0)>(p0)); }   // DoCollideHullToHull__20CB3ConvexHullCollideFP20CB3HullCollideParams
inline auto b3n_rsp_ch::CB3ConvexHullCollide::DoCollideHullToHull(b3n_rsp_ch::CB3HullCollideParams* p0) -> decltype(DoCollideHullToHull(p0)) { { b3host::CallResult r_; if (b3native::hot::hull_direct(b3host::guest_address(p0), r_)) return b3host::detail::convert_result<decltype(DoCollideHullToHull(p0))>(r_); } return b3host::call_direct<decltype(DoCollideHullToHull(p0)), 0x002B8920u, &::b3gen_002B8920>(b3host::stub_arg<decltype(p0)>(p0)); }   // DoCollideHullToHull__20CB3ConvexHullCollideFP20CB3HullCollideParams

// ---------------------------------------------------------------------------------------------------------------------
// the inlined guest_fn_direct sites (their declarations replaced the units' macros above)
unsigned char b3n_rsp_bbr::b3n_inl_CollideBodyHulls(CB3HullCollideParams* p, UnkStruct_001B4BF0_body* a, UnkStruct_001B4BF0_body* b, bool c) {
    if (const b3host::NativeOverride* n = b3native::hot::rsp::direct<0x002B9520u, &::b3gen_002B9520>()) {
        const unsigned char v = static_cast<unsigned char>(b3n_rsp_cbh::CB3ConvexHullCollide::CollideBodyHulls(
            reinterpret_cast<b3n_rsp_cbh::CB3HullCollideParams*>(p), reinterpret_cast<b3n_rsp_cbh::CB3CollidingBody*>(a),
            reinterpret_cast<b3n_rsp_cbh::CB3CollidingBody*>(b), c));
        b3native::hot::charge(n->cost);
        return v;
    }
    return b3host::guest_fn_direct<decltype(b3n_rsp_bbr::CollideBodyHulls__20CB3ConvexHullCollideFP20CB3HullCollideParamsP16CB3CollidingBodyP16CB3CollidingBodyb),
                                   0x002B9520u, &::b3gen_002B9520>::call(p, a, b, c);
}
int b3n_rsp_vtr::b3n_inl_CollideHulls(CB3HullCollideParams* p) {
    if (const b3host::NativeOverride* n = b3native::hot::rsp::direct<0x002B9400u, &::b3gen_002B9400>()) {
        const int v = b3n_rsp_ch::CB3ConvexHullCollide::CollideHulls(reinterpret_cast<b3n_rsp_ch::CB3HullCollideParams*>(p));
        b3native::hot::charge(n->cost);
        return v;
    }
    return b3host::guest_fn_direct<decltype(b3n_rsp_vtr::CollideHulls__20CB3ConvexHullCollideFP20CB3HullCollideParams), 0x002B9400u,
                                   &::b3gen_002B9400>::call(p);
}

// CollideAndRespondPair's guest-ABI wrapper, as the generated unit's b3gen_001B7220 (native_entry reads it)
static void b3n_rsp_car_wrapper(b3host::gp<void> self, b3host::gp<void> a0) {
    self.cast<b3n_rsp_car::CB3PhysicsManager>()->CollideAndRespondPair(a0.cast<b3n_rsp_car::CB3CollidingPair>());
}

namespace b3native::hot {
namespace {

constexpr gaddr kCollidePair = 0x001B7220u;
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflowRespond = true;
#else
constexpr bool kDataflowRespond = false;
#endif

shadow::Counts g_car{"RESPOND", "RESPOND", "dataflow/-/-/-/-", &respond_mode};
int g_ref = 0;   // >0: inside a check's generated run (a nested call runs the generated function)
unsigned g_every = 32;

void respond_at_exit() { shadow::summary(g_car, " (end)"); }

// the native: the call's registers unpacked as the generated row's native_entry does (IncomingScope included)
inline void car_native(const CallArgs& a, CallResult& r) { b3host::native_entry<&b3n_rsp_car_wrapper>(a, r); }

// 0x1B7220 CollideAndRespondPair(this, pair) (void)
void car_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_car;
    ++c.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    if (kDataflowRespond) {
        ++c.refused[1];
        next(a, r);
        return;
    }
    if (respond_mode() == 2 && c.calls % g_every == 0) [[unlikely]] {   // a sampled call: checked when it can be
        if (!detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_ref, 400000u, [&](CallResult& rn) { car_native(a, rn); }))
            return;
        ++c.skipped;
    }
    ++c.native;
    car_native(a, r);
}

}  // namespace

int respond_mode() {
    static const int m = shadow::env_mode("B3NATIVE_RESPOND");
    return m;
}
void respond_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_RESPOND_CHECK_EVERY", 32);
        std::printf("[b3native] RESPOND (B3NATIVE_RESPOND %d): CollideAndRespondPair 0x1B7220 as a host function (BodyBodyResponse, "
                    "WorldSafeBodyTranslations, VehicleTrafficResponse, CollideBodyHulls, CollideHulls inline; DoCollideHullToHull "
                    "straight into HULL's native when HULL is 1)%s%s\n",
                    respond_mode(), kDataflowRespond ? " (B3_DATAFLOW build: every call refused)" : "",
                    respond_mode() == 2 ? "; the check: whole guest RAM, the generated function kept" : "");
        if (respond_mode() == 2) std::printf("[b3native] RESPOND check: every %u-th call\n", g_every);
        std::atexit(respond_at_exit);
        return true;
    }();
    (void)once;
}

void register_respond(std::vector<Fn>& out) {
    out.push_back({kCollidePair, "CollideAndRespondPair", &car_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
