// native_hot/hot.h -- native mode, owner K: the hottest EE functions of the race rewritten as native C++ (host pointers
// into the guest RAM image, host floats)
//   B3NATIVE_HOT=<list>          the functions made native
//   B3NATIVE_HOT_CHECK=<n>[:<max>]  differential check on recorded calls (PC analysis)
//   B3NATIVE_HOT_CHECK=<n>:<max>:<headroom>  ... and the virtual instructions a check needs before the next time event
//   B3NATIVE_HOT_TIME=native|gen every call timed (steady_clock, inclusive of what it calls) through the hook
//   B3NATIVE_HOT_STATS=1         calls per function at exit; with it or HOT_TIME every call goes through the row's hook
#ifndef B3NATIVE_HOT_H
#define B3NATIVE_HOT_H

#include "b3host/call.h"
#include "b3host/eeasm.h"
#include "b3host/host.h"
#include "hook_table.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace b3native::hot {

using b3host::gaddr;
using b3host::CallArgs;
using b3host::CallResult;
// A native: the call's register image in, its result out; `next` is the generated function (the layer below: call it
// for a path the native does not cover, the function's whole job then done by it)
using NativeFn = void (*)(const CallArgs& a, CallResult& r, HookEntry next);

struct Fn {
    gaddr address;
    const char* name;      // the short name B3NATIVE_HOT takes (and the report prints)
    NativeFn fn;
    bool deflt;            // in "all"
    float rel_tol = 2e-4f; // the check's float tolerance: |n - g| <= abs_tol + rel_tol * max(|n|, |g|)
    float abs_tol = 2e-4f;
};
// The registration functions, one per source file (hot.cpp calls each; no static registrars: the Vita links the native
// layer as a static library)
void register_wheels(std::vector<Fn>& out);       // wheels.cpp: line / triangle, the wheel collision
void register_physics(std::vector<Fn>& out);      // physics.cpp: CB3RaceCarPhysics::ApplyDrivingForces
void register_suspension(std::vector<Fn>& out);   // suspension.cpp: UpdateSuspension, CB3CollidingBody::Update
void register_ai(std::vector<Fn>& out);           // ai.cpp: CB3AILane / CB3AITargetSpline / CB3AIAvoidanceMap
void register_traffic(std::vector<Fn>& out);      // traffic.cpp: CB3TrafficAxle / CB3TrafficVehicle / the traffic spline
void register_world(std::vector<Fn>& out);        // world.cpp: the world-triangle cache and its polygon clipping
void register_manager(std::vector<Fn>& out);      // manager.cpp: CB3PhysicsManager, the sphere / mesh walk
void register_sort(std::vector<Fn>& out);         // sort.cpp: qsort of the physics manager's interval ends (batch 2)
void register_sound(std::vector<Fn>& out);        // sound.cpp: the RW Audio listener / sound-model EE code (batch 2)
void register_kdtree(std::vector<Fn>& out);       // kdtree.cpp: GT-1's early-outs round the collision VU0 programs
void register_sprcopy(std::vector<Fn>& out);      // sprcopy.cpp: GT-1's scratchpad copy
void register_hull(std::vector<Fn>& out);         // hull.cpp: CRASH-60's convex-hull edge clipping (not in "all")
void register_hull2(std::vector<Fn>& out);
void register_globe(std::vector<Fn>& out);        // globe.cpp: FE-60 WP-2, the World Tour globe's _Render
void register_im3d(std::vector<Fn>& out);         // im3d.cpp: MENU-30 G2, B3Im3d::RenderTristrip / RenderLinelist
void register_g2d(std::vector<Fn>& out);          // g2d.cpp: MENU-30 P4.2, Gt2dRenderer::_Dispatch (not in "all")
void register_triclip(std::vector<Fn>& out);      // triclip.cpp: RACE-GT TriClip
void register_fxspawn(std::vector<Fn>& out);      // fxspawn.cpp: P1 FX-SPAWN, func_0025D430 / func_0025D930
void register_spline(std::vector<Fn>& out);       // spline.cpp: P2b SPLINE, func_001618C0 the traffic spline

// triclip.cpp: B3NATIVE_TRICLIP=1 (func_00272EA0 0x272EA0's VU0 launches 338 / 347 / 437 / 442 / 447 as one exact host
// function) / 2
int triclip_mode();
void triclip_set_skip(bool on);
// fxspawn.cpp: B3NATIVE_FXSPAWN=1 (FxPopcorn 0x25D430 and FxSparks 0x25D930, SpawnBouncyPopcorn / SpawnBouncySpark
// inline, as exact host functions) / 2
int fxspawn_mode();
// the install line and the end summary (once)
void fxspawn_announce();
// spline.cpp: B3NATIVE_SPLINE=1 (Spline 0x1618C0: func_001618C0 as an exact host function, its VU0 launch as the
// generated specialised one through Vu0Unit::spline_launch) / 2
int spline_mode();
// the install line and the end summary (once)
void spline_announce();
// hull2.cpp; Crash Mode's game-thread natives: B3NATIVE_HULL=1 (HullToHull 0x2B8920, DoCollideHullToHull with its
// callees inline, as an exact host function) / 2
int hull_mode();
int hulltris_mode();
// the install lines and the end summaries (once)
void hull_announce();
// deform.cpp: B3NATIVE_NEAREST=1 (FindPointNearestTo 0x3DA920 and NearestPointOnHull 0x3DAA70, with
// NearestPointOnTriangle 0x3DABE0 inline, as exact host functions) / 2
int nearest_mode();
void nearest_announce();
void register_deform(std::vector<Fn>& out);   // deform.cpp: CRASH-N's vehicle-deform nearest point (not in "all")
// deform2.cpp: B3NATIVE_DEFORM=1 (ImpactBody 0x3DC730 and CreateDeformedHull
// 0x3D9C50 as host functions: the generated units' statements, their guest calls to DeformHullVerts, func_003DC1A0,
// RotateAndScaleCornerBones..., GetVirtualBones, CreateDeformedHull, GetHullPoints, MakeConvexHull, func_003D9360 made
// direct calls
int deform_mode();
void deform_announce();
void register_deform2(std::vector<Fn>& out);
// respond.cpp: B3NATIVE_RESPOND=1
int respond_mode();
void respond_announce();
void register_respond(std::vector<Fn>& out);
// aisub.cpp: B3NATIVE_AI_SUBSTEP=1 (NON-EXACT: CB3RaceCarPhysics::Update
// 0x1C4890 as the generated unit's copy in which AI racers, field_1914 1, sub-step as the player when dt > 1/60) / 2 (the
// whole-RAM shadow check of the copy without the AI sub-step against the generated function, kept); 0 (unset): off.
// Installs it even when B3NATIVE_HOT is unset; its counters every 300 VBlanks via counters_line.
int ai_substep_mode();
void ai_substep_announce();
void ai_substep_counters(std::uint64_t vblank);
void register_aisub(std::vector<Fn>& out);
// crashsub.cpp: B3NATIVE_CRASH_SUBSTEP=1
int crash_substep_mode();
void crash_substep_announce();
void crash_substep_counters(std::uint64_t vblank);
void register_crashsub(std::vector<Fn>& out);
// worldsphere.cpp: B3NATIVE_WORLDSPHERE=1
int worldsphere_mode();
void worldsphere_announce();
void register_worldsphere(std::vector<Fn>& out);
// sphere16.cpp: B3NATIVE_SPHERE16=1
int sphere16_mode();
void sphere16_announce();
void register_sphere16(std::vector<Fn>& out);
// the SPHERE16 / WORLDSPHERE counters during the run (their at_exit lines never print on the Vita): totals and the
// change since the last line.
void sphere16_counters(std::uint64_t vblank);
void worldsphere_counters(std::uint64_t vblank);
void counters_line(std::uint64_t vblank);
// worldsphere.cpp: B3NATIVE_WCACHE=1
namespace wsph {
int wcache_mode();
void wcache_announce();
void wcache_counters(std::uint64_t vblank);
// CRASH60 PARWORLD (worldsphere.cpp)
int parworld_mode();
}  // namespace wsph
void parworld_hooks(HookTable& hooks, std::vector<Hook>& set);
void parworld_counters(std::uint64_t vblank);
// hull2.cpp: B3NATIVE_HULLSEP=1 (NON-EXACT: DoCollideHullToHull's clip skipped for a pair that a conservative box /
// plane separation test proves apart: v0 0 returned, an estimate of the skipped charges charged) / 3
int hullsep_mode();
void hullsep_announce();
void hullsep_counters(std::uint64_t vblank);
// hull2.cpp / deform.cpp for those callers: the native run directly when B3NATIVE_HULL / B3NATIVE_NEAREST is 1 and its
// hook is what dispatch would run (hot_direct_row), the row's cost charged as dispatch charges it
bool hull_direct(gaddr params, CallResult& r);
// B3NATIVE_SPEC_HULL=1 (the pair loop's DoCollideHullToHull calls computed ahead on a helper thread from snapshots,
// used when the live inputs equal them byte for byte) / 2 (every hit also run live and compared); 0 (unset): off.
int spec_hull_mode();
void spec_hull_hooks(HookTable& hooks, std::vector<Hook>& set);
bool nearest_direct(gaddr self, gaddr v, gaddr hull, gaddr pts, int bone, gaddr out);
// pmu.cpp: B3NATIVE_PMU=1
int pmu_mode();
void pmu_announce();
void pmu_counters(std::uint64_t vblank);
void register_pmu(std::vector<Fn>& out);
// world.cpp for pmu.cpp: GetIntervals' native entry (hot_direct_row's key) and its body on one CB3ActiveBody
NativeFn get_intervals_native();
void get_intervals_on(gaddr body);
// kdtree.cpp: VU0BSkip's test and skip (true: v0 = 0 returned, nothing else to run); false: not skipped (counted)
bool vu0b_try_skip(const CallArgs& a, CallResult& r, HookEntry next);

// three exact cuts of the player-crash step, each default 0 (not in "all", not in kDefaults / kPerfDetail), each
// installed even when B3NATIVE_HOT is unset; =1 the native, =2 its check (ramcheck.h, the generated function kept).
int rigvis_mode();
void rigvis_announce();
void rigvis_counters(std::uint64_t vblank);
void register_rigvis(std::vector<Fn>& out);
// two more exact cuts, each default 0 (not in "all", not in kDefaults / kPerfDetail), installed even when B3NATIVE_HOT
// is unset; =1 the native, =2 its check (ramcheck.h, the generated function kept).
int crashmode_mode();
void crashmode_announce();
void crashmode_counters(std::uint64_t vblank);
void register_crashmode(std::vector<Fn>& out);
void crashmode_set_hooks(const HookTable* hooks);   // the table (hot::install's)
// obj->vtable[slot](obj) (vptr at +0) as an int when dispatch would run a plain "game:matched" row that is a retail
// 2-instruction getter (a constant, or a field of obj)
bool getter_vcall(gaddr obj, std::uint32_t slot, std::int32_t* v);
// B3NATIVE_SNDTREE (sndtree.cpp): ObjStart 0x2928D0 / ObjFinish 0x292820, RW Audio's execute tree, the library's
// execute callbacks through call_direct, idle virtual voices and quiet SPU2 voices in place.
int sndtree_mode();
void sndtree_announce();
void sndtree_counters(std::uint64_t vblank);
void register_sndtree(std::vector<Fn>& out);
// B3NATIVE_CAMRAY (camray.cpp): KdLine 0x3BEF60 CGtCollisionKDTree::IntersectLine, each soup16 leaf without dispatch
// (kdtree.cpp line_cb_direct).
int camray_mode();
void camray_announce();
void camray_counters(std::uint64_t vblank);
void register_camray(std::vector<Fn>& out);
// kdtree.cpp for camray.cpp: func_00273400(line, soup16, cb, ctx) through LineCbNoHit's test without dispatch when its
// hook is what dispatch would run (no POISON), the row's cost charged
bool line_cb_direct(gaddr line, gaddr soup, std::uint32_t cb, gaddr ctx);
// B3NATIVE_STRIPMEMO (stripmemo.cpp): FlatTexMemo 0x218D00 Gt2dRenderer::RenderTriStripFlatTex, its vertex loop's bytes
// memoised on its full inputs.
int stripmemo_mode();
void stripmemo_announce();
void stripmemo_counters(std::uint64_t vblank);
void register_stripmemo(std::vector<Fn>& out);
// B3NATIVE_TRAFFIC_POS=1 (traffic.cpp): the existing UpdatePosition native (0x172E40 CB3TrafficVehicle::UpdatePosition,
// not in "all") on whatever B3NATIVE_HOT says; 0 (unset): as the list says.
int traffic_pos_mode();

// globe.cpp: B3NATIVE_GLOBE_FAST=1 (GlobeRender native) / 2 (the check: the generated function runs, the fast kernel
// dry and compared); 0 (unset): off. Installs GlobeRender even when B3NATIVE_HOT is unset.
int globe_fast_mode();
// =2: the check's pass-through hooks (DrawInvisiblePolys, DrawGlobeHalo, RenderLinelist, RenderTristrip) appended to
// `set`
void globe_check_hooks(HookTable& hooks, std::vector<Hook>& set);

// im3d.cpp: B3NATIVE_IM3D_FAST=1 (Im3dTristrip 0x365040 / Im3dLinelist 0x364920 native) / 2 (the check: the generated
// functions run, the native packet writer on a shadow, compared); 0 (unset): off.
int im3d_fast_mode();
// =2: the check's pass-through hook on _rwDMAOpenVIFPkt 0x1F3080 appended to `set`
void im3d_check_hooks(HookTable& hooks, std::vector<Hook>& set);

// MENU-30 full speed P4.2 (g2d.cpp): B3NATIVE_G2D_FAST=1 (G2dDispatch 0x21A4F0 native) / 2 (the check: the generated
// function runs, the native copy kernel on a shadow, compared); 0 (unset): off.
int g2d_fast_mode();
// =2: the check's pass-through hook on _rwDMAOpenVIFPkt 0x1F3080 appended to `set`
void g2d_check_hooks(HookTable& hooks, std::vector<Hook>& set);
// the counts / check line at exit (registered once)
void g2d_install_report();

// fntime.cpp: B3NATIVE_FN_TIME=<list> -- inclusive wall time of guest functions through pass-through port hooks
// (installed after the natives: they time what runs), split by whether the player's car is crashed
bool install_fn_time(HookTable& hooks);

// The install (native_play): reads B3NATIVE_HOT / _CHECK / _STATS; false (nothing installed, a message on stderr) on an
// unknown name or a refused hook. Installs nothing when B3NATIVE_HOT is unset.
bool install(HookTable& hooks);
// the static cost dispatch charges for a call to `fn` (its row's: native_override(fn)->cost; 0: no row or self-costing)
std::uint32_t cost_of(gaddr fn);
// the row dispatch runs at `address` when its entry is hot's own hook of the native `fn` with nothing above it (no
// other hook layer such as fn-time's or a mod's; B3NATIVE_HOT_CHECK / _TIME off)
const b3host::NativeOverride* hot_direct_row(gaddr address, NativeFn fn, HookEntry* entry);
// a call site's hot_direct_row, looked up again when the dispatch table's generation changes; the row's entry and
// `enabled` read live on every call (dispatch's native_override answers null for a row switched off)
struct HotDirect {
    std::uint32_t gen = ~0u;
    const b3host::NativeOverride* row = nullptr;
    HookEntry entry = nullptr;
    const b3host::NativeOverride* get(gaddr address, NativeFn fn) {
#if defined(B3NM_CALLS) && B3NM_CALLS
        const std::uint32_t g = b3host::g_table_generation;
        if (gen != g) [[unlikely]] {
            row = hot_direct_row(address, fn, &entry);
            gen = g;
        }
#else
        row = hot_direct_row(address, fn, &entry);
#endif
        if (!row || row->entry != entry || !row->enabled->load(std::memory_order_relaxed)) return nullptr;
        return row;
    }
};

// ---- virtual time ----
namespace detail {
#if defined(__vita__)
// plain globals on the Vita (the check is a PC tool; a thread_local there is an emulated-TLS call in every charge())
inline bool g_counting = false;
inline std::uint64_t g_counted = 0;
#else
inline thread_local bool g_counting = false;       // the check's native run: count, do not charge
inline thread_local std::uint64_t g_counted = 0;
#endif
// hull2.cpp's HullMemo: while counting, each charge also appended here when set (the memo's fill records the native's
// charges in order, then replays them one by one; the normal path is untouched)
inline std::vector<std::uint32_t>* g_charges = nullptr;
}
// the cost of guest work the native stands for (callees it no longer dispatches)
inline void charge(std::uint32_t instructions) {
    if (detail::g_counting) [[unlikely]] {
        detail::g_counted += instructions;
        if (detail::g_charges) detail::g_charges->push_back(instructions);
        return;
    }
    if (instructions) b3host::add_cost(instructions);
}
// a callee's cost looked up once (a function-local static per call site: cost_of runs at the first call)
#define B3HOT_COST(addr) ([] { static const std::uint32_t c = ::b3native::hot::cost_of(addr); return c; }())

// ---- guest memory ----
// a guest address (RAM or scratchpad) as a host pointer; fatal outside both (as the generated code's access)
template <class T> [[gnu::always_inline]] inline T* gp(gaddr a) {
    void* p = b3host::host_pointer(a, static_cast<std::uint32_t>(sizeof(T)));
    if (!p) [[unlikely]] b3host::fatal("native_hot: guest access outside RAM / scratchpad");
    return static_cast<T*>(p);
}
[[gnu::always_inline]] inline float ldf(gaddr a) { float f; std::memcpy(&f, gp<float>(a), 4); return f; }
[[gnu::always_inline]] inline void stf(gaddr a, float f) { std::memcpy(gp<float>(a), &f, 4); }
[[gnu::always_inline]] inline std::uint32_t ldw(gaddr a) { std::uint32_t v; std::memcpy(&v, gp<std::uint32_t>(a), 4); return v; }
[[gnu::always_inline]] inline void stw(gaddr a, std::uint32_t v) { std::memcpy(gp<std::uint32_t>(a), &v, 4); }

// a quad as four floats (CGtV3d / CGtV4d: 16 bytes, w the fourth)
struct alignas(16) V4 {
    float x, y, z, w;
};
[[gnu::always_inline]] inline V4 ldv(gaddr a) { V4 v; std::memcpy(&v, gp<V4>(a), 16); return v; }
[[gnu::always_inline]] inline void stv(gaddr a, const V4& v) { std::memcpy(gp<V4>(a), &v, 16); }
[[gnu::always_inline]] inline V4 from_q(const u_long128& q) { return std::bit_cast<V4>(q); }
[[gnu::always_inline]] inline u_long128 to_q(const V4& v) { return std::bit_cast<u_long128>(v); }

// ---- the call's registers ----
[[gnu::always_inline]] inline gaddr arg(const CallArgs& a, unsigned i) { return a.gpr[i].w[0]; }
[[gnu::always_inline]] inline std::int32_t iarg(const CallArgs& a, unsigned i) { return static_cast<std::int32_t>(a.gpr[i].w[0]); }
[[gnu::always_inline]] inline float farg(const CallArgs& a, unsigned i) { return std::bit_cast<float>(a.fpr[i]); }
[[gnu::always_inline]] inline void ret_int(CallResult& r, std::int32_t v) {   // v0 sign-extended, as the EE leaves it
    const std::uint64_t x = static_cast<std::uint64_t>(static_cast<std::int64_t>(v));
    r.v0.w[0] = static_cast<std::uint32_t>(x);
    r.v0.w[1] = static_cast<std::uint32_t>(x >> 32);
}
[[gnu::always_inline]] inline void ret_float(CallResult& r, float f) { r.f0 = std::bit_cast<std::uint32_t>(f); }

// ---- calling the generated code (a callee kept): through dispatch, as the generated caller does ----
inline void call(gaddr fn, const CallArgs& a, CallResult& r) { b3host::detail::dispatch(fn, a, r); }
// a call with guest-address / integer arguments in a0.. and float arguments in f12..; the result registers back. The
// callee's static cost is charged by dispatch (charge nothing for it).
inline CallResult call_regs(gaddr fn, std::initializer_list<std::uint32_t> gprs, std::initializer_list<float> fprs = {}) {
    CallArgs a;
    for (std::uint32_t v : gprs) {
        const std::uint64_t x = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(v)));
        a.gpr[a.n_gpr].w[0] = static_cast<std::uint32_t>(x);
        a.gpr[a.n_gpr].w[1] = static_cast<std::uint32_t>(x >> 32);
        ++a.n_gpr;
    }
    for (float f : fprs) a.fpr[a.n_fpr++] = std::bit_cast<std::uint32_t>(f);
    a.sp = b3host::guest_sp();
    CallResult r;
    b3host::detail::dispatch(fn, a, r);
    return r;
}
// a retail libm function of one float (sinf 0x11E138, ...: self-costing rows, so the virtual time is the original's)
inline float call_f1(gaddr fn, float x) { return std::bit_cast<float>(call_regs(fn, {}, {x}).f0); }

// ---- VU0 ----
// the VU0 image the code manager says is loaded (CGtVu0CodeManager::gmpCurrentVu0Code, guest 0x004E2D58)
inline gaddr vu0_current_code() { return ldw(0x004E2D58u); }

}  // namespace b3native::hot

#endif
