// native_hot/ai.cpp -- native mode, owner K: the AI lane / spline / avoidance-map hot functions (see hot.h).
//   IsInSegment      0x148440 CB3AILane::IsInSegment(CGtV3d p, u16 seg) const: a bit per segment edge p is outside of
//   CalculateSpline  0x149180 CB3AITargetSpline::CalculateSpline(segs, lane, fracs, d0, d1, d2, pos)
//   FillInNoGoData   0x13E530 CB3AIAvoidanceMap::FillInNoGoData(lane, seg, risk, f, g)
#if B3_NATIVE_MODE
#include "hot.h"

#include <cfloat>
#include <climits>

namespace b3native::hot {
namespace {

constexpr gaddr kIsInSegment = 0x00148440u;
constexpr gaddr kGetWidth = 0x00147C10u;
constexpr gaddr kClamp = 0x00149C90u;   // CB3AITargetSpline::ClampToWithinDesiredLanes
constexpr gaddr kVerts = 0x0064D354u;   // the lane vertex array pointer
constexpr gaddr kYAxis = 0x004C9CF0u;
constexpr gaddr kSplinePos = 0x004B5E70u;
constexpr gaddr kSplineDir = 0x004B5EB0u;

[[gnu::always_inline]] inline std::uint32_t fbits(float f) { return std::bit_cast<std::uint32_t>(f); }
// cvt.w.s: truncation, saturating (NaN cannot come from these operands' finite inputs)
[[gnu::always_inline]] inline std::int32_t cvt_w(float f) {
    if (!(std::fabs(f) < 2147483648.0f)) return f < 0.0f ? INT_MIN : INT_MAX;
    return static_cast<std::int32_t>(f);
}
// the smallest v in [lo, hi] with p < k * (float)v (k > 0: the product is monotonic in v), hi + 1 when none (or p NaN)
inline std::int32_t first_above(float k, float p, std::int32_t lo, std::int32_t hi) {
    if (!(p < k * static_cast<float>(hi))) return hi + 1;
    while (lo < hi) {
        const std::int32_t mid = (lo + hi) >> 1;   // floor, negatives included
        if (p < k * static_cast<float>(mid)) hi = mid;
        else lo = mid + 1;
    }
    return lo;
}
// a quad as a VU register image
[[gnu::always_inline]] inline u_long128 q4(std::uint32_t x, std::uint32_t y, std::uint32_t z, std::uint32_t w) {
    u_long128 q;
    q.w[0] = x; q.w[1] = y; q.w[2] = z; q.w[3] = w;
    return q;
}
// a 32-bit GPR value moved to a VU register (qmtc2 of a sign-extended word)
[[gnu::always_inline]] inline u_long128 gpr_q(std::uint32_t v) {
    return q4(v, (v & 0x80000000u) ? 0xFFFFFFFFu : 0u, 0u, 0u);
}

// the edge a -> b side test: dot(p - a, cross(b - a, Y)) (neg: the negated cross), > 0
[[gnu::always_inline]] inline bool side(const V4& p, const V4* a, const V4* b, const V4& y, bool neg) {
    const float ex = b->x - a->x, ey = b->y - a->y, ez = b->z - a->z;
    // vopmula / vopmsub: cross(e, y)
    float cx = ey * y.z - y.y * ez;
    float cy = ez * y.x - y.z * ex;
    float cz = ex * y.y - y.x * ey;
    if (neg) { cx = 0.0f - cx; cy = 0.0f - cy; cz = 0.0f - cz; }
    const float vx = p.x - a->x, vy = p.y - a->y, vz = p.z - a->z;
    return ((vx * cx + vy * cy) + vz * cz) > 0.0f;
}

// 0x148440's body: lane = this, p the point, seg the segment
inline int is_in_segment(gaddr lane, const V4& p, std::uint32_t seg) {
    const gaddr idx = ldw(ldw(lane + 4));
    const std::uint16_t* s0 = gp<std::uint16_t>(idx + 4u * seg);
    const std::uint16_t* s1 = gp<std::uint16_t>(idx + 4u * (seg + 1u));
    const std::uint32_t l0 = s0[0], r0 = s0[1], l1 = s1[0], r1 = s1[1];
    const gaddr vb = ldw(kVerts);
    const V4 y = ldv(kYAxis);
    auto vert = [vb](std::uint32_t i) { return gp<V4>(vb + 16u * i); };
    int r = 0;
    if (l1 != r1 && side(p, vert(l1), vert(r1), y, true)) r |= 4;
    if (side(p, vert(l0), vert(l1), y, true)) r |= 1;
    if (side(p, vert(r0), vert(r1), y, false)) r |= 2;
    if (r0 == l0) return r;
    if (side(p, vert(l0), vert(r0), y, false)) r |= 8;
    return r;
}

// 0x148440 IsInSegment(CGtV3d p, u16 seg) const: a0 = this, a1 = &p (the caller's copy), a2 = seg
void is_in_segment_hook(const CallArgs& a, CallResult& r, HookEntry) {
    ret_int(r, is_in_segment(arg(a, 0), ldv(arg(a, 1)), arg(a, 2) & 0xFFFFu));
}

// 0x149180 CalculateSpline(int* segs, CB3AILane* lane, float* fracs, CGtV3d* d0, d1, d2, pos): a0 = this, a1..a7.
// Per point i: GetWidth (inline: its vf1), the point at fracs[i] * width across the segment from its left vertex
// (inline Normalise / scale: vf1, vf2, Q)
void calculate_spline(const CallArgs& a, CallResult& r, HookEntry) {
    (void)r;
    const gaddr self = arg(a, 0), segs = arg(a, 1), lane = arg(a, 2), fracs = arg(a, 3);
    const gaddr d0 = arg(a, 4), d1 = arg(a, 5), d2 = arg(a, 6), pos = arg(a, 7);
    const std::uint8_t* me = gp<std::uint8_t>(self);
    const gaddr buf = me[0x150] ? self + 0x60u : self;
    const gaddr road = ldw(lane + 4);
    const gaddr idx = ldw(road);
    const gaddr vb = ldw(kVerts);
    b3asm::State& st = b3asm::state();
    for (std::uint32_t i = 0; i < 6; ++i) {
        const float f = ldf(fracs + 4u * i);
        const std::uint32_t seg = ldw(segs + 4u * i) & 0xFFFFu;
        const std::uint16_t* sp = gp<std::uint16_t>(idx + 4u * seg);
        const std::uint32_t l = sp[0], rr = sp[1];
        const V4 L = *gp<V4>(vb + 16u * l);
        const V4 R = *gp<V4>(vb + 16u * rr);
        // GetWidth: vf1 = (L - R).x, 0, (L - R).z, L.w; |that|
        charge(B3HOT_COST(kGetWidth));
        const float wx = L.x - R.x, wz = L.z - R.z;
        st.vf[1] = q4(fbits(wx), 0u, fbits(wz), fbits(L.w));
        const float s = f * std::sqrt((wx * wx + 0.0f) + wz * wz);
        const gaddr bi = buf + 16u * i;
        V4 p;
        if (l != rr) {
            const float dx = R.x - L.x, dy = R.y - L.y, dz = R.z - L.z;
            const float sx = dx * dx, sy = dy * dy, sz = dz * dz;
            const float len2 = (sx + sy) + sz;
            st.vf[1] = q4(fbits(len2), fbits(sy), fbits(sz), fbits(R.w));
            float q;
            if ((fbits(len2) & 0x7F800000u) == 0) q = FLT_MAX;   // vrsqrt(1, 0): the signed max
            else q = 1.0f / std::sqrt(std::fabs(len2));
            st.q = fbits(q);
            st.vf[2] = gpr_q(fbits(s));
            const float px = (dx * q) * s, py = (dy * q) * s, pz = (dz * q) * s;
            st.vf[1] = q4(fbits(px), fbits(py), fbits(pz), fbits(R.w));
            p = V4{px + L.x, py + L.y, pz + L.z, R.w};
        } else {
            p = L;
        }
        stv(bi, p);
        // ClampToWithinDesiredLanes(this, p, lane, seg, &buf[i])
        const int flags = is_in_segment(lane, p, seg);
        if ((flags & 3) == 0) {
            charge(B3HOT_COST(kClamp));
            charge(B3HOT_COST(kIsInSegment));   // *out = p: buf[i] already holds it
        } else {
            call_regs(kClamp, {self, bi, lane, seg, bi});
        }
    }
    float t = ldf(ldw(self + 0x154) + 0x1BD0);
    t = t > 0.0f ? t : 0.0f;
    t = t < 1.0f ? t : 1.0f;
    const float t2 = t * t;
    const float tv[4] = {t2 * t, t2, t, 1.0f};
    auto xform4 = [&tv](gaddr m, float out[4]) {
        const V4* M = gp<V4>(m);
        const V4 m0 = M[0], m1 = M[1], m2 = M[2], m3 = M[3];
        out[0] = ((m0.x * tv[0] + m1.x * tv[1]) + m2.x * tv[2]) + m3.x * tv[3];
        out[1] = ((m0.y * tv[0] + m1.y * tv[1]) + m2.y * tv[2]) + m3.y * tv[3];
        out[2] = ((m0.z * tv[0] + m1.z * tv[1]) + m2.z * tv[2]) + m3.z * tv[3];
        out[3] = ((m0.w * tv[0] + m1.w * tv[1]) + m2.w * tv[2]) + m3.w * tv[3];
    };
    const V4* B = gp<V4>(buf);
    auto xform3 = [B](unsigned k, const float m[4]) {
        const V4 &a0 = B[k], &a1 = B[k + 1], &a2 = B[k + 2], &a3 = B[k + 3];
        return V4{((a0.x * m[0] + a1.x * m[1]) + a2.x * m[2]) + a3.x * m[3],
                  ((a0.y * m[0] + a1.y * m[1]) + a2.y * m[2]) + a3.y * m[3],
                  ((a0.z * m[0] + a1.z * m[1]) + a2.z * m[2]) + a3.z * m[3], a0.w};
    };
    if (pos) {
        float pm[4];
        xform4(kSplinePos, pm);
        stv(pos, xform3(1, pm));
    }
    float dm[4];
    xform4(kSplineDir, dm);
    if (d0) stv(d0, xform3(0, dm));
    if (d1) stv(d1, xform3(1, dm));
    if (d2) stv(d2, xform3(2, dm));
    if (*gp<std::uint8_t>(road + 0xE) == 0) {
        const std::int32_t n = *gp<std::uint16_t>(road + 0xC);
        const std::int32_t s1 = static_cast<std::int32_t>(ldw(segs + 4));
        if (s1 == n - 3) {
            if (d2) {
                if (d1) stv(d2, ldv(d1));
                else if (d0) stv(d2, ldv(d0));
            }
        } else if (s1 == n - 2 || s1 == n - 1) {
            if (d2 && d0) stv(d2, ldv(d0));
            if (d1 && d0) stv(d1, ldv(d0));
        }
    }
}

// 0x13E530 FillInNoGoData(const CB3AILane* lane, u16 seg, EAIAvoidanceRisk risk, float f, float g): a0 = this, a1 =
// lane, a2 = seg, a3 = risk, f12 = f, f13 = g. The channel range between the segment's two interpolated edge points
// (left: hi, right: lo) gets risk / f in field_40 / field_140 where f is lower, g in field_240 where g is lower.
void fill_in_no_go_data(const CallArgs& a, CallResult& r, HookEntry) {
    (void)r;
    const gaddr self = arg(a, 0), lane = arg(a, 1);
    const std::uint32_t seg = arg(a, 2) & 0xFFFFu;
    const std::uint32_t risk = arg(a, 3);
    const float p3 = farg(a, 0), p4 = farg(a, 1);
    std::uint8_t* me = gp<std::uint8_t>(self);
    const std::uint16_t* s = gp<std::uint16_t>(ldw(ldw(lane + 4)) + 4u * seg);
    float t = ldf(ldw(self + 0x454) + 0x18BC);
    t = t < 1.0f ? t : 1.0f;
    t = t > 0.0f ? t : 0.0f;
    V4 f10, f30;
    std::memcpy(&f10, me + 0x10, 16);
    std::memcpy(&f30, me + 0x30, 16);
    const gaddr vb = ldw(kVerts);
    b3asm::State& st = b3asm::state();
    float dot[2];
    for (int k = 0; k < 2; ++k) {
        const V4 A = *gp<V4>(vb + 16u * s[k]);       // s[0].field_k
        const V4 B = *gp<V4>(vb + 16u * s[2 + k]);   // s[1].field_k
        const float ax = A.x - A.x * t, ay = A.y - A.y * t, az = A.z - A.z * t;   // ACC = a - a*t
        const float qx = (ax + B.x * t) - f10.x, qy = (ay + B.y * t) - f10.y, qz = (az + B.z * t) - f10.z;
        const float wx = qx * f30.x, wy = qy * f30.y, wz = qz * f30.z;
        const float acc = wx + wy;
        dot[k] = acc + wz;
        if (k == 1) {
            st.vf[1] = q4(fbits(dot[1]), fbits(qy), fbits(qz), fbits(B.w));
            st.vf[2] = q4(fbits(wx), fbits(wy), fbits(wz), 0u);
            st.acc.w[0] = fbits(acc);
            st.acc.w[1] = fbits(ay);
            st.acc.w[2] = fbits(az);
        }
    }
    float f44c;
    std::memcpy(&f44c, me + 0x44C, 4);
    std::int32_t hi = static_cast<std::int32_t>(static_cast<std::uint32_t>(cvt_w(5.0f * (dot[0] - f44c))) + 128u);
    std::int32_t lo = static_cast<std::int32_t>(static_cast<std::uint32_t>(cvt_w(5.0f * (dot[1] - f44c))) + 128u);
    if (hi < 0 || lo >= 256) return;
    if (lo < 0) lo = 0;
    if (hi >= 256) hi = 255;
    if (lo > hi) return;
    std::uint8_t* f40 = me + 0x40;
    std::uint8_t* f140 = me + 0x140;
    std::uint8_t* f240 = me + 0x240;
    const std::uint8_t n140 = static_cast<std::uint8_t>(cvt_w((255.0f * p3) / 8.0f));
    const std::uint8_t nrisk = static_cast<std::uint8_t>(risk);
    float g = p4 > -500.0f ? p4 : -500.0f;
    g = g < 500.0f ? g : 500.0f;
    const std::int16_t n240 = static_cast<std::int16_t>(cvt_w((32767.0f * g) / 500.0f));
    // the per-entry tests p < k * (float)v are monotonic in v (k > 0, v exact as a float): the smallest v that passes,
    // found once, turns them into integer compares (the same float products, so the same outcome for every v)
    const std::int32_t min140 = first_above(0.03137255f, p3, 0, 255);
    const std::int32_t min240 = first_above(0.015259255f, p4, -32768, 32767);
    for (std::int32_t i = lo; i <= hi; ++i) {
        if (f140[i] >= min140) {
            f140[i] = n140;
            f40[i] = nrisk;
        }
        std::int16_t v;
        std::memcpy(&v, f240 + 2 * i, 2);
        if (v >= min240) std::memcpy(f240 + 2 * i, &n240, 2);
    }
}

}  // namespace

void register_ai(std::vector<Fn>& out) {
    out.push_back({kIsInSegment, "IsInSegment", &is_in_segment_hook, true});
    // abs 1e-3: both take differences of world positions (|x| ~ 1000..4000: an ulp is 6e-5..2.4e-4)
    out.push_back({0x00149180u, "CalculateSpline", &calculate_spline, true, 2e-4f, 1e-3f});
    out.push_back({0x0013E530u, "FillInNoGoData", &fill_in_no_go_data, true, 2e-4f, 1e-3f});
}

}  // namespace b3native::hot
#endif
