// native_hot/suspension.cpp -- native mode, owner K: the suspension and the rigid-body integration (see hot.h).
//   UpdateSuspension  0x1CC900 CB3VehiclePhysics::UpdateSuspension(float dt)
//   Update            0x1AC470 CB3CollidingBody::Update(float dt)
#if B3_NATIVE_MODE
#include "hot.h"

namespace b3native::hot {
namespace {

constexpr float kFmax = 3.40282347e38f;
constexpr std::uint32_t kFabsfCost = 10;   // fabsf 0x11DF70: libm row, self-costing (ps2_basic.h B3LIBM_B(1, 10))

[[gnu::always_inline]] inline std::uint32_t fbits(float f) { return std::bit_cast<std::uint32_t>(f); }
// div.s / the VU's division: a zero (or denormal) divisor gives the signed max float
[[gnu::always_inline]] inline float fdiv(float a, float b) {
    if ((fbits(b) & 0x7F800000u) == 0) [[unlikely]]
        return std::bit_cast<float>(((fbits(a) ^ fbits(b)) & 0x80000000u) | 0x7F7FFFFFu);
    return a / b;
}
// 1 / sqrt|x| (vrsqrt / rsqrt.s with 1.0): a zero radicand gives the max float (sign of x)
[[gnu::always_inline]] inline float rsq(float x) {
    if ((fbits(x) & 0x7F800000u) == 0) [[unlikely]] return std::bit_cast<float>((fbits(x) & 0x80000000u) | 0x7F7FFFFFu);
    return 1.0f / std::sqrt(std::fabs(x));
}
[[gnu::always_inline]] inline float fsqrt(float x) { return std::sqrt(std::fabs(x)); }

struct V3 {
    float x, y, z;
};
[[gnu::always_inline]] inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
[[gnu::always_inline]] inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
[[gnu::always_inline]] inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
[[gnu::always_inline]] inline V3 cross(V3 a, V3 b) {
    return {a.y * b.z - b.y * a.z, a.z * b.x - b.z * a.x, a.x * b.y - b.x * a.y};
}
[[gnu::always_inline]] inline float dot(V3 a, V3 b) { return (a.x * b.x + a.y * b.y) + a.z * b.z; }
// r * v.x + u * v.y + a * v.z (vmulax / vmadday / vmaddz)
[[gnu::always_inline]] inline V3 rows(V3 r, V3 u, V3 a, V3 v) {
    return {(r.x * v.x + u.x * v.y) + a.x * v.z, (r.y * v.x + u.y * v.y) + a.y * v.z, (r.z * v.x + u.z * v.y) + a.z * v.z};
}

// guest object bytes (host pointers)
template <std::uint32_t N> [[gnu::always_inline]] inline std::uint8_t* gb(gaddr a) {
    void* p = b3host::host_pointer(a, N);
    if (!p) [[unlikely]] b3host::fatal("native_hot: guest access outside RAM / scratchpad");
    return static_cast<std::uint8_t*>(p);
}
[[gnu::always_inline]] inline float F(const std::uint8_t* p, std::uint32_t o) { float f; std::memcpy(&f, p + o, 4); return f; }
[[gnu::always_inline]] inline void SF(std::uint8_t* p, std::uint32_t o, float f) { std::memcpy(p + o, &f, 4); }
[[gnu::always_inline]] inline std::uint32_t W32(const std::uint8_t* p, std::uint32_t o) { std::uint32_t v; std::memcpy(&v, p + o, 4); return v; }
[[gnu::always_inline]] inline void SW(std::uint8_t* p, std::uint32_t o, std::uint32_t v) { std::memcpy(p + o, &v, 4); }
[[gnu::always_inline]] inline V3 L3(const std::uint8_t* p, std::uint32_t o) { V3 v; std::memcpy(&v, p + o, 12); return v; }
[[gnu::always_inline]] inline void S3(std::uint8_t* p, std::uint32_t o, V3 v) { std::memcpy(p + o, &v, 12); }   // w kept
[[gnu::always_inline]] inline void S4(std::uint8_t* p, std::uint32_t o, V3 v, std::uint32_t w) {
    S3(p, o, v);
    SW(p, o + 12, w);
}

// ---------------------------------------------------------------------------------------------------------------
// 0x1CC900 CB3VehiclePhysics::UpdateSuspension(float dt): a0 = this, f12 = dt
// ---------------------------------------------------------------------------------------------------------------
constexpr gaddr kImpact = 0x003DB450u;
constexpr std::uint32_t kWheels = 0x820, kWheelStride = 0xC0;

// the generated function's odd Taylor sine (func_001CC900_inl2)
[[gnu::always_inline]] inline float sine13(float x) {
    const float x2 = x * x;
    return x + x2 * x *
                   (-0.1666666716f +
                    x2 * (0.008333333768f + x2 * (-0.0001984127011f + x2 * (2.75573143e-06f + x2 * (-2.505075969e-08f + 1.589691018e-10f * x2)))));
}

// the rigid body state UpdateSuspension reads (re-read after a kept Impact call: the callee may change it)
struct Body {
    V3 mr, mu, mp;           // field_204: mRight, mUp, mPos (the at row is not read)
    V3 r40, u40, a40;        // field_40: the inverse inertia rows
    V3 b0, d0;               // linear / angular velocity
    float b0w, mass;
    V3 f0, f100, f110, f120, f130;
    std::uint8_t f210;
    std::int8_t f215;
};
inline void load_body(const std::uint8_t* me, const std::uint8_t* M, Body& b) {
    b.mr = L3(M, 0x00);
    b.mu = L3(M, 0x10);
    b.mp = L3(M, 0x30);
    b.r40 = L3(me, 0x40);
    b.u40 = L3(me, 0x50);
    b.a40 = L3(me, 0x60);
    b.b0 = L3(me, 0xB0);
    b.b0w = F(me, 0xBC);
    b.d0 = L3(me, 0xD0);
    b.mass = F(me, 0x1F0);
    b.f0 = L3(me, 0xF0);
    b.f100 = L3(me, 0x100);
    b.f110 = L3(me, 0x110);
    b.f120 = L3(me, 0x120);
    b.f130 = L3(me, 0x130);
    b.f210 = me[0x210];
    b.f215 = static_cast<std::int8_t>(me[0x215]);
}
inline void store_forces(std::uint8_t* me, const Body& b) {   // the accumulators' xyz (w lanes kept)
    S3(me, 0xF0, b.f0);
    S3(me, 0x100, b.f100);
    S3(me, 0x110, b.f110);
    S3(me, 0x120, b.f120);
    S3(me, 0x130, b.f130);
}

void update_suspension(const CallArgs& a, CallResult& r, HookEntry next) {
    const gaddr self = arg(a, 0);
    const float dt = farg(a, 0);
    std::uint8_t* me = gb<0x13F8>(self);
    const int nw = static_cast<std::int8_t>(me[0x1169]);
    // the impulse loop runs over all four wheels: a wheel past the count with a stale impulse flag would apply the
    // generated function's uninitialised laImpulse (and more than four wheels does not fit field_820[4])
    if (nw > 4) [[unlikely]] { next(a, r); return; }
    for (int i = nw < 0 ? 0 : nw; i < 4; ++i)
        if (me[kWheels + kWheelStride * i + 0xB4]) [[unlikely]] { next(a, r); return; }

    gaddr cc4 = ldw(self + 0xCC4);
    std::uint8_t* C4 = gb<0x101C>(cc4);
    const std::uint8_t* M = gb<0x40>(ldw(self + 0x204));
    const std::uint8_t* d665ece = gb<1>(0x00665ECEu);
    Body b;
    load_body(me, M, b);
    std::uint32_t nfabs = 0;
    int n_imp = 0, n_con = 0;
    V3 cons{0.0f, 0.0f, 0.0f};
    V3 imp[4];

    // func_001CC900_inl4: the wheel's attach point (its matrix's position, y = field_60) into world space -> field_0
    auto attach_point = [&](int i, std::uint8_t* W) {
        const std::uint8_t* wm = gb<0x40>(ldw(self + 0xCC8 + 4u * std::uint32_t(i)));
        V3 p = L3(wm, 0x30);
        p.y = F(W, 0x60);
        const V3 t = rows(b.mr, b.mu, L3(M, 0x20), p);
        S4(W, 0x00, {t.x + b.mp.x, t.y + b.mp.y, t.z + b.mp.z}, W32(M, 0x3C));
    };

    for (int i = 0; i < nw; ++i) {
        std::uint8_t* W = me + kWheels + kWheelStride * std::uint32_t(i);
        W[0xB2] = 0;
        W[0xB4] = 0;
        if (static_cast<std::int8_t>(C4[0x4AC + i]) == 3) continue;
        const float attach = F(W, 0x74);
        float k, damp, len;
        if (i < 2) {
            k = F(me, 0xCA8);
            damp = F(me, 0xCA4);
            len = F(me, 0xCAC);
        } else {
            len = F(me, 0xCBC);
            k = F(me, 0xCB8);
            damp = F(me, 0xCB4);
        }
        if (W[0xB3] != 0) {
            W[0xB2] = 0;
            bool bump = false;
            if (F(W, 0x64) - F(W, 0x60) > 0.12f) W[0xB2] = 1;
            float pen = attach - F(W, 0x64);
            const float q = 0.25f * len;
            if (pen < q) {
                SF(W, 0x64, attach - q);
                const float kerbed = q - pen;
                pen = q;
                if (b.b0w > 1.0f || b.f210 == 0) bump = true;
                if (kerbed > 0.001f) {
                    cons = cons + L3(W, 0x20) * kerbed;
                    ++n_con;
                }
            } else if (b.f210 != 0 && pen > 0.75f * len) {
                pen = 0.75f * len;
            }
            const float w64 = F(W, 0x64), w60 = F(W, 0x60);
            const float dv = *d665ece != 0 ? fdiv(w64 - w60, 1.2f * dt) : fdiv(w64 - w60, dt);
            SF(W, 0x60, w64);
            const float force = damp * dv + -k * (pen - len);
            attach_point(i, W);
            const V3 w0 = L3(W, 0x00);
            const V3 w20 = L3(W, 0x20);
            V3 t = w20 * force;
            if (b.f210 != 0) {
                const float rr = fdiv(pen, 0.75f * len);
                if (rr > 0.5f) t = t * (2.0f * (1.0f - rr));
            }
            b.f0 = b.f0 + t;
            b.f100 = b.f100 + cross(w0 - b.mp, t);
            W[0xB4] = 0;
            if (bump) {
                const V3 rw = w0 - b.mp;
                const V3 pv = cross(b.d0, rw) + b.b0;
                const V3 n = b.mu;
                const float num = dot(n, pv) * -1.0f;
                const float den = dot(cross(rows(b.r40, b.u40, b.a40, cross(rw, n)), rw), n) + fdiv(1.0f, b.mass);
                const float li = fdiv(num, den);
                ++nfabs;
                imp[i] = n * std::fabs(li);
                if (li > 0.0f) {
                    W[0xB4] = 1;
                    ++n_imp;
                    if (b.f210 != 0 && b.f215 == 1 && i < 2 && li > 2000.0f) [[unlikely]] {
                        // kept: CB3VehicleDeform::Impact(deform, this, CC0, CC4, field_13F4->field_1960, 1, 2, 2,
                        // field_0, field_20, 0, 0.5 * imp) -- the two vectors by reference to the wheel's own fields
                        store_forces(me, b);
                        const gaddr wg = self + kWheels + kWheelStride * std::uint32_t(i);
                        const std::uint64_t v1960 = [&] {
                            std::uint64_t v;
                            std::memcpy(&v, gb<8>(ldw(self + 0x13F4) + 0x1960), 8);
                            return v;
                        }();
                        b3host::call_guest<void>(kImpact, std::uint32_t(cc4 + 0x300), std::uint32_t(self),
                                                 std::uint32_t(ldw(self + 0xCC0)), std::uint32_t(cc4), v1960, 1, 2, 2,
                                                 std::uint32_t(wg), std::uint32_t(wg + 0x20), 0, 0.5f * li);
                        cc4 = ldw(self + 0xCC4);
                        C4 = gb<0x101C>(cc4);
                        M = gb<0x40>(ldw(self + 0x204));
                        load_body(me, M, b);
                    }
                }
            }
            const bool bb = static_cast<unsigned>(b.f215 - 1) < 3u;
            if (b.f210 == 0) continue;
            if (me[0x116B] != 0) continue;
            SW(W, 0x78, 5u);
            if (!(b.b0w > 0.1f)) continue;
            const V3 w10 = L3(W, 0x10);
            V3 dir = cross(b.d0, w10 - b.mp) + b.b0;
            dir = dir * rsq(dot(dir, dir));
            ++nfabs;
            const float aa = std::fabs(dot(dir, b.mr));
            V3 fr = dir * ((static_cast<float>(nw) * ((1.0f + aa) * (-3.0f * b.mass))) / 4.0f);
            if (!bb && C4[0x101B] == 0) fr = fr * 0.5f;
            b.f0 = b.f0 + fr;
            b.f100 = b.f100 + cross(w10 - b.mp, fr);
        } else {
            const float push = 0.75f * len;
            const float ext = attach - push;
            const float kk = std::min(std::max(1.0f - fdiv(len, attach - ext), 0.0f), 1.0f);
            const float w60 = ext - k * kk * dt * dt * dt;
            SF(W, 0x60, attach - w60 < 0.25f * len ? attach - 0.25f * len : ext);
            attach_point(i, W);
        }
    }
    if (n_con > 0) b.f130 = b.f130 + cons * fdiv(1.0f, static_cast<float>(n_con));
    if (n_imp > 0) {
        b.f110 = b.f110 - b.mu * dot(b.f110, b.mu);
        const float recip = fdiv(1.0f, static_cast<float>(n_imp));
        for (int i = 0; i < 4; ++i) {
            const std::uint8_t* W = me + kWheels + kWheelStride * std::uint32_t(i);
            if (W[0xB4] == 0) continue;
            const V3 im = imp[i] * recip;
            b.f110 = b.f110 + im;
            b.f120 = b.f120 + cross(L3(W, 0x00) - b.mp, im);
        }
    }
    store_forces(me, b);

    // the wheel matrices: steer, spin, the loose wheel's 20-degree turn about z, the scale
    const float ss = sine13(0.017453292f * -F(me, 0x1164));
    const float cs_ = fsqrt(std::max(0.0f, 1.0f - ss * ss));
    // CreateRotationMatrix3x4((0, 0, 1), 20 degrees): rows (c, s, 0), (-s, c, 0), (0, 0, 1)
    constexpr float kS20 = 0.342020143f, kC20 = 0.939692621f;
    for (int i = 0; i < nw; ++i) {
        std::uint8_t* W = me + kWheels + kWheelStride * std::uint32_t(i);
        const std::int8_t state = static_cast<std::int8_t>(C4[0x4AC + i]);
        if (state == 3) continue;
        const bool b2 = static_cast<unsigned>(b.f215 - 1) < 3u;
        float w5c = F(W, 0x5C);
        if (b.f210 != 0 || !b2) {
            w5c *= 0.99f;
            if (W[0xB3] != 0) w5c *= 0.8f;
            SF(W, 0x5C, w5c);
        }
        float w58 = F(W, 0x58) + w5c * dt;
        if (w58 > 628.31854f) w58 = w58 - 628.31854f;
        else if (w58 < -628.31854f) w58 += 628.31854f;
        SF(W, 0x58, w58);
        float ang = w58 - 6.2831855f * static_cast<float>(static_cast<std::int32_t>(0.15915494f * w58));
        if (ang > 3.1415927f) ang -= 6.2831855f;
        const float sn = sine13(ang);
        float cs = fsqrt(std::max(0.0f, 1.0f - sn * sn));
        ++nfabs;
        if (std::fabs(ang) > 1.5707964f) cs *= -1.0f;
        float s, c;
        if (i < 2) {
            s = ss;
            c = cs_;
        } else {
            s = 0.0f;
            c = 1.0f;
        }
        std::uint8_t* m = gb<0x40>(ldw(self + 0xCC8 + 4u * std::uint32_t(i)));
        const float w6c = F(W, 0x6C);
        const float sx = F(W, 0x70), sy = w6c, sz = (i & 1) ? -w6c : w6c;
        V3 R{c, 0.0f, s};
        V3 U{-s * sn, cs, sn * c};
        V3 A{-s * cs, -sn, cs * c};
        if (state == 2) {
            const V3 r2 = R * kC20 + U * kS20;
            const V3 u2 = R * -kS20 + U * kC20;
            R = r2;
            U = u2;
        }
        // lScalingMat * m: the rows scaled; lScalingMat's rows have w = 0 (a host local, zeroed), so the rows' w = 0
        S4(m, 0x00, R * sx, 0u);
        S4(m, 0x10, U * sy, 0u);
        S4(m, 0x20, A * sz, 0u);
        SF(m, 0x34, F(W, 0x60));
        SF(C4, 0x4E8 + 4u * std::uint32_t(i), w5c);
    }
    charge(nfabs * kFabsfCost);
    (void)r;
}

// ---------------------------------------------------------------------------------------------------------------
// 0x1AC470 CB3CollidingBody::Update(float dt): a0 = this, f12 = dt
// ---------------------------------------------------------------------------------------------------------------
constexpr gaddr kGravity = 0x004C9CC0u;

struct Row {
    V3 v;
    std::uint32_t w;
};
// in place: xyz *= 1 / |xyz| (w kept)
[[gnu::always_inline]] inline void normalise(V3& v) { v = v * rsq(dot(v, v)); }

void colliding_update(const CallArgs& a, CallResult& r, HookEntry next) {
    (void)next;
    (void)r;
    const gaddr self = arg(a, 0);
    const float dt = farg(a, 0);
    std::uint8_t* me = gb<0x218>(self);
    std::uint8_t* M = gb<0x40>(ldw(self + 0x204));
    const std::uint8_t* G = gb<16>(kGravity);
    const float mass = F(me, 0x1F0);
    const V3 g{F(G, 0), F(G, 4) * mass, F(G, 8)};
    if (me[0x211]) me[0x20E] = 0;
    const bool up = me[0x210] != 0 || static_cast<std::int8_t>(me[0x215]) == 6;
    V3 f0 = L3(me, 0xF0) + g;
    V3 f100 = L3(me, 0x100);
    if (up) {
        const V3 mp = L3(M, 0x30);
        const V3 p = L3(M, 0x10) * F(me, 0x1F4) + mp;
        f100 = f100 + cross(p - mp, g);
    }
    V3 f110 = L3(me, 0x110), f120 = L3(me, 0x120), f130 = L3(me, 0x130);
    V3 b0 = L3(me, 0xB0), e0 = L3(me, 0xE0);
    std::uint32_t b0w = W32(me, 0xBC);
    if (me[0x20E]) {
        const V3 z{0.0f, 0.0f, 0.0f};
        e0 = b0 = f0 = f100 = f110 = f120 = f130 = z;
        b0w = 0;
        SW(me, 0x194, 0);
        SW(me, 0x198, 0);
        me[0x212] = 0;
        me[0x213] = 0;
    }
    f110 = f110 + f0 * dt;
    f120 = f120 + f100 * dt;
    b0 = b0 + f110 * fdiv(1.0f, mass);
    if (b0.y > 120.0f) b0.y = 120.0f;
    e0 = e0 + f120;
    // TransformVector(field_40) in vf1 (w = field_40.mAt.w), ACC.xyz = R * e.x + U * e.y
    const V3 r40 = L3(me, 0x40), u40 = L3(me, 0x50), a40 = L3(me, 0x60);
    const V3 accd{r40.x * e0.x + u40.x * e0.y, r40.y * e0.x + u40.y * e0.y, r40.z * e0.x + u40.z * e0.y};
    V3 d0{accd.x + a40.x * e0.z, accd.y + a40.y * e0.z, accd.z + a40.z * e0.z};
    const std::uint32_t d0w = W32(me, 0x6C);
    b3asm::State& vs = b3asm::state();
    vs.vf[1].w[0] = fbits(d0.x);
    vs.vf[1].w[1] = fbits(d0.y);
    vs.vf[1].w[2] = fbits(d0.z);
    vs.vf[1].w[3] = d0w;
    const float sq = dot(d0, d0);
    if (sq > 10000.0f) {
        normalise(d0);
        d0 = d0 * (100.0f * rsq(sq));
        e0 = e0 * 0.95f;
    }
    // the matrix: position, the rotation by the angular velocity, orthonormalised
    Row R{L3(M, 0x00), W32(M, 0x0C)}, U{L3(M, 0x10), W32(M, 0x1C)}, A{L3(M, 0x20), W32(M, 0x2C)};
    const std::uint32_t mu_w0 = U.w;
    V3 mp = L3(M, 0x30) + b0 * dt;
    const V3 wv = d0 * dt;
    A.v = A.v - cross(A.v, wv);
    U.v = U.v - cross(U.v, wv);
    R.v = R.v - cross(R.v, wv);
    {   // CGtMatrix3x4::OrthoNormalise
        const float lr = dot(R.v, R.v);
        R.v = R.v * rsq(lr);
        const float lu = dot(U.v, U.v);
        U.v = U.v * rsq(lu);
        const float la = dot(A.v, A.v);
        A.v = A.v * rsq(la);
        // the lengths (sqrt.s) are only compared with 0: sqrt|x| > 0 <=> x != 0
        auto pos = [](float sqlen) { return fsqrt(sqlen) > 0.0f; };
        // x = y cross z, normalised, with z's w
        auto cr = [](Row& x, const Row& y, const Row& z) {
            x.v = cross(y.v, z.v);
            x.w = z.w;
            normalise(x.v);
        };
        int which;   // 0: right then at, 1: at then up, 2: up then right
        if (pos(lr)) {
            if (pos(lu)) {
                if (pos(la)) {
                    const float dx = std::fabs(dot(U.v, A.v)), dy = std::fabs(dot(A.v, R.v)), dz = std::fabs(dot(R.v, U.v));
                    if (dx < dy) which = dx < dz ? 0 : 1;
                    else which = dy < dz ? 2 : 1;
                } else which = 1;
            } else which = 2;
        } else which = 0;
        if (which == 0) { cr(R, U, A); cr(A, R, U); }
        else if (which == 1) { cr(A, R, U); cr(U, A, R); }
        else { cr(U, A, R); cr(R, U, A); }
    }
    mp = mp + f130;
    S4(M, 0x00, R.v, R.w);
    S4(M, 0x10, U.v, U.w);
    S4(M, 0x20, A.v, A.w);
    S3(M, 0x30, mp);
    // field_40 = (R^T * field_10) * R (rows; every row's w = field_10.mAt.w)
    {
        const V3 r10 = L3(me, 0x10), u10 = L3(me, 0x20), a10 = L3(me, 0x30);
        const std::uint32_t w10 = W32(me, 0x3C);
        const V3 t0{R.v.x, U.v.x, A.v.x}, t1{R.v.y, U.v.y, A.v.y}, t2{R.v.z, U.v.z, A.v.z};
        const V3 x0 = rows(r10, u10, a10, t0), x1 = rows(r10, u10, a10, t1), x2 = rows(r10, u10, a10, t2);
        S4(me, 0x40, rows(R.v, U.v, A.v, x0), w10);
        S4(me, 0x50, rows(R.v, U.v, A.v, x1), w10);
        S4(me, 0x60, rows(R.v, U.v, A.v, x2), w10);
        vs.acc.w[0] = fbits(R.v.x * x2.x + U.v.x * x2.y);
        vs.acc.w[1] = fbits(R.v.y * x2.x + U.v.y * x2.y);
        vs.acc.w[2] = fbits(R.v.z * x2.x + U.v.z * x2.y);
    }
    // field_70 = the inverse of the matrix (transposed rotation keeping each row's w; the position's w = mUp.w)
    {
        const V3 ir{R.v.x, U.v.x, A.v.x}, iu{R.v.y, U.v.y, A.v.y}, ia{R.v.z, U.v.z, A.v.z};
        S4(me, 0x70, ir, R.w);
        S4(me, 0x80, iu, U.w);
        S4(me, 0x90, ia, A.w);
        const V3 s = (ir * mp.x + iu * mp.y) + ia * mp.z;
        S4(me, 0xA0, {0.0f - s.x, 0.0f - s.y, 0.0f - s.z}, U.w);
    }
    // the accumulators cleared (xyz; F0.w = mUp.w on the upright path, F120.w = B0.w)
    const V3 z{0.0f, 0.0f, 0.0f};
    S3(me, 0xF0, z);
    if (up) SW(me, 0xFC, mu_w0);   // the matrix's mUp.w before the update
    S3(me, 0x100, z);
    S3(me, 0x110, z);
    S4(me, 0x120, z, b0w);
    S3(me, 0x130, z);
    S3(me, 0xE0, e0);
    S4(me, 0xD0, d0, d0w);
    // the velocity direction and the speed
    const float l2 = dot(b0, b0);
    if (l2 < 2.3283064e-10f) {
        S4(me, 0xB0, b0, 0u);
        S4(me, 0xC0, A.v, A.w);
    } else {
        S4(me, 0xC0, b0 * rsq(l2), b0w);
        S4(me, 0xB0, b0, fbits(fsqrt(l2)));
    }
}

}  // namespace

void register_suspension(std::vector<Fn>& out) {
    out.push_back({0x001CC900u, "UpdateSuspension", &update_suspension, true});
    out.push_back({0x001AC470u, "CollidingBodyUpdate", &colliding_update, true});
}

}  // namespace b3native::hot
#endif
