// native_hot/fntime.cpp -- native mode, CRASH-60: the crash tick's per-function table on the device.
// B3NATIVE_FN_TIME=<list>   pass-through port hooks on guest functions
//                           kStepBegin; default 300): per bucket (crashed / driving) the steps, then each function's
//                           calls a step and ms a step, largest first (24 a line).
//                           call's game-thread CPU time beside its wall time
//                           microseconds, a syscall a read; elsewhere CLOCK_THREAD_CPUTIME_ID)
//                           its wall: wall less CPU is the time the game thread was preempted or blocked inside
//                           (_Dispatch's 42 us a call: the copy, _rwDMAOpenVIFPkt, the capture observer).
//                           read "... S steps (W ms wall, C ms CPU a step; calls a step, ms a step, CPU ms a step) |
//                           <calls/step> <ms/step> <cpu ms/step> ..." (the rows still ordered by wall).
//                           corrected as the clock's (calibrated: one CPU read and two clock reads a timed call, two of
//                           each a nested timed call), and the wall for the nested calls' CPU reads.
// B3NATIVE_FN_TIME_TE=1:    the wall spent inside time events
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3host/host_thread.h"
#include "../platform.h"   // time_event_ns (B3NATIVE_FN_TIME_TE)

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifdef __vita__
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>   // B3NATIVE_FN_TIME_CPU (runClocks)
#else
#include <chrono>
#include <time.h>   // B3NATIVE_FN_TIME_CPU (CLOCK_THREAD_CPUTIME_ID where there is one)
#endif

namespace b3native::hot {
namespace {

constexpr gaddr kStepBegin = 0x001D3D20u;       // phase_meter.h kStepBegin
constexpr gaddr kPlayerCrashing = 0x0064EC9Au;  // takedown_log.h

inline std::uint64_t now_ns() {
#ifdef __vita__
    return sceKernelGetProcessTimeWide() * 1000ull;
#else
    return std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
#endif
}
// B3NATIVE_FN_TIME_CPU: the calling thread's CPU time in ns (0: unknown)
inline std::uint64_t cpu_ns() {
#ifdef __vita__
    SceKernelThreadInfo info{};
    info.size = sizeof info;
    if (sceKernelGetThreadInfo(sceKernelGetThreadId(), &info) < 0) return 0;
    return std::uint64_t(info.runClocks) * 1000ull;
#elif defined(CLOCK_THREAD_CPUTIME_ID)
    timespec ts{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) != 0) return 0;
    return std::uint64_t(ts.tv_sec) * 1000000000ull + std::uint64_t(ts.tv_nsec);
#else
    return 0;
#endif
}

struct Named {
    gaddr address;
    const char* name;
};
// "crash": what a crash adds to the game step (the step 6 -> 43 ms over a pile-up) and the race's usual large items for
// scale
constexpr Named kCrashSet[] = {
    {0x0019A550u, "WorldUpdate"},              // func_0019A550: the world's update (physics manager, traffic, cars)
    {0x001B8F00u, "PhysicsManagerUpdate"},     // CB3PhysicsManager::Update
    {0x001B7220u, "CollideAndRespondPair"},    // CB3PhysicsManager::CollideAndRespondPair
    {0x002B9520u, "CollideBodyHulls"},         // CB3ConvexHullCollide::CollideBodyHulls
    {0x002B9400u, "CollideHulls"},             // CB3ConvexHullCollide::CollideHulls
    {0x002B8920u, "DoCollideHullToHull"},      // CB3ConvexHullCollide::DoCollideHullToHull
    {0x002B87E0u, "BuildClippedEdgeList"},     // CB3ConvexHullCollide::BuildClippedEdgeList
    {0x002B7A00u, "ClipEdgesByHull"},          // CB3ConvexHullCollide::ClipEdgesByHull
    {0x002B9470u, "CollideBodyHullWithWorld"}, // CB3ConvexHullCollide::CollideBodyHullWithWorld
    {0x001AB6B0u, "CollidingBodyCollideWorld"},// CB3CollidingBody::CollideWithWorld
    {0x001AC470u, "CollidingBodyUpdate"},      // CB3CollidingBody::Update
    {0x001BDF60u, "PropCollideWorld"},         // CB3PropPhysics::CollideWithWorld
    {0x001BE250u, "PropUpdate"},               // CB3PropPhysics::Update
    {0x001CE470u, "VehiclePhysicsUpdate"},     // CB3VehiclePhysics::Update
    {0x001C4890u, "RaceCarPhysicsUpdate"},     // CB3RaceCarPhysics::Update
    {0x001CAD30u, "UpdateCrashSteering"},      // CB3VehiclePhysics::UpdateCrashSteering
    {0x001CDB70u, "CollideWheels"},            // CB3VehiclePhysics::CollideWheels
    {0x00334010u, "BodyPartUpdate"},           // CB3BodyPartPhysics::Update (flying parts)
    {0x00333150u, "BodyPartWheelWorld"},       // CB3BodyPartPhysics::CollideWheelWithWorld
    {0x003DB450u, "DeformImpact"},             // CB3VehicleDeform::Impact
    {0x003DC730u, "DeformImpactBody"},         // CB3VehicleDeform::ImpactBody
    {0x003DE1F0u, "DeformSideways"},           // CB3VehicleDeform::SidewaysDeformation
    {0x003DC070u, "DeformUpdate"},             // CB3VehicleDeform::Update
    {0x003E1F80u, "DeformFlyingBits"},         // CB3VehicleDeform::UpdateFlyingBits
    {0x003E19C0u, "DeformFlyingBitsBones"},    // CB3VehicleDeform::UpdateFlyingBitsBones
    {0x003E0FE0u, "DeformAttachState"},        // CB3VehicleDeform::UpdateAttachState
    {0x003D9C50u, "CreateDeformedHull"},       // CB3VehicleDeform::CreateDeformedHull
    {0x003D8DB0u, "MakeVerticesIntoHull"},     // CB3ConvexHullMaker::MakeVerticesIntoHull
    {0x001AF450u, "StartRaceCarCrashing"},     // CB3CrashActionDirector::StartRaceCarCrashing
    {0x001B1CC0u, "CrashActionDirector"},      // CB3CrashActionDirector::Update
    {0x00395490u, "OfflineStageLogic"},        // CB3OfflineStageLogic::Update
    {0x003A1010u, "CrashPickupUpdate"},        // CB3CrashPickup::Update
    {0x00166160u, "TrafficSystemUpdate"},      // CB3TrafficSystem::Update
    {0x00186850u, "TrafficVehicleUpdate"},     // CB3TrafficVehicle::Update
    {0x00143B10u, "AICarUpdate"},              // CB3AICar::Update
    {0x0015B000u, "ScoreUpdate"},              // CB3Score::Update
    {0x00199DC0u, "WorldUpdateSound"},         // CB3World::UpdateSound
    {0x0025F950u, "CrashVehicleFxPoints"},     // CB3EffectsManager::UpdateCrashingVehicleEffectsPoints
    {0x00260DB0u, "CrashTrafficFx"},           // CB3EffectsManager::UpdateCrashingTrafficEffects
    {0x00356700u, "CrashCameraMode"},          // CB3CrashCameraDirector::UpdateCrashMode
    {0x00394C30u, "TakedownCameraMgr"},        // CB3TakedownCameraManager::Update
    {0x00134A20u, "StageRender"},              // CB3OnePlayerStage::Render (the game thread's render walk)
    {0x00276300u, "WorldRender"},              // CB3World::Render
    {0x00199A20u, "RenderRaceCars"},           // CB3World::RenderRaceCars
    {0x003078F0u, "TrafficDraw"},              // CB3TrafficSystem::Draw
    {0x003012D0u, "VehicleRenderData"},        // CB3StreamedTrack::ComputeVehicleRenderData
    {0x00261E00u, "PostFogEffects"},           // CB3EffectsManager::RenderPostFogEffects
    {0x002BD560u, "PreFogEffects"},            // func_002BD560 (RenderPreFogEffects' work)
    {0x002F4320u, "RenderDebrisArray"},        // CB3DebrisRenderer::RenderDebrisArray
    {0x00365920u, "PopcornRender"},            // CB3PopcornArray::Render
    {0x001A0790u, "HUDRender"},                // CB3HUDManager::Render
    {0x00214610u, "UpdatePort"},               // the pads; the scene capture's poll hook at its return is host work
    // CollideAndRespondPair's ~7.6 ms outside the hull test split (the responses and their callees)
    {0x001B4BF0u, "BodyBodyResponse"},         // CB3PhysicsManager::BodyBodyResponse
    {0x001B6380u, "RaceCarRaceCarResponse"},   // CB3PhysicsManager::RaceCarRaceCarResponse
    {0x001B5AA0u, "VehicleTrafficResponse"},   // CB3PhysicsManager::VehicleTrafficResponse
    {0x001B5730u, "BodyTrafficResponse"},      // CB3PhysicsManager::BodyTrafficResponse
    {0x001B4530u, "DynamisePropBody"},         // CB3PhysicsManager::DynamisePropBody
    {0x001ADC70u, "CrashVehVehCollision"},     // CB3CrashActionDirector::HandleCrashingVehicleVehicleCollision
    {0x001B3B40u, "WorldSafeBodyTranslations"},// CB3PhysicsManager::WorldSafeBodyTranslations
    {0x001AB120u, "ImpulseWithTraffic"},       // CB3CollidingBody::CalculateCollisionImpulseWithTraffic
    {0x001B41D0u, "CrashTrafficBody"},         // CB3PhysicsManager::CrashTrafficBody
    {0x001AE500u, "StartTrafficCrashing"},     // CB3CrashActionDirector::StartTrafficCrashing
    {0x002F0440u, "PropBoxTest"},              // func_002F0440 (the vehicle / prop box test)
    {0x00156EF0u, "HandlePropHit"},            // CB3Score::HandlePropHit
    {0x003CCC60u, "DamageDeltas"},             // func_003CCC60 (the damage deltas)
    {0x003CD380u, "TrafficCrashOther"},        // func_003CD380 (traffic crash bookkeeping)
    {0x001CBCE0u, "TrafficCrashOwn"},          // func_001CBCE0 (traffic crash bookkeeping, own + trailer)
    {0x001BEBD0u, "NonSpinoutForce"},          // CB3RaceCarPhysics::ApplyNonSpinoutPositionedForce
    {0x00284D00u, "RaceCarCollisionSound"},    // CB3HUDSoundManager::OnRaceCarCollision
    {0x001BA4C0u, "func_001BA4C0"},            // VehicleTrafficResponse's callee
    {0x0025C3C0u, "ObjObjCollisionFx"},        // CB3EffectsManager::HandleObjectObjectCollisionEffects
    // CreateDeformedHull's (MakeConvexHull's) callees and ImpactBody's larger ones
    {0x003D8D60u, "MakeConvexHull"},           // CB3ConvexHullMaker::MakeConvexHull
    {0x003D9740u, "GetBasePoints"},            // CB3ConvexHullMaker::GetBasePoints
    {0x003D9360u, "func_003D9360"},            // MakeConvexHull's middle step
    {0x003D9E90u, "GetHullPoints"},            // CB3VehicleDeform::GetHullPoints
    {0x003DA920u, "FindPointNearestTo"},       // CB3VehicleDeform::FindPointNearestTo
    {0x002BA0F0u, "DeformHullVerts"},          // CB3ConvexHull::DeformHullVerts
    {0x002B96A0u, "HullVehicleInitialise"},    // CB3ConvexHullVehicle::Initialise
    {0x003DC1A0u, "func_003DC1A0"},            // ImpactBody's callee
    {0x003E0B10u, "RotateCornerBones"},        // CB3VehicleDeform::RotateAndScaleCornerBonesToPointToRestOfCar
    {0x003E18E0u, "GetClosestBitToPoint"},     // CB3VehicleDeform::GetClosestBitToPoint
    {0x003E7110u, "GetVirtualBones"},          // CB3VehicleDeform::GetVirtualBones
};
// CRASH-P WP-1 "pileup" (crash_pileup_plan.md): PhysicsManagerUpdate's parts the "crash" set does not time
constexpr Named kPileupSet[] = {
    {0x001B4810u, "AllowCollision"},           // broad phase: CB3PhysicsManager::AllowCollision
    {0x001B3EA0u, "UpdateNearMissArray"},      // CB3PhysicsManager::UpdateNearMissArray
    {0x001B4AB0u, "GetIntervals"},             // (native)
    {0x00125338u, "QsortEnds"},                // (native)
    {0x001CEE10u, "VehicleCollideWorld"},      // world collision: func_001CEE10 (the vehicles' CollideWithWorld)
    {0x001ABE70u, "CacheWorldTriangles"},      // CB3CollidingBody::CacheWorldTriangles
    {0x00251740u, "TestPosition"},             // TestPosition
    {0x003BE9B0u, "KDTreeIntersectSphere"},    // func_003BE9B0 (CGtCollisionKDTree::IntersectSphere)
    {0x00273070u, "IntersectSphere16"},        // func_00273070, a leaf: sphere vs a u16 soup
    {0x00274ED0u, "IntersectSphereSoup"},      // func_00274ED0, a leaf: sphere vs a float soup
    {0x001ABFC0u, "CacheTriangleCb"},          // func_001ABFC0, CacheWorldTriangles' callback (one triangle cached)
    {0x001C8290u, "func_001C8290"},            // the vehicles' CollideWithWorld step
    {0x001AD890u, "CrashVehWorldCollision"},   // CB3CrashActionDirector::HandleCrashingVehicleWorldCollision
    {0x00333740u, "BodyPartCollideWorld"},     // func_00333740 (the parts' CollideWithWorld)
    {0x002F2E70u, "CollideMeshBox"},           // (native)
    {0x00250350u, "TrafficPhysicsUpdate"},     // pool updates: CB3TrafficPhysics::Update
    {0x001C8870u, "UpdateHingedPart"},         // CB3VehiclePhysics::UpdateHingedPart
    {0x001CC900u, "UpdateSuspension"},         // (native)
    {0x001B1240u, "CADUpdateTraffic"},         // CB3CrashActionDirector::UpdateTraffic
    {0x001B20D0u, "CADUpdateRaceCar"},         // CB3CrashActionDirector::UpdateRaceCar
    {0x002F0640u, "PropBoxTestBody"},          // pair chain: func_002F0640 (the prop box test's body)
    {0x001BA950u, "GetInteractionType"},       // CB3PhysicsManager::GetInteractionTypeAgainst
    {0x003D9360u, "func_003D9360"},            // deform (most already in "crash"; a duplicate is timed once)
    {0x003D9740u, "GetBasePoints"},
    {0x003D8DB0u, "MakeVerticesIntoHull"},
    {0x003D8D60u, "MakeConvexHull"},
};
// CRASH-P WP-1 "post" (/)
constexpr Named kPostSet[] = {
    {0x00131F90u, "UpdatePostSimulation"},     // func_00131F90 (sound and cameras)
    {0x00289BF0u, "SoundGameModeMgr"},         // SoundGameModeManager::Update
    {0x002ED3E0u, "SoundRaceCarMgr"},          // SoundRaceCarManager::Update
    {0x00385010u, "GtSoundManagerUpdate"},     // CGtSoundManager::Update
    {0x00290D30u, "RwaCoreUpdateStart"},
    {0x00290CF0u, "RwaCoreUpdateFinish"},
    {0x002F66C0u, "CollisionResolveCamWorld"}, // CollisionResolveCameraWorld
    {0x003BEF60u, "KDTreeIntersectLine"},      // KD-tree IntersectLine
    {0x00358850u, "ClusterRigUpdateFocus"},    // ClusterRig::UpdateFocus
    {0x001F43B0u, "RWKick"},                   // the RW kick
    {0x00134A20u, "StageRender"},
    {0x00276300u, "WorldRender"},
    {0x001A0790u, "HUDRender"},
    {0x001D75C0u, "Gt2dSceneRender"},          // CGt2dScene::Render
    {0x0021A4F0u, "Gt2dDispatch"},             // _Dispatch
    {0x001F3080u, "rwDMAOpenVIFPkt"},          // _rwDMAOpenVIFPkt
    {0x00219830u, "RenderSpritesTex"},
    {0x00218D00u, "FlatTex"},
    {0x002187B0u, "GouraudTex"},
    {0x00381AB0u, "func_00381AB0"},
    {0x002F3C80u, "DebrisDispatchBuffer"},     // CB3DebrisRenderer::DispatchBuffer
    {0x00254970u, "RenderParticleArray"},
    {0x002637F0u, "RenderSparkArray"},
    {0x003073A0u, "RenderDynamicArray"},       // the coronas
};

// DRIVE-DIPS R2 "drive": the plain-driving step's large callees outside "crash" (with "crash")
constexpr Named kDriveExtra[] = {
    {0x00131F90u, "UpdatePostSimulation"},     // func_00131F90 (sound and cameras)
    {0x00289BF0u, "SoundGameModeMgr"},         // SoundGameModeManager::Update
    {0x002ED3E0u, "SoundRaceCarMgr"},          // SoundRaceCarManager::Update
    {0x00385010u, "GtSoundManagerUpdate"},     // CGtSoundManager::Update
    {0x002F66C0u, "CollisionResolveCamWorld"}, // CollisionResolveCameraWorld
    {0x00358850u, "ClusterRigUpdateFocus"},    // ClusterRig::UpdateFocus
    {0x001F43B0u, "RWKick"},                   // the RW kick
    {0x001D75C0u, "Gt2dSceneRender"},          // CGt2dScene::Render
};

struct Bucket {
    std::uint64_t calls = 0, ns = 0, nested = 0;   // nested: timed calls inside this one's (their clock reads)
    std::uint64_t cpu = 0;                         // the game thread's CPU ns (B3NATIVE_FN_TIME_CPU)
    // the timed direct callees' wall (B3NATIVE_FN_TIME_SELF) and their count (their reads' correction); the time
    // events' wall inside the calls, and inside their direct timed callees (B3NATIVE_FN_TIME_TE)
    std::uint64_t child_ns = 0, kids = 0, te = 0, child_te = 0;
};
struct Timed {
    gaddr address = 0;
    std::string name;
    unsigned depth = 0;        // recursion on the game thread: only the outermost call timed
    bool probe = false;        // CreateDeformedHull under B3NATIVE_FN_TIME_PROBE
    Bucket b[2];               // [0] driving, [1] crashed: this window
    Bucket total[2];
    std::uint64_t s_calls = 0, s_ns = 0, s_child = 0;   // B3NATIVE_FN_TIME_SLOW_MS: this step's
};
std::vector<std::unique_ptr<Timed>> g_timed;
const b3host::HostThread* g_game = nullptr;   // the thread of the first step (the game thread)
std::uint64_t g_timed_calls = 0;              // every timed call so far (for the nested count)
std::uint64_t g_read_ns = 0;                  // one clock read (calibrated)
std::uint64_t g_every = 300;
std::uint64_t g_steps[2] = {0, 0}, g_steps_total[2] = {0, 0}, g_wall_ns[2] = {0, 0}, g_wall_total[2] = {0, 0};
std::uint64_t g_last_step_ns = 0, g_window = 0;
int g_last_bucket = 0;
// B3NATIVE_FN_TIME_CPU: on; one CPU read's cost (calibrated, wall ns); the steps' CPU (this window, total)
bool g_cpu = false;
std::uint64_t g_cpu_read_ns = 0;
std::uint64_t g_step_cpu[2] = {0, 0}, g_step_cpu_total[2] = {0, 0}, g_last_step_cpu = 0;
// rows a window line (B3NATIVE_FN_TIME_ROWS), the self column (_SELF), the time-event column (_TE) and the steps'
// time-event wall; the open timed calls on the game thread (their direct timed callees' wall / count / TE)
unsigned g_rows = 24;
bool g_self = false, g_te = false;
std::uint64_t g_step_te[2] = {0, 0}, g_step_te_total[2] = {0, 0}, g_last_step_te = 0;
struct Frame {
    std::uint64_t child_ns = 0, kids = 0, child_te = 0;
};
std::vector<Frame> g_stack;
// B3NATIVE_FN_TIME_SLOW_MS: the threshold (ns, 0 off), the lines' cap, the step's outermost timed wall, this window's
// longest step / steps over, the run's slow steps by bucket and lines printed
std::uint64_t g_slow_ns = 0, g_slow_max = 300, g_slow_lines = 0, g_step_top_ns = 0;
std::uint64_t g_win_max_ns[2] = {0, 0}, g_win_slow[2] = {0, 0}, g_slow_total[2] = {0, 0}, g_step_no = 0;

// B3NATIVE_FN_TIME_PROBE=1: CreateDeformedHull's inputs hashed at each timed call -- the points (the hull's vertex
// count of them)
constexpr gaddr kCreateDeformedHull = 0x003D9C50u;
bool g_probe = false;
struct Probe {
    std::uint64_t calls = 0, repeats = 0, ns = 0, ns_rep = 0;
};
Probe g_pw[2], g_pt[2];
std::vector<std::pair<gaddr, std::uint64_t>> g_last_in;   // hull -> its last inputs' hash
inline void probe_mix(std::uint64_t& h, gaddr a, std::uint32_t n) {
    const auto* p = static_cast<const unsigned char*>(b3host::host_pointer(a, n));
    if (!p) return;
    for (std::uint32_t i = 0; i + 4 <= n; i += 4) {
        std::uint32_t w;
        std::memcpy(&w, p + i, 4);
        h = (h ^ w) * 0x100000001B3ull;
    }
}
std::uint64_t probe_hash(const CallArgs& a) {
    const gaddr self = a.gpr[0].w[0], hull = a.gpr[1].w[0], pts = a.gpr[2].w[0];
    std::uint64_t h = 0xCBF29CE484222325ull;
    probe_mix(h, pts, 16u * b3host::load<std::uint8_t>(hull + 0x18u));
    probe_mix(h, self + 0x10u, 0x28u);
    probe_mix(h, b3host::load<std::uint32_t>(self + 0x14u) + 0x740u, 0x140u);
    return h;
}
void probe_line(const char* what, const Probe* p) {
    static const char* const kName[2] = {"driving", "crashed"};
    for (int k = 0; k < 2; ++k)
        if (p[k].calls)
            std::printf("fn-time probe CreateDeformedHull %s %s: %llu calls, %llu same inputs as the hull's last (%.1f %%), all %.3f ms, repeats %.3f ms\n",
                        what, kName[k], (unsigned long long)p[k].calls, (unsigned long long)p[k].repeats,
                        100.0 * double(p[k].repeats) / double(p[k].calls), double(p[k].ns) / 1e6, double(p[k].ns_rep) / 1e6);
}

inline int bucket_now() { return b3host::load<std::uint8_t>(kPlayerCrashing) != 0 ? 1 : 0; }

double corrected_ms(const Bucket& b) {
    double ns = double(b.ns) - double(b.calls) * double(g_read_ns) - double(b.nested) * 2.0 * double(g_read_ns);
    if (g_cpu) ns -= double(b.nested) * 2.0 * double(g_cpu_read_ns);   // the nested calls' CPU reads
    return std::max(0.0, ns) / 1e6;
}
// B3NATIVE_FN_TIME_SELF: the exclusive ms -- the wall less the direct timed callees', less this call's own read pair
// and each direct child's two reads outside its span (and its CPU reads)
double corrected_self_ms(const Bucket& b) {
    double ns = double(b.ns) - double(b.child_ns) - double(b.calls) * double(g_read_ns) - double(b.kids) * 2.0 * double(g_read_ns);
    if (g_cpu) ns -= double(b.kids) * 2.0 * double(g_cpu_read_ns);
    return std::max(0.0, ns) / 1e6;
}
// B3NATIVE_FN_TIME_CPU: the CPU ms, less the reads inside each call's CPU window (its own: one CPU read and two clock
// reads; each nested timed call's: two of each)
double corrected_cpu_ms(const Bucket& b) {
    const double rd = double(g_read_ns) + double(g_cpu_read_ns);
    const double ns = double(b.cpu) - double(b.calls) * (double(g_cpu_read_ns) + 2.0 * double(g_read_ns)) - double(b.nested) * 2.0 * rd;
    return std::max(0.0, ns) / 1e6;
}

void report(bool final) {
    static const char* const kName[2] = {"driving", "crashed"};
    for (int k = 0; k < 2; ++k) {
        const std::uint64_t steps = final ? g_steps_total[k] : g_steps[k];
        if (steps == 0) continue;
        std::vector<std::pair<double, const Timed*>> rows;
        for (const auto& t : g_timed) {
            const Bucket& b = final ? t->total[k] : t->b[k];
            if (b.calls) rows.push_back({corrected_ms(b), t.get()});
        }
        std::sort(rows.begin(), rows.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
        std::string line;
        unsigned n = 0;
        for (const auto& [ms, t] : rows) {
            if (!final && n >= g_rows) break;
            const Bucket& b = final ? t->total[k] : t->b[k];
            char cell[192];
            if (g_cpu)   // B3NATIVE_FN_TIME_CPU: the CPU ms a step after the wall
                std::snprintf(cell, sizeof cell, " | %s %.1f %.3f %.3f", t->name.c_str(), double(b.calls) / double(steps), ms / double(steps),
                              corrected_cpu_ms(b) / double(steps));
            else
                std::snprintf(cell, sizeof cell, " | %s %.1f %.3f", t->name.c_str(), double(b.calls) / double(steps), ms / double(steps));
            line += cell;
            if (g_self) {
                std::snprintf(cell, sizeof cell, " %.3f", corrected_self_ms(b) / double(steps));
                line += cell;
            }
            if (g_te) {
                std::snprintf(cell, sizeof cell, " %.3f", double(b.te) / 1e6 / double(steps));
                line += cell;
                if (g_self) {
                    const double own = b.te > b.child_te ? double(b.te - b.child_te) : 0.0;
                    std::snprintf(cell, sizeof cell, " %.3f", own / 1e6 / double(steps));
                    line += cell;
                }
            }
            ++n;
        }
        if (g_self || g_te) {   // the extra columns' names and the steps' time-event wall before the rows
            std::string cols = "; columns: calls a step, ms a step";
            if (g_cpu) cols += ", CPU ms";
            if (g_self) cols += ", self ms";
            if (g_te) cols += g_self ? ", TE ms, self TE ms" : ", TE ms";
            if (g_te) {
                char te[64];
                std::snprintf(te, sizeof te, "; time events %.2f ms a step",
                              double(final ? g_step_te_total[k] : g_step_te[k]) / 1e6 / double(steps));
                cols += te;
            }
            line = cols + line;
        }
        const double wall = double(final ? g_wall_total[k] : g_wall_ns[k]) / 1e6 / double(steps);
        if (g_cpu) {
            const double cpu = double(final ? g_step_cpu_total[k] : g_step_cpu[k]) / 1e6 / double(steps);
            if (final)
                std::printf("fn-time total %s: %llu steps (%.2f ms wall, %.2f ms CPU a step; calls a step, ms a step, CPU ms a step)%s\n",
                            kName[k], (unsigned long long)steps, wall, cpu, line.c_str());
            else
                std::printf("fn-time window %llu %s: %llu steps (%.2f ms wall, %.2f ms CPU a step; calls a step, ms a step, CPU ms a step)%s\n",
                            (unsigned long long)g_window, kName[k], (unsigned long long)steps, wall, cpu, line.c_str());
            continue;
        }
        if (final)
            std::printf("fn-time total %s: %llu steps (%.2f ms wall a step; calls a step, ms a step)%s\n", kName[k],
                        (unsigned long long)steps, wall, line.c_str());
        else
            std::printf("fn-time window %llu %s: %llu steps (%.2f ms wall a step; calls a step, ms a step)%s\n",
                        (unsigned long long)g_window, kName[k], (unsigned long long)steps, wall, line.c_str());
    }
}

// B3NATIVE_FN_TIME_SLOW_MS: the step that just ended (wall dt, CPU dc, its bucket k) against the threshold: its line
// (its own rows), then every timed function's step counters back to 0
bool slow_step(std::uint64_t dt, std::uint64_t dc, int k) {   // true: a line printed (its cost not the next step's)
    bool printed = false;
    g_win_max_ns[k] = std::max(g_win_max_ns[k], dt);
    if (dt >= g_slow_ns) {
        ++g_win_slow[k];
        ++g_slow_total[k];
        if (g_slow_lines < g_slow_max) {
            ++g_slow_lines;
            printed = true;
            static const char* const kName[2] = {"driving", "crashed"};
            std::vector<const Timed*> rows;
            for (const auto& t : g_timed)
                if (t->s_calls) rows.push_back(t.get());
            std::sort(rows.begin(), rows.end(), [](const Timed* x, const Timed* y) { return x->s_ns > y->s_ns; });
            std::string line;
            unsigned n = 0;
            for (const Timed* t : rows) {
                if (n++ >= g_rows) break;
                const double inc = double(t->s_ns > t->s_calls * g_read_ns ? t->s_ns - t->s_calls * g_read_ns : 0) / 1e6;
                const double self = double(t->s_ns > t->s_child ? t->s_ns - t->s_child : 0) / 1e6;
                char cell[160];
                std::snprintf(cell, sizeof cell, " | %s %llu %.2f %.2f", t->name.c_str(), (unsigned long long)t->s_calls, inc, self);
                line += cell;
            }
            const double wall = double(dt) / 1e6, top = double(g_step_top_ns) / 1e6;
            char cpu[48] = "";
            if (g_cpu && dc) std::snprintf(cpu, sizeof cpu, ", %.2f ms CPU", double(dc) / 1e6);
            std::printf("fn-time slow step %llu %s (VBlank %llu): %.2f ms wall%s; timed at the top %.2f ms, untimed %.2f ms (calls, ms, "
                        "self ms)%s%s\n", (unsigned long long)g_step_no, kName[k], (unsigned long long)platform::vblank_count(), wall, cpu,
                        top, std::max(0.0, wall - top), line.c_str(), g_slow_lines == g_slow_max ? " (the next ones only counted)" : "");
        }
    }
    for (auto& t : g_timed) t->s_calls = t->s_ns = t->s_child = 0;
    g_step_top_ns = 0;
    return printed;
}

void window_end() {
    report(false);
    if (g_slow_ns) {   // the window's longest step and its steps over the threshold
        std::printf("fn-time window %llu slow (B3NATIVE_FN_TIME_SLOW_MS %.1f): driving max step %.2f ms, %llu over; crashed max step "
                    "%.2f ms, %llu over\n", (unsigned long long)g_window, double(g_slow_ns) / 1e6, double(g_win_max_ns[0]) / 1e6,
                    (unsigned long long)g_win_slow[0], double(g_win_max_ns[1]) / 1e6, (unsigned long long)g_win_slow[1]);
        g_win_max_ns[0] = g_win_max_ns[1] = g_win_slow[0] = g_win_slow[1] = 0;
    }
    if (g_probe) {
        char w[32];
        std::snprintf(w, sizeof w, "window %llu", (unsigned long long)g_window);
        probe_line(w, g_pw);
        g_pw[0] = g_pw[1] = Probe{};
    }
    ++g_window;
    for (auto& t : g_timed)
        for (int k = 0; k < 2; ++k) t->b[k] = Bucket{};
    g_steps[0] = g_steps[1] = 0;
    g_wall_ns[0] = g_wall_ns[1] = 0;
    g_step_cpu[0] = g_step_cpu[1] = 0;
    g_step_te[0] = g_step_te[1] = 0;
}

// the step marker: a step's wall time goes to the bucket of the step it ends
void step_entry(const CallArgs& a, CallResult& r, void*, HookEntry next) {
    const b3host::HostThread* h = b3host::host_thread();
    if (g_game == nullptr) g_game = h;
    if (h == g_game) {
        const std::uint64_t t = now_ns();
        const std::uint64_t step_dt = g_last_step_ns ? t - g_last_step_ns : 0;   // the step that ends here
        std::uint64_t step_dc = 0;
        if (g_last_step_ns) {
            g_wall_ns[g_last_bucket] += t - g_last_step_ns;
            g_wall_total[g_last_bucket] += t - g_last_step_ns;
        }
        g_last_step_ns = t;
        if (g_cpu) {   // B3NATIVE_FN_TIME_CPU: the step's game-thread CPU, to the same bucket as its wall
            const std::uint64_t c = cpu_ns();
            if (g_last_step_cpu && c >= g_last_step_cpu) {
                g_step_cpu[g_last_bucket] += c - g_last_step_cpu;
                g_step_cpu_total[g_last_bucket] += c - g_last_step_cpu;
                step_dc = c - g_last_step_cpu;
            }
            g_last_step_cpu = c;
        }
        if (g_slow_ns) {   // DRIVE-DIPS R2 (B3NATIVE_FN_TIME_SLOW_MS)
            if (step_dt) {
                if (slow_step(step_dt, step_dc, g_last_bucket)) {   // the line's own cost left out of the next step
                    g_last_step_ns = now_ns();
                    if (g_cpu) g_last_step_cpu = cpu_ns();
                }
            } else {   // (the first step: what ran before it is no step's)
                for (auto& tm : g_timed) tm->s_calls = tm->s_ns = tm->s_child = 0;
                g_step_top_ns = 0;
            }
            ++g_step_no;
        }
        if (g_te) {   // B3NATIVE_FN_TIME_TE: the step's time-event wall, to the step's bucket
            const std::uint64_t e = platform::time_event_ns();
            g_step_te[g_last_bucket] += e - g_last_step_te;
            g_step_te_total[g_last_bucket] += e - g_last_step_te;
            g_last_step_te = e;
        }
        const int k = bucket_now();
        g_last_bucket = k;
        ++g_steps[k];
        ++g_steps_total[k];
        if (g_steps[0] + g_steps[1] >= g_every) window_end();
    }
    next(a, r);
}

void timed_entry(const CallArgs& a, CallResult& r, void* user, HookEntry next) {
    Timed& t = *static_cast<Timed*>(user);
    if (b3host::host_thread() != g_game || t.depth != 0) [[unlikely]] {
        ++t.depth;
        next(a, r);
        --t.depth;
        return;
    }
    const int k = bucket_now();
    bool rep = false;
    if (t.probe) [[unlikely]] {
        const std::uint64_t h = probe_hash(a);
        const gaddr hull = a.gpr[1].w[0];
        bool found = false;
        for (auto& [hl, last] : g_last_in)
            if (hl == hull) {
                rep = last == h;
                last = h;
                found = true;
                break;
            }
        if (!found) g_last_in.push_back({hull, h});
    }
    const std::uint64_t n0 = g_timed_calls++;
    ++t.depth;
    const bool framed = g_self || g_te || g_slow_ns;   // this call's frame (its direct timed callees); DRIVE-DIPS R2
    if (framed) g_stack.push_back(Frame{});
    const std::uint64_t e0 = g_te ? platform::time_event_ns() : 0;
    const std::uint64_t c0 = g_cpu ? cpu_ns() : 0;   // B3NATIVE_FN_TIME_CPU: outside the wall pair
    const std::uint64_t t0 = now_ns();
    next(a, r);
    const std::uint64_t dt = now_ns() - t0;
    const std::uint64_t c1 = g_cpu ? cpu_ns() : 0;
    const std::uint64_t dc = c0 && c1 >= c0 ? c1 - c0 : 0;
    const std::uint64_t de = g_te ? platform::time_event_ns() - e0 : 0;
    --t.depth;
    Frame f{};
    if (framed) {
        f = g_stack.back();
        g_stack.pop_back();
        if (!g_stack.empty()) {
            Frame& up = g_stack.back();
            up.child_ns += dt;
            ++up.kids;
            up.child_te += de;
        }
    }
    if (g_slow_ns) {   // this step's own counters; an outermost call's wall to the step's timed part
        ++t.s_calls;
        t.s_ns += dt;
        t.s_child += f.child_ns;
        if (g_stack.empty()) g_step_top_ns += dt;
    }
    const std::uint64_t nested = g_timed_calls - n0 - 1;
    for (Bucket* b : {&t.b[k], &t.total[k]}) {
        ++b->calls;
        b->ns += dt;
        b->nested += nested;
        b->cpu += dc;
        b->child_ns += f.child_ns;
        b->kids += f.kids;
        b->te += de;
        b->child_te += f.child_te;
    }
    if (t.probe) [[unlikely]] {
        for (Probe* p : {&g_pw[k], &g_pt[k]}) {
            ++p->calls;
            p->ns += dt;
            if (rep) {
                ++p->repeats;
                p->ns_rep += dt;
            }
        }
    }
}

void at_exit() {
    report(true);
    if (g_slow_ns)
        std::printf("fn-time slow total (B3NATIVE_FN_TIME_SLOW_MS %.1f): %llu driving steps, %llu crashed steps over; %llu lines\n",
                    double(g_slow_ns) / 1e6, (unsigned long long)g_slow_total[0], (unsigned long long)g_slow_total[1],
                    (unsigned long long)g_slow_lines);
    if (g_probe) probe_line("total", g_pt);
}

}  // namespace

bool install_fn_time(HookTable& hooks) {
    const char* e = std::getenv("B3NATIVE_FN_TIME");
    if (!e || !*e || *e == '0') return true;
    if (const char* pe = std::getenv("B3NATIVE_FN_TIME_PROBE"); pe && *pe == '1') g_probe = true;
    if (const char* ev = std::getenv("B3NATIVE_FN_TIME_EVERY"); ev && *ev) g_every = std::max<std::uint64_t>(1, std::strtoull(ev, nullptr, 10));
    if (const char* rv = std::getenv("B3NATIVE_FN_TIME_ROWS"); rv && *rv) g_rows = unsigned(std::max<unsigned long>(1, std::strtoul(rv, nullptr, 10)));
    if (const char* sv = std::getenv("B3NATIVE_FN_TIME_SELF"); sv && *sv == '1') g_self = true;
    // the slow-step lines' threshold (ms, fractions allowed) and cap
    if (const char* sl = std::getenv("B3NATIVE_FN_TIME_SLOW_MS"); sl && *sl)
        g_slow_ns = std::uint64_t(std::clamp(std::atof(sl), 0.0, 10000.0) * 1e6);
    if (const char* sm = std::getenv("B3NATIVE_FN_TIME_SLOW_MAX"); sm && *sm) g_slow_max = std::strtoull(sm, nullptr, 10);
    if (const char* tv = std::getenv("B3NATIVE_FN_TIME_TE"); tv && *tv == '1') {
        g_te = true;
        platform::enable_time_event_ns();
        g_last_step_te = platform::time_event_ns();
    }
    std::vector<Named> want;
    std::vector<gaddr> drop;
    std::string list = e;
    for (std::size_t p = 0; p <= list.size();) {
        std::size_t q = list.find(',', p);
        if (q == std::string::npos) q = list.size();
        std::string tok = list.substr(p, q - p);
        p = q + 1;
        if (tok.empty()) continue;
        if (tok == "crash" || tok == "1") {
            for (const Named& n : kCrashSet) want.push_back(n);
        } else if (tok == "drive") {   // "crash" plus the driving step's other large callees
            for (const Named& n : kCrashSet) want.push_back(n);
            for (const Named& n : kDriveExtra) want.push_back(n);
        } else if (tok == "pileup") {
            for (const Named& n : kPileupSet) want.push_back(n);
        } else if (tok == "post") {
            for (const Named& n : kPostSet) want.push_back(n);
        } else if (tok[0] == '-') {
            drop.push_back(static_cast<gaddr>(std::strtoul(tok.c_str() + 1, nullptr, 16)));
        } else {
            want.push_back({static_cast<gaddr>(std::strtoul(tok.c_str(), nullptr, 16)), nullptr});
        }
    }
    // the clock read's cost (the correction)
    {
        const std::uint64_t t0 = now_ns();
        std::uint64_t x = 0;
        for (int i = 0; i < 2000; ++i) x += now_ns();
        g_read_ns = (now_ns() - t0) / 2001;
        (void)x;
    }
    // B3NATIVE_FN_TIME_CPU=1: the thread CPU beside the wall; a CPU read's cost (wall ns; the correction)
    bool cpu_none = false;
    if (const char* ce = std::getenv("B3NATIVE_FN_TIME_CPU"); ce && *ce == '1') {
        if (cpu_ns() == 0) {
            cpu_none = true;   // (no thread CPU clock here: wall only)
        } else {
            g_cpu = true;
            const std::uint64_t t0 = now_ns();
            std::uint64_t x = 0;
            for (int i = 0; i < 200; ++i) x += cpu_ns();
            g_cpu_read_ns = (now_ns() - t0) / 200;
            (void)x;
        }
    }
    std::vector<Hook> set;
    std::vector<std::unique_ptr<Timed>> mine;
    std::string missing;
    set.push_back(bind_hook(kStepBegin, HookLayer::kPort, &step_entry, nullptr));
    for (const Named& n : want) {
        if (std::find(drop.begin(), drop.end(), n.address) != drop.end()) continue;
        bool dup = false;
        for (const auto& t : mine) dup = dup || t->address == n.address;
        if (dup || n.address == kStepBegin) continue;
        char hex[16];
        std::snprintf(hex, sizeof hex, "%08X", unsigned(n.address));
        if (!hooks.has_row(n.address)) {
            missing += (missing.empty() ? "" : ",") + std::string(hex);
            continue;
        }
        auto t = std::make_unique<Timed>();
        t->address = n.address;
        t->name = n.name ? n.name : hex;
        t->probe = g_probe && n.address == kCreateDeformedHull;
        set.push_back(bind_hook(n.address, HookLayer::kPort, &timed_entry, t.get()));
        mine.push_back(std::move(t));
    }
    std::string error;
    if (!hooks.install("port:fn_time", set, &error)) {
        std::fprintf(stderr, "native_hot: B3NATIVE_FN_TIME: the hooks were refused: %s\n", error.c_str());
        return false;
    }
    for (auto& t : mine) g_timed.push_back(std::move(t));
    std::printf("fn-time (CRASH-60, B3NATIVE_FN_TIME): %zu functions timed on the game thread, split crashed / driving, a "
                "report every %llu steps; clock read %llu ns (corrected)%s%s\n",
                g_timed.size(), (unsigned long long)g_every, (unsigned long long)g_read_ns,
                missing.empty() ? "" : "; no native row (left out): ", missing.c_str());
    if (g_self || g_te || g_rows != 24)
        std::printf("fn-time (CRASH-P WP-1): %u rows a window line%s%s\n", g_rows,
                    g_self ? ", self ms (B3NATIVE_FN_TIME_SELF 1)" : "",
                    g_te ? ", time events' wall (B3NATIVE_FN_TIME_TE 1: TE ms inside each call; with SELF the self part too)" : "");
    if (g_cpu)
        std::printf("fn-time (MENU-30 P2, B3NATIVE_FN_TIME_CPU 1): the game thread's CPU beside the wall (thread CPU read %llu ns, "
                    "corrected)\n", (unsigned long long)g_cpu_read_ns);
    else if (cpu_none)
        std::printf("fn-time (MENU-30 P2, B3NATIVE_FN_TIME_CPU 1): no thread CPU clock here; wall only\n");
    if (g_slow_ns)
        std::printf("fn-time (DRIVE-DIPS R2, B3NATIVE_FN_TIME_SLOW_MS %.1f): a line for each game step of at least %.1f ms (its own "
                    "rows), at most %llu lines\n", double(g_slow_ns) / 1e6, double(g_slow_ns) / 1e6, (unsigned long long)g_slow_max);
    std::atexit(at_exit);
    return true;
}

}  // namespace b3native::hot
#endif
