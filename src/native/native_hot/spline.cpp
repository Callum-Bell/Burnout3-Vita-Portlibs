// native_hot/spline.cpp -- native mode, P2b SPLINE: func_001618C0 0x1618C0, the traffic spline cubic (from
// CB3TrafficParam 0x161B20 / 0x162E80 and CB3TrafficVehicle
// 0x1710E0), as an exact host function. Profiled: the spline inclusive 0.46-0.80 ms a driving tick, ~0.5 ms a
// crash-3 tick, its VU0 launch (image 004839E0 entry 0: 150 pairs, 4 RSQRTs) the largest share of the [vu0] phase.
//   - b3asm::state() taken once a call instead of once a statement
//   - the Vu0Unit::spline_launch runs the exact generated specialised launch spec_004839E0_0
//     State, the settled state and the data memory, counted as a launch -- no Vu0Unit::call (image lookup, per-entry
//     map, BusyScope), no float-environment switch in native mode (the game thread is already RZ + FZ: B3NM_FLOATS;
//     otherwise Ps2FloatEnv here, as run_spec). Its 4 RSQRTs are vufast's: B3_VU_QFAST=1 (ps2float_hw.h) makes them
//     one host division / root each instead of ref's binary64 staging inside a DefaultFloatEnv switch. When the unit
//     cannot (another image resident, B3_VU0_SPEC_CHECK, B3_VU0_AOT not 1, a non-generated launch in slot 512) the
#if B3_NATIVE_MODE
#include "hot.h"

#include "platform_vu0.h"
#include "vu0_aot_rt.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3host/native_backend.h"
#include "b3host/host_thread.h"
#include "b3host/fenv.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>

// the direct callees' guest-ABI wrappers (defined in their own units; declared as the generated unit declares them)
unsigned int b3gen_00103D20(unsigned int a0);
int b3gen_001042F0(unsigned int a0, int a1, int a2);

#include "b3/GtMathPs2.h"

namespace b3spline {
using namespace GtMathPs2;

// ---- counts the copy keeps (read by the hook's summary) ----
std::uint64_t g_uploads = 0;   // calls that made the upload (UploadVu0Code returned true)
std::uint64_t g_unit = 0;      // launches through b3asm::vcallms (Vu0Unit::spline_launch could not)
std::uint64_t g_lchecks = 0, g_ldiffer = 0, g_lregs = 0, g_lcore = 0, g_ldata = 0;   // =2's in-place launch compares
unsigned g_printed = 0;

// sceDmaGetChan / sceDmaSync as the unit calls them (guest_fn_direct, the unit's signatures)
using DmaGetChanFn = int(int);
using DmaSyncFn = int(int, int, int);
using DmaGetChan = b3host::guest_fn_direct<DmaGetChanFn, 0x00103D20u, &::b3gen_00103D20>;
using DmaSync = b3host::guest_fn_direct<DmaSyncFn, 0x001042F0u, &::b3gen_001042F0>;

// [C] names: E B3O0PCH map (CGtVu0CodeManager::UploadVu0Code 0x2294A0, WaitForUploadToFinish 0x2293C0,
// GetCurrentVu0CodePointer 0x229520); static gmpCurrentVu0Code -> guest 0x004E2D58 (the unit's T12)
class CGtVu0CodeManager {
public:
    static bool UploadVu0Code(void *code);
    static void WaitForUploadToFinish();
    static void *GetCurrentVu0CodePointer() { return (b3host::guest_global<b3host::gp<void>>(0x004E2D58u)); }
};
inline bool CGtVu0CodeManager::UploadVu0Code(void *code)
{
    if ((b3host::guest_global<b3host::gp<void>>(0x004E2D58u)) == code) {
        return false;
    } else {
        (b3host::guest_global<b3host::gp<void>>(0x004E2D58u)) = code;
        if (code) {
            b3host::mmio<unsigned int>(0x10008020) = 0;
            b3host::mmio<unsigned int>(0x10008030) = b3host::icast<unsigned int>(code);
            b3host::mmio<unsigned int>(0x10008000) = 0x145;
            return true;
        } else {
            return false;
        }
    }
}
inline void CGtVu0CodeManager::WaitForUploadToFinish()
{
    while (DmaSync::call(DmaGetChan::call(0), 1, 0) != 0) {}
}
#define vu_game_004839E0 (&b3host::guest_global<char>(0x004839E0u))   // the unit's T4 guest arrays / global
#define _gTargetParamPosMtx (&b3host::guest_global<u_long128>(0x00521640u))
#define _gTargetParamVelMtx (&b3host::guest_global<u_long128>(0x00521680u))
struct UnkStruct_001618C0_e { unsigned short field_0; unsigned short field_2; };
struct UnkStruct_001618C0_s { b3host::gp<UnkStruct_001618C0_e> field_0; int field_4; int field_8; b3host::gp<u_long128> field_C; int field_10; };
struct UnkStruct_001618C0_r { b3host::gp<UnkStruct_001618C0_s> field_0; unsigned char pad_4[0x48]; };
struct UnkStruct_00522660 { unsigned char pad_0[0x22C]; b3host::open_array<UnkStruct_001618C0_r> field_22C; };
#define D_00522660 (b3host::guest_global<UnkStruct_00522660>(0x00522660u))
struct UnkStruct_001618C0 { unsigned char pad_0[0x34]; ps2f field_34; unsigned char pad_38[9]; unsigned char field_41; };
struct UnkStruct_001618C0_m { u_long128 field_0[4]; };

// the unit's lane stand-ins (its asm, translated by eeasm.py), the State handed in
static inline void func_001618C0_inl1(b3asm::State& _eS, CGtV4d &v, ps2f f)   // w = 1.0 * f
{
    u_long128 t;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(v.mData); b3asm::Q _o2 = b3asm::gpr_in(f); /* qmtc2 %1, $vf2 */ _eS.vf[2] = _o1; /* qmtc2.ni %2, $vf1 */ _eS.vf[1] = _o2; /* vmulx.w $vf2, $vf0, $vf1x */ _eS.vf[2] = b3asm::vmul<8>(_eS.vf[2], b3asm::vf0(), b3asm::bc<0>(_eS.vf[1])); /* qmfc2 %0, $vf2 */ _o0 = _eS.vf[2]; b3asm::gpr_out(t, _o0); } while (0);
    v.mData = t;
}
static inline void func_001618C0_inl2(b3asm::State& _eS, CGtV4d &v, ps2f f)   // z = f
{
    u_long128 t;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(v.mData); b3asm::Q _o2 = b3asm::gpr_in(f); /* qmtc2 %1, $vf2 */ _eS.vf[2] = _o1; /* qmtc2.ni %2, $vf1 */ _eS.vf[1] = _o2; /* vaddx.z $vf2, $vf0, $vf1x */ _eS.vf[2] = b3asm::vadd<4>(_eS.vf[2], b3asm::vf0(), b3asm::bc<0>(_eS.vf[1])); /* qmfc2 %0, $vf2 */ _o0 = _eS.vf[2]; b3asm::gpr_out(t, _o0); } while (0);
    v.mData = t;
}
static inline ZAxisType func_001618C0_inl3(b3asm::State& _eS, ZAxisType a, ZAxisType b)   // a.z * b.z
{
    (void)b;
    u_long128 t;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(a.lVector); /* qmtc2 %1, $vf2 */ _eS.vf[2] = _o1; /* vmulz.z $vf1, $vf2, $vf2z */ _eS.vf[1] = b3asm::vmul<4>(_eS.vf[1], _eS.vf[2], b3asm::bc<2>(_eS.vf[2])); /* qmfc2 %0, $vf1 */ _o0 = _eS.vf[1]; b3asm::gpr_out(t, _o0); } while (0);
    return ZAxisType(t);
}
static inline ZAxisType func_001618C0_inl6(b3asm::State& _eS, ZAxisType a, YAxisType b)   // a.z * b.y
{
    (void)b;
    u_long128 t;
    do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(a.lVector); /* qmtc2 %1, $vf2 */ _eS.vf[2] = _o1; /* vmuly.z $vf1, $vf2, $vf2y */ _eS.vf[1] = b3asm::vmul<4>(_eS.vf[1], _eS.vf[2], b3asm::bc<1>(_eS.vf[2])); /* qmfc2 %0, $vf1 */ _o0 = _eS.vf[1]; b3asm::gpr_out(t, _o0); } while (0);
    return ZAxisType(t);
}
static inline void func_001618C0_inl4(b3asm::State& _eS, CGtV4d &v, ZAxisType a)   // y = a.z
{
    u_long128 t;
    do { b3asm::Q _o0 = {}; unsigned char* _b1 = b3asm::host_base(&a); b3asm::Q _o2 = b3asm::gpr_in(v.mData); /* lqc2 $vf1, 0(%1) */ _eS.vf[1] = b3asm::ldq((_b1 + 0)); /* qmtc2 %2, $vf2 */ _eS.vf[2] = _o2; /* vaddz.y $vf2, $vf0, $vf1z */ _eS.vf[2] = b3asm::vadd<2>(_eS.vf[2], b3asm::vf0(), b3asm::bc<2>(_eS.vf[1])); /* qmfc2 %0, $vf2 */ _o0 = _eS.vf[2]; b3asm::gpr_out(t, _o0); } while (0);
    v.mData = t;
}
static inline void func_001618C0_inl5(b3asm::State& _eS, CGtV4d &v, ZAxisType a)   // x = a.z
{
    u_long128 t;
    do { b3asm::Q _o0 = {}; unsigned char* _b1 = b3asm::host_base(&a); b3asm::Q _o2 = b3asm::gpr_in(v.mData); /* lqc2 $vf1, 0(%1) */ _eS.vf[1] = b3asm::ldq((_b1 + 0)); /* qmtc2 %2, $vf2 */ _eS.vf[2] = _o2; /* vaddz.x $vf2, $vf0, $vf1z */ _eS.vf[2] = b3asm::vadd<1>(_eS.vf[2], b3asm::vf0(), b3asm::bc<2>(_eS.vf[1])); /* qmfc2 %0, $vf2 */ _o0 = _eS.vf[2]; b3asm::gpr_out(t, _o0); } while (0);
    v.mData = t;
}
static inline int func_001618C0_max(int a, int b) { int r; do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(a); b3asm::Q _o2 = b3asm::gpr_in(b); /* pmaxw %0, %1, %2 */ _o0 = b3asm::pmaxw(_o1, _o2); b3asm::gpr_out(r, _o0); } while (0); return r; }
static inline int func_001618C0_min(int a, int b) { int r; do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(a); b3asm::Q _o2 = b3asm::gpr_in(b); /* pminw %0, %1, %2 */ _o0 = b3asm::pminw(_o1, _o2); b3asm::gpr_out(r, _o0); } while (0); return r; }
static inline unsigned int func_001618C0_zx(int a) { unsigned int r; do { b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(a); /* pextlw %0, $0, %1 */ _o0 = b3asm::pextlw(b3asm::Q{}, _o1); b3asm::gpr_out(r, _o0); } while (0); return r; }

// ---- the launch ----
// spec_004839E0_0 through Vu0Unit::spline_launch, in the generated programs' float environment
[[gnu::noinline]] unsigned launch_native(b3asm::State& s) {
#if !B3NM_FLOATS && defined(B3HOST_HAVE_PS2_FLOAT_ENV)
    std::optional<b3host::Ps2FloatEnv> fenv;
    if (b3fp::vufast::kHw) fenv.emplace();
#endif
    return b3native::platform::vu0_spline_launch(s);
}

// the first difference between two runs' VU0 registers (VF / VI / ACC / Q / I / R), or nullptr
const char* vu_regs_differ(const b3asm::State& a, const b3asm::State& b, unsigned& at) {
    for (unsigned k = 0; k < 32; ++k)
        for (unsigned l = 0; l < 4; ++l)
            if (a.vf[k].w[l] != b.vf[k].w[l]) { at = k * 4 + l; return "vf (reg*4+lane)"; }
    for (unsigned k = 0; k < 16; ++k)
        if (a.vi[k] != b.vi[k]) { at = k; return "vi"; }
    for (unsigned l = 0; l < 4; ++l)
        if (a.acc.w[l] != b.acc.w[l]) { at = l; return "ACC lane"; }
    at = 0;
    if (a.q != b.q) return "Q";
    if (a.i != b.i) return "I";
    if (a.r != b.r) return "R";
    return nullptr;
}
// MAC / STATUS / CLIP / P / tpc / counters (the register copies are not compared: a specialised launch leaves them
// stale)
const char* core_differ(const b3native::vu0aot::Core& a, const b3native::vu0aot::Core& b) {
    if (a.mac != b.mac) return "MAC";
    if (a.status != b.status) return "STATUS";
    if (a.clip != b.clip) return "CLIP";
    if (a.P != b.P) return "P";
    if (a.tpc != b.tpc) return "tpc";
    if (std::memcmp(&a.stats, &b.stats, sizeof a.stats) != 0) return "counters";
    return nullptr;
}
void diff_line(const char* where, const char* what, unsigned at, std::uint32_t nv, std::uint32_t gv) {
    if (g_printed >= 12) return;
    ++g_printed;
    std::printf("[b3native] SPLINE check: %s differs: %s %u native %08X generated %08X\n", where, what, at, unsigned(nv), unsigned(gv));
}

// =2, a call with an upload: the launch both ways on the same state, the generated one (b3asm::vcallms) kept
void launch_checked(b3asm::State& s) {
    b3native::vu0aot::Core& c = b3native::platform::vu0_core();
    std::uint8_t* data = b3native::platform::vu0_data_bytes();
    static b3asm::State s0, sn;   // off the game thread's stack (one thread: the hook's owner test)
    static b3native::vu0aot::Core c0, cn;
    static std::uint8_t d0[4096], dn[4096];
    s0 = s;
    c0 = c;
    std::memcpy(d0, data, 4096);
    if (launch_native(s) == 0u) {   // nothing ran: the generated launch only
        ++g_unit;
        b3asm::vcallms(s, 0u);
        return;
    }
    sn = s;
    cn = c;
    std::memcpy(dn, data, 4096);
    s = s0;
    c = c0;
    std::memcpy(data, d0, 4096);
    b3asm::vcallms(s, 0u);
    ++g_lchecks;
    bool bad = false;
    unsigned at = 0;
    if (const char* w = vu_regs_differ(sn, s, at)) {
        ++g_lregs;
        bad = true;
        const bool lane = w[0] == 'v' && w[1] == 'f';
        diff_line("an upload call's launch", w, at, lane ? sn.vf[at / 4].w[at % 4] : 0u, lane ? s.vf[at / 4].w[at % 4] : 0u);
    }
    if (const char* w = core_differ(cn, c)) {
        ++g_lcore;
        bad = true;
        diff_line("an upload call's launch", w, 0, w[0] == 'M' ? cn.mac : w[0] == 't' ? cn.tpc : 0u, w[0] == 'M' ? c.mac : w[0] == 't' ? c.tpc : 0u);
    }
    if (std::memcmp(dn, data, 4096) != 0) {
        ++g_ldata;
        bad = true;
        diff_line("an upload call's launch", "VU0 data memory", 0, 0, 0);
    }
    if (bad) ++g_ldiffer;
}

// 0x001618C0 -- the unit's func_001618C0, statement for statement (see the head). C: =2's in-place launch compare.
template <bool C>
void run(UnkStruct_001618C0 *self, UnkStruct_001618C0_m *out, ps2f t)
{
    b3asm::State& _eS = b3asm::state();   // the unit takes it once a statement: the same object
    u_long128 buf[8];
    CGtV4d b;
    CGtV4d a;
    std::memset(&b, 0, sizeof b);   // the unit's -ftrivial-auto-var-init zero
    std::memset(&a, 0, sizeof a);
    unsigned char idx = self->field_41;
    UnkStruct_001618C0_r *r = (idx == 0xFF) ? 0 : &D_00522660.field_22C[idx];   // (0xFF refused by the hook)
    int n = r->field_0->field_10;
    int i = b3host::icast<int>(t);
    a.SetX(self->field_34);
    if (!(i < n - 1)) {
        t = (ps2f)(n - 1);
        i = n - 2;
    }
    ps2f f = t - (ps2f)i;
    func_001618C0_inl1(_eS, b, 1.0f);
    func_001618C0_inl2(_eS, b, f);
    func_001618C0_inl4(_eS, b, func_001618C0_inl3(_eS, b.Z(), b.Z()));
    func_001618C0_inl5(_eS, b, func_001618C0_inl6(_eS, b.Z(), b.Y()));
    UnkStruct_001618C0_s *sp = r->field_0;
    u_long128 *q = sp->field_C;
    UnkStruct_001618C0_e *ents = sp->field_0;
    for (int j = 0; j < 4; j++) {
        UnkStruct_001618C0_e *e = &ents[func_001618C0_zx(func_001618C0_min(func_001618C0_max(i + j - 1, 0), n - 1))];
        buf[j * 2] = q[e->field_0];
        buf[j * 2 + 1] = q[e->field_2];
    }
    if (CGtVu0CodeManager::GetCurrentVu0CodePointer() != b3host::pcast<void>(vu_game_004839E0)) {
        if (CGtVu0CodeManager::UploadVu0Code(b3host::pcast<void>(vu_game_004839E0))) {
            ++g_uploads;
            CGtVu0CodeManager::WaitForUploadToFinish();
        }
    }
    do { unsigned char* _b0 = b3asm::host_base(&a); unsigned char* _b1 = b3asm::host_base(buf); unsigned char* _b2 = b3asm::host_base(_gTargetParamPosMtx); unsigned char* _b3 = b3asm::host_base(_gTargetParamVelMtx); unsigned char* _b4 = b3asm::host_base(&b); /* lqc2 $vf1, 0x0(%0) */ _eS.vf[1] = b3asm::ldq((_b0 + 0)); /* lqc2 $vf2, 0x0(%1) */ _eS.vf[2] = b3asm::ldq((_b1 + 0)); /* lqc2 $vf3, 0x10(%1) */ _eS.vf[3] = b3asm::ldq((_b1 + 16)); /* lqc2 $vf4, 0x20(%1) */ _eS.vf[4] = b3asm::ldq((_b1 + 32)); /* lqc2 $vf5, 0x30(%1) */ _eS.vf[5] = b3asm::ldq((_b1 + 48)); /* lqc2 $vf6, 0x40(%1) */ _eS.vf[6] = b3asm::ldq((_b1 + 64)); /* lqc2 $vf7, 0x50(%1) */ _eS.vf[7] = b3asm::ldq((_b1 + 80)); /* lqc2 $vf8, 0x60(%1) */ _eS.vf[8] = b3asm::ldq((_b1 + 96)); /* lqc2 $vf9, 0x70(%1) */ _eS.vf[9] = b3asm::ldq((_b1 + 112)); /* lqc2 $vf11, 0x0(%2) */ _eS.vf[11] = b3asm::ldq((_b2 + 0)); /* lqc2 $vf12, 0x10(%2) */ _eS.vf[12] = b3asm::ldq((_b2 + 16)); /* lqc2 $vf13, 0x20(%2) */ _eS.vf[13] = b3asm::ldq((_b2 + 32)); /* lqc2 $vf14, 0x30(%2) */ _eS.vf[14] = b3asm::ldq((_b2 + 48)); /* lqc2 $vf15, 0x0(%3) */ _eS.vf[15] = b3asm::ldq((_b3 + 0)); /* lqc2 $vf16, 0x10(%3) */ _eS.vf[16] = b3asm::ldq((_b3 + 16)); /* lqc2 $vf17, 0x20(%3) */ _eS.vf[17] = b3asm::ldq((_b3 + 32)); /* lqc2 $vf18, 0x30(%3) */ _eS.vf[18] = b3asm::ldq((_b3 + 48)); /* lqc2 $vf19, 0x0(%4) */ _eS.vf[19] = b3asm::ldq((_b4 + 0)); } while (0);
    // vcallms 0x0; cfc2.i $0, $vi0
    if constexpr (C) {
        launch_checked(_eS);
    } else if (launch_native(_eS) == 0u) {
        ++g_unit;
        b3asm::vcallms(_eS, 0u);
    }
    do { unsigned char* _b0 = b3asm::host_base(out); /* sqc2 $vf4, 0x20(%0) */ b3asm::stq((_b0 + 32), _eS.vf[4]); /* sqc2 $vf3, 0x10(%0) */ b3asm::stq((_b0 + 16), _eS.vf[3]); /* sqc2 $vf5, 0x30(%0) */ b3asm::stq((_b0 + 48), _eS.vf[5]); /* sqc2 $vf2, 0x0(%0) */ b3asm::stq((_b0 + 0), _eS.vf[2]); } while (0);
}
#undef vu_game_004839E0
#undef _gTargetParamPosMtx
#undef _gTargetParamVelMtx
#undef D_00522660

// the generated wrapper's signature (b3gen_001618C0) for native_entry: the same parameter reads
template <bool C>
void entry(b3host::gp<void> a0, b3host::gp<void> a1, float a2) {
    run<C>(a0.cast<UnkStruct_001618C0>(), a1.cast<UnkStruct_001618C0_m>(), ps2f(a2));
}

}  // namespace b3spline

namespace b3native::hot {
namespace {

constexpr gaddr kSpline = 0x001618C0u;
constexpr gaddr kSplineImage = 0x004839E0u;   // vu_game_004839E0
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif

enum class Why : int { kOk, kNull, kBusy, kThread, kRange, kEnv, kDataflow, kN };

struct Counts {
    std::uint64_t calls = 0, native = 0, refused[static_cast<int>(Why::kN)] = {};
    std::uint64_t checks = 0, differ = 0, regs_bad = 0, core_bad = 0, data_bad = 0, out_bad = 0, nested = 0;
    unsigned printed = 0;
};
Counts g_n;
bool g_busy = false;
const b3host::HostThread* g_owner = nullptr;
[[maybe_unused]] int g_env_ok = -1;   // native mode: the game thread's RZ + FZ, seen at the first call (=2: every call)

struct BusyGuard {
    BusyGuard() { g_busy = true; }
    ~BusyGuard() { g_busy = false; }
    BusyGuard(const BusyGuard&) = delete;
    BusyGuard& operator=(const BusyGuard&) = delete;
};

bool env_ok(bool every) {
#if B3NM_FLOATS && defined(B3HOST_HAVE_PS2_FLOAT_ENV)
    if (every) return b3host::in_ps2_float_env();
    if (g_env_ok < 0) g_env_ok = b3host::in_ps2_float_env() ? 1 : 0;
    return g_env_ok == 1;
#else
    (void)every;
    return true;   // launch_native sets Ps2FloatEnv itself (or vufast runs ref: no environment)
#endif
}

Why take(const CallArgs& a) {
    if constexpr (kDataflow) return Why::kDataflow;
    if (g_busy) return Why::kBusy;
    const b3host::HostThread* t = b3host::host_thread();
    if (g_owner == nullptr) g_owner = t;
    if (t != g_owner) return Why::kThread;
    const auto* me = static_cast<const std::uint8_t*>(b3host::host_pointer(arg(a, 0), 0x42u));
    if (me == nullptr) return Why::kRange;
    if (me[0x41] == 0xFFu) return Why::kNull;
    if (!env_ok(spline_mode() == 2)) return Why::kEnv;
    return Why::kOk;
}

void summary(const char* when) {
    const Counts& c = g_n;
    const std::uint64_t* rf = c.refused;
    std::printf("[b3native] SPLINE (B3NATIVE_SPLINE %d)%s: func_001618C0: %llu calls, %llu native, %llu uploads, %llu unit "
                "fallbacks (vcallms); refused: %llu null record, %llu busy, %llu thread, %llu range, %llu float env, "
                "%llu dataflow\n",
                spline_mode(), when, (unsigned long long)c.calls, (unsigned long long)c.native,
                (unsigned long long)b3spline::g_uploads, (unsigned long long)b3spline::g_unit, (unsigned long long)rf[1],
                (unsigned long long)rf[2], (unsigned long long)rf[3], (unsigned long long)rf[4], (unsigned long long)rf[5],
                (unsigned long long)rf[6]);
    if (spline_mode() == 2)
        std::printf("[b3native] SPLINE check%s: %llu whole calls compared, %llu differ (VU0 registers %llu, VU0 settled state "
                    "%llu, VU0 data %llu, out %llu); %llu upload calls' launches compared, %llu differ (registers %llu, "
                    "settled state %llu, data %llu); nested (HOT_CHECK) %llu\n",
                    when, (unsigned long long)c.checks, (unsigned long long)c.differ, (unsigned long long)c.regs_bad,
                    (unsigned long long)c.core_bad, (unsigned long long)c.data_bad, (unsigned long long)c.out_bad,
                    (unsigned long long)b3spline::g_lchecks, (unsigned long long)b3spline::g_ldiffer,
                    (unsigned long long)b3spline::g_lregs, (unsigned long long)b3spline::g_lcore,
                    (unsigned long long)b3spline::g_ldata, (unsigned long long)c.nested);
#if defined(B3HOST_HAVE_PS2_FLOAT_ENV)
    namespace qf = b3fp::vufast::qfast;
    if (const int qm = qf::mode(); qm != 0) {
        std::printf("[b3native] Q-FAST (B3_VU_QFAST %d)%s: %llu DIV / SQRT / RSQRT compared with ref's, %llu differ",
                    qm, when, (unsigned long long)qf::g_compared.load(std::memory_order_relaxed),
                    (unsigned long long)qf::g_differ.load(std::memory_order_relaxed));
        if (qf::g_first_taken.load(std::memory_order_relaxed) != 0u)
            std::printf("; first: op %u (0 div, 1 sqrt, 2 rsqrt) operands %08X %08X fast %08X ref %08X", unsigned(qf::g_first[0]),
                        unsigned(qf::g_first[1]), unsigned(qf::g_first[2]), unsigned(qf::g_first[3]), unsigned(qf::g_first[4]));
        std::printf("\n");
    }
#endif
    std::fflush(stdout);
}
void at_exit_summary() { summary(" (end)"); }

// the first difference between two b3asm::State (the whole register file), or nullptr
const char* state_differ(const b3asm::State& a, const b3asm::State& b, unsigned& at) {
    if (const char* w = b3spline::vu_regs_differ(a, b, at)) return w;
    for (unsigned k = 0; k < 32; ++k)
        for (unsigned l = 0; l < 4; ++l)
            if (a.gpr[k].w[l] != b.gpr[k].w[l]) { at = k * 4 + l; return "gpr (reg*4+word)"; }
    for (unsigned k = 0; k < 32; ++k)
        if (a.fpr[k] != b.fpr[k]) { at = k; return "fpr"; }
    at = 0;
    if (a.sa != b.sa) return "SA";
    if (a.lo != b.lo || a.hi != b.hi || a.lo1 != b.lo1 || a.hi1 != b.hi1) return "LO / HI";
    if (a.cmsar0 != b.cmsar0) return "CMSAR0";
    return nullptr;
}
void detail_line(const char* what, unsigned at, std::uint32_t nv, std::uint32_t gv) {
    if (g_n.printed >= 12) return;
    ++g_n.printed;
    std::printf("[b3native] SPLINE check: call %llu differs: %s %u native %08X generated %08X\n", (unsigned long long)g_n.calls, what,
                at, unsigned(nv), unsigned(gv));
}

// =2, a call with no upload to make: the native on the real state, put back; the generated function kept; compared
void check_whole(const CallArgs& a, CallResult& r, HookEntry next, unsigned char* outh) {
    b3asm::State& s = b3asm::state();
    vu0aot::Core& c = platform::vu0_core();
    std::uint8_t* data = platform::vu0_data_bytes();
    static b3asm::State s0, sn;   // off the game thread's stack (one thread: take)
    static vu0aot::Core c0, cn;
    static std::uint8_t d0[4096], dn[4096];
    std::uint8_t out0[0x40], outn[0x40];
    s0 = s;
    c0 = c;
    std::memcpy(d0, data, 4096);
    std::memcpy(out0, outh, 0x40);
    {
        BusyGuard busy;
        CallResult rn = r;
        b3host::native_entry<&b3spline::entry<false>>(a, rn);
    }
    sn = s;
    cn = c;
    std::memcpy(dn, data, 4096);
    std::memcpy(outn, outh, 0x40);
    s = s0;
    c = c0;
    std::memcpy(data, d0, 4096);
    std::memcpy(outh, out0, 0x40);
    {
        BusyGuard busy;
        next(a, r);   // the generated function: its effects kept
    }
    ++g_n.checks;
    bool bad = false;
    unsigned at = 0;
    if (const char* w = state_differ(sn, s, at)) {
        ++g_n.regs_bad;
        bad = true;
        const bool lane = w[0] == 'v' && w[1] == 'f';
        detail_line(w, at, lane ? sn.vf[at / 4].w[at % 4] : 0u, lane ? s.vf[at / 4].w[at % 4] : 0u);
    }
    if (const char* w = b3spline::core_differ(cn, c)) {
        ++g_n.core_bad;
        bad = true;
        detail_line(w, 0, w[0] == 'M' ? cn.mac : w[0] == 't' ? cn.tpc : 0u, w[0] == 'M' ? c.mac : w[0] == 't' ? c.tpc : 0u);
    }
    if (std::memcmp(dn, data, 4096) != 0) {
        ++g_n.data_bad;
        bad = true;
        detail_line("VU0 data memory", 0, 0, 0);
    }
    if (std::memcmp(outn, outh, 0x40) != 0) {
        ++g_n.out_bad;
        bad = true;
        for (unsigned k = 0; k < 0x40; k += 4)
            if (std::memcmp(outn + k, outh + k, 4) != 0) {
                std::uint32_t x, y;
                std::memcpy(&x, outn + k, 4);
                std::memcpy(&y, outh + k, 4);
                detail_line("out byte", k, x, y);
                break;
            }
    }
    if (bad) ++g_n.differ;
}

void spline(const CallArgs& a, CallResult& r, HookEntry next) {
    ++g_n.calls;
    const Why why = take(a);
    if (why != Why::kOk) {
        ++g_n.refused[static_cast<int>(why)];
        next(a, r);
        return;
    }
    if (spline_mode() == 2) [[unlikely]] {
        if (detail::g_counting) {
            ++g_n.nested;   // inside B3NATIVE_HOT_CHECK's native run: the native, as =1
        } else {
            unsigned char* outh = static_cast<unsigned char*>(b3host::host_pointer(arg(a, 1), 0x40u));
            if (vu0_current_code() == kSplineImage && outh != nullptr) {   // no upload either way: the whole call compared
                check_whole(a, r, next, outh);
            } else {   // the upload (once, by the native's copy of the unit's code), the launch compared in place
                BusyGuard busy;
                b3host::traced_entry<kSpline, &b3host::native_entry<&b3spline::entry<true>>>(a, r);
            }
            // once per power of two (a call that compared nothing -- an upload call whose launch fell back to vcallms
            // -- leaves k as it was and must not print the line again)
            static std::uint64_t last_k = 0;
            const std::uint64_t k = g_n.checks + b3spline::g_lchecks;
            if (k != last_k && k >= 16 && (k & (k - 1)) == 0) summary("");
            last_k = k;
            return;
        }
    }
    {
        BusyGuard busy;
        // the row's own entry around the native body: the native chain, watch / oracle hooks, the parameters as the
        // generated wrapper reads them (IncomingScope)
        b3host::traced_entry<kSpline, &b3host::native_entry<&b3spline::entry<false>>>(a, r);
    }
    ++g_n.native;
}

}  // namespace

int spline_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_SPLINE");
        const int v = e && *e ? std::atoi(e) : 0;
        return v == 1 || v == 2 ? v : 0;
    }();
    return m;
}

void spline_announce() {
    static const bool once = [] {
        std::printf("[b3native] SPLINE (B3NATIVE_SPLINE %d): func_001618C0 (the traffic spline cubic) as an exact host function, "
                    "VU0 image 004839E0 entry 0 as the generated specialised launch%s%s\n",
                    spline_mode(), kDataflow ? " (B3_DATAFLOW build: every call refused)" : "",
                    spline_mode() == 2 ? "; the check: the generated function (or its launch) kept, every call compared" : "");
        std::atexit(at_exit_summary);
        return true;
    }();
    (void)once;
}

void register_spline(std::vector<Fn>& out) {
    // zero tolerance: the generated statements in their order (B3NATIVE_HOT_CHECK expects 0 words)
    out.push_back({kSpline, "Spline", &spline, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
