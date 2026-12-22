// native_hot/crashsub.cpp -- native mode, RACER-TWITCH F3: CB3VehiclePhysics::Update
// 0x1CE470 (fn-time's VehiclePhysicsUpdate) as a host function, so crashed vehicles can take the game's own 2-step branch
// offline. The generated function (gen/native_nm/units/Update__17CB3VehiclePhysicsFf.cpp:165-171 / 234-239 / 288-290)
// runs its damping / rest test / UpdateSuspension / CB3CollidingBody::Update twice at dt / 2 only with lb30HzCrash
//   B3NATIVE_CRASH_SUBSTEP_NEAR=<m> (try 25): only for a vehicle whose matrix position
//   B3NATIVE_CRASH_SUBSTEP_GOV=1: not while the Crash Mode governor is over budget
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3live/pileup_gov.h"   // SIXTY-OPT B3NATIVE_CRASH_SUBSTEP_GOV
#include "b3gfx/rmark.h"         // B3VITA_PROF_CTX's wreck count

#include <cstdint>
#include <cstdio>
#include <cstdlib>

// the generated units' guest-ABI wrappers (defined in their own units)
void b3gen_001AC470(b3host::gp<void> self, float a0);
b3host::gp<void> b3gen_001B86A0(b3host::gp<void> a0, b3host::gp<void> a1, int a2, int a3);
void b3gen_001C8870(b3host::gp<void> self, int a0, float a1);
void b3gen_001CAD30(b3host::gp<void> self, float a0);
void b3gen_001CC900(b3host::gp<void> self, float a0);
void b3gen_0027A920(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_0027D240(b3host::gp<void> a0, b3host::gp<void> a1, float a2, int a3);
void b3gen_00333990(b3host::gp<void> a0);
#include "b3/GtMath.h"
#include "b3/GtMathPs2.h"
namespace b3n_crashsub {
inline std::uint64_t g_crash_substepped = 0;   // calls forced into the 2-step branch
inline std::uint64_t g_crash_sub_far = 0, g_crash_sub_gov = 0;   // crashed calls left at 1 step (NEAR / GOV)
using namespace GtMathPs2;

// [G] the grounded-wheel / body test range (retail lbu + bltz + slti 0x21: an int parameter tested 0..32)
static inline bool func_001CE470_inl1(int v, int lo, int hi) { if (v < lo) return false; if (v > hi) return false; return true; }
// [G] |a. b| above the threshold (the level-with-world test, three rows)
static inline bool func_001CE470_inl2(CGtV3d a, CGtV3d b) { return GtMath::Abs(DotProduct(a, b)) > 0.99f; }

class CB3VehiclePhysics;
struct UnkStruct_001CE470_cc4 {     // [G]
    unsigned char pad_0[0x4AC];
    signed char field_4AC[4];       // [G] per-wheel part state (2 damaged, 3 detached)
    unsigned char pad_4B0[0x2];
    signed char field_4B2[8];       // [G] per hinged part state (2 damaged, 3 detached)
    unsigned char pad_4BA[0x16];
    ps2f field_4D0[4];             // [G] per-wheel damage amount
    unsigned char pad_4E0[0xF78 - 0x4E0];
    ps2f field_F78[4];             // [G] per-wheel damage
    unsigned char pad_F88[0x8];
    ps2f field_F90[8];             // [G] per hinged part damage
    unsigned char pad_FB0[0x10];
    ps2f field_FC0[8];             // [G] per hinged part damage threshold
    unsigned char pad_FE0[0x10];
    CGtV4d field_FF0;               // [G] w read
};
struct UnkStruct_001CE470_cc0_40 { unsigned char pad_0[0xC]; signed char field_C; };   // [G] hinged part count
struct UnkStruct_001CE470_cc0 { unsigned char pad_0[0x40]; b3host::gp<UnkStruct_001CE470_cc0_40> field_40; };
struct UnkStruct_001CE470_wheel {   // [G] 0xC0 stride, base veh+0x820
    unsigned char pad_0[0x20];
    CGtV3d field_20;                // [G] wheel axis / normal
    unsigned char pad_30[0x2C];
    ps2f field_5C;                 // [G] wheel spin rate
    unsigned char pad_60[0x50];
    unsigned char field_B0;
    unsigned char pad_B1[0x2];
    unsigned char field_B3;         // [G] on the ground
    unsigned char pad_B4[0xC];
};
struct UnkStruct_001CE470_part { unsigned char pad_0[0x204]; b3host::gp<CGtMatrix3x4> field_204; };   // [L] CB3BodyPartPhysics
struct UnkStruct_001CE470_cam { unsigned char pad_0[0x1B4]; b3host::gp<void> field_1B4; };
struct UnkStruct_D_0051BA88 { b3host::gp<UnkStruct_001CE470_cam> field_0; unsigned char pad_4[0xC]; };
struct UnkStruct_D_01E65499 { unsigned char field_0; unsigned char pad_1[0xF]; };
struct UnkStruct_D_00522680 { ps2f field_0; unsigned char pad_4[0xC]; };
class CB3PhysicsManager;
class CB3SoundCrashManager {
public:
    void PlayCarAlarm(CB3VehiclePhysics * p0);
};
#define D_0051BA88 (b3host::guest_global<UnkStruct_D_0051BA88>(0x0051BA88u))   // decomp2host T4: guest global
#define D_01E65499 (b3host::guest_global<UnkStruct_D_01E65499>(0x01E65499u))   // decomp2host T4: guest global
#define D_00522680 (b3host::guest_global<UnkStruct_D_00522680>(0x00522680u))   // decomp2host T4: guest global
#define D_0051B714 (&b3host::guest_global<unsigned char>(0x0051B714u))   // decomp2host T4: guest array
#define D_0051B788 (&b3host::guest_global<unsigned char>(0x0051B788u))   // decomp2host T4: guest array
#define D_004E1700 (b3host::guest_global<signed char>(0x004E1700u))   // decomp2host T4: guest global
#define D_0055EF70 (b3host::guest_global<CB3PhysicsManager>(0x0055EF70u))   // decomp2host T4: guest global
#define D_01E78510 (b3host::guest_global<CB3SoundCrashManager>(0x01E78510u))   // decomp2host T4: guest global
// [C] names research/retail_names.csv: 0x1B86A0 CB3PhysicsManager::AddBodyPart(CB3VehiclePhysics*, int, EBodyPartType);
// 0x333990 CB3BodyPartPhysics::Detach(); 0x27D240 CB3SoundCrashManager::DetachBodyPart(CGtV3d, float, EVehicleFlyingBit)
// (the CGtV3d passed by address in retail: the queued by-value gap, so const& here [G]).
UnkStruct_001CE470_part * func_001B86A0(CB3PhysicsManager *, CB3VehiclePhysics *, int, int);
#define func_001B86A0 (b3host::guest_fn_direct<decltype(func_001B86A0), 0x001B86A0u, &::b3gen_001B86A0>::call)   // decomp2host: guest call

void func_00333990(UnkStruct_001CE470_part *);
#define func_00333990 (b3host::guest_fn_direct<decltype(func_00333990), 0x00333990u, &::b3gen_00333990>::call)   // decomp2host: guest call

void func_0027D240(CB3SoundCrashManager *, const CGtV3d &, ps2f, int);
#define func_0027D240 (b3host::guest_fn_direct<decltype(func_0027D240), 0x0027D240u, &::b3gen_0027D240>::call)   // decomp2host: guest call


class CB3CollidingBody {
public:
    void Update(ps2f lrTimeStep);

    unsigned char pad_0[0xB0];
    CGtV3dPlus field_B0;            // [G] linear velocity, w = speed
    CGtV3d field_C0;                // [G] velocity direction
    CGtV3d field_D0;                // [G] angular velocity
    CGtV3d field_E0;                // [G] angular momentum
    CGtV3d field_F0;                // [G] force accumulator
    unsigned char pad_100[0x70];
    CGtV3d field_170;               // [G] a body axis tested against the world matrix rows
    unsigned char pad_180[0x10];
    unsigned char field_190;
    unsigned char pad_191[0x73];
    b3host::gp<CGtMatrix3x4> field_204;
    unsigned char pad_208[0x6];
    unsigned char field_20E;        // [G] at rest
    unsigned char pad_20F[0x2];
    unsigned char field_211;
    unsigned char field_212;
    unsigned char pad_213[0x2];
    signed char field_215;
    unsigned char pad_216[0xA];
};

class CB3VehiclePhysics : public CB3CollidingBody {
public:
    void Update(ps2f lrTimeStep);
    void UpdateSub(ps2f lrTimeStep, bool lbForce);   // RACER-TWITCH F3 (Update's copy)
    void UpdateCrashSteering(ps2f lrTimeStep);
    void UpdateSuspension(ps2f lrTimeStep);
    void UpdateHingedPart(int lnPart, ps2f lrTimeStep);

    alignas(alignof(CB3CollidingBody)) unsigned char b3_t42_base_end[0];   // decomp2host T42: no tail-padding reuse
    unsigned char pad_220[0x820 - 0x220];
    UnkStruct_001CE470_wheel field_820[4];
    unsigned char pad_B20[0xCC0 - 0xB20];
    b3host::gp<UnkStruct_001CE470_cc0> field_CC0;
    b3host::gp<UnkStruct_001CE470_cc4> field_CC4;
    unsigned char pad_CC8[0x1168 - 0xCC8];
    unsigned char field_1168;       // [G] all wheels off the ground
    signed char field_1169;         // [G] wheel count
    unsigned char pad_116A;
    unsigned char field_116B;       // [G] crash steering active
    unsigned char pad_116C[0x1354 - 0x116C];
    signed char field_1354;         // [G] frames at rest
};

// [G] a wheel (or the body, field_212) touching within range
static inline bool func_001CE470_inl3(CB3VehiclePhysics * v)
{
    if (v->field_212 && func_001CE470_inl1(v->field_190, 0, 32)) {
        return true;
    }
    int i = v->field_1169;
    while (i-- != 0) {
        if (v->field_820[i].field_B3 && v->field_CC4->field_4AC[i] != 3 && func_001CE470_inl1(v->field_820[i].field_B0, 0, 32)) {
            return true;
        }
    }
    return false;
}

// the generated CB3VehiclePhysics::Update with one change: lbForce (B3NATIVE_CRASH_SUBSTEP=1, a crashed vehicle, dt
// over 1/60) takes the lb30HzCrash 2-step branch without the online flag D_01E65499
void CB3VehiclePhysics::UpdateSub(ps2f lrTimeStep, bool lbForce)
{
    bool lb30HzCrash = false;
    if (D_01E65499.field_0) {
        void * p = D_0051BA88.field_0->field_1B4;
        if (p != 0 && (p == D_0051B714 || p == D_0051B788)) {
            lb30HzCrash = true;
        }
    }
    if (lbForce && !lb30HzCrash) {
        lb30HzCrash = true;
        ++g_crash_substepped;
    }

    bool lbAllWheelsOnGround = true;
    field_1168 = true;
    bool lbAllWheelsOff = true;
    for (int lnWheel = 0; lnWheel < field_1169; lnWheel++) {
        if (field_CC4->field_4AC[lnWheel] != 3) {
            lbAllWheelsOff = false;
            if (field_820[lnWheel].field_B3) {
                field_1168 = false;
            } else {
                lbAllWheelsOnGround = false;
            }
        }
    }
    if (lbAllWheelsOff) {
        lbAllWheelsOnGround = false;
    }

    ps2f lrLinearSpeed = field_B0.Plus();
    ps2f lrAirResistance = -1.0f * (lrLinearSpeed * lrLinearSpeed);
    field_F0 += field_C0 * lrAirResistance;

    for (int lnIndex = 0; lnIndex < field_CC0->field_40->field_C; lnIndex++) {
        if (field_CC4->field_F90[lnIndex] > field_CC4->field_FC0[lnIndex] && b3host::icast<unsigned int>(field_CC4->field_4B2[lnIndex]) < 2) {
            field_CC4->field_4B2[lnIndex] = 2;
        }
        if (field_CC4->field_F90[lnIndex] > 999 && field_CC4->field_4B2[lnIndex] == 2) {
            field_CC4->field_4B2[lnIndex] = 3;
            UnkStruct_001CE470_part * lpPart = func_001B86A0(&D_0055EF70, this, lnIndex, 1);
            if (lpPart != 0) {
                func_00333990(lpPart);
                func_0027D240(&D_01E78510, lpPart->field_204->mPos, 100.0f, lnIndex);
            } else {
                field_CC4->field_4B2[lnIndex] = 2;
            }
        }
    }

    for (int lnWheel = 0; lnWheel < field_1169; lnWheel++) {
        if (field_CC4->field_F78[lnWheel] > 0.3f && b3host::icast<unsigned int>(field_CC4->field_4AC[lnWheel]) < 2) {
            field_CC4->field_4AC[lnWheel] = 2;
        }
        if (field_CC4->field_F78[lnWheel] > 0.5f && field_CC4->field_4AC[lnWheel] == 2 && field_CC4->field_4D0[lnWheel] > 0.05f) {
            field_CC4->field_4AC[lnWheel] = 3;
            UnkStruct_001CE470_part * lpPart = func_001B86A0(&D_0055EF70, this, lnWheel, 0);
            if (lpPart != 0) {
                func_00333990(lpPart);
            } else {
                field_CC4->field_4AC[lnWheel] = 2;
            }
        }
    }

    if (field_116B) {
        if (field_CC4->field_4AC[0] == 0 && field_CC4->field_4AC[1] == 0 && lrLinearSpeed > 5.0f) {
            UpdateCrashSteering(lrTimeStep);
        } else {
            field_116B = false;
        }
    }

    int lnNumSteps;
    if (lb30HzCrash) {
        lnNumSteps = 2;
        lrTimeStep *= 0.5f;
    } else {
        lnNumSteps = 1;
    }
    while (lnNumSteps-- != 0) {
        if (field_211 == 0 && lbAllWheelsOnGround && lrLinearSpeed < 1.0f) {
            field_E0.SetY(field_E0.Y() * 0.95f);
            field_B0.SetGtV3d(field_B0.GtV3d() * 0.95f);
            field_B0.SetPlus(field_B0.Plus() * 0.95f);
        } else if (field_1168) {
            field_E0.SetX(field_E0.X() * 0.99f);
            field_E0.SetY(field_E0.Y() * 0.99f);
            field_E0.SetZ(field_E0.Z() * 0.97f);
        }
        if (lrLinearSpeed < 1.0f && (func_001CE470_inl3(this) || field_20E)) {
            field_E0 = field_E0 * 0.9f;
            field_B0.SetGtV3d(field_B0.GtV3d() * 0.95f);
            field_B0.SetPlus(field_B0.Plus() * 0.95f);
            field_1354++;
            bool lbLevelWithWorld = true;
            if (field_212) {
                CGtV3d lAxis = field_170;
                CGtMatrix3x4 * m = field_204;
                lbLevelWithWorld = func_001CE470_inl2(lAxis, m->mUp) || func_001CE470_inl2(lAxis, m->mAt) || func_001CE470_inl2(lAxis, m->mRight);
            } else {
                for (int lnWheel = 0; lnWheel < field_1169; lnWheel++) {
                    if (field_820[lnWheel].field_B3 && DotProduct(field_204->mUp, field_820[lnWheel].field_20) < 0.98f) {
                        lbLevelWithWorld = false;
                        break;
                    }
                }
            }
            if (lrLinearSpeed < 0.5f && field_D0.GetSquaredLength() < 0.25f && D_00522680.field_0 > field_CC4->field_FF0.W()
                && (lbLevelWithWorld || lbAllWheelsOnGround) && field_1354 > D_004E1700) {
                for (int lnWheel = 0; lnWheel < field_1169; lnWheel++) {
                    field_820[lnWheel].field_5C = 0.0f;
                }
                if (field_215 != 1) {
                    D_01E78510.PlayCarAlarm(this);
                }
                field_20E = true;
            }
        } else {
            field_20E = false;
            field_1354 = 0;
        }
        if (!field_20E) {
            UpdateSuspension(lrTimeStep);
        }
        CB3CollidingBody::Update(lrTimeStep);
    }
    if (lb30HzCrash) {
        lrTimeStep *= 2.0f;
    }
    for (int lnPart = 0; lnPart < field_CC0->field_40->field_C; lnPart++) {
        if (field_CC4->field_4B2[lnPart] == 2) {
            UpdateHingedPart(lnPart, lrTimeStep);
        }
    }
}

}  // namespace b3n_crashsub

// ---- decomp2host: calls to other game functions (b3host::call_guest: native override if enabled, else the original)
#include <cstddef>
#include <utility>
inline auto b3n_crashsub::CB3CollidingBody::Update(b3host::ps2f p0) -> decltype(Update(p0)) { return b3host::call_direct<decltype(Update(p0)), 0x001AC470u, &::b3gen_001AC470>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // Update__16CB3CollidingBodyFf
inline auto b3n_crashsub::CB3VehiclePhysics::UpdateHingedPart(int p0, b3host::ps2f p1) -> decltype(UpdateHingedPart(p0, p1)) { return b3host::call_direct<decltype(UpdateHingedPart(p0, p1)), 0x001C8870u, &::b3gen_001C8870>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // UpdateHingedPart__17CB3VehiclePhysicsFif
inline auto b3n_crashsub::CB3VehiclePhysics::UpdateSuspension(b3host::ps2f p0) -> decltype(UpdateSuspension(p0)) { return b3host::call_direct<decltype(UpdateSuspension(p0)), 0x001CC900u, &::b3gen_001CC900>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // UpdateSuspension__17CB3VehiclePhysicsFf
inline auto b3n_crashsub::CB3VehiclePhysics::UpdateCrashSteering(b3host::ps2f p0) -> decltype(UpdateCrashSteering(p0)) { return b3host::call_direct<decltype(UpdateCrashSteering(p0)), 0x001CAD30u, &::b3gen_001CAD30>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // UpdateCrashSteering__17CB3VehiclePhysicsFf
inline auto b3n_crashsub::CB3SoundCrashManager::PlayCarAlarm(b3n_crashsub::CB3VehiclePhysics* p0) -> decltype(PlayCarAlarm(p0)) { return b3host::call_direct<decltype(PlayCarAlarm(p0)), 0x0027A920u, &::b3gen_0027A920>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0)); }   // PlayCarAlarm__20CB3SoundCrashManagerFP17CB3VehiclePhysics


// CRASH_SUBSTEP_NEAR / _GOV: the switches, read once
struct CrsSelect { float near_m = 0.0f; bool gov = false; };
static const CrsSelect& crs_select() {
    static const CrsSelect c = [] {
        CrsSelect r;
        if (const char* e = std::getenv("B3NATIVE_CRASH_SUBSTEP_NEAR"); e && *e) r.near_m = float(std::atof(e));
        if (!(r.near_m > 0.0f)) r.near_m = 0.0f;
        if (const char* e = std::getenv("B3NATIVE_CRASH_SUBSTEP_GOV"); e && *e) r.gov = *e != '0';
        return r;
    }();
    return c;
}
// a crashed vehicle's forced 2-step branch kept (NEAR: within near_m of the player's car; GOV: the governor not over
// budget)
static bool crs_selected(b3host::gp<void> self) {
    const CrsSelect& c = crs_select();
    if (c.gov && b3live::pileup_gov_over().load(std::memory_order_relaxed)) {
        ++b3n_crashsub::g_crash_sub_gov;
        return false;
    }
    if (c.near_m > 0.0f) {
        constexpr b3host::gaddr kCarList = 0x00522660u + 0x12AD28u;   // car_jerk.h kCarList (the player's car first)
        const b3host::gaddr car = b3host::load<std::uint32_t>(kCarList);
        const b3host::gaddr m = b3host::load<std::uint32_t>(self.addr() + 0x204u);
        if (car && m && b3host::host_pointer(car, 0x40u) && b3host::host_pointer(m, 0x40u)) {
            const float dx = b3host::load<float>(m + 0x30u) - b3host::load<float>(car + 0x30u);
            const float dy = b3host::load<float>(m + 0x34u) - b3host::load<float>(car + 0x34u);
            const float dz = b3host::load<float>(m + 0x38u) - b3host::load<float>(car + 0x38u);
            if (!(dx * dx + dy * dy + dz * dz <= c.near_m * c.near_m)) {
                ++b3n_crashsub::g_crash_sub_far;
                return false;
            }
        }
    }
    return true;
}
static void b3n_crs_wrapper_sub(b3host::gp<void> self, float a0) {
    const bool crashed = b3host::load<std::int8_t>(self.addr() + 0x210u) != 0;
    const bool force = crashed && a0 > (1.0f / 60.0f) * 1.001f && crs_selected(self);
    self.cast<b3n_crashsub::CB3VehiclePhysics>()->UpdateSub(b3host::ps2f(a0), force);
}
static void b3n_crs_wrapper_plain(b3host::gp<void> self, float a0) {
    self.cast<b3n_crashsub::CB3VehiclePhysics>()->UpdateSub(b3host::ps2f(a0), false);
}

namespace b3native::hot {
namespace {

constexpr gaddr kVehicleUpdate = 0x001CE470u;

shadow::Counts g_crs{"CRASH_SUBSTEP", "CRASH_SUBSTEP", "-/-/-/-/-", &crash_substep_mode};
int g_crs_ref = 0;   // >0: inside a check's generated run (a nested call runs the generated function)
unsigned g_crs_every = 16;

void crs_at_exit() { shadow::summary(g_crs, " (end)"); }

// 0x1CE470 CB3VehiclePhysics::Update(this, dt) (void)
void crs_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_crs;
    ++c.calls;
    if (b3rmark::g_ctx_on) [[unlikely]] b3rmark::g_wreck_calls = b3rmark::g_wreck_calls + 1;   // B3VITA_PROF_CTX
    if (g_crs_ref) [[unlikely]] { next(a, r); return; }
    if (crash_substep_mode() == 2) {   // the check: the copy with lbForce off must be the generated function
        if (c.calls % g_crs_every == 0 && !detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_crs_ref, 400000u, [&](CallResult& rn) { b3host::native_entry<&b3n_crs_wrapper_plain>(a, rn); }))
            return;
        if (c.calls % g_crs_every == 0) ++c.skipped;
        ++c.native;
        b3host::native_entry<&b3n_crs_wrapper_plain>(a, r);
        return;
    }
    ++c.native;
    b3host::native_entry<&b3n_crs_wrapper_sub>(a, r);
}

}  // namespace

int crash_substep_mode() {
    static const int m = shadow::env_mode("B3NATIVE_CRASH_SUBSTEP");
    return m;
}
void crash_substep_announce() {
    static const bool once = [] {
        g_crs_every = ramcheck::env_every("B3NATIVE_CRASH_SUBSTEP_CHECK_EVERY", 16);
        std::printf("[b3native] CRASH_SUBSTEP (B3NATIVE_CRASH_SUBSTEP %d, RACER-TWITCH F3): CB3VehiclePhysics::Update 0x1CE470 as a host "
                    "function (the generated unit's copy)%s\n", crash_substep_mode(),
                    crash_substep_mode() == 2 ? "; the check: the copy without the forced branch against the generated function (kept), whole guest RAM"
                                              : "; NON-EXACT: crashed vehicles (+0x210) take the lb30HzCrash 2-step branch offline when dt > 1/60 "
                                                "(D_01E65499 untouched)");
        if (crash_substep_mode() == 2) std::printf("[b3native] CRASH_SUBSTEP check: every %u-th call\n", g_crs_every);
        if (crash_substep_mode() == 1 && (crs_select().near_m > 0.0f || crs_select().gov))
            std::printf("[b3native] CRASH_SUBSTEP select (SIXTY-OPT, NON-EXACT): the forced branch only: NEAR %.1f m of the player's car "
                        "(B3NATIVE_CRASH_SUBSTEP_NEAR; 0: any distance), GOV %d (B3NATIVE_CRASH_SUBSTEP_GOV: not while the pile-up governor "
                        "is over budget)\n", double(crs_select().near_m), crs_select().gov ? 1 : 0);
        std::fflush(stdout);
        std::atexit(crs_at_exit);
        return true;
    }();
    (void)once;
}
void crash_substep_counters(std::uint64_t vblank) {
    static std::uint64_t last_calls = 0, last_sub = 0;
    const std::uint64_t sub = b3n_crashsub::g_crash_substepped;
    char sel[96] = "";   // NEAR / GOV
    if (crs_select().near_m > 0.0f || crs_select().gov)
        std::snprintf(sel, sizeof sel, ", not forced: far %llu, governor %llu", (unsigned long long)b3n_crashsub::g_crash_sub_far,
                      (unsigned long long)b3n_crashsub::g_crash_sub_gov);
    std::printf("[b3native] CRASH_SUBSTEP at VBlank %llu: calls %llu (+%llu), forced into 2 steps %llu (+%llu)%s\n",
                (unsigned long long)vblank, (unsigned long long)g_crs.calls, (unsigned long long)(g_crs.calls - last_calls),
                (unsigned long long)sub, (unsigned long long)(sub - last_sub), sel);
    if (crash_substep_mode() == 2) shadow::summary(g_crs, "");
    std::fflush(stdout);
    last_calls = g_crs.calls;
    last_sub = sub;
}

void register_crashsub(std::vector<Fn>& out) {
    out.push_back({kVehicleUpdate, "CrashSubstep", &crs_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
