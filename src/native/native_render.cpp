// native_render.cpp -- native mode N2 (stage RENDER): render-lite.
//   B3NM_RENDER builds: on by default; B3NATIVE_RENDER_LITE=0 turns it off.
//   other native builds: B3NATIVE_RENDER_LITE=1 turns it on.
//   B3NATIVE_RENDER_LITE_SET=<hex>[,<hex>...] replaces the default set with addresses from kLeaves
#if !defined(B3_NATIVE_MODE) || !B3_NATIVE_MODE
#error "src/native/native_render.cpp belongs to native-mode builds only"
#endif

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "b3host/call.h"
#include "hook_table.h"

// B3NATIVE_ENVVIS, pass 2: the host copy of DoUnitFrustumTesting (see pass2's ENVVIS section)
#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3/GtMathPs2.h"
#include "native_hot/hot.h"
#include "platform.h"

namespace b3native {
namespace {

struct Leaf {
    b3host::gaddr address;
    bool on;            // in the default set
    const char* name;
};

// Every one is a void function (or an int whose callers all drop the result: func_0026AF50), reached by dispatch.
constexpr Leaf kLeaves[] = {
    // vehicles: the packet path below traffic Draw / CB3RaceCar::Draw (RenderObject 0x21FBB0, RenderDeformedObject
    // 0x21F790, VU0 251 / 362, SetTexture's texture-cache upload); the frustum tests and irradiance are the callers'
    {0x0021E6F0u, true, "RenderVehicle__18CB3VehicleRenderer"},
    {0x003033F0u, true, "RenderShadows__12CB3ShadowMgrFi"},
    // track: inside RenderBeforeVehicles / RenderAfterSpecular (DoUnitFrustumTesting, func_0026AE30 and the
    // render-state calls stay)
    {0x0026AF50u, true, "func_0026AF50 (CB3TrackRenderer mesh)"},
    {0x0026B2B0u, true, "EndMaterial__16CB3TrackRendererFv"},
    {0x0026B2F0u, true, "ReallySetMaterial__16CB3TrackRendererFv"},
    {0x00332D00u, true, "RenderBackdrop__14CB3StaticTrack"},
    {0x0021D770u, true, "RenderStaticObject__14CB3StaticTrack"},
    {0x0021C590u, true, "RenderAfterVehicles__16CB3StreamedTrackFv"},
    // sky, environment map, GS registers, full-screen passes
    {0x00222F70u, true, "ClearOffscreenBuffer__18CB3GraphicsManagerFUi"},
    {0x002BC380u, true, "RenderSky__21CB3EnvironmentManagerFv"},
    {0x002BC2B0u, true, "RenderSunBlob__21CB3EnvironmentManagerFv"},
    {0x002BC270u, true, "RenderClouds__21CB3EnvironmentManagerFv"},
    {0x002253C0u, true, "SendRegistersToGS__13CB3CameraDataCFv"},
    {0x002BC140u, true, "RenderSkyToEnvironmentMap__21CB3EnvironmentManagerFv"},
    {0x002BC070u, true, "RenderSunToEnvironmentMap__21CB3EnvironmentManagerFv"},
    {0x00222CA0u, true, "func_00222CA0 (GS packet, InvalidateCurrentTexture)"},
    {0x002274B0u, true, "RenderFullScreenSpecular__18CB3GraphicsManager"},
    {0x002419C0u, true, "Render__6CB3Fog"},
    {0x002659C0u, true, "Render__8CB3BloomFbb"},
    // not in the default set (no tracker region of their own yet)
    {0x0021D550u, false, "RenderWater__14CB3StaticTrack"},
    {0x002F99E0u, false, "func_002F99E0"},
};
constexpr std::size_t kMax = sizeof(kLeaves) / sizeof(kLeaves[0]);

std::atomic<std::uint64_t> g_counts[kMax];

template <std::size_t I>
void skip(const b3host::CallArgs&, b3host::CallResult&) { g_counts[I].fetch_add(1, std::memory_order_relaxed); }

template <std::size_t... I>
constexpr auto make_skips(std::index_sequence<I...>) {
    return std::array<HookEntry, sizeof...(I)>{&skip<I>...};
}
constexpr auto kSkip = make_skips(std::make_index_sequence<kMax>{});
HookEntry g_next[kMax] = {};

bool env_on() {
    const char* e = std::getenv("B3NATIVE_RENDER_LITE");
#if defined(B3NM_RENDER) && B3NM_RENDER
    return !(e && std::strcmp(e, "0") == 0);
#else
    return e && std::strcmp(e, "1") == 0;
#endif
}

// The set: kLeaves' defaults, or B3NATIVE_RENDER_LITE_SET's addresses (each must be in kLeaves). Empty on a bad list.
std::vector<std::size_t> chosen() {
    std::vector<std::size_t> out;
    const char* e = std::getenv("B3NATIVE_RENDER_LITE_SET");
    if (!e || !*e) {
        for (std::size_t i = 0; i < kMax; ++i)
            if (kLeaves[i].on) out.push_back(i);
        return out;
    }
    for (const char* q = e; *q;) {
        char* end = nullptr;
        const unsigned long a = std::strtoul(q, &end, 16);
        if (end == q) break;
        std::size_t i = 0;
        while (i < kMax && kLeaves[i].address != a) ++i;
        if (i == kMax) {
            std::fprintf(stderr, "native_render: 0x%08lX is not a render-lite leaf (src/native/native_render.cpp): render-lite off\n", a);
            return {};
        }
        out.push_back(i);
        q = *end == ',' ? end + 1 : end;
    }
    return out;
}

struct Report {
    std::vector<std::size_t> set;
    ~Report() {
        for (std::size_t i : set)
            std::printf("native_render: 0x%08X %s skipped %llu calls\n", unsigned(kLeaves[i].address), kLeaves[i].name,
                        (unsigned long long)g_counts[i].load());
    }
};
std::unique_ptr<Report> g_report;

bool pass1_install(HookTable& hooks) {
    if (!env_on()) return false;
    const std::vector<std::size_t> set = chosen();
    if (set.empty()) return false;
    std::vector<Hook> hs;
    for (std::size_t i : set) {
        if (!hooks.has_row(kLeaves[i].address)) {
            std::fprintf(stderr, "native_render: 0x%08X has no native row: render-lite off\n", unsigned(kLeaves[i].address));
            return false;
        }
        hs.push_back({kLeaves[i].address, HookLayer::kPort, kSkip[i], &g_next[i]});
    }
    std::string error;
    if (!hooks.install("port:native_render", hs, &error)) {
        std::fprintf(stderr, "native_render: %s: render-lite off\n", error.c_str());
        return false;
    }
    g_report = std::make_unique<Report>();
    g_report->set = set;
    std::printf("native_render: render-lite on, %zu packet leaves return at once (N2; B3NATIVE_RENDER_LITE)\n", set.size());
    std::fflush(stdout);
    return true;
}

}  // namespace
}  // namespace b3native

// ---- DoUnitFrustumTesting 0x21D080 for camera 0 only (B3NATIVE_ENVVIS; pass 2's ENVVIS section) ----
// gen/native_nm/units/B3StreamedTrackPS2_0021D080.cpp verbatim
int b3gen_00274AF0(b3host::gp<void> a0, b3host::gp<void> a1);
int b3gen_002BF2E0(b3host::gp<void> a0, b3host::gp<void> a1);
void b3gen_003D7F70(b3host::gp<void> self, b3host::gp<void> a0);
void b3gen_0021D080(b3host::gp<void> self);

namespace b3n_envvis {

using namespace GtMathPs2;

class CGtFrustum;
class CGtExtrudedBox;
class CGtOrientedBox;

struct UnkStruct_0021D080_cam {
    unsigned char pad_0[0xD0];
    CGtV3d field_D0;
    unsigned char pad_E0[0x150];
};
struct UnkStruct_0021D080_gm {
    unsigned char pad_0[0x470];
    UnkStruct_0021D080_cam field_470[4];
};

struct UnkStruct_0021D080_u {
    unsigned char pad_0[0x10];
    CGtV3d field_10[4];
};

struct UnkStruct_0021D080_sb {
    CGtV3d field_0[8];
};

struct UnkStruct_0021D080_ob {
    unsigned char pad_0[0xE0];
};

class GtIntersection {
public:
    static int IntersectFrustum(const CGtFrustum &f, const CGtExtrudedBox &b);
    static int IntersectSphere(CGtSphere s, const CGtOrientedBox &b);
};

class CB3StreamedTrack {
public:
    void DoUnitFrustumTestingCam0();   // DoUnitFrustumTesting with the camera loop's bound 1
    unsigned char pad_0[0x58];
    unsigned short field_58[17];
    unsigned char pad_7A[0x2];
    b3host::gp<UnkStruct_0021D080_u> field_7C[17];
};

struct UnkStruct_0021D080_pad { int x[8]; UnkStruct_0021D080_pad() {} ~UnkStruct_0021D080_pad() {} };

class CB3GraphicsManager;
#define D_00665EC0 (b3host::guest_global<CB3GraphicsManager>(0x00665EC0u))   // decomp2host T4: guest global
void ConvertTo__20CGtSimpleOrientedBoxCFP14CGtOrientedBox(const UnkStruct_0021D080_sb *, UnkStruct_0021D080_ob *);   // decltype only
#define ConvertTo__20CGtSimpleOrientedBoxCFP14CGtOrientedBox (b3host::guest_fn_direct<decltype(ConvertTo__20CGtSimpleOrientedBoxCFP14CGtOrientedBox), 0x003D7F70u, &::b3gen_003D7F70>::call)   // decomp2host: guest call

static inline CGtV3d DoUnitFrustumTesting_inl1(const CGtV3d &a) {
    u_long128 t;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; /* vadd.xyz %0, $vf0, $vf0 */ _o0 = b3asm::vadd<7>(b3asm::vf0(), b3asm::vf0(), b3asm::vf0()); b3asm::vf_out(t, _o0); } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(t); b3asm::Q _o1 = b3asm::vf_in(a.mData); /* vaddw.y %0, $vf0, %1w */ _o0 = b3asm::vadd<2>(_o0, b3asm::vf0(), b3asm::bc<3>(_o1)); b3asm::vf_out(t, _o0); } while (0);
    return CGtV3d(t);
}

static inline CGtV3d DoUnitFrustumTesting_inl2(const CGtV3d &a, const CGtV3d &b) {
    u_long128 r;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.mData); b3asm::Q _o2 = b3asm::vf_in(b.mData); /* vadd.xyz %0, %1, %2 */ _o0 = b3asm::vadd<7>(_o1, _o1, _o2); b3asm::vf_out(r, _o0); } while (0);
    return CGtV3d(r);
}

// 0x0021D080, the camera loop's bound 1 (marked); every other statement as the generated unit's
void CB3StreamedTrack::DoUnitFrustumTestingCam0()
{
  int v0[2];
  UnkStruct_0021D080_cam *cam;
  for (v0[1] = 0; v0[1] < 17; v0[1]++)
  {
    field_58[v0[1]] = 0;
  }

  for (v0[1] = 0; v0[1] < 1; v0[1]++)   // camera 0 only (was v0[1] < 4)
  {
    cam = &(b3host::pcast<UnkStruct_0021D080_gm>((&D_00665EC0)))->field_470[v0[1]];
    int sh __attribute__((uninitialized)); sh = v0[1] * 2; /* decomp2host T8 */
    int mask;
    for (v0[0] = 0; v0[0] < 17; v0[0]++)
    {
      b3host::gp<UnkStruct_0021D080_u> *pu __attribute__((uninitialized)); pu = &field_7C[v0[0]]; /* decomp2host T8 */
      mask = ~(3 << sh);
      if ((*pu) == 0)
      {
        goto none;
      }
      int v;
      int r __attribute__((uninitialized)); r = GtIntersection::IntersectFrustum(*(b3host::pcast<const CGtFrustum>(cam)), *(b3host::pcast<const CGtExtrudedBox>((*pu)->field_10))); /* decomp2host T8 */
      if (r == 0)
      {
        v = 0;
      }
      else
        if (r == 2)
      {
        v = 1;
      }
      else
      {
        b3host::GuestLocal<CGtSphere> b3_esc_s; CGtSphere &s = *b3_esc_s; /* decomp2host T31: escapes into guest memory */
        CGtV3d c[8];
        b3host::GuestLocal<UnkStruct_0021D080_sb> b3_esc_sb; UnkStruct_0021D080_sb &sb = *b3_esc_sb; /* decomp2host T31: escapes into guest memory */
        b3host::GuestLocal<UnkStruct_0021D080_ob> b3_esc_ob; UnkStruct_0021D080_ob &ob = *b3_esc_ob; /* decomp2host T31: escapes into guest memory */
        UnkStruct_0021D080_pad pad;
        s.SetPosition(cam->field_D0);
        s.SetRadius(100.0f);
        UnkStruct_0021D080_u *u __attribute__((uninitialized)); u = *pu; /* decomp2host T8 */
        CGtV3d h __attribute__((uninitialized)); h = DoUnitFrustumTesting_inl1(u->field_10[0]); /* decomp2host T8 */
        c[0] = u->field_10[0];
        c[1] = u->field_10[1];
        c[2] = u->field_10[2];
        c[3] = u->field_10[3];
        c[4] = DoUnitFrustumTesting_inl2(c[0], h);
        c[5] = DoUnitFrustumTesting_inl2(c[1], h);
        c[6] = DoUnitFrustumTesting_inl2(c[2], h);
        c[7] = DoUnitFrustumTesting_inl2(c[3], h);
        sb.field_0[0] = c[0];
        sb.field_0[1] = c[3];
        sb.field_0[2] = c[2];
        sb.field_0[3] = c[1];
        sb.field_0[4] = c[4];
        sb.field_0[5] = c[7];
        sb.field_0[6] = c[6];
        sb.field_0[7] = c[5];
        ConvertTo__20CGtSimpleOrientedBoxCFP14CGtOrientedBox(&sb, &ob);
        if (GtIntersection::IntersectSphere(s, *(b3host::pcast<const CGtOrientedBox>((&ob)))))
        {
          v = 3;
        }
        else
        {
          v = 2;
        }
      }
      field_58[v0[0]] &= mask;
      field_58[v0[0]] |= (b3host::icast<unsigned short>(v)) << sh;
      continue;
      none:
      field_58[v0[0]] &= mask;

    }

  }

}

// the generated unit's calls to other game functions (call_direct: the callee's plain row inline, else dispatch)
inline int GtIntersection::IntersectSphere(GtMathPs2::CGtSphere p0, CGtOrientedBox const& p1) { return b3host::call_direct<int, 0x002BF2E0u, &::b3gen_002BF2E0>(b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // IntersectSphere__14GtIntersectionFQ29GtMathPs29CGtSphereRC14CGtOrientedBox
inline int GtIntersection::IntersectFrustum(CGtFrustum const& p0, CGtExtrudedBox const& p1) { return b3host::call_direct<int, 0x00274AF0u, &::b3gen_00274AF0>(b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1)); }   // IntersectFrustum__14GtIntersectionFRC10CGtFrustumRC14CGtExtrudedBox

#undef ConvertTo__20CGtSimpleOrientedBoxCFP14CGtOrientedBox
#undef D_00665EC0

}  // namespace b3n_envvis

namespace b3native {
namespace {

// ---- pass 2: the draw phase's remaining packet work, by group (B3NATIVE_RENDER_LITE2) ----
// The dataflow tracker (tools/native/dataflow_tracker.h) on the K2 race (VBlanks 2251-4851) with each function below as
// its own region
//   unset: every group when pass 1 is on (B3NM_RENDER builds: by default), none when it is off; 0: none;
//   1 / all: every group; else a comma list of group names (bisecting). Pass 1 need not be on.
//   track: CB3StreamedTrack::RenderBeforeVehicles 0x21C780 and RenderAfterSpecular 0x21C120 replaced by state-only
//     _gpCache+0x4 0x4E2D58 (the current VU0 code image: func_0026AE30's, read by the traffic sim's func_001618C0), and
//     VU0 residue no reader uses
//     it: gen/native/vu0/vu0_residue_gen.h; ACC.xyz / vf3 from the instance path's macro code into AI functions, to be
//     settled by the race proof). Kept: DoUnitFrustumTesting
//     the RW sky states, the frustum copies D_01E327D0)
//     are constant: the 004787D0 image, +0x9B / +0x9C = 0, the mesh cache's pointers; the rest Restore resets),
//     RenderWater as the original calls it (no water on K2: never reached, so not proved: left as it was). Dropped: the
//     scratchpad DMA of the unit table (read only by this function's own loops; the table is read from RAM here), the
//     per-camera camera-data refresh (+0x99 / +0xA8 / +0xB8: Restore rewrites them; ReallySetupCameraData is
//     instance culling and packets) and CB3PropManager::Render 0x2F99E0 (the props' instances; its stage-logic query,
//   fx: CB3TrailRenderer::Render 0x2F3600 (skid-mark packets; outputs read only by the texture cache's flush / RW DMA
//     flip records), CB3ScrapeRenderer::Render 0x375F90 (the same)
namespace pass2 {

// on by default with pass 1: the PC race proof showed the K2 race identical
constexpr bool kDefaultOn = true;

using b3host::gaddr;
using b3host::load;

constexpr gaddr kTrackRenderer = 0x01E32A10u;   // D_01E32A10 (CB3TrackRenderer)
constexpr gaddr kTrackData = 0x0064C994u;       // D_0064C994: the static track's data
constexpr gaddr kStaticTrack = 0x0064C990u;     // D_0064C990
constexpr gaddr kDoUnitFrustumTesting = 0x0021D080u, kPrepare = 0x0026B8E0u, kRestore = 0x0026B7B0u,
                kSetUnitMaterial = 0x0026AE30u, kRenderWater = 0x0021D550u;
constexpr std::uint32_t kUnitSize = 0x28;      // the track data's unit records (+0x8)

std::atomic<std::uint64_t> g_rbv{0}, g_ras{0};

// ---- P2 ENVVIS (B3NATIVE_ENVVIS) ----
// Acts only where pass 2's track group is installed (render_before_vehicles is its hook); a line at the install says
// when it is not.
//   unset / 0: off
//   1: render_before_vehicles runs b3n_envvis's copy
//      row unobserved (direct_row: no fn-time / mod hook, oracle or watch on 0x21D080; B3NM_CALLS and B3NM_MEM), its
//      row's cost charged after it as dispatch charges it
//   2: the check: the copy (no row cost charged), its bits 0-1 kept
int envvis_mode() {
    static const int m = [] {
        // exactly "1" / "2" (src/b3replay/view.cpp drops its env-map pre-filter on exactly "1": an "01" or "1x" acting
        // here but not there would leave the env map with no slot within 100 m)
        const char* e = std::getenv("B3NATIVE_ENVVIS");
        if (!e) return 0;
        if (std::strcmp(e, "1") == 0) return 1;
        if (std::strcmp(e, "2") == 0) return 2;
        return 0;
    }();
    return m;
}
bool g_envvis_track = false;   // set at the install: the track group is on
std::atomic<std::uint64_t> g_ev_calls{0}, g_ev_fallback{0}, g_ev_units{0}, g_ev_diff{0};
std::atomic<std::uint64_t> g_ev_window{~0ull};

// DoUnitFrustumTesting's plain row as call_guest would run it unobserved, else null (the copy is not this build's
// model)
const b3host::NativeOverride* envvis_row() {
#if defined(B3NM_CALLS) && B3NM_CALLS && defined(B3NM_MEM) && B3NM_MEM
    return b3host::direct_row<kDoUnitFrustumTesting, &::b3gen_0021D080>();
#else
    return nullptr;
#endif
}

void envvis_check_line(const char* when) {
    std::printf("native_render: ENVVIS check (B3NATIVE_ENVVIS 2)%s: calls %llu, units %llu, bits 0-1 differ %llu (fallback %llu)\n",
                when, (unsigned long long)g_ev_calls.load(), (unsigned long long)g_ev_units.load(),
                (unsigned long long)g_ev_diff.load(), (unsigned long long)g_ev_fallback.load());
    std::fflush(stdout);
}

// render_before_vehicles' DoUnitFrustumTesting(t) under ENVVIS 1 / 2 (the caller's IncomingScope still open: a0 = t, so
// the callees' pass-through registers are those call_guest's image would give)
void envvis_run(gaddr t) {
    const b3host::NativeOverride* n = envvis_row();
    if (!n) {
        g_ev_fallback.fetch_add(1, std::memory_order_relaxed);
        b3host::call_guest<void>(kDoUnitFrustumTesting, t);
        return;
    }
    g_ev_calls.fetch_add(1, std::memory_order_relaxed);
    const auto trk = b3host::gp<void>::from_raw(t).cast<b3n_envvis::CB3StreamedTrack>();   // as b3gen_0021D080's self
    if (envvis_mode() == 1) {
        trk->DoUnitFrustumTestingCam0();
        hot::charge(n->cost);   // dispatch's add_cost of the row after its entry
        return;
    }
    trk->DoUnitFrustumTestingCam0();
    std::uint16_t mine[17];
    for (std::uint32_t j = 0; j < 17; ++j) mine[j] = std::uint16_t(load<std::uint16_t>(t + 0x58 + 2 * j) & 3);
    b3host::call_guest<void>(kDoUnitFrustumTesting, t);
    for (std::uint32_t j = 0; j < 17; ++j) {
        const std::uint16_t orig = load<std::uint16_t>(t + 0x58 + 2 * j);
        g_ev_units.fetch_add(1, std::memory_order_relaxed);
        if ((orig & 3) != mine[j]) {
            const std::uint64_t d = g_ev_diff.fetch_add(1, std::memory_order_relaxed);
            if (d < 5)
                std::printf("native_render: ENVVIS check: difference %llu at VBlank %llu: track 0x%08X slot %u: original +0x58 "
                            "0x%04X (bits 0-1 %u), copy bits 0-1 %u\n",
                            (unsigned long long)(d + 1), (unsigned long long)platform::vblank_count(), unsigned(t), unsigned(j),
                            unsigned(orig), unsigned(orig & 3), unsigned(mine[j]));
        }
    }
    const std::uint64_t w = platform::vblank_count() / 300;
    if (g_ev_window.exchange(w, std::memory_order_relaxed) != w) envvis_check_line("");
}

// CB3StreamedTrack::RenderBeforeVehicles(this)
void render_before_vehicles(const b3host::CallArgs& a, b3host::CallResult&) {
    g_rbv.fetch_add(1, std::memory_order_relaxed);
    const b3host::detail::IncomingScope incoming(*b3host::host_thread(), a);
    const gaddr t = a.gpr[0].w[0];
    if (load<std::uint8_t>(t + 0x44) == 0) return;
    const gaddr g = load<std::uint32_t>(kTrackData);
    if (envvis_mode() != 0) envvis_run(t);   // P2 ENVVIS (off by default)
    else b3host::call_guest<void>(kDoUnitFrustumTesting, t);
    const gaddr table = load<std::uint32_t>(t + 0x1C4) + 0x60;   // what retail DMAs to the scratchpad 0x70002000
    b3host::call_guest<void>(kPrepare, kTrackRenderer);
    const int units = load<std::int8_t>(table + 3);
    if (units > 0) {
        const int u = load<std::int16_t>(table + 0x14 + 2 * std::uint32_t(units - 1));
        b3host::call_guest<void>(kSetUnitMaterial, kTrackRenderer, load<std::uint32_t>(g + 8) + kUnitSize * std::uint32_t(u));
    }
    if (load<std::uint8_t>(0x00665F1Du) != 0) {   // the water, as the original
        const int w = load<std::int8_t>(table + 0xE);
        if (w >= 0) {
            const int w2 = load<std::int8_t>(table + 0xF);
            const gaddr o = w2 >= 0 ? load<std::uint32_t>(g + 0x30) + 8u * std::uint32_t(w2) : 0u;
            const gaddr d = load<std::uint32_t>(t + 0x1C4);
            const float lv = d == 0 ? 0.0f : load<float>(d + 0x70);
            b3host::call_guest<void>(kRenderWater, kStaticTrack, lv, load<std::uint32_t>(g + 0x2C) + 8u * std::uint32_t(w), o);
        }
    }
    b3host::call_guest<void>(kRestore, kTrackRenderer);
}

// CB3StreamedTrack::RenderAfterSpecular(this)
void render_after_specular(const b3host::CallArgs& a, b3host::CallResult&) {
    g_ras.fetch_add(1, std::memory_order_relaxed);
    const b3host::detail::IncomingScope incoming(*b3host::host_thread(), a);
    const gaddr t = a.gpr[0].w[0];
    const gaddr g = load<std::uint32_t>(kTrackData);
    if (load<std::uint8_t>(t + 0x44) == 0) return;
    b3host::call_guest<void>(kPrepare, kTrackRenderer);
    if (load<std::uint8_t>(0x00665F1Fu) != 0 && load<std::uint8_t>(0x004EB8F6u) == 0) {
        const gaddr d = load<std::uint32_t>(t + 0x1C4);
        const int lo = load<std::int8_t>(d + 0x62), hi = load<std::int8_t>(d + 0x61);
        if (lo < hi) {
            const int u = load<std::int16_t>(d + 0x74 + 2 * std::uint32_t(hi - 1));
            b3host::call_guest<void>(kSetUnitMaterial, kTrackRenderer, load<std::uint32_t>(g + 8) + kUnitSize * std::uint32_t(u));
        }
    }
    b3host::call_guest<void>(kRestore, kTrackRenderer);
}

struct Replace {
    gaddr address;
    HookEntry fn;
    const char* name;
};
struct Group {
    const char* name;
    std::vector<Replace> hooks;
};

// fx's leaves return at once (counted)
std::atomic<std::uint64_t> g_fx[3];
template <unsigned I>
void fx_skip(const b3host::CallArgs&, b3host::CallResult&) { g_fx[I].fetch_add(1, std::memory_order_relaxed); }

const std::vector<Group>& groups() {
    static const std::vector<Group> g = {
        {"track", {{0x0021C780u, &render_before_vehicles, "RenderBeforeVehicles__16CB3StreamedTrackFv (state only)"},
                   {0x0021C120u, &render_after_specular, "RenderAfterSpecular__16CB3StreamedTrackFv (state only)"}}},
        {"fx", {{0x002F3600u, &fx_skip<0>, "Render__16CB3TrailRenderer"},
                {0x00375F90u, &fx_skip<1>, "Render__17CB3ScrapeRenderer"},
                {0x00256FD0u, &fx_skip<2>, "AddTrafficCorona__17CB3EffectsManager"}}},
    };
    return g;
}

std::uint64_t count_of(gaddr a) {
    switch (a) {
    case 0x0021C780u: return g_rbv.load();
    case 0x0021C120u: return g_ras.load();
    case 0x002F3600u: return g_fx[0].load();
    case 0x00375F90u: return g_fx[1].load();
    case 0x00256FD0u: return g_fx[2].load();
    default: return 0;
    }
}

// the chosen groups (indices into groups()); empty: off
std::vector<std::size_t> chosen(bool pass1_on) {
    const char* e = std::getenv("B3NATIVE_RENDER_LITE2");
    std::vector<std::size_t> out;
    const auto& gs = groups();
    if (!e) {
        if (pass1_on && kDefaultOn)
            for (std::size_t i = 0; i < gs.size(); ++i) out.push_back(i);
        return out;
    }
    const std::string s = e;
    if (s == "0" || s.empty()) return out;
    if (s == "1" || s == "all") {
        for (std::size_t i = 0; i < gs.size(); ++i) out.push_back(i);
        return out;
    }
    std::size_t p = 0;
    while (p <= s.size()) {
        const std::size_t q = s.find(',', p);
        const std::string name = s.substr(p, q == std::string::npos ? std::string::npos : q - p);
        std::size_t i = 0;
        while (i < gs.size() && name != gs[i].name) ++i;
        if (i == gs.size()) {
            std::fprintf(stderr, "native_render: B3NATIVE_RENDER_LITE2 group '%s' unknown (track, fx): pass 2 off\n", name.c_str());
            return {};
        }
        out.push_back(i);
        if (q == std::string::npos) break;
        p = q + 1;
    }
    return out;
}

struct Report2 {
    std::vector<Replace> set;
    ~Report2() {
        for (const Replace& r : set)
            std::printf("native_render: pass 2 0x%08X %s replaced %llu calls\n", unsigned(r.address), r.name,
                        (unsigned long long)count_of(r.address));
        if (g_envvis_track && envvis_mode() == 1)
            std::printf("native_render: ENVVIS 1 (B3NATIVE_ENVVIS): DoUnitFrustumTesting camera 0 only replaced %llu calls "
                        "(fallback to the original %llu)\n",
                        (unsigned long long)g_ev_calls.load(), (unsigned long long)g_ev_fallback.load());
        if (g_envvis_track && envvis_mode() == 2) envvis_check_line(" (end)");
    }
};

// the ENVVIS install line (after pass 2's install, whether or not it installed)
void envvis_note() {
    const int m = envvis_mode();
    if (m == 0) return;
    if (!g_envvis_track)
        std::printf("native_render: ENVVIS %d (B3NATIVE_ENVVIS): no effect: pass 2's track group is off "
                    "(render_before_vehicles not installed)\n", m);
    else if (m == 1)
        std::printf("native_render: ENVVIS 1 (B3NATIVE_ENVVIS): DoUnitFrustumTesting for camera 0 only; +0x58 bits 2..7 zero "
                    "(render-lite standard)\n");
    else
        std::printf("native_render: ENVVIS 2 (B3NATIVE_ENVVIS): check: DoUnitFrustumTesting camera-0 copy, then the original; "
                    "+0x58 bits 0-1 compared per slot (RAM keeps the original's)\n");
    std::fflush(stdout);
}
std::unique_ptr<Report2> g_report2;

bool install(HookTable& hooks, bool pass1_on) {
    const std::vector<std::size_t> sel = chosen(pass1_on);
    if (sel.empty()) return false;
    std::vector<Hook> hs;
    std::vector<Replace> set;
    std::string names;
    for (std::size_t gi : sel) {
        for (const Replace& r : groups()[gi].hooks) {
            if (!hooks.has_row(r.address)) {
                std::fprintf(stderr, "native_render: 0x%08X has no native row: pass 2 off\n", unsigned(r.address));
                return false;
            }
            hs.push_back({r.address, HookLayer::kPort, r.fn, nullptr});
            set.push_back(r);
        }
        names += (names.empty() ? "" : ",") + std::string(groups()[gi].name);
    }
    std::string error;
    if (!hooks.install("port:native_render2", hs, &error)) {
        std::fprintf(stderr, "native_render: %s: pass 2 off\n", error.c_str());
        return false;
    }
    for (std::size_t gi : sel)
        if (std::string(groups()[gi].name) == "track") g_envvis_track = true;
    g_report2 = std::make_unique<Report2>();
    g_report2->set = std::move(set);
    std::printf("native_render: pass 2 on, groups %s (%zu functions; B3NATIVE_RENDER_LITE2)\n", names.c_str(), hs.size());
    std::fflush(stdout);
    return true;
}

}  // namespace pass2

}  // namespace

}  // namespace b3native

// src/native/native_render_tdlite.cpp; B3NATIVE_TRAFFICDRAW_LITE / _MASK, default off: after pass 1 / pass 2, whose
// hooks it checks (LITE needs pass 1's RenderVehicle skip). false: nothing installed.
bool b3nm_tdlite_install(b3native::HookTable& hooks);

// N2 render-lite: after hook_table().attach, before seal (tools/native/native_play.cpp declares it at its one call).
// false: nothing installed.
bool b3nm_render_install(b3native::HookTable& hooks) {
    const bool on1 = b3native::pass1_install(hooks);
    const bool on2 = b3native::pass2::install(hooks, on1);
    b3native::pass2::envvis_note();   // B3NATIVE_ENVVIS: its install line, when set
    const bool on3 = b3nm_tdlite_install(hooks);   // P3 TRAFFICDRAW-LITE, independent of render-lite on / off
    return on1 || on2 || on3;
}
