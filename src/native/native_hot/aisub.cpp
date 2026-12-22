// native_hot/aisub.cpp -- native mode, RACER-TWITCH F2: CB3RaceCarPhysics::Update 0x1C4890 (fn-time's
// RaceCarPhysicsUpdate) as a host function, so AI racers can sub-step as the player does.
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

// the generated units' guest-ABI wrappers (defined in their own units)
int b3gen_00131E40(b3host::gp<void> a0);
void b3gen_00151DC0(b3host::gp<void> self);
void b3gen_001AC0A0(b3host::gp<void> self);
void b3gen_001AC470(b3host::gp<void> self, float a0);
void b3gen_001AF450(b3host::gp<void> self, b3host::gp<void> a0, int a1, b3host::gp<void> a2, b3host::gp<void> a3);
void b3gen_001BB6E0(b3host::gp<void> a0);
void b3gen_001BF170(b3host::gp<void> a0);
void b3gen_001C1B20(b3host::gp<void> self, float a0);
void b3gen_001C5080(b3host::gp<void> self, int a0);
int b3gen_001C5430(b3host::gp<void> a0);
float b3gen_001C6F90(b3host::gp<void> a0, int a1, int a2, float a3, float a4);
void b3gen_001C8290(b3host::gp<void> a0, int a1);
void b3gen_001C8870(b3host::gp<void> self, int a0, float a1);
void b3gen_001CC520(b3host::gp<void> a0, unsigned int a1, bool a2, float a3);
void b3gen_001CC900(b3host::gp<void> self, float a0);
void b3gen_001CDB70(b3host::gp<void> self);
void b3gen_001CE470(b3host::gp<void> self, float a0);
#include "b3/GtMathPs2.h"
namespace b3n_aisub {
inline std::uint64_t g_ai_substepped = 0;   // AI racer calls sub-stepped
using namespace GtMathPs2;

struct UnkStruct_001C4890_vt { unsigned char pad_0[0x2C]; b3host::gfn<void(void *)> vfunc_2C; };
struct UnkStruct_001C4890_cu {
    unsigned char pad_0[0x178C]; int field_178C;   // fix3 [C] retail 0x1C4B24: lw 0x13F4(s2)
    unsigned char pad_1790[0x15F]; unsigned char field_18EF;
    unsigned char pad_18F0[0x24]; int field_1914;
    unsigned char pad_1918[0x74]; unsigned char field_198C;
    unsigned char pad_198D[0xB]; unsigned char field_1998;
    unsigned char pad_1999[0x13]; signed char field_19AC;
    unsigned char pad_19AD[0xE1B]; unsigned char field_27C8;   // fix3 [C] retail 0x1C497C lbu 0x27C8 (pad was 0x1000 long)
};
struct UnkStruct_001C4890_cz { unsigned char pad_0[0x40]; };
struct UnkStruct_001C4890_cc { unsigned char pad_0[0x40]; b3host::gp<struct UnkStruct_001C4890_cd> field_40; unsigned char pad_44[0x10]; ps2f field_54; unsigned char field_58; };
struct UnkStruct_001C4890_cd { unsigned char pad_0[0xC]; signed char field_C; };
struct UnkStruct_001C4890_cm {
    unsigned char pad_0[0x4B2]; b3host::open_array<unsigned char> field_4B2;
    unsigned char pad_4B3[0xB68]; unsigned char field_101B; unsigned char pad_101C[0xC]; int field_1028; int field_102C;
    unsigned char field_1030; unsigned char field_1031; unsigned char field_1032; unsigned char field_1033;
};
struct UnkStruct_001C4890_w { unsigned char pad_0[0x820]; };
struct UnkStruct_001C4890_ci { unsigned char field_0; unsigned char field_1; unsigned char pad_2[2]; int field_4; int field_8; int field_C; };
struct UnkStruct_001C4890_p {
    b3host::gp<UnkStruct_001C4890_vt> field_0;
    unsigned char pad_4[0xAC];
    CGtV4d field_B0;
    unsigned char pad_C0[0x3C];
    ps2f field_FC;
    unsigned char pad_100[0x104];
    b3host::open_array<unsigned char> field_204_pad;
};

#define D_00522680 (b3host::guest_global<ps2f>(0x00522680u))   // decomp2host T4: guest global
#define D_004E0CC8 (b3host::guest_global<ps2f>(0x004E0CC8u))   // decomp2host T4: guest global
#define D_004E0C18 (b3host::guest_global<ps2f>(0x004E0C18u))   // decomp2host T4: guest global
#define D_004E0E30 (b3host::guest_global<ps2f>(0x004E0E30u))   // decomp2host T4: guest global
#define D_004E0790 (b3host::guest_global<ps2f>(0x004E0790u))   // decomp2host T4: guest global
#define D_004E09BC (b3host::guest_global<ps2f>(0x004E09BCu))   // decomp2host T4: guest global
#define D_004E0E14 (b3host::guest_global<ps2f>(0x004E0E14u))   // decomp2host T4: guest global
#define D_004E0E4C (b3host::guest_global<ps2f>(0x004E0E4Cu))   // decomp2host T4: guest global
#define D_0051BA88 (b3host::guest_global<int>(0x0051BA88u))   // decomp2host T4: guest global
#define D_0051B714 (&b3host::guest_global<unsigned char>(0x0051B714u))   // decomp2host T4: guest array
#define D_0051B788 (&b3host::guest_global<unsigned char>(0x0051B788u))   // decomp2host T4: guest array
#define D_0055E948 (&b3host::guest_global<unsigned char>(0x0055E948u))   // decomp2host T4: guest array
#define D_004EE040 (&b3host::guest_global<unsigned char>(0x004EE040u))   // decomp2host T4: guest array
#define D_006485C8 (&b3host::guest_global<int>(0x006485C8u))   // decomp2host T4: guest array
void CacheWorldTriangles__17CB3RaceCarPhysicsFi(void *, int);
#define CacheWorldTriangles__17CB3RaceCarPhysicsFi (b3host::guest_fn_direct<decltype(CacheWorldTriangles__17CB3RaceCarPhysicsFi), 0x001C5080u, &::b3gen_001C5080>::call)   // decomp2host: guest call

void ApplyDrivingForces__17CB3RaceCarPhysicsFf(void *, ps2f);
#define ApplyDrivingForces__17CB3RaceCarPhysicsFf (b3host::guest_fn_direct<decltype(ApplyDrivingForces__17CB3RaceCarPhysicsFf), 0x001C1B20u, &::b3gen_001C1B20>::call)   // decomp2host: guest call

int DoDrivingWorldCollision__17CB3RaceCarPhysicsFv(void *);
#define DoDrivingWorldCollision__17CB3RaceCarPhysicsFv (b3host::guest_fn_direct<decltype(DoDrivingWorldCollision__17CB3RaceCarPhysicsFv), 0x001C5430u, &::b3gen_001C5430>::call)   // decomp2host: guest call

void CollideWheels__17CB3VehiclePhysicsFv(void *);
#define CollideWheels__17CB3VehiclePhysicsFv (b3host::guest_fn_direct<decltype(CollideWheels__17CB3VehiclePhysicsFv), 0x001CDB70u, &::b3gen_001CDB70>::call)   // decomp2host: guest call

void UpdateSuspension__17CB3VehiclePhysicsFf(void *, ps2f);
#define UpdateSuspension__17CB3VehiclePhysicsFf (b3host::guest_fn_direct<decltype(UpdateSuspension__17CB3VehiclePhysicsFf), 0x001CC900u, &::b3gen_001CC900>::call)   // decomp2host: guest call

void Update__16CB3CollidingBodyFf(void *, ps2f);
#define Update__16CB3CollidingBodyFf (b3host::guest_fn_direct<decltype(Update__16CB3CollidingBodyFf), 0x001AC470u, &::b3gen_001AC470>::call)   // decomp2host: guest call

void func_001C8290(void *, int);
#define func_001C8290 (b3host::guest_fn_direct<decltype(func_001C8290), 0x001C8290u, &::b3gen_001C8290>::call)   // decomp2host: guest call

void UpdateHingedPart__17CB3VehiclePhysicsFif(void *, int, ps2f);
#define UpdateHingedPart__17CB3VehiclePhysicsFif (b3host::guest_fn_direct<decltype(UpdateHingedPart__17CB3VehiclePhysicsFif), 0x001C8870u, &::b3gen_001C8870>::call)   // decomp2host: guest call

void UpdateAggressiveReaction__10CB3RaceCarFv(void *);
#define UpdateAggressiveReaction__10CB3RaceCarFv (b3host::guest_fn_direct<decltype(UpdateAggressiveReaction__10CB3RaceCarFv), 0x00151DC0u, &::b3gen_00151DC0>::call)   // decomp2host: guest call

void UpdateWheelStates__17CB3RaceCarPhysicsFv(void *);
#define UpdateWheelStates__17CB3RaceCarPhysicsFv (b3host::guest_fn_direct<decltype(UpdateWheelStates__17CB3RaceCarPhysicsFv), 0x001BF170u, &::b3gen_001BF170>::call)   // decomp2host: guest call

void StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo(void *, void *, int, void *, void *);
#define StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo (b3host::guest_fn_direct<decltype(StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo), 0x001AF450u, &::b3gen_001AF450>::call)   // decomp2host: guest call

int func_00131E40(void *);
#define func_00131E40 (b3host::guest_fn_direct<decltype(func_00131E40), 0x00131E40u, &::b3gen_00131E40>::call)   // decomp2host: guest call

void SetRealisticMomentsOfInertia__16CB3CollidingBodyFv(void *);
#define SetRealisticMomentsOfInertia__16CB3CollidingBodyFv (b3host::guest_fn_direct<decltype(SetRealisticMomentsOfInertia__16CB3CollidingBodyFv), 0x001AC0A0u, &::b3gen_001AC0A0>::call)   // decomp2host: guest call

void func_001CC520(ps2f, void *, int, int);
#define func_001CC520 (b3host::guest_fn_direct<decltype(func_001CC520), 0x001CC520u, &::b3gen_001CC520>::call)   // decomp2host: guest call

ps2f func_001C6F90(void *, ps2f, ps2f, int, int);
#define func_001C6F90 (b3host::guest_fn_direct<decltype(func_001C6F90), 0x001C6F90u, &::b3gen_001C6F90>::call)   // decomp2host: guest call
   // (trans, f12, f13, a1, a2) as GetDrivingControls' archive and retail 0x1C4D94
void GetCrashingDrivingControls__19CB3PlayerCarPhysicsFv(void *);
#define GetCrashingDrivingControls__19CB3PlayerCarPhysicsFv (b3host::guest_fn_direct<decltype(GetCrashingDrivingControls__19CB3PlayerCarPhysicsFv), 0x001BB6E0u, &::b3gen_001BB6E0>::call)   // decomp2host: guest call

void Update__17CB3VehiclePhysicsFf(void *, ps2f);
#define Update__17CB3VehiclePhysicsFf (b3host::guest_fn_direct<decltype(Update__17CB3VehiclePhysicsFf), 0x001CE470u, &::b3gen_001CE470>::call)   // decomp2host: guest call


// the generated function with one change: ai_sub (an AI racer, B3NATIVE_AI_SUBSTEP=1, dt over 1/60)
void Update(UnkStruct_001C4890_p *self, ps2f p0, bool ai_sub)
{
    char *b = b3host::pcast<char>(self);
    UnkStruct_001C4890_cu *car = *b3host::pcast<b3host::gp<UnkStruct_001C4890_cu>>((b + 0x13F4));
    UnkStruct_001C4890_cc *cc = *b3host::pcast<b3host::gp<UnkStruct_001C4890_cc>>((b + 0xCC0));
    UnkStruct_001C4890_cm *cm = *b3host::pcast<b3host::gp<UnkStruct_001C4890_cm>>((b + 0xCC4));
    if (car->field_1998 == 0) return;
    if (*b3host::pcast<signed char>((b + 0x210)) == 0) {
        if (*b3host::pcast<unsigned char>((b + 0x153F)) != 0) {
            if (D_004E0CC8 < D_00522680 - *b3host::pcast<ps2f>((b + 0x1538)))
                *b3host::pcast<unsigned char>((b + 0x153F)) = 0;
            else
                *b3host::pcast<unsigned char>((b + 0x1353)) |= 0x10;
        }
        CacheWorldTriangles__17CB3RaceCarPhysicsFi(self, 0);
        self->field_0->vfunc_2C(self);
        cc->field_58 = 0;
        if (b3host::icast<signed char>(*b3host::pcast<int>((b + 0x210))) == 0 && cm->field_101B == 0) {
            if (*b3host::pcast<int>((b + 0x14C8)) != 0) {
                int m = car->field_1914;
                if (m == 1 || (m == 0 && car->field_27C8 != 0)) {
                    if (*b3host::pcast<unsigned char>((b + 0x1552)) != 0) cc->field_58 |= 0x10;
                } else if (D_004E0C18 < *b3host::pcast<ps2f>((b + 0x1420))) {
                    cc->field_58 |= 0x10;
                }
            }
            if (*b3host::pcast<int>((b + 0x14C8)) == -1) cc->field_58 |= 0x80;
            cc->field_58 |= car->field_18EF;
        }
        bool sub = car->field_1914 == 0;
        if (car->field_1914 == 2) {
            int o = *b3host::pcast<int>((D_0051BA88 + 0x1B4));
            if (o != 0 && (o == b3host::icast<int>(D_0051B714) || o == b3host::icast<int>(D_0051B788))) sub = true;
        }
        if (!sub && ai_sub && car->field_1914 == 1) {   // an AI racer sub-steps as the player
            sub = true;
            ++g_ai_substepped;
        }
        ps2f k = D_004E0C18;
        int n;
        u_long128 s60[6];
        u_long128 sc0[6];
        if (sub) {
            signed char cnt = *b3host::pcast<signed char>((b + 0x1169));
            n = 2;
            p0 = p0 * 0.5f;
            for (b3host::ps2_long i = 0; i < cnt; i++) {
                s60[i] = *b3host::pcast<u_long128>((b + 0x820 + i * 0xC0));
                sc0[i] = *b3host::pcast<u_long128>((b + 0x830 + i * 0xC0));
            }
        } else {
            n = 1;
        }
        for (; n > 0; n--) {
            ApplyDrivingForces__17CB3RaceCarPhysicsFf(self, p0);
            *b3host::pcast<unsigned char>((b + 0x212)) = 0;
            *b3host::pcast<unsigned char>((b + 0x213)) = 0;
            if (DoDrivingWorldCollision__17CB3RaceCarPhysicsFv(self) == 0) {
                if (*b3host::pcast<int>((b + 0x1524)) == 3) *b3host::pcast<int>((b + 0x1524)) = 0;
            } else {
                *b3host::pcast<int>((b + 0x1524)) = 3;
                *b3host::pcast<unsigned char>((b + 0x212)) = 1;
            }
            CollideWheels__17CB3VehiclePhysicsFv(self);
            UpdateSuspension__17CB3VehiclePhysicsFf(self, p0);
            if ((*b3host::pcast<ps2f>((b + 0xBC)) < 0.5f && *b3host::pcast<ps2f>((b + 0x1400)) <= k) || car->field_178C == 0 || car->field_178C == 2) {
                self->field_B0.Zero();
                CGtV4d *f0 = b3host::pcast<CGtV4d>((b + 0xF0));
                f0->SetX(0.0f);
                f0->SetZ(0.0f);   // fix3 [C] retail 0x1C4B5C/60: vaddx.x / vaddx.z
            }
            Update__16CB3CollidingBodyFf(self, p0);
        }
        if (sub) {
            for (b3host::ps2_long i = 0; i < *b3host::pcast<signed char>((b + 0x1169)); i++) {
                *b3host::pcast<u_long128>((b + 0x850 + i * 0xC0)) = s60[i];
                *b3host::pcast<u_long128>((b + 0x860 + i * 0xC0)) = sc0[i];
            }
            p0 = p0 * 2.0f;
        }
        if (D_004E0E30 <= *b3host::pcast<ps2f>((b + 0x152C))) *b3host::pcast<ps2f>((b + 0x152C)) = *b3host::pcast<ps2f>((b + 0x152C)) - p0;
        for (b3host::ps2_long i = 0; i < cc->field_40->field_C; i++) {
            if (cm->field_4B2[i] == 2) {
                func_001C8290(self, i);
                UpdateHingedPart__17CB3VehiclePhysicsFif(self, i, p0);
            }
        }
        UpdateAggressiveReaction__10CB3RaceCarFv(car);
        cc->field_54 = *b3host::pcast<ps2f>((b + 0xBC));
        cm->field_1028 = *b3host::pcast<int>((b + 0x14C8));
        cm->field_102C = b3host::icast<int>((D_004E0790 * *b3host::pcast<ps2f>((b + 0x149C))));
        cm->field_1030 = b3host::icast<unsigned char>(*b3host::pcast<int>((b + 0x1168)));
        cm->field_1032 = b3host::icast<unsigned int>((*b3host::pcast<int>((b + 0x1524)) - 1)) < 2;
        cm->field_1031 = b3host::icast<unsigned char>(*b3host::pcast<int>((b + 0x1444)));
        cm->field_1033 = *b3host::pcast<unsigned char>((b + 0x1446));
        UpdateWheelStates__17CB3RaceCarPhysicsFv(self);
        if (*b3host::pcast<ps2f>((*b3host::pcast<b3host::gp<char>>((b + 0x204)) + 0x14)) < 0.5f && *b3host::pcast<signed char>((b + 0x215)) != 3) {
            StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo(D_0055E948, self, car->field_19AC, 0, 0);
        }
        if (func_00131E40(D_004EE040) != 0 && *b3host::pcast<signed char>((b + 0x215)) != 3) {
            if (*b3host::pcast<signed char>((b + 0x1540)) == 0) {
                for (b3host::ps2_long i = 0; i < *b3host::pcast<signed char>((b + 0x1169)); i++) {
                    if (*b3host::pcast<signed char>((b + 0x8D0 + i * 0xC0)) == 0x26) {
                        *b3host::pcast<unsigned char>((b + 0x1540)) = 1;
                        return;
                    }
                }
            } else {
                SetRealisticMomentsOfInertia__16CB3CollidingBodyFv(self);
                bool ok = true;
                for (b3host::ps2_long i = 0; i < *b3host::pcast<signed char>((b + 0x1169)); i++) {
                    if (*b3host::pcast<unsigned char>((b + 0x8D3 + i * 0xC0)) != 0) { ok = false; break; }
                }
                if (ok) {
                    b3host::GuestLocal<UnkStruct_001C4890_ci> b3_esc_info; UnkStruct_001C4890_ci &info = *b3_esc_info; /* decomp2host T31: escapes into guest memory */
                    info.field_0 = 1;
                    info.field_1 = 0;
                    info.field_4 = 0x26;
                    info.field_8 = 0;
                    info.field_C = 0;
                    StartRaceCarCrashing__22CB3CrashActionDirectorFP17CB3RaceCarPhysicsiP16CB3CollidingPairP17CB3CrashStartInfo(D_0055E948, self, car->field_19AC, 0, &info);
                    int *mode = &D_006485C8[car->field_19AC];
                    if (*mode == 2) {
                        func_001CC520(D_004E09BC, self, 0x10, 1);
                        func_001CC520(D_004E0E14, self, 8, 1);
                    } else if (*mode == 3) {
                        func_001CC520(D_004E09BC, self, 0x10, 1);
                        func_001CC520(D_004E0E14, self, 4, 1);
                    }
                }
            }
        }
    } else {
        *b3host::pcast<ps2f>((b + 0x1530)) = *b3host::pcast<ps2f>((b + 0x1530)) + p0;
        ps2f c = D_004E0E4C;
        if (*b3host::pcast<int>((b + 0x14C8)) != 0) {
            *b3host::pcast<int>((b + 0x14C8)) = 0;
            *b3host::pcast<int>((b + 0x14A4)) = 1;
            *b3host::pcast<ps2f>((b + 0x14A0)) = c;
        }
        func_001C6F90(b + 0x1448, 0.0f, 0.0f, 0, 0);   // audit1 [C] retail 0x1C4D94..0x1C4DA4
        if (car->field_1914 == 0) GetCrashingDrivingControls__19CB3PlayerCarPhysicsFv(self);
        Update__17CB3VehiclePhysicsFf(self, p0);
        cc->field_54 = *b3host::pcast<ps2f>((b + 0xBC));
        cm->field_1028 = *b3host::pcast<int>((b + 0x14C8));
        cm->field_102C = b3host::icast<int>((D_004E0790 * *b3host::pcast<ps2f>((b + 0x149C))));
        cm->field_1030 = b3host::icast<unsigned char>(*b3host::pcast<int>((b + 0x1168)));
        cm->field_1032 = b3host::icast<unsigned int>((*b3host::pcast<int>((b + 0x1524)) - 1)) < 2;
        cm->field_1031 = b3host::icast<unsigned char>(*b3host::pcast<int>((b + 0x1444)));
        cm->field_1033 = *b3host::pcast<unsigned char>((b + 0x1446));
    }
}

}  // namespace b3n_aisub

static void b3n_ais_wrapper_sub(b3host::gp<void> self, float a0) {
    b3n_aisub::Update(self.cast<b3n_aisub::UnkStruct_001C4890_p>(), b3host::ps2f(a0), a0 > (1.0f / 60.0f) * 1.001f);
}
static void b3n_ais_wrapper_plain(b3host::gp<void> self, float a0) {
    b3n_aisub::Update(self.cast<b3n_aisub::UnkStruct_001C4890_p>(), b3host::ps2f(a0), false);
}

namespace b3native::hot {
namespace {

constexpr gaddr kRaceCarUpdate = 0x001C4890u;

shadow::Counts g_ais{"AI_SUBSTEP", "AI_SUBSTEP", "-/-/-/-/-", &ai_substep_mode};
int g_ais_ref = 0;   // >0: inside a check's generated run (a nested call runs the generated function)
unsigned g_ais_every = 16;

void ais_at_exit() { shadow::summary(g_ais, " (end)"); }

// 0x1C4890 CB3RaceCarPhysics::Update(this, dt) (void)
void ais_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_ais;
    ++c.calls;
    if (g_ais_ref) [[unlikely]] { next(a, r); return; }
    if (ai_substep_mode() == 2) {   // the check: the copy with ai_sub off must be the generated function
        if (c.calls % g_ais_every == 0 && !detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_ais_ref, 400000u, [&](CallResult& rn) { b3host::native_entry<&b3n_ais_wrapper_plain>(a, rn); }))
            return;
        if (c.calls % g_ais_every == 0) ++c.skipped;
        ++c.native;
        b3host::native_entry<&b3n_ais_wrapper_plain>(a, r);
        return;
    }
    ++c.native;
    b3host::native_entry<&b3n_ais_wrapper_sub>(a, r);
}

}  // namespace

int ai_substep_mode() {
    static const int m = shadow::env_mode("B3NATIVE_AI_SUBSTEP");
    return m;
}
void ai_substep_announce() {
    static const bool once = [] {
        g_ais_every = ramcheck::env_every("B3NATIVE_AI_SUBSTEP_CHECK_EVERY", 16);
        std::printf("[b3native] AI_SUBSTEP (B3NATIVE_AI_SUBSTEP %d, RACER-TWITCH F2): CB3RaceCarPhysics::Update 0x1C4890 as a host function "
                    "(the generated unit's copy)%s\n", ai_substep_mode(),
                    ai_substep_mode() == 2 ? "; the check: the copy with the AI sub-step OFF against the generated function (kept), whole guest RAM"
                                           : "; NON-EXACT: AI racers (field_1914 1) sub-step as the player (2 x dt/2, the wheel quads kept) when dt > 1/60");
        if (ai_substep_mode() == 2) std::printf("[b3native] AI_SUBSTEP check: every %u-th call\n", g_ais_every);
        std::fflush(stdout);
        std::atexit(ais_at_exit);
        return true;
    }();
    (void)once;
}
void ai_substep_counters(std::uint64_t vblank) {
    static std::uint64_t last_calls = 0, last_sub = 0;
    const std::uint64_t sub = b3n_aisub::g_ai_substepped;
    std::printf("[b3native] AI_SUBSTEP at VBlank %llu: calls %llu (+%llu), AI racer calls sub-stepped %llu (+%llu)\n",
                (unsigned long long)vblank, (unsigned long long)g_ais.calls, (unsigned long long)(g_ais.calls - last_calls),
                (unsigned long long)sub, (unsigned long long)(sub - last_sub));
    if (ai_substep_mode() == 2) shadow::summary(g_ais, "");
    std::fflush(stdout);
    last_calls = g_ais.calls;
    last_sub = sub;
}

void register_aisub(std::vector<Fn>& out) {
    out.push_back({kRaceCarUpdate, "AiSubstep", &ais_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
