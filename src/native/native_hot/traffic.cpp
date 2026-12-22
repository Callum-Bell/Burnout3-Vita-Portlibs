// native_hot/traffic.cpp -- native mode, owner K: the traffic cars (see hot.h).
//   IntersectLineSegment  0x15F410 CB3TrafficAxle::IntersectLineSegment()
//   UpdatePosition        0x172E40 CB3TrafficVehicle::UpdatePosition()
//   func_001618C0         0x1618C0 func_001618C0: the traffic spline cubic
#if B3_NATIVE_MODE
#include "hot.h"

#include <array>
#include <cfloat>
#include <cstdlib>

namespace b3native::hot {
namespace {

constexpr gaddr kLineTri = 0x00274C90u;
constexpr gaddr kLineTriImage = 0x004787D0u;    // the image IntersectLineTriangle's entry 123 is in
constexpr std::uint32_t kEntryLineTri = 123u;   // vcallms 0x3D8
constexpr gaddr kSplineImage = 0x004839E0u;     // vu_game_004839E0
constexpr gaddr kAdjustAxleHeight = 0x0015F650u;
constexpr gaddr kMoveToSegmentCentre = 0x0015F270u;

// a host pointer to n guest bytes (one range check for the whole object)
template <std::uint32_t N> [[gnu::always_inline]] inline std::uint8_t* bytes(gaddr a) {
    return reinterpret_cast<std::uint8_t*>(gp<std::array<std::uint8_t, N>>(a));
}
[[gnu::always_inline]] inline V4 ld4(const std::uint8_t* p) { V4 v; std::memcpy(&v, p, 16); return v; }
[[gnu::always_inline]] inline void st4(std::uint8_t* p, const V4& v) { std::memcpy(p, &v, 16); }
[[gnu::always_inline]] inline float ldf_(const std::uint8_t* p) { float f; std::memcpy(&f, p, 4); return f; }
[[gnu::always_inline]] inline void stf_(std::uint8_t* p, float f) { std::memcpy(p, &f, 4); }
[[gnu::always_inline]] inline std::uint32_t bits(float f) { return std::bit_cast<std::uint32_t>(f); }

// the VU's x*x'+y*y'+z*z' (vmul; vadday ACC; vmaddz): (x + y) + z
[[gnu::always_inline]] inline float dot3(const V4& a, const V4& b) { return (a.x * b.x + a.y * b.y) + a.z * b.z; }
// vopmula / vopmsub: a x b, w = b's (the result is in b's register)
[[gnu::always_inline]] inline V4 cross(const V4& a, const V4& b) {
    return V4{a.y * b.z - b.y * a.z, a.z * b.x - b.z * a.x, a.x * b.y - b.x * a.y, b.w};
}
// x * FLT_MAX as the PS2 computes it (a denormal is 0): the zero-length normalise (Q = rsqrt(1, 0) = FLT_MAX)
inline float mul_fmax(float x) { return std::fabs(x) < FLT_MIN ? std::copysign(0.0f, x) : x * FLT_MAX; }
// CGtV3d::NormaliseGetLength() == 0.0f: Q = rsqrt(1, l), xyz *= Q; the sqrt.s length is 0 for l zero / denormal
inline bool normalise_is_zero(V4& v) {
    const float sq = dot3(v, v);
    if (!(sq >= FLT_MIN)) [[unlikely]] {
        v.x = mul_fmax(v.x);
        v.y = mul_fmax(v.y);
        v.z = mul_fmax(v.z);
        return true;
    }
    const float q = 1.0f / std::sqrt(sq);
    v.x *= q;
    v.y *= q;
    v.z *= q;
    return false;
}
// func_00172E40_inl1: IsEffectivelyZero (l < 2^-32) -> z = 1, else NormaliseGetLength (its zero test cannot fire then)
inline void normalise_or_z(V4& v) {
    const float sq = dot3(v, v);
    if (sq < 2.3283064e-10f) {
        v.z = 1.0f;
        return;
    }
    const float q = 1.0f / std::sqrt(sq);
    v.x *= q;
    v.y *= q;
    v.z *= q;
}
// cvt.w.s (truncation, saturating)
inline std::int32_t cvt_w_s(float f) {
    if (!(std::fabs(f) < 2147483648.0f)) return f < 0.0f ? INT32_MIN : INT32_MAX;
    return static_cast<std::int32_t>(f);
}
// a float division the PS2 way for a zero divisor (div.s: the signed max)
inline float ee_divf(float a, float b) {
    if (b == 0.0f || std::fabs(b) < FLT_MIN) [[unlikely]]
        return std::copysign(FLT_MAX, std::bit_cast<float>(((bits(a) ^ bits(b)) & 0x80000000u) | 0x3F800000u));
    return a / b;
}

// round toward zero (the VU's add / mul) of a double holding the exact result: the line ends (below)
[[gnu::always_inline]] inline float rz(double d) {
    float f = static_cast<float>(d);
    if (std::fabs(static_cast<double>(f)) > std::fabs(d)) f = std::bit_cast<float>(bits(f) - 1u);
    return f;
}
#if defined(B3NM_FLOATS) && B3NM_FLOATS
// B3NM_FLOATS: the game thread already rounds toward zero (b3host/fenv.h): plain operations
[[gnu::always_inline]] inline float rz_mul(float a, float b) { return a * b; }
[[gnu::always_inline]] inline float rz_add(float a, float b) { return a + b; }
#else
[[gnu::always_inline]] inline float rz_mul(float a, float b) { return rz(static_cast<double>(a) * b); }   // exact product
[[gnu::always_inline]] inline float rz_add(float a, float b) { return rz(static_cast<double>(a) + b); }
#endif

// one entry-123 launch (wheels.cpp's line_tri): the line (vf2 start, vf4 end) against the triangle (vf5..vf7); true: a
// hit, out = vf24
[[gnu::always_inline]] inline bool line_tri(b3asm::State& s, const u_long128& l0, const u_long128& l1, gaddr a, gaddr b,
                                            gaddr c, u_long128& out) {
    s.vf[2] = l0;
    s.vf[4] = l1;
    std::memcpy(&s.vf[5], gp<u_long128>(a), 16);
    std::memcpy(&s.vf[6], gp<u_long128>(b), 16);
    std::memcpy(&s.vf[7], gp<u_long128>(c), 16);
    b3asm::vcallms(s, kEntryLineTri);
    const std::uint32_t hit = b3asm::cfc2_vi(s, 1);
    out = s.vf[24];
    return hit != 0;
}

// 0x15F410 CB3TrafficAxle::IntersectLineSegment(): a0 = this {CGtSphere 0x0 (position, radius in w); CGtV3d up 0x10;
// u16 vertex index[4] 0x20; CGtV3d* vertices 0x28}. The line pos + up * 10 -> pos - up * 10 against (v0, v1, v2), then
// (v2, v1, v3)
void intersect_line_segment(const CallArgs& a, CallResult& r, HookEntry next) {
    if (vu0_current_code() != kLineTriImage) { next(a, r); return; }   // 0x274C90 would upload: the generated path
    std::uint8_t* me = bytes<0x2C>(arg(a, 0));
    V4 pos = ld4(me);
    const V4 up = ld4(me + 0x10);
    std::uint16_t ix[4];
    std::memcpy(ix, me + 0x20, 8);
    std::uint32_t verts;
    std::memcpy(&verts, me + 0x28, 4);
    const gaddr p0 = verts + 16u * ix[0], p1 = verts + 16u * ix[1], p2 = verts + 16u * ix[2], p3 = verts + 16u * ix[3];
    // the line's ends rounded toward zero as the VU does (they go into the VU program: nearest-rounded ends moved its
    // cancelling temporaries vf3 / vf13 / vf21 by up to 1e-2)
    const float u10x = rz_mul(up.x, 10.0f), u10y = rz_mul(up.y, 10.0f), u10z = rz_mul(up.z, 10.0f);
    const V4 l0{rz_add(pos.x, u10x), rz_add(pos.y, u10y), rz_add(pos.z, u10z), pos.w};
    const V4 l1{rz_add(pos.x, -u10x), rz_add(pos.y, -u10y), rz_add(pos.z, -u10z), pos.w};
    const u_long128 q0 = to_q(l0), q1 = to_q(l1);
    b3asm::State& s = b3asm::state();
    u_long128 out;
    bool hit = line_tri(s, q0, q1, p0, p1, p2, out);
    if (!hit) {
        hit = line_tri(s, q0, q1, p2, p1, p3, out);
        charge(2u * B3HOT_COST(kLineTri));
    } else {
        charge(B3HOT_COST(kLineTri));
    }
    if (hit) {
        const float t = std::bit_cast<float>(out.w[0]);
        const float sc = 10.0f + 2.0f * (-10.0f * t);
        const V4 v0 = ldv(p0), v1 = ldv(p1), v2 = ldv(p2), v3 = ldv(p3);
        const V4 ea{(v2.x - v0.x) + (v3.x - v1.x), (v2.y - v0.y) + (v3.y - v1.y), (v2.z - v0.z) + (v3.z - v1.z), 0.0f};
        const V4 eb{(v0.x - v1.x) + (v2.x - v3.x), (v0.y - v1.y) + (v2.y - v3.y), (v0.z - v1.z) + (v2.z - v3.z), v0.w};
        V4 n = cross(ea, eb);   // w = v0.w
        const float sx = n.x * n.x, sy = n.y * n.y, sz = n.z * n.z;
        const float sq = (sx + sy) + sz;
        const bool zero = !(sq >= FLT_MIN);
        const float len = zero ? 0.0f : std::sqrt(sq);
        const float q = zero ? FLT_MAX : 1.0f / std::sqrt(sq);
        s.vf[1] = to_q(V4{len, 0.0f, sz, n.w});   // y: mfc1's sign extension of the (non-negative) sqrt.s length
        s.q = bits(q);
        if (zero) {
            n.x = 0.0f;
            n.y = 1.0f;
            n.z = 0.0f;
        } else {
            n.x *= q;
            n.y *= q;
            n.z *= q;
        }
        const float y = pos.y + up.y * (pos.w + sc);
        pos.x = 0.0f + pos.x;   // SetPosition: vadd.xyz m, vf0, p
        pos.y = 0.0f + y;
        pos.z = 0.0f + pos.z;
        st4(me, pos);
        st4(me + 0x10, n);
    }
    ret_int(r, hit ? 1 : 0);
}

// MoveToSegmentCentre(CGtV3d p) on an axle: the by-value vector as the address of a copy on the guest stack
void move_to_segment_centre(gaddr axle, const V4& p) {
    b3host::GuestStackFrame f(16);
    stv(f.addr(), p);
    call_regs(kMoveToSegmentCentre, {axle, f.addr()});
}
bool adjust_axle_height(gaddr axle) { return call_regs(kAdjustAxleHeight, {axle, 0u, 0xFFFFFFFFu}).v0.w[0] != 0; }

// 0x172E40 CB3TrafficVehicle::UpdatePosition(): a0 = this. Layout (the unit's): front axle 0x0 (position 0x0, ground
// normal 0x10), rear axle 0x30 (0x30, 0x40), interpolator point 0x60, matrix 0x70 (right, up 0x80, at 0x90,
// pos 0xA0), 0xB0 -> {s8 0xD}, pitch 0xB4 / 0xB8, roll 0xBC / 0xC0, speed 0xC4, 0x114 -> type data {0x18, 0x28, u8
// lane 0x49}
void update_position(const CallArgs& a, CallResult& r, HookEntry next) {
    (void)r;
    (void)next;
    const gaddr self = arg(a, 0);
    std::uint8_t* me = bytes<0x178>(self);
    std::uint32_t dptr;
    std::memcpy(&dptr, me + 0x114, 4);
    const std::uint8_t* d = bytes<0x4A>(dptr);
    const std::uint8_t* rec = bytes<0x50>(0x00522660u + 0x34210u + 0x50u * d[0x49]);
    const V4 rRight = ld4(rec), rUp = ld4(rec + 0x10), rAt = ld4(rec + 0x20), rPt = ld4(rec + 0x40);
    const float d1038 = ldf(0x004E1038u);

    const V4 old = ld4(me);
    const V4 mUp0 = ld4(me + 0x80), mAt0 = ld4(me + 0x90), mPos0 = ld4(me + 0xA0);
    const float f120 = ldf_(me + 0x120), fC4 = ldf_(me + 0xC4);
    V4 p60 = rPt;
    p60.x = p60.x + mUp0.x * f120;
    p60.y = p60.y + mUp0.y * f120;
    p60.z = p60.z + mUp0.z * f120;
    st4(me + 0x60, p60);
    V4 diff{p60.x - old.x, p60.y - old.y, p60.z - old.z, 0.0f};
    const float distFrom = std::sqrt(dot3(diff, diff));
    const float across = dot3(diff, rRight) * ldf_(d + 0x28);
    const float dp = dot3(diff, rAt);
    float speedMod;
    if (dp < 0.0f) {
        const float m = -dp;
        diff = V4{rAt.x * m, rAt.y * m, rAt.z * m, 0.0f};
        speedMod = d1038 * (dp - 1.0f) + 2.0f * dp;
    } else {
        speedMod = d1038 * (dp - 1.0f);
    }
    const float ts = ldf(0x0052267Cu);
    float move = (fC4 + speedMod) * ts;
    if (!(move <= distFrom)) move = distFrom;
    if (move < 0.0f) move = 0.0f;
    const float k = across <= 0.0f ? ee_divf(1.0f, 2.0f * ldf_(me + 0x124)) : 2.0f;
    const float mv = move * fC4, lim = 225.0f * ts;
    const float scale = mv < lim ? k * (10.0f * lim) : k * (10.0f * mv);
    V4 amort{diff.x + rAt.x * scale, diff.y + rAt.y * scale, diff.z + rAt.z * scale, 0.0f};
    normalise_or_z(amort);

    // steering
    const V4 cr = cross(amort, mAt0);
    const float clen = std::sqrt(dot3(cr, cr));
    float sinT = cr.y > 0.0f ? clen : -clen;
    const float s = ldf_(me + 0x130);
    const float sdiff = sinT - s;
    const float d1170 = ldf(0x004E1170u), d0B18 = ldf(0x004E0B18u);
    if (s > 0.0f) {
        if (!(sdiff <= d1170)) sinT = d1170 + s;
        if (sdiff < ldf(0x004E125Cu)) sinT = s - d0B18;
    } else {
        if (!(sdiff <= d0B18)) sinT = d0B18 + s;
        if (sdiff < ldf(0x004E1260u)) sinT = s - d1170;
    }
    stf_(me + 0x130, sinT);
    const float cosT = std::sqrt(std::fabs(1.0f - sinT * sinT));
    amort.x = mAt0.x * cosT - mAt0.z * sinT;
    amort.z = mAt0.x * sinT + mAt0.z * cosT;
    V4 f0 = old;
    f0.x = 0.0f + (old.x + amort.x * move);   // CGtV3dPlus::SetGtV3d: vadd.xyz m, vf0, v (w kept)
    f0.y = 0.0f + (old.y + amort.y * move);
    f0.z = 0.0f + (old.z + amort.z * move);
    st4(me, f0);
    {
        const float f14C = ldf_(me + 0x14C);
        V4 f30 = ld4(me + 0x30);
        f30.x = 0.0f + (mPos0.x + mAt0.x * f14C);
        f30.y = 0.0f + (mPos0.y + mAt0.y * f14C);
        f30.z = 0.0f + (mPos0.z + mAt0.z * f14C);
        st4(me + 0x30, f30);
    }
    if (static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(me[0x173])) - 8) < 2u) {
        move_to_segment_centre(self, p60);
        me = bytes<0x178>(self);
        move_to_segment_centre(self + 0x30, ld4(me));
        me = bytes<0x178>(self);
    }

    // the matrix from the axles
    const float f150 = ldf_(me + 0x150);
    auto axis_at = [&](V4& at) {
        const V4 a0 = ld4(me), a1 = ld4(me + 0x30);
        at = V4{a0.x - a1.x, a0.y - a1.y, a0.z - a1.z, a0.w};
        normalise_or_z(at);
        st4(me + 0x90, at);
        st4(me + 0xA0, V4{a0.x - at.x * f150, a0.y - at.y * f150, a0.z - at.z * f150, a0.w});
    };
    V4 at;
    axis_at(at);
    if (!adjust_axle_height(self)) {
        me = bytes<0x178>(self);
        st4(me + 0x10, rUp);
    }
    if (!adjust_axle_height(self + 0x30)) {
        me = bytes<0x178>(self);
        std::memcpy(me + 0x40, me + 0x10, 16);
    }
    me = bytes<0x178>(self);
    {   // the second at / pos (the axle heights moved), the direction change against the old right
        const V4 a0 = ld4(me), a1 = ld4(me + 0x30);
        at = V4{a0.x - a1.x, a0.y - a1.y, a0.z - a1.z, a0.w};
        normalise_or_z(at);
        st4(me + 0x90, at);
    }
    const float dirChange = dot3(at, ld4(me + 0x70));
    {
        const V4 a0 = ld4(me);
        st4(me + 0xA0, V4{a0.x - at.x * f150, a0.y - at.y * f150, a0.z - at.z * f150, a0.w});
    }
    const V4 g0 = ld4(me + 0x10), g1 = ld4(me + 0x40);
    V4 upv{g0.x + g1.x, g0.y + g1.y, g0.z + g1.z, g1.w};
    if (normalise_is_zero(upv)) upv.y = 1.0f;
    st4(me + 0x80, upv);
    V4 right = cross(upv, at);
    if (normalise_is_zero(right)) right.x = 1.0f;
    st4(me + 0x70, right);
    upv = cross(at, right);
    if (normalise_is_zero(upv)) upv.y = 1.0f;
    st4(me + 0x80, upv);

    // wheel spin
    std::uint32_t b0;
    std::memcpy(&b0, me + 0xB0, 4);
    if (static_cast<std::int8_t>(bytes<0xE>(b0)[0xD]) > 0) {
        const float d1264 = ldf(0x004E1264u);
        float w = ldf_(me + 0x128) + ee_divf(move, f120);
        if (!(w <= d1264)) w = w - d1264;
        else if (w < ldf(0x004E1268u)) w = w + d1264;
        stf_(me + 0x128, w);
    }
    if (me[0x174] & 4) return;

    // body roll and pitch springs
    const float lim15C = ldf_(me + 0x15C);
    auto clampf = [&](float v) {
        const float lo = -lim15C;
        v = v > lo ? v : lo;   // GtMath::Max (max.s)
        return v < lim15C ? v : lim15C;   // GtMath::Min (min.s)
    };
    float bc = ldf_(me + 0xBC) * ldf(0x004E0978u);
    bc = bc + ldf_(me + 0x158) * (ldf(0x004E126Cu) * ldf_(d + 0x18));
    bc = clampf(bc);
    stf_(me + 0xBC, bc);
    stf_(me + 0xC0, std::sqrt(std::fabs(1.0f - bc * bc)));
    const float turn = d1038 * dirChange;
    float b4 = ldf_(me + 0xB4) * ldf(0x004E1270u);
    b4 = b4 + fC4 * (fC4 * (ldf_(me + 0x154) * turn));
    b4 = clampf(b4);
    stf_(me + 0xB4, b4);
    stf_(me + 0xB8, std::sqrt(std::fabs(1.0f - b4 * b4)));
}

// 0x1618C0 func_001618C0(self, out, float t): a0 = self {float 0x34; u8 spline 0x41}, a1 = out (4 quads), f12 = t. The
// spline record 0x00522660 + 0x22C + spline * 0x4C -> {u16 pair* ents 0x0; quad* points 0xC; int n 0x10}; segment i =
// (int)t (clamped to n - 2, t to n - 1), f = t - i
void spline_cubic(const CallArgs& a, CallResult& r, HookEntry next) {
    const gaddr self = arg(a, 0);
    const std::uint8_t* me = bytes<0x42>(self);
    const std::uint8_t idx = me[0x41];
    if (idx == 0xFFu || vu0_current_code() != kSplineImage) { next(a, r); return; }   // null record / the upload path
    const std::uint8_t* rec = bytes<4>(0x00522660u + 0x22Cu + 0x4Cu * idx);
    std::uint32_t sp;
    std::memcpy(&sp, rec, 4);
    const std::uint8_t* spl = bytes<0x14>(sp);
    std::uint32_t ents, pts;
    std::int32_t n;
    std::memcpy(&ents, spl, 4);
    std::memcpy(&pts, spl + 0xC, 4);
    std::memcpy(&n, spl + 0x10, 4);
    float t = farg(a, 0);
    std::int32_t i = cvt_w_s(t);
    if (!(i < n - 1)) {
        t = static_cast<float>(n - 1);
        i = n - 2;
    }
    const float f = t - static_cast<float>(i);
    const float f2 = f * f, f3 = f * f2;
    b3asm::State& s = b3asm::state();
    s.vf[1] = to_q(V4{ldf_(me + 0x34), 0.0f, 0.0f, 0.0f});
    for (std::int32_t j = 0; j < 4; ++j) {
        std::int32_t e = i + j - 1;
        e = e > 0 ? e : 0;
        e = e < n - 1 ? e : n - 1;
        std::uint16_t pr[2];
        std::memcpy(pr, gp<std::uint32_t>(ents + 4u * static_cast<std::uint32_t>(e)), 4);
        std::memcpy(&s.vf[2 + 2 * j], gp<u_long128>(pts + 16u * pr[0]), 16);
        std::memcpy(&s.vf[3 + 2 * j], gp<u_long128>(pts + 16u * pr[1]), 16);
    }
    std::memcpy(&s.vf[11], bytes<0x40>(0x00521640u), 0x40);
    std::memcpy(&s.vf[15], bytes<0x40>(0x00521680u), 0x40);
    s.vf[19] = to_q(V4{f3, f2, f, 1.0f});
    b3asm::vcallms(s, 0u);
    std::uint8_t* o = bytes<0x40>(arg(a, 1));
    std::memcpy(o + 0x20, &s.vf[4], 16);
    std::memcpy(o + 0x10, &s.vf[3], 16);
    std::memcpy(o + 0x30, &s.vf[5], 16);
    std::memcpy(o + 0x00, &s.vf[2], 16);
}

}  // namespace

// B3NATIVE_TRAFFIC_POS=1 turns UpdatePosition on (hot.cpp); default 0
int traffic_pos_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_TRAFFIC_POS");
        return e && *e && std::atoi(e) == 1 ? 1 : 0;
    }();
    return m;
}

void register_traffic(std::vector<Fn>& out) {
    out.push_back({0x0015F410u, "IntersectLineSegment", &intersect_line_segment, true});
    out.push_back({0x00172E40u, "UpdatePosition", &update_position, false});   // not in "all": x0.8 under B3NM_FLOATS (PC)
    out.push_back({0x001618C0u, "func_001618C0", &spline_cubic, false});   // not in "all": x1.05 (the VU0 launch dominates)
}

}  // namespace b3native::hot
#endif
