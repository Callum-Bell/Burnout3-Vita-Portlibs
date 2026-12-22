// native_render_tdlite.cpp -- native mode, RACE-PACK P3 TRAFFICDRAW-LITE: CB3TrafficSystem::Draw 0x3078F0 (fn-time's
// TrafficDraw, 1.45-1.65 ms a pack step) without its dead tail.
// 0x220270 (+0xCB) / FrustumTestDamaged 0x220170 (+0x13BB / +0x5B), the camera-inside flag +0x17A, the 5 b3guest_qsort
// calls (0x125338 with the 4 compare callbacks), the drawn lists (the two LOD arrays too: guest locals, written as the
// original writes them), GetIrradiance 0x301340 into +0xCC, BeginVehicleRendering 0x220540 / EndVehicleRendering
// 0x2204C0 (the VU0 code pointer 0x4E2D58 and the renderer's state), RenderTrafficImmediateEffects 0x2621A0 (the
// randomiser), and the two corona loops (TS_U8(0x363BA), TS_U32(0x36320)) unless AddTrafficCorona is a no-op (below).
// 0x0055E840)); its +0 points at the heap traffic data. Taken from a0 at run time all the same (the plan's heap case).
// Virtual time: exact. A skip hook charges nothing itself, but dispatch still charges the hooked row's own static cost
// after it (call.h dispatch: `if (n->cost != 0) add_cost(n->cost)` whatever the entry; hook_table.cpp's head)
//   B3NATIVE_TRAFFICDRAW_LITE=1       the hook runs the lite copy.
//   B3NATIVE_TRAFFICDRAW_LITE_MASK=1  (LITE unset / 0 / refused) a pass-through hook
#if !defined(B3_NATIVE_MODE) || !B3_NATIVE_MODE
#error "src/native/native_render_tdlite.cpp belongs to native-mode builds only"
#endif

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"   // call_direct / guest_fn_direct (decomp2host --mode native N6)
#include "b3host/split_array.h"
#include "b3/GtMathPs2.h"

#include "hook_table.h"
#include "native_hot/hot.h"   // hot::charge / B3HOT_COST (the dropped calls' row costs)
#include "ram_hash_ignore.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

// the generated units' guest-ABI wrappers (defined in their own units)
bool b3gen_0021CFF0(b3host::gp<void> a0, int a1);
void b3gen_00220170(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1);
void b3gen_00220270(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_002204C0(b3host::gp<void> self);
void b3gen_00220540(b3host::gp<void> self);
void b3gen_00256FD0(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2, b3host::gp<void> a3, float a4);
void b3gen_002621A0(b3host::gp<void> a0, b3host::gp<void> a1);
void b3gen_00301220(b3host::gp<void> a0, std::uint64_t a1, b3host::gp<void> a2);
void b3gen_00301340(b3host::gp<void> self, int a0, b3host::gp<void> a1, b3host::gp<void> a2, float a3);
int b3gen_00308FE0(b3host::gp<void> a0, b3host::gp<void> a1);
int b3gen_00309010(b3host::gp<void> a0, b3host::gp<void> a1);
int b3gen_00309040(b3host::gp<void> a0, b3host::gp<void> a1);
int b3gen_00309070(b3host::gp<void> a0, b3host::gp<void> a1);
int b3gen_00309300(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_00309390(b3host::gp<void> a0, int a1, b3host::gp<void> a2);

namespace b3native {
namespace {
namespace tdl {
using namespace GtMathPs2;

// ---- the unit's declarations (Draw__16CB3TrafficSystemFi.cpp:41-248), the dropped tail's only (func_003090A0,
// kXAxisVector / kYAxisVector, RenderVehicle, EVehicleLOD, UnkStruct_003078F0_rp) left out
void b3guest_qsort(void *, unsigned int, unsigned int, int (*)(const void *, const void *));
#define b3guest_qsort (b3host::guest_fn<decltype(b3guest_qsort), 0x00125338u>::call)   // decomp2host: guest call

int func_00309070(const void *, const void *);
#define func_00309070 (b3host::guest_fn_direct<decltype(func_00309070), 0x00309070u, &::b3gen_00309070>::call)   // decomp2host: guest call
   // [L] _CompareVehicleDistanceQSortCallback (B3O0PCH order)
int func_00309040(const void *, const void *);
#define func_00309040 (b3host::guest_fn_direct<decltype(func_00309040), 0x00309040u, &::b3gen_00309040>::call)   // decomp2host: guest call
   // [L] _CompareCrashingVehicleDistanceQSortCallback
int func_00309010(const void *, const void *);
#define func_00309010 (b3host::guest_fn_direct<decltype(func_00309010), 0x00309010u, &::b3gen_00309010>::call)   // decomp2host: guest call
   // [L] _CompareVehicleTypesQSortCallback
int func_00308FE0(const void *, const void *);
#define func_00308FE0 (b3host::guest_fn_direct<decltype(func_00308FE0), 0x00308FE0u, &::b3gen_00308FE0>::call)   // decomp2host: guest call
   // [L] _CompareCrashingVehicleTypesQSortCallback

struct CB3StreamedTrackLODAndCollisionData;
class CB3StreamedTrack {
public:
    void ForEveryUnitInSafeArea(void (*)(CB3StreamedTrackLODAndCollisionData *, int, void *), void *);
    bool IsUnitVisibleToMainCamera(int);
};
void func_00309390(CB3StreamedTrackLODAndCollisionData *, int, void *);
#define func_00309390 (b3host::guest_fn_direct<decltype(func_00309390), 0x00309390u, &::b3gen_00309390>::call)   // decomp2host: guest call
   // [L] _safeUnitCallback
struct CGtIrradianceMap;
// [G] stand-in: retail passes the CGtV3d argument's address with no copy (b119p copies a by-value class argument)
void GetIrradiance__16CB3StreamedTrackFiQ29GtMathPs26CGtV3dP16CGtIrradianceMapf(CB3StreamedTrack *, int, const CGtV3d &, CGtIrradianceMap *, ps2f);
#define GetIrradiance__16CB3StreamedTrackFiQ29GtMathPs26CGtV3dP16CGtIrradianceMapf (b3host::guest_fn_direct<decltype(GetIrradiance__16CB3StreamedTrackFiQ29GtMathPs26CGtV3dP16CGtIrradianceMapf), 0x00301340u, &::b3gen_00301340>::call)   // decomp2host: guest call

struct CB3VehicleEssentialParams;
struct CB3VehicleParams;
class CB3VehicleRenderer {
public:
    void FrustumTestUndamagedVehicle(CB3VehicleEssentialParams *);
    void FrustumTestDamagedVehicle(CB3VehicleEssentialParams *, CB3VehicleParams *);
    void BeginVehicleRendering();
    void EndVehicleRendering();
};
#define gVehicleRenderer (b3host::guest_global<CB3VehicleRenderer>(0x0067D490u))   // decomp2host T4: guest global
class CB3TrafficVehicle;
class CB3EffectsManager {
public:
    void RenderTrafficImmediateEffects(CB3TrafficVehicle *);
    void AddTrafficCorona(CGtV3d, CGtV3d, CGtV3d, CGtV3d, ps2f);
    unsigned char pad_0[0x100];
};
#define D_01D9D200 (b3host::guest_global<CB3EffectsManager>(0x01D9D200u))   // decomp2host T4: guest global

struct CGtAxisAlignedBox { CGtV3d field_0; CGtV3d field_10; };   // [C] name (E map); [L] upper / lower corner (compare senses)
struct UnkStruct_003078F0_vd {                    // [G] traffic vehicle data (vehicle-type table entry)
    unsigned char pad_0[0xC];
    signed char field_C;                          // body matrix count
    signed char field_D;                          // wheel count
    unsigned char pad_E[0x6];
    ps2f field_14;                               // bounding radius
    ps2f field_18;                               // wheel radius
    unsigned char pad_1C[0xB80 - 0x1C];
    CGtMatrix3x4 field_B80[6];                    // wheel matrices
    CGtMatrix3x4 field_D00[0x1C];                 // body matrices
    unsigned char pad_1400[0x16C0 - 0x1400];
    b3host::gp<unsigned char> field_16C0;
    unsigned char pad_16C4[4];
    signed char field_16C8;
};
struct UnkStruct_003078F0_vd2 {                   // [G] same object seen through the source-data pointer
    unsigned char pad_0[0x14];
    ps2f field_14;
    unsigned char pad_18[0xE80 - 0x18];
    CGtAxisAlignedBox field_E80;
};
class CB3TrafficVehicle {                         // [C] name (RenderTrafficImmediateEffects' parameter); stride 0x180
public:
    unsigned char pad_0[0x70];
    CGtMatrix3x4 field_70;                        // start of the CB3VehicleEssentialParams (+0x70)
    b3host::gp<UnkStruct_003078F0_vd2> field_B0;
    unsigned char pad_B4[0x10];
    ps2f field_C4;                               // [G] wheel spin speed
    unsigned char pad_C8[2];
    signed char field_CA;                         // streamed-track unit
    signed char field_CB;                         // frustum result
    unsigned char field_CC[0x5C];                 // irradiance map
    ps2f field_128;                              // [G] wheel spin angle
    unsigned char pad_12C[4];
    ps2f field_130;                              // [G] steer angle
    unsigned char pad_134[0x3D];
    unsigned char field_171;
    unsigned char pad_172[2];
    unsigned char field_174;                      // flags: bit 0 active, bit 2 crashing
    unsigned char pad_175;
    unsigned char field_176;                      // vehicle type
    unsigned char pad_177[3];
    unsigned char field_17A;                      // flags: bit 1 camera inside
    unsigned char pad_17B[5];
};
struct UnkStruct_003078F0_cm { b3host::ps2_ulong field_0; };   // [L] CB3PlayerCameraManager (Revenge `this` of the inline)
struct UnkStruct_003078F0_ph {                    // [G] crashing traffic physics
    unsigned char pad_0[0x204];
    b3host::gp<CGtMatrix3x4> field_204;
    unsigned char pad_208[0x1360 - 0x208];
    unsigned char field_1360[0x30];               // CB3VehicleEssentialParams
    CGtV3d field_1390;
    unsigned char pad_13A0[0x1A];
    signed char field_13BA;
    signed char field_13BB;
    unsigned char pad_13BC[0x24];
    unsigned char field_13E0[0x4A0];              // CB3VehicleParams
    int field_1880;
    unsigned char pad_1884[0x2402 - 0x1884];
    unsigned char field_2402;
};
class CSortedTrafficVehicle {                     // [C] name (B3O0PCH operator=); 12 bytes
public:
    b3host::gp<CB3TrafficVehicle> field_0;
    ps2f field_4;                                // squared distance
    signed char field_8;                          // LOD
    signed char field_9;                          // vehicle type
};
struct UnkStruct_003078F0_cr { b3host::gp<UnkStruct_003078F0_ph> field_0; ps2f field_4; int field_8; int field_C; };
class CDrawnTrafficCache {                        // [C] name; lives in the scratchpad (0x70002000)
public:
    unsigned char TestPosition(CGtV3d);
    // [C] name/size: B3O0PCH 0x3373C0 (0x78); inlined
    bool IsUnitVisibleToMainCamera(int lnUnit)
    {
        for (int i = 0; i < field_9B0; i++) {
            if (field_980[i] == lnUnit) return field_9A4[i];
        }
        return false;
    }
    CSortedTrafficVehicle field_0[64];
    int field_300;
    CSortedTrafficVehicle field_304[16];
    int field_3C4;
    UnkStruct_003078F0_cr field_3C8[64];
    int field_7C8;
    unsigned char pad_7CC[0x980 - 0x7CC];
    int field_980[9];
    bool field_9A4[12];
    int field_9B0;
};
struct UnkStruct_003078F0_lt { unsigned char pad_0[0x10]; unsigned char field_10[4]; unsigned char field_14; };
struct UnkStruct_003078F0_tl { b3host::gp<UnkStruct_003078F0_lt> field_0; unsigned char pad_4[0x10]; unsigned char field_14; unsigned char pad_15[3]; };
struct UnkStruct_003078F0_co { CGtV3d field_0; CGtV3d field_10; };
struct UnkStruct_003078F0_td {
    unsigned char pad_0[0x38];
    int field_38;
    unsigned char pad_3C[0xAC - 0x3C];
    b3host::gp<UnkStruct_003078F0_co> field_AC;
    int field_B0;
};
struct UnkStruct_003078F0_cam { unsigned char pad_0[0x20]; CGtV3d field_20; };
struct UnkStruct_003078F0_g { unsigned char pad_0[0x68]; b3host::gp<UnkStruct_003078F0_cam> field_68; unsigned char pad_6C[0x24]; ps2f field_90; };
#define D_00666270 (b3host::guest_global<b3host::gp<UnkStruct_003078F0_g>>(0x00666270u))   // decomp2host T4: guest global
#define D_00665F25 (b3host::guest_global<unsigned char>(0x00665F25u))   // decomp2host T4: guest global
#define D_00665F3C (b3host::guest_global<ps2f>(0x00665F3Cu))   // decomp2host T4: guest global
#define D_00665F40 (b3host::guest_global<ps2f>(0x00665F40u))   // decomp2host T4: guest global
#define D_0064517C (b3host::guest_global<int>(0x0064517Cu))   // decomp2host T4: guest global
#define D_00522660 (&b3host::guest_global<unsigned char>(0x00522660u))   // decomp2host T4: guest array
#define D_004EE040 (&b3host::guest_global<unsigned char>(0x004EE040u))   // decomp2host T4: guest array
#define D_004C4980 (b3host::guest_global<CGtV3d>(0x004C4980u))   // decomp2host T4: guest global
#define D_004C4990 (b3host::guest_global<CGtV3d>(0x004C4990u))   // decomp2host T4: guest global
#define D_004C49A0 (b3host::guest_global<CGtV3d>(0x004C49A0u))   // decomp2host T4: guest global
#define D_004C49B0 (b3host::guest_global<CGtV3d>(0x004C49B0u))   // decomp2host T4: guest global
#define D_004C49C0 (b3host::guest_global<CGtV3d>(0x004C49C0u))   // decomp2host T4: guest global

class CB3TrafficSystem {
public:
    void DrawLite(int, bool);   // the unit's Draw(int) without lines 382-427; bool: run the corona loops
    b3host::gp<UnkStruct_003078F0_td> field_0;
    unsigned char pad_4[0x117CC - 4];
    UnkStruct_003078F0_tl field_117CC[0xA9];
    unsigned char pad_127A4[0x2C];                // the lights table ends at 0x127A4; the vehicles start at 0x127D0
    CB3TrafficVehicle field_127D0[0xFE];          // 254 x 0x180 = 0x17D00 [C] the matched constructor
    unsigned char pad_2A4D0[0x343F0 - 0x2A4D0];   // [0x160] put field_343F0 at 0x337D0 (retail 0x3082D4 reads 0x343F0)
    b3host::gp<UnkStruct_003078F0_vd> field_343F0[0x20];
    unsigned char pad_34470[0x35C24 - 0x34470];
    b3host::split_array<unsigned char[0xFE], 6, 8> field_35C24;
    unsigned char pad_36414[0];
};

#define TS_U8(o) (*b3host::pcast<unsigned char>((b3host::pcast<char>(this) + (o))))
#define TS_U32(o) (*b3host::pcast<unsigned int>((b3host::pcast<char>(this) + (o))))

// ---- the unit's member calls (Draw__16CB3TrafficSystemFi.cpp:503-512, RenderVehicle's left out)
inline auto CB3StreamedTrack::ForEveryUnitInSafeArea(void (*p0)(CB3StreamedTrackLODAndCollisionData*, int, void*), void* p1) -> decltype(ForEveryUnitInSafeArea(p0, p1)) { return b3host::call_direct<decltype(ForEveryUnitInSafeArea(p0, p1)), 0x00301220u, &::b3gen_00301220>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // ForEveryUnitInSafeArea__16CB3StreamedTrackFPFP35CB3StreamedTrackLODAndCollisionDataiPv_vPv
inline auto CB3StreamedTrack::IsUnitVisibleToMainCamera(int p0) -> decltype(IsUnitVisibleToMainCamera(p0)) { return b3host::call_direct<decltype(IsUnitVisibleToMainCamera(p0)), 0x0021CFF0u, &::b3gen_0021CFF0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // IsUnitVisibleToMainCamera__16CB3StreamedTrackFi
inline auto CB3EffectsManager::AddTrafficCorona(GtMathPs2::CGtV3d p0, GtMathPs2::CGtV3d p1, GtMathPs2::CGtV3d p2, GtMathPs2::CGtV3d p3, b3host::ps2f p4) -> decltype(AddTrafficCorona(p0, p1, p2, p3, p4)) { return b3host::call_direct<decltype(AddTrafficCorona(p0, p1, p2, p3, p4)), 0x00256FD0u, &::b3gen_00256FD0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1), b3host::stub_arg<decltype(p2)>(p2), b3host::stub_arg<decltype(p3)>(p3), b3host::stub_arg<decltype(p4)>(p4)); }   // AddTrafficCorona__17CB3EffectsManagerFQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3dQ29GtMathPs26CGtV3df
inline auto CB3EffectsManager::RenderTrafficImmediateEffects(CB3TrafficVehicle* p0) -> decltype(RenderTrafficImmediateEffects(p0)) { return b3host::call_direct<decltype(RenderTrafficImmediateEffects(p0)), 0x002621A0u, &::b3gen_002621A0>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // RenderTrafficImmediateEffects__17CB3EffectsManagerFP17CB3TrafficVehicle
inline auto CB3VehicleRenderer::EndVehicleRendering() -> decltype(EndVehicleRendering()) { return b3host::call_direct<decltype(EndVehicleRendering()), 0x002204C0u, &::b3gen_002204C0>(b3host::ptr_arg(this)); }   // EndVehicleRendering__18CB3VehicleRendererFv
inline auto CB3VehicleRenderer::BeginVehicleRendering() -> decltype(BeginVehicleRendering()) { return b3host::call_direct<decltype(BeginVehicleRendering()), 0x00220540u, &::b3gen_00220540>(b3host::ptr_arg(this)); }   // BeginVehicleRendering__18CB3VehicleRendererFv
inline auto CB3VehicleRenderer::FrustumTestDamagedVehicle(CB3VehicleEssentialParams* p0, CB3VehicleParams* p1) -> decltype(FrustumTestDamagedVehicle(p0, p1)) { return b3host::call_direct<decltype(FrustumTestDamagedVehicle(p0, p1)), 0x00220170u, &::b3gen_00220170>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // FrustumTestDamagedVehicle__18CB3VehicleRendererFP25CB3VehicleEssentialParamsP16CB3VehicleParams
inline auto CB3VehicleRenderer::FrustumTestUndamagedVehicle(CB3VehicleEssentialParams* p0) -> decltype(FrustumTestUndamagedVehicle(p0)) { return b3host::call_direct<decltype(FrustumTestUndamagedVehicle(p0)), 0x00220270u, &::b3gen_00220270>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // FrustumTestUndamagedVehicle__18CB3VehicleRendererFP25CB3VehicleEssentialParams
inline auto CDrawnTrafficCache::TestPosition(GtMathPs2::CGtV3d p0) -> decltype(TestPosition(p0)) { return b3host::call_direct<decltype(TestPosition(p0)), 0x00309300u, &::b3gen_00309300>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // TestPosition__18CDrawnTrafficCacheFQ29GtMathPs26CGtV3d

// ---- CB3TrafficSystem::Draw(int), the unit's lines 250-380 / 381 / 428-491 verbatim (the corona loops under lbCoronas)
void CB3TrafficSystem::DrawLite(int lePlayer, bool lbCoronas)
{
    CGtV3d lTLAt(0.0f, 1.0f, 0.0f);
    UnkStruct_003078F0_cam *lpCamera = D_00666270->field_68;
    CGtV3d lCamPos = lpCamera->field_20;
    if (field_0 == 0 || D_00665F25 == 0) return;
    ps2f larLodDistances[2];
    larLodDistances[1] = D_00665F40 * D_00666270->field_90;
    larLodDistances[0] = D_00665F3C * D_00666270->field_90;
    int lePlayerRaceCarIndex = *b3host::pcast<signed char>((D_00522660 + lePlayer * 0x27D0 + 0x12AD50 + 0x19AC));
    larLodDistances[0] = larLodDistances[0] * larLodDistances[0];
    larLodDistances[1] = larLodDistances[1] * larLodDistances[1];
    CDrawnTrafficCache *lpCache = b3host::pcast<CDrawnTrafficCache>(0x70002000);
    CB3StreamedTrack *lpTrack = b3host::pcast<CB3StreamedTrack>((D_00522660 + lePlayer * 0x1CC + 0x12A348));
    lpCache->field_9B0 = 0;
    lpCache->field_300 = 0;
    lpCache->field_3C4 = 0;
    lpCache->field_7C8 = 0;
    lpTrack->ForEveryUnitInSafeArea(func_00309390, lpCache);
    int lnIndex;
    for (lnIndex = 0; lnIndex < lpCache->field_9B0; lnIndex++)
        lpCache->field_9A4[lnIndex] = lpTrack->IsUnitVisibleToMainCamera(lpCache->field_980[lnIndex]);
    ps2f lrMaxDistanceSq = (ps2f)75625;
    for (lnIndex = 0; lnIndex < TS_U8(0x36350 + lePlayerRaceCarIndex); lnIndex++) {
        CB3TrafficVehicle *lpTrafficVehicle = &field_127D0[field_35C24[lePlayerRaceCarIndex][lnIndex]];
        if (!(lpTrafficVehicle->field_174 & 1)) continue;
        ps2f lrDistanceSq = (lpTrafficVehicle->field_70.mPos - lCamPos).GetSquaredLength();
        if (!(lrDistanceSq <= lrMaxDistanceSq) && !(lpTrafficVehicle->field_174 & 4)) continue;
        signed char leVehicleLOD;
        if (lrDistanceSq <= larLodDistances[1]) {
            if (lrDistanceSq <= larLodDistances[0]) leVehicleLOD = 2;
            else leVehicleLOD = 1;
        } else {
            leVehicleLOD = 0;
        }
        if (!(lpTrafficVehicle->field_174 & 4)) {
            lpTrafficVehicle->field_CA = lpCache->TestPosition(lpTrafficVehicle->field_70.mPos);
            if (!lpCache->IsUnitVisibleToMainCamera(lpTrafficVehicle->field_CA)) continue;
        } else {
            lpTrafficVehicle->field_CA = lpCache->TestPosition(lpTrafficVehicle->field_70.mPos);
        }
        gVehicleRenderer.FrustumTestUndamagedVehicle(b3host::pcast<CB3VehicleEssentialParams>(&lpTrafficVehicle->field_70));
        if (lpTrafficVehicle->field_CB == 0) continue;
        bool lbCameraInside = false;
        UnkStruct_003078F0_cm *lpCameraManager = b3host::pcast<UnkStruct_003078F0_cm>((D_004EE040 + lePlayer * 0xBB0 + 0x29980));
        if ((lpCameraManager->field_0 & 4) && lpTrafficVehicle->field_CB == 1) {
            UnkStruct_003078F0_vd2 *lpData = lpTrafficVehicle->field_B0;
            ps2f lrRadiusSquared = lpData->field_14 * lpData->field_14;
            if (lrDistanceSq < lrRadiusSquared) {
                CGtAxisAlignedBox lBBox = lpData->field_E80;
                CGtMatrix3x4 lInverseMatrix = lpTrafficVehicle->field_70;
                lInverseMatrix.Invert();
                CGtV3d lTransformedPoint = TransformPoint(lInverseMatrix, lCamPos);
                lbCameraInside = lTransformedPoint.X() >= lBBox.field_10.X() && lTransformedPoint.Y() >= lBBox.field_10.Y() &&
                    lTransformedPoint.Z() >= lBBox.field_10.Z() && lTransformedPoint.X() <= lBBox.field_0.X() &&
                    lTransformedPoint.Y() <= lBBox.field_0.Y() && lTransformedPoint.Z() <= lBBox.field_0.Z();
            }
        }
        if (lbCameraInside) {
            lpTrafficVehicle->field_17A |= 2;
        } else {
            if (lpTrafficVehicle->field_174 & 4) {
                if (lpCache->field_3C4 < 16) {
                    lpCache->field_304[lpCache->field_3C4].field_8 = leVehicleLOD;
                    lpCache->field_304[lpCache->field_3C4].field_0 = lpTrafficVehicle;
                    lpCache->field_304[lpCache->field_3C4].field_4 = lrDistanceSq;
                    lpCache->field_304[lpCache->field_3C4].field_9 = lpTrafficVehicle->field_176;
                    lpCache->field_3C4++;
                }
            } else if (lpCache->field_300 < 64) {
                lpCache->field_0[lpCache->field_300].field_8 = leVehicleLOD;
                lpCache->field_0[lpCache->field_300].field_0 = lpTrafficVehicle;
                lpCache->field_0[lpCache->field_300].field_4 = lrDistanceSq;
                lpCache->field_0[lpCache->field_300].field_9 = lpTrafficVehicle->field_176;
                lpCache->field_300++;
            }
            lpTrafficVehicle->field_17A &= ~2;
        }
    }
    ps2f lrFarDistanceSq = larLodDistances[1];
    for (lnIndex = 0; lnIndex < D_0064517C; lnIndex++) {
        UnkStruct_003078F0_ph *lpPhysics = (b3host::pcast<b3host::gp<UnkStruct_003078F0_ph>>((D_00522660 + 0x122A10)))[lnIndex];
        ps2f lrDistanceSq = (lpPhysics->field_204->mPos - lCamPos).GetSquaredLength();
        if (!(lrDistanceSq <= lrMaxDistanceSq)) continue;
        int leVehicleLOD;
        if (lrDistanceSq <= lrFarDistanceSq) {
            if (lrDistanceSq <= larLodDistances[0]) leVehicleLOD = 2;
            else leVehicleLOD = 1;
        } else {
            leVehicleLOD = 0;
        }
        lpPhysics->field_13BA = lpCache->TestPosition(lpPhysics->field_1390);
        if (!lpCache->IsUnitVisibleToMainCamera(lpPhysics->field_13BA)) continue;
        gVehicleRenderer.FrustumTestDamagedVehicle(b3host::pcast<CB3VehicleEssentialParams>(lpPhysics->field_1360), b3host::pcast<CB3VehicleParams>(lpPhysics->field_13E0));
        if (lpPhysics->field_13BB == 0 && lpPhysics->field_2402 == 0) continue;
        if (lpCache->field_7C8 < 64) {
            lpCache->field_3C8[lpCache->field_7C8].field_8 = leVehicleLOD;
            lpCache->field_3C8[lpCache->field_7C8].field_0 = lpPhysics;
            lpCache->field_3C8[lpCache->field_7C8].field_4 = lrDistanceSq;
            lpCache->field_3C8[lpCache->field_7C8].field_C = lpPhysics->field_1880;
            lpCache->field_7C8++;
        }
    }
    b3guest_qsort(lpCache->field_304, lpCache->field_3C4, 0xC, func_00309070);
    b3guest_qsort(lpCache->field_0, lpCache->field_300, 0xC, func_00309070);
    b3guest_qsort(lpCache->field_3C8, lpCache->field_7C8, 0x10, func_00309040);
    if (lpCache->field_3C4 > 8) lpCache->field_3C4 = 8;
    if (lpCache->field_300 > 32 - lpCache->field_3C4) lpCache->field_300 = 32 - lpCache->field_3C4;
    if (lpCache->field_7C8 > 32) lpCache->field_7C8 = 32;
    for (lnIndex = 0; lnIndex < lpCache->field_3C4; lnIndex++)
        lpCache->field_0[lnIndex + lpCache->field_300] = lpCache->field_304[lnIndex];
    lpCache->field_300 += lpCache->field_3C4;
    b3guest_qsort(lpCache->field_0, lpCache->field_300, 0xC, func_00309010);
    b3guest_qsort(lpCache->field_3C8, lpCache->field_7C8, 0x10, func_00308FE0);
    b3host::gp<CB3TrafficVehicle> lapDrawnNonCrashing[32];
    b3host::GuestLocalArray<signed char, (32)> b3_esc_laeDrawnNonCrashingLODs; signed char (&laeDrawnNonCrashingLODs)[32] = *b3_esc_laeDrawnNonCrashingLODs; /* decomp2host T31: escapes into guest memory */
    UnkStruct_003078F0_ph *lapDrawnCrashing[32];
    b3host::GuestLocalArray<signed char, (32)> b3_esc_laeDrawnCrashingLODs; signed char (&laeDrawnCrashingLODs)[32] = *b3_esc_laeDrawnCrashingLODs; /* decomp2host T31: escapes into guest memory */
    int lnNumNonCrashingDrawnVehicles = lpCache->field_300;
    for (lnIndex = 0; lnIndex < lnNumNonCrashingDrawnVehicles; lnIndex++) {
        CB3TrafficVehicle *lpTrafficVehicle = lpCache->field_0[lnIndex].field_0;
        lapDrawnNonCrashing[lnIndex] = lpTrafficVehicle;
        laeDrawnNonCrashingLODs[lnIndex] = lpCache->field_0[lnIndex].field_8;
        GetIrradiance__16CB3StreamedTrackFiQ29GtMathPs26CGtV3dP16CGtIrradianceMapf(lpTrack, lpTrafficVehicle->field_CA,
            lpTrafficVehicle->field_70.mPos, b3host::pcast<CGtIrradianceMap>(lpTrafficVehicle->field_CC), lpTrafficVehicle->field_B0->field_14);
    }
    int lnNumCrashingDrawnVehicles = lpCache->field_7C8;
    for (lnIndex = 0; lnIndex < lnNumCrashingDrawnVehicles; lnIndex++) {
        lapDrawnCrashing[lnIndex] = lpCache->field_3C8[lnIndex].field_0;
        laeDrawnCrashingLODs[lnIndex] = lpCache->field_3C8[lnIndex].field_8;
    }
    (void)laeDrawnNonCrashingLODs;   // read only by the dropped RenderVehicle loops
    (void)laeDrawnCrashingLODs;
    gVehicleRenderer.BeginVehicleRendering();
    // the unit's lines 382-427 dropped (the params block's memset and fill, both RenderVehicle loops; see the head).
    for (lnIndex = lnNumNonCrashingDrawnVehicles - 1; lnIndex >= 0; lnIndex--) {
        hot::charge(B3HOT_COST(0x003090A0u));   // lWheelSpinMatrix
        hot::charge(B3HOT_COST(0x003090A0u));   // lWheelRevSpinMatrix
        hot::charge(B3HOT_COST(0x003090A0u));   // lSteerMatrix
        hot::charge(B3HOT_COST(0x0021E6F0u));   // RenderVehicle
    }
    for (lnIndex = lnNumCrashingDrawnVehicles - 1; lnIndex >= 0; lnIndex--)
        hot::charge(B3HOT_COST(0x0021E6F0u));   // RenderVehicle
    gVehicleRenderer.EndVehicleRendering();
    for (lnIndex = 0; lnIndex < lnNumNonCrashingDrawnVehicles; lnIndex++)
        D_01D9D200.RenderTrafficImmediateEffects(b3host::pcast<CB3TrafficVehicle>(&lapDrawnNonCrashing[lnIndex]->field_70));
    for (lnIndex = lnNumCrashingDrawnVehicles - 1; lnIndex >= 0; lnIndex--)
        D_01D9D200.RenderTrafficImmediateEffects(b3host::pcast<CB3TrafficVehicle>(lapDrawnCrashing[lnIndex]->field_1360));
    if (!lbCoronas) {   // AddTrafficCorona is pass 2's skip: the loops below change nothing but the virtual time (see
        // the head): the same loop bounds and the same flag walk, reads only, one AddTrafficCorona row cost per call
        for (int lnTL = 0; lnTL < field_0->field_38; lnTL++)
            for (int lnC = 0; lnC < field_117CC[lnTL].field_0->field_14; lnC++) hot::charge(B3HOT_COST(0x00256FD0u));
        unsigned int lx32F = 1;
        int lnW = 0;
        unsigned int lx32U = TS_U32(0x36320);
        for (int lnC = 0; lnC < field_0->field_B0; lnC++) {
            if (~lx32U & lx32F) hot::charge(B3HOT_COST(0x00256FD0u));
            if (lx32F < 0x7F000000) {
                lx32F <<= 1;
            } else {
                lnW++;
                lx32U = TS_U32(0x36320 + lnW * 4);
                lx32F = 1;
            }
        }
        return;
    }
    int lnTLIndex;
    for (lnTLIndex = 0; lnTLIndex < field_0->field_38; lnTLIndex++) {
        UnkStruct_003078F0_tl *lpTrafficLight = &field_117CC[lnTLIndex];
        CGtV3d lTLColour;
        CGtV3d lTLPosOffset;
        switch (lpTrafficLight->field_14) {
        case 0:
            lTLColour = D_004C49A0;
            lTLPosOffset = D_004C49C0;
            break;
        case 2:
            lTLColour = D_004C4980;
            lTLPosOffset = D_004C49B0;
            break;
        default:
        case 1:
            lTLColour = D_004C4990;
            lTLPosOffset.Zero();
            break;
        }
        for (int lnTLCoronaIndex = 0; lnTLCoronaIndex < lpTrafficLight->field_0->field_14; lnTLCoronaIndex++) {
            int lnCoronaIndex = lpTrafficLight->field_0->field_10[lnTLCoronaIndex];
            if (TS_U8(0x363BA) == 0) {
                CGtV3d lCross = CrossProduct(lTLAt, field_0->field_AC[lnCoronaIndex].field_10 * -1.0f);
                if (lpTrafficLight->field_14 == 2) lTLPosOffset = lCross * -0.5f;
                else if (lpTrafficLight->field_14 == 0) lTLPosOffset = lCross * 0.5f;
            }
            b3host::GuestLocal<CGtV3d> b3_esc_lColour(b3host::copy_init, lTLColour); CGtV3d &lColour = *b3_esc_lColour; /* decomp2host T31: escapes into guest memory */
            b3host::GuestLocal<CGtV3d> b3_esc_lDir(b3host::copy_init, field_0->field_AC[lnCoronaIndex].field_10 * -1.0f); CGtV3d &lDir = *b3_esc_lDir; /* decomp2host T31: escapes into guest memory */
            b3host::GuestLocal<CGtV3d> b3_esc_lPos(b3host::copy_init, field_0->field_AC[lnCoronaIndex].field_0 + lTLPosOffset); CGtV3d &lPos = *b3_esc_lPos; /* decomp2host T31: escapes into guest memory */
            b3host::GuestLocal<CGtV3d> b3_esc_lToCamera(b3host::copy_init, lPos - lpCamera->field_20); CGtV3d &lToCamera = *b3_esc_lToCamera; /* decomp2host T31: escapes into guest memory */
            ps2f lrDistance = lToCamera.NormaliseGetLength();
            D_01D9D200.AddTrafficCorona(lToCamera, lDir, lPos, lColour, 1.5f + 0.004f * lrDistance);
        }
    }
    unsigned int lx32Flag = 1;
    int w = 0;
    CGtV3d lUColour = D_004C49A0;
    CGtV3d lUPosOffset = D_004C49C0;
    unsigned int lx32UnassignedCorona = TS_U32(0x36320);
    for (int lnCoronaIndex = 0; lnCoronaIndex < field_0->field_B0; lnCoronaIndex++) {
        if (~lx32UnassignedCorona & lx32Flag) {
            if (TS_U8(0x363BA) == 0)
                lUPosOffset = CrossProduct(lTLAt, field_0->field_AC[lnCoronaIndex].field_10 * -1.0f) * 0.5f;
            b3host::GuestLocal<CGtV3d> b3_esc_lColour(b3host::copy_init, lUColour); CGtV3d &lColour = *b3_esc_lColour; /* decomp2host T31: escapes into guest memory */
            b3host::GuestLocal<CGtV3d> b3_esc_lDir(b3host::copy_init, field_0->field_AC[lnCoronaIndex].field_10 * -1.0f); CGtV3d &lDir = *b3_esc_lDir; /* decomp2host T31: escapes into guest memory */
            b3host::GuestLocal<CGtV3d> b3_esc_lPos(b3host::copy_init, field_0->field_AC[lnCoronaIndex].field_0 + lUPosOffset); CGtV3d &lPos = *b3_esc_lPos; /* decomp2host T31: escapes into guest memory */
            b3host::GuestLocal<CGtV3d> b3_esc_lToCamera(b3host::copy_init, lPos - lpCamera->field_20); CGtV3d &lToCamera = *b3_esc_lToCamera; /* decomp2host T31: escapes into guest memory */
            ps2f lrDistance = lToCamera.NormaliseGetLength();
            D_01D9D200.AddTrafficCorona(lToCamera, lDir, lPos, lColour, 1.5f + 0.004f * lrDistance);
        }
        if (lx32Flag < 0x7F000000) {
            lx32Flag <<= 1;
        } else {
            w++;
            lx32UnassignedCorona = TS_U32(0x36320 + w * 4);
            lx32Flag = 1;
        }
    }
}

#undef TS_U8
#undef TS_U32

}  // namespace tdl

// ---- the hook ----
constexpr b3host::gaddr kDraw = 0x003078F0u;              // CB3TrafficSystem::Draw(this, lePlayer)
constexpr b3host::gaddr kRenderVehicle = 0x0021E6F0u;     // pass 1's leaf (native_render.cpp kLeaves)
constexpr b3host::gaddr kAddTrafficCorona = 0x00256FD0u;  // pass 2's fx leaf
constexpr std::uint32_t kParamsLo = 0x363C0u, kParamsHi = 0x37400u;   // the params block (UnkStruct_003078F0_rp, 0x1040 bytes)

int g_lite = 0, g_mask = 0;                 // the switches as read
HookEntry g_next = nullptr;                 // the layer below (MASK's pass-through)
const HookTable* g_table = nullptr;         // the process table (corona check)
HookEntry g_fx_top = nullptr;               // what ran at 0x256FD0 at the install when it was pass 2's skip, else null
bool g_coronas = true;                      // this call: run the corona loops
std::uint32_t g_ts = 0;                     // the last TS seen (masked)
std::atomic<std::uint64_t> g_calls{0}, g_corona_runs{0}, g_corona_drops{0};

int env01(const char* name) {
    const char* e = std::getenv(name);
    return e && std::strcmp(e, "1") == 0 ? 1 : 0;
}

// the first call / a new TS: the params block into the RAM-hash mask, one line
void note_ts(std::uint32_t ts) {
    if (ts == g_ts) [[likely]] return;
    g_ts = ts;
    const std::uint32_t lo = ts + kParamsLo, hi = ts + kParamsHi;
    ram_hash_ignore_add(lo, hi);
    std::printf("TDLITE: TS at 0x%08X, masked [0x%08X,0x%08X) (B3NATIVE_TRAFFICDRAW_LITE %d, _MASK %d)\n", unsigned(ts),
                unsigned(lo), unsigned(hi), g_lite, g_mask);
    std::fflush(stdout);
}

void lite_wrapper(b3host::gp<void> self, int a0) { self.cast<tdl::CB3TrafficSystem>()->DrawLite(a0, g_coronas); }

// B3NATIVE_TRAFFICDRAW_LITE=1
void lite_entry(const b3host::CallArgs& a, b3host::CallResult& r) {
    g_calls.fetch_add(1, std::memory_order_relaxed);
    note_ts(a.gpr[0].w[0]);
    g_coronas = !(g_fx_top && g_table->top(kAddTrafficCorona) == g_fx_top);
    (g_coronas ? g_corona_runs : g_corona_drops).fetch_add(1, std::memory_order_relaxed);
    b3host::native_entry<&lite_wrapper>(a, r);
}

// B3NATIVE_TRAFFICDRAW_LITE_MASK=1: Draw as it is, TS noted
void mask_entry(const b3host::CallArgs& a, b3host::CallResult& r) {
    g_calls.fetch_add(1, std::memory_order_relaxed);
    note_ts(a.gpr[0].w[0]);
    g_next(a, r);
}

struct ReportTd {
    ~ReportTd() {
        if (g_lite)
            std::printf("native_render: TRAFFICDRAW_LITE 0x%08X CB3TrafficSystem::Draw ran lite %llu calls (coronas run %llu, dropped %llu)\n",
                        unsigned(kDraw), (unsigned long long)g_calls.load(), (unsigned long long)g_corona_runs.load(),
                        (unsigned long long)g_corona_drops.load());
        else
            std::printf("native_render: TRAFFICDRAW_LITE_MASK 0x%08X CB3TrafficSystem::Draw passed through %llu calls\n", unsigned(kDraw),
                        (unsigned long long)g_calls.load());
    }
};
std::unique_ptr<ReportTd> g_report_td;

// the owner of the top hook at `a` (empty: none / no hook)
std::string top_owner(const HookTable& hooks, b3host::gaddr a) {
    const std::vector<HookTable::Link> c = hooks.chain(a);
    return c.size() > 1 ? c.back().owner : std::string();
}

}  // namespace
}  // namespace b3native

// from b3nm_render_install (native_render.cpp declares it at its one call), after pass 1 / pass 2. false: nothing
// installed.
bool b3nm_tdlite_install(b3native::HookTable& hooks) {
    using namespace b3native;
    int lite = env01("B3NATIVE_TRAFFICDRAW_LITE");
    const int mask = env01("B3NATIVE_TRAFFICDRAW_LITE_MASK");
    if (!lite && !mask) return false;
    if (!hooks.has_row(kDraw) || !hooks.has_row(kRenderVehicle) || !hooks.has_row(kAddTrafficCorona)) {
        std::fprintf(stderr, "native_render: 0x%08X / 0x%08X / 0x%08X: no native row: TRAFFICDRAW_LITE off\n", unsigned(kDraw),
                     unsigned(kRenderVehicle), unsigned(kAddTrafficCorona));
        return false;
    }
    if (lite && top_owner(hooks, kRenderVehicle) != "port:native_render") {
        std::fprintf(stderr, "native_render: B3NATIVE_TRAFFICDRAW_LITE refused: render-lite pass 1 does not skip RenderVehicle 0x%08X "
                     "(B3NATIVE_RENDER_LITE / _SET): LITE without it drops the vehicles' params that RenderVehicle would read%s\n",
                     unsigned(kRenderVehicle), mask ? " (B3NATIVE_TRAFFICDRAW_LITE_MASK still on)" : "");
        lite = 0;
        if (!mask) return false;
    }
    g_lite = lite;
    g_mask = mask;
    g_table = &hooks;
    g_fx_top = top_owner(hooks, kAddTrafficCorona) == "port:native_render2" ? hooks.top(kAddTrafficCorona) : nullptr;
    const Hook h{kDraw, HookLayer::kPort, lite ? &lite_entry : &mask_entry, &g_next};
    std::string error;
    if (!hooks.install("port:native_render_tdlite", &h, 1, &error)) {
        std::fprintf(stderr, "native_render: %s: TRAFFICDRAW_LITE off\n", error.c_str());
        g_lite = g_mask = 0;
        return false;
    }
    g_report_td = std::make_unique<ReportTd>();
    if (lite)
        std::printf("native_render: TRAFFICDRAW_LITE 1 (B3NATIVE_TRAFFICDRAW_LITE): CB3TrafficSystem::Draw without its dead tail "
                    "(params block masked in the RAM hash)%s\n",
                    g_fx_top ? "; corona loops dropped while AddTrafficCorona is pass 2's skip" : "; corona loops kept (AddTrafficCorona live)");
    else
        std::printf("native_render: TRAFFICDRAW_LITE_MASK 1 (B3NATIVE_TRAFFICDRAW_LITE_MASK): CB3TrafficSystem::Draw as it is, its "
                    "params block masked in the RAM hash\n");
    std::fflush(stdout);
    return true;
}
