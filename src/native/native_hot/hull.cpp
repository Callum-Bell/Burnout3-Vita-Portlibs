// native_hot/hull.cpp -- native mode, CRASH-60: the convex-hull edge clipping of car / body contacts
// (CB3ConvexHullCollide), the crash pile-ups' narrow phase, made native (see hot.h).
//   ClipEdgesByPlane  0x2B78A0 CB3ConvexHullCollide::ClipEdgesByPlane(out, in, n, plane)
//   ClipEdgesByHull   0x2B7A00 CB3ConvexHullCollide::ClipEdgesByHull(out, unused, in, nIn, planes, nPlanes)
#if B3_NATIVE_MODE
#include "hot.h"

#include "hull_clip.h"

namespace b3native::hot {
namespace {

using namespace hullclip;   // the clip itself (hull_clip.h, shared with hull2.cpp)

// 0x2B78A0 ClipEdgesByPlane(out, in, n, &plane): the count
void clip_edges_by_plane(const CallArgs& a, CallResult& r, HookEntry next) {
    const unsigned n = arg(a, 2);
    if (n > 4096u) { next(a, r); return; }   // never seen: the generated function
    b3asm::State& s = b3asm::state();
    Vu v{s.vf[1], s.vf[2], s.acc};
    const Q pl = *qp(arg(a, 3), 1);
    const int k = clip_plane(qp(arg(a, 0), n), qp(arg(a, 1), in_extent(n)), n, pl, v);
    s.vf[1] = v.vf1;
    s.vf[2] = v.vf2;
    s.acc = v.acc;
    ret_int(r, k);
}

// 0x2B7A00 ClipEdgesByHull(out, unused, in, nIn, planes, nPlanes): the count copied out
void clip_edges_by_hull(const CallArgs& a, CallResult& r, HookEntry next) {
    const gaddr out_a = arg(a, 0), in_a = arg(a, 2), planes_a = arg(a, 4);
    const unsigned n_in = arg(a, 3), n_planes = arg(a, 5);
    // the first plane is clipped unconditionally (as the generated function: nPlanes 0 still reads planes[0]); an input
    // that could overflow a 120-entry buffer goes to the generated function (it would write past it the same way)
    if (n_in > kPingPongN || n_planes > 255u) { next(a, r); return; }
    b3asm::State& s = b3asm::state();
    const Q* planes = qp(planes_a, n_planes ? n_planes : 1u);
    // (the output holds at most n_in rounded up points)
    const unsigned out_n = clip_hull(qp(out_a, in_extent(n_in)), qp(in_a, in_extent(n_in)), n_in, planes, n_planes, s);
    ret_int(r, static_cast<std::int32_t>(out_n));
}

}  // namespace

void register_hull(std::vector<Fn>& out) {
    // zero tolerance: the same primitives in the same order, so the check expects 0 differing words
    out.push_back({kClipPlane, "ClipEdgesByPlane", &clip_edges_by_plane, false, 0.0f, 0.0f});
    out.push_back({kClipHull, "ClipEdgesByHull", &clip_edges_by_hull, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
