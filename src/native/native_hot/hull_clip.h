// native_hot/hull_clip.h -- native mode, CRASH-60: the convex-hull edge clip (CB3ConvexHullCollide::ClipEdgesByPlane /
// ClipEdgesByHull) on host pointers
#ifndef B3NATIVE_HOT_HULL_CLIP_H
#define B3NATIVE_HOT_HULL_CLIP_H
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3host/ps2f.h"

namespace b3native::hot::hullclip {

using b3asm::Q;
using b3host::ps2f;

inline constexpr gaddr kClipPlane = 0x002B78A0u;
inline constexpr gaddr kClipHull = 0x002B7A00u;
inline constexpr gaddr kPingPong = 0x01E84A00u;   // D_01E84A00: CGtV3d[2][120]
inline constexpr unsigned kPingPongN = 120;

// the VU0 registers the generated statements write (vf1, vf2, ACC), from the thread's state and back
struct Vu {
    Q vf1, vf2, acc;
};

[[gnu::always_inline]] inline Q* qp(gaddr a, std::uint32_t count) {
    void* p = b3host::host_pointer(a, 16u * (count ? count : 1u));
    if (!p) [[unlikely]] b3host::fatal("native_hot: guest access outside RAM / scratchpad");
    return static_cast<Q*>(p);
}
[[gnu::always_inline]] inline ps2f lane(const Q& q, unsigned l) { return ps2f(std::bit_cast<float>(q.w[l])); }

// func_002B78A0_inl0 (GtMathPs2::DotProduct with $vf1 hard-coded): qmtc2 a -> vf1; vmul.xyz vf1, n, vf1; vadday.x ACC,
// vf1, vf1y; one = vaddw.x vf0, vf0w; vmaddz.x vf1, one, vf1z; the x lane
[[gnu::always_inline]] inline ps2f dot(const Q& a, const Q& n, const Q& one, Vu& v) {
    v.vf1 = a;
    v.vf1 = b3asm::vmul<7>(v.vf1, n, v.vf1);
    v.acc = b3asm::vadd<1>(v.acc, v.vf1, b3asm::bc<1>(v.vf1));
    v.vf1 = b3asm::vmadd<1>(v.vf1, v.acc, one, b3asm::bc<2>(v.vf1));
    return lane(v.vf1, 0);
}

// CB3ConvexHullCollide::ClipEdgesByPlane's body on host pointers (out / in may be the same guest buffer: the reads and
// writes run in the generated order)
inline int clip_plane(Q* out, const Q* in, unsigned n, const Q& pl, Vu& v) {
    int k = 0;
    if (n == 0) return k;
    const ps2f dist = lane(pl, 3);   // pl.Distance(): the w lane
    // the generated inl0 computes `one` (vaddw.x of vf0) in a temporary: the same value every call
    const Q one = b3asm::vadd<1>(b3asm::vf0(), b3asm::vf0(), b3asm::bc<3>(b3asm::vf0()));
    for (unsigned i = 0; i < n;) {
        const Q a = in[i];
        const Q b = in[i + 1];
        const ps2f d0 = dot(a, pl, one, v);
        const ps2f d1 = dot(b, pl, one, v);
        const int in0 = d0 <= dist ? 1 : 0;
        const int in1 = d1 <= dist ? 1 : 0;
        if (in0 != in1) {
            const ps2f t = b3host::ee_div((dist - d0), (d1 - d0));
            // qmtc2 a -> vf1; vaddax.xyz ACC, vf1, vf0x; qmtc2 t -> vf2; vmsubax.xyz ACC, vf1, vf2x; qmtc2 b -> vf1;
            // vmaddx.xyz vf1, vf1, vf2x
            v.vf1 = a;
            v.acc = b3asm::vadd<7>(v.acc, v.vf1, b3asm::bc<0>(b3asm::vf0()));
            v.vf2 = b3asm::gpr_in(t);
            v.acc = b3asm::vmsub<7>(v.acc, v.acc, v.vf1, b3asm::bc<0>(v.vf2));
            v.vf1 = b;
            v.vf1 = b3asm::vmadd<7>(v.vf1, v.acc, v.vf1, b3asm::bc<0>(v.vf2));
            out[k++] = v.vf1;
        }
        if (in0 == 1) out[k++] = a;
        if (in1 == 1) out[k++] = b;
        i += 2;
    }
    return k;
}

// the input's extent: the loop reads in[0 .. n rounded up to even)
[[gnu::always_inline]] inline unsigned in_extent(unsigned n) { return (n + 1u) & ~1u; }

// ClipEdgesByHull(out, unused, in, nIn, planes, nPlanes)'s body: every plane through the ping-pong buffers
template <class Charge>
inline unsigned clip_hull_on(Q* buf, Charge&& chg, std::uint32_t c_plane, Q* out, const Q* in, unsigned n_in, const Q* planes,
                             unsigned n_planes, b3asm::State& s, unsigned* ext) {
    Vu v{s.vf[1], s.vf[2], s.acc};
    auto charged = [&] {
        s.vf[1] = v.vf1;
        s.vf[2] = v.vf2;
        s.acc = v.acc;
        chg(c_plane);
    };
    unsigned cnt = static_cast<unsigned>(clip_plane(buf, in, n_in, planes[0], v));
    if (ext && cnt > ext[0]) ext[0] = cnt;
    charged();
    int cur = 0;
    for (unsigned char i = 1; i < n_planes && cnt >= 2; i++) {
        const int nxt = 1 - cur;
        cnt = static_cast<unsigned>(clip_plane(buf + nxt * kPingPongN, buf + cur * kPingPongN, cnt, planes[i], v));
        if (ext && cnt > ext[nxt]) ext[nxt] = cnt;
        charged();
        cur = nxt;
    }
    // (cnt <= n_in rounded up <= 120 at every stage: an edge pair gives at most two points)
    const Q* src = buf + cur * kPingPongN;
    // func_002B7A00_inl2's operand: qmtc2 of the ps2f 1e-7 (the GPR image: lane 0 the bits, lane 1 their sign)
    const Q eps = b3asm::gpr_in(ps2f(1e-07f));
    unsigned out_n = 0;
    for (unsigned j = 0; j < cnt; j++) {
        bool dup = false;
        for (unsigned k = 0; k < out_n; k++) {
            // CGtV3d operator- (vsub.xyz: w the left's), vabs.xyz (w the operand's), vsubx.xyz d, d, eps.x
            Q d = b3vu::sub<b3vu::XYZ>(src[j], src[j], out[k]);
            d = b3asm::vabs<7>(d, d);
            d = b3asm::vsub<7>(d, d, b3asm::bc<0>(eps));
            if (std::bit_cast<float>(d.w[0]) < 0.0f && std::bit_cast<float>(d.w[1]) < 0.0f && std::bit_cast<float>(d.w[2]) < 0.0f) {
                dup = true;
                break;
            }
        }
        if (!dup) out[out_n++] = src[j];
    }
    return out_n;   // (the VU registers: stored at the last charge)
}
// on the guest's buffers D_01E84A00, charged to the virtual time (hot::charge)
inline unsigned clip_hull(Q* out, const Q* in, unsigned n_in, const Q* planes, unsigned n_planes, b3asm::State& s,
                          unsigned* ext = nullptr) {
    return clip_hull_on(qp(kPingPong, 2u * kPingPongN), [](std::uint32_t c) { charge(c); }, B3HOT_COST(kClipPlane), out, in, n_in,
                        planes, n_planes, s, ext);
}

}  // namespace b3native::hot::hullclip
#endif
#endif
