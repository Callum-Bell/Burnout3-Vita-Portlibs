// native_hot/physics.cpp -- native mode, owner K: the race car's driving forces (see hot.h).
//   ApplyDrivingForces  0x1C1B20 CB3RaceCarPhysics::ApplyDrivingForces(float dt)
// 0x11E138 (once a wheel), GtIDConvertToString 0x21AB40 (the rare heavy-car path, into a guest stack buffer). Nothing
// is charged here. No VU0 register is touched by the generated function (its b3vu ops are values, its one asm form
// works on locals), so none is here.
#if B3_NATIVE_MODE
#include "hot.h"

#include <cfloat>

namespace b3native::hot {
namespace {

constexpr gaddr kApplyDrivingForces = 0x001C1B20u;
constexpr gaddr kLowSpeed = 0x001C38F0u;     // CB3RaceCarPhysics::ApplyLowSpeedDrivingForces(float)
constexpr gaddr kSinf = 0x0011E138u;         // retail libm sinf
constexpr gaddr kGtIdToString = 0x0021AB40u; // GtIDConvertToString(unsigned long, char*)

struct V3 {
    float x, y, z;
};
[[gnu::always_inline]] inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
[[gnu::always_inline]] inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
[[gnu::always_inline]] inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
[[gnu::always_inline]] inline float dot(V3 a, V3 b) { return (a.x * b.x + a.y * b.y) + a.z * b.z; }
// vopmula / vopmsub: a x b
[[gnu::always_inline]] inline V3 cross(V3 a, V3 b) {
    return {a.y * b.z - b.y * a.z, a.z * b.x - b.z * a.x, a.x * b.y - b.x * a.y};
}
// the PS2's division: x / 0 is the signed max float (no Inf / NaN)
[[gnu::always_inline]] inline float pdiv(float a, float b) {
    if (b == 0.0f) [[unlikely]] {
        const bool neg = std::signbit(a) != std::signbit(b);
        return neg ? -FLT_MAX : FLT_MAX;
    }
    return a / b;
}

// field access on a host pointer to the object
[[gnu::always_inline]] inline float F(const std::uint8_t* p, std::uint32_t o) { float f; std::memcpy(&f, p + o, 4); return f; }
[[gnu::always_inline]] inline void SF(std::uint8_t* p, std::uint32_t o, float f) { std::memcpy(p + o, &f, 4); }
[[gnu::always_inline]] inline std::int32_t I(const std::uint8_t* p, std::uint32_t o) { std::int32_t v; std::memcpy(&v, p + o, 4); return v; }
[[gnu::always_inline]] inline void SI(std::uint8_t* p, std::uint32_t o, std::int32_t v) { std::memcpy(p + o, &v, 4); }
[[gnu::always_inline]] inline std::uint32_t W(const std::uint8_t* p, std::uint32_t o) { std::uint32_t v; std::memcpy(&v, p + o, 4); return v; }
[[gnu::always_inline]] inline V3 L3(const std::uint8_t* p, std::uint32_t o) { V3 v; std::memcpy(&v, p + o, 12); return v; }
[[gnu::always_inline]] inline void S3(std::uint8_t* p, std::uint32_t o, V3 v) { std::memcpy(p + o, &v, 12); }   // w kept

struct Mat {
    V3 r, u, a, p;
};
[[gnu::always_inline]] inline Mat load_mat(const std::uint8_t* m) { return {L3(m, 0x00), L3(m, 0x10), L3(m, 0x20), L3(m, 0x30)}; }
// TransformPoint: ((R*x + U*y) + A*z) + pos
[[gnu::always_inline]] inline V3 xform_point(const Mat& m, V3 v) {
    return {((m.r.x * v.x + m.u.x * v.y) + m.a.x * v.z) + m.p.x, ((m.r.y * v.x + m.u.y * v.y) + m.a.y * v.z) + m.p.y,
            ((m.r.z * v.x + m.u.z * v.y) + m.a.z * v.z) + m.p.z};
}
// TransformVector: (R*x + U*y) + A*z
[[gnu::always_inline]] inline V3 xform_vec(const Mat& m, V3 v) {
    return {(m.r.x * v.x + m.u.x * v.y) + m.a.x * v.z, (m.r.y * v.x + m.u.y * v.y) + m.a.y * v.z,
            (m.r.z * v.x + m.u.z * v.y) + m.a.z * v.z};
}

// GtMathPs2's CosFast4 lane (the VU polynomial: cos(v) = sin(2 pi t), t = |frac(|v| / 2pi) - 0.5| - 0.25)
inline float cos_fast(float v) {
    const float a = std::fabs(v);
    const float u = a * 0.15915494f;
    const float fr = u - std::floor(u);
    const float t = std::fabs(fr - 0.5f) - 0.25f;
    const float t2 = t * t, t4 = t2 * t2, t8 = t4 * t4;
    const float c3 = (t * std::bit_cast<float>(0xC2992661u)) * t2;
    const float ca = t * std::bit_cast<float>(0xC2255DE0u);
    const float cb = t * std::bit_cast<float>(0x42A33457u);
    const float cc = t * std::bit_cast<float>(0x421ED7B7u);
    float acc = ca * t2;
    acc = acc + c3 * t4;
    acc = acc + cb * t4;
    acc = acc + t * std::bit_cast<float>(0x40C90FDAu);
    return acc + cc * t8;
}

// ApplyPositionedForce(point, force) on the accumulators: F += force, T += (point - pos) x force
[[gnu::always_inline]] inline void apply_force(V3& f, V3& t, V3 pos, V3 point, V3 force) {
    f = f + force;
    t = t + cross(point - pos, force);
}

// 0x1C1B20 CB3RaceCarPhysics::ApplyDrivingForces(float dt): a0 = this, f12 = dt
void apply_driving_forces(const CallArgs& args, CallResult& r, HookEntry next) {
    (void)r;
    (void)next;
    const gaddr self = arg(args, 0);
    const float dt = farg(args, 0);
    struct Obj { std::uint8_t b[0x1540]; };
    std::uint8_t* me = gp<Obj>(self)->b;
    struct M64 { std::uint8_t b[64]; };
    const gaddr mat_addr = W(me, 0x204);
    const std::uint8_t* mp = gp<M64>(mat_addr)->b;
    const Mat M = load_mat(mp);
    const V3 lRight = M.r, lUp = M.u, lAt = M.a;
    constexpr std::uint32_t kWheel = 0x820, kWs = 0xC0;
    const bool g0 = me[kWheel + 0xB3] != 0, g1 = me[kWheel + kWs + 0xB3] != 0, g2 = me[kWheel + 2 * kWs + 0xB3] != 0,
               g3 = me[kWheel + 3 * kWs + 0xB3] != 0;
    const bool lbLeft = g0 || g2, lbRight = g1 || g3;
    const V3 vel = L3(me, 0xB0);
    const V3 fwd = L3(me, 0xC0);
    const bool lbReversing = dot(lAt, vel) < 0.0f;
    float speed = F(me, 0xBC);
    const float mph = speed * 2.2374146f;
    const float side_slip = dot(fwd, lRight);

    const std::uint8_t f1168 = me[0x1168];
    me[0x1445] = f1168;
    if (!g0 && !g1 && !g2 && !g3) {
        if (f1168 == 0) SF(me, 0x143C, 0.0f);
        me[0x1168] = 1;
        SF(me, 0x143C, F(me, 0x143C) + dt);
        SI(me, 0x14A8, 1);
    } else {
        if (f1168 == 1) {
            SI(me, 0x14A8, 0);
            if (F(me, 0x143C) > 0.1f) {
                const float th = F(me, 0x13DC);
                if (side_slip > th) {
                    if (I(me, 0x1524) == 0) { SF(me, 0x142C, 0.0f); SF(me, 0x1430, F(me, 0x1390)); }
                    SI(me, 0x1524, 2);
                } else if (side_slip < -th) {
                    if (I(me, 0x1524) == 0) { SF(me, 0x142C, 0.0f); SF(me, 0x1430, F(me, 0x1390)); }
                    SI(me, 0x1524, 1);
                }
            }
        }
        me[0x1168] = 0;
    }

    const float steer_in = F(me, 0x1408);
    float steer_drag;
    if (I(me, 0x1524) == 0 && me[0x153D] == 0) steer_drag = (speed * (steer_in * steer_in)) * F(me, 0x13C0);
    else steer_drag = 0.0f;
    V3 Fa = L3(me, 0xF0);
    if ((me[0x1444] != 0 || me[0x1446] != 0) && speed < 0.44704f * F(me, 0x13D4) &&
        (I(me, 0x14C8) == I(me, 0x14CC) || 9.549296379f * F(me, 0x149C) < F(me, 0x1470))) {
        Fa = Fa + V3{0.0f, 0.0f, 0.0f};
    } else {
        const float k = (-speed) * F(me, 0x1360) - steer_drag;
        Fa = Fa + vel * k;
    }

    if (me[0x1168] == 0) {
        const bool f1446 = me[0x1446] != 0;
        if (f1446 || (mph >= F(me, 0x13AC) && I(me, 0x14C8) != -1)) {
            // ---- the driving path ----
            V3 Ta = L3(me, 0x100);
            const float half1520 = 0.5f * F(me, 0x1520);
            SF(me, kWheel + 2 * kWs + 0x54, F(me, kWheel + 2 * kWs + 0x54) + half1520);
            SF(me, kWheel + 3 * kWs + 0x54, F(me, kWheel + 3 * kWs + 0x54) + half1520);
            V3 lPoint = lUp * F(me, 0x1368) + M.p;
            const std::int32_t drift0 = I(me, 0x1524);
            const float brake = F(me, 0x1400);
            const float thr = (drift0 == 2 || drift0 == 1 || brake > 0.1f) ? 0.0f : 1.0f;
            float drive = (speed + 1.0f) * (-20000.0f * (F(me, 0x138C) * F(me, 0x1404)) + thr * F(me, 0x13CC));
            drive = drive / 70.0f;
            if (drift0 == 1 || drift0 == 2) {
                if (F(me, 0x142C) < 0.3f) drive = 0.0f;
                lPoint = M.p;
            }
            apply_force(Fa, Ta, M.p, lPoint, fwd * drive);

            // field_14E0 = CreateRotationMatrix3x4((0,1,0), steer) * body matrix
            const float ang = 0.017453292f * F(me, 0x1164);
            const float s = cos_fast(ang - 1.5707964f);
            const float c = cos_fast(ang);
            const float omc = 1.0f - c;
            const float cc = 1.0f - omc;
            const V3 rr{cc, 0.0f, 0.0f - s}, ru{0.0f, 1.0f, 0.0f}, ra{0.0f + s, 0.0f, cc};
            auto row = [&](V3 v) {
                return V3{(M.r.x * v.x + M.u.x * v.y) + M.a.x * v.z, (M.r.y * v.x + M.u.y * v.y) + M.a.y * v.z,
                          (M.r.z * v.x + M.u.z * v.y) + M.a.z * v.z};
            };
            const V3 fR = row(rr), fU = row(ru), fA = row(ra);
            {
                float m14e0[12] = {fR.x, fR.y, fR.z, 1.0f, fU.x, fU.y, fU.z, 1.0f, fA.x, fA.y, fA.z, 1.0f};
                std::memcpy(me + 0x14E0, m14e0, 48);
                std::memcpy(me + 0x1510, mp + 0x30, 16);
            }

            const V3 oldT = Ta;
            const V3 angv = L3(me, 0xD0);
            const std::int32_t drift = drift0;
            const bool drifting = static_cast<std::uint32_t>(drift - 1) < 2u;
            const float mass = F(me, 0x1F0);
            const float f142C = F(me, 0x142C), f1440 = F(me, 0x1440);
            const float f1370 = F(me, 0x1370), f1374 = F(me, 0x1374), f136C = F(me, 0x136C);
            V3 Ea{};
            bool e_dirty = false;
            V3 total_lat{0.0f, 0.0f, 0.0f};
            for (std::uint32_t i = 0; i < 4; ++i) {
                std::uint8_t* wh = me + kWheel + kWs * i;
                const float wpw = 0.25f * (20.0f * mass);
                V3 p = L3(gp<M64>(W(me, 0xCC8 + 4 * i))->b, 0x30);
                p.y = F(wh, 0x74);
                const V3 contact = xform_point(M, p);
                const V3 pvel = cross(angv, contact - M.p) + vel;
                const V3 wAt = i < 2 ? fA : lAt;
                const V3 wRight = i < 2 ? fR : lRight;
                const float lat = dot(wRight, pvel);
                const float fws = dot(wAt, pvel);
                const float radius = F(wh, 0x50);
                float tread = F(wh, 0x5C) * radius;
                if (i < 2) SF(wh, 0x5C, pdiv(fws, radius));
                const float slip_long = fws - tread;
                float slip = std::sqrt(lat * lat + slip_long * slip_long);
                if (tread == 0.0f) tread = 1e-06f;
                if (slip == 0.0f) slip = 1e-07f;
                float K, dyn, stat;
                if (i < 2) {
                    K = 60.0f;
                    stat = 150000.0f;
                    dyn = 2.3f + 2.5f * (1.0f - brake);
                } else {
                    K = 12.0f;
                    float sc = speed * 0.025f;
                    if (sc < 0.5f) sc = 0.5f;
                    if (sc > 1.0f) sc = 1.0f;
                    stat = 500000.0f * sc;
                    dyn = (6.0f + 7.0f * (1.0f - brake)) * sc;
                }
                float clamped = std::fabs(pdiv(stat * slip, tread * (wpw * K)));
                if (clamped > 1.0f) clamped = 1.0f;
                const float angle = 0.4f - 0.8f * clamped;
                const float sn = call_f1(kSinf, angle);
                const float curve = (0.38941833f - sn) + 0.92106098f * (angle - 0.4f);
                const float totalf = -(curve * (dyn * (23.816387f * wpw)) +
                                       0.5f * (stat * (slip * pdiv(angle - -0.4f, tread))));
                const float latF = pdiv(totalf * lat, slip);
                float longF = pdiv(totalf * slip_long, slip);
                if (f1446 && longF > 0.0f) [[unlikely]] {
                    bool lb = false;
                    if (*gp<std::uint8_t>(0x01E32AE0u + 0x329B9u) != 0) {
                        const gaddr m = ldw(ldw(0x004EE040u + 0x2DA48u) + 0x1B4u);
                        if (m != 0 && (m == 0x004EE040u + 0x2D6D4u || m == 0x004EE040u + 0x2D748u)) lb = true;
                    }
                    longF = longF * (lb ? 4.0f : 8.0f);
                    const gaddr car = W(me, 0x13F4);
                    b3host::GuestStackFrame frame(16);
                    CallArgs ca;
                    ca.gpr[0].w[0] = ldw(car + 0x1960);
                    ca.gpr[0].w[1] = ldw(car + 0x1964);
                    const std::uint64_t bx = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(frame.addr())));
                    ca.gpr[1].w[0] = static_cast<std::uint32_t>(bx);
                    ca.gpr[1].w[1] = static_cast<std::uint32_t>(bx >> 32);
                    ca.n_gpr = 2;
                    ca.sp = frame.addr();
                    CallResult cr;
                    call(kGtIdToString, ca, cr);
                    char name[16];
                    std::memcpy(name, gp<M64>(frame.addr())->b, 16);
                    name[15] = 0;
                    if (std::strcmp(name, "HEVYCAR9") == 0 || std::strcmp(name, "HEVYCAR36") == 0) {
                        if (ldf(0x00522680u) - ldf(car + 0x1340) < 0.2f) {
                            if (!e_dirty) { Ea = L3(me, 0xE0); e_dirty = true; }
                            Ea = Ea - M.u * dot(M.u, Ea);
                        }
                    }
                }
                float torque = F(wh, 0x54) + (-longF) * radius;
                SF(wh, 0x5C, F(wh, 0x5C) + dt * (torque / 25.0f));
                SF(wh, 0x54, 0.0f);
                if (drifting) {
                    const V3 latForce = wRight * latF;
                    const float d = dot(fwd, lAt);
                    float dr = (4200.0f + 6400.0f * d) * (1.0f - f1440 / 1.5f);
                    if (!(latF > 0.0f)) dr = -dr;
                    if (f142C < 1.0f) dr = dr * f142C;
                    const V3 force = wRight * (dr * f1440) + latForce * (1.0f - f1440);
                    V3 off{0.0f, 0.0f, 0.0f};
                    if (i < 2) {
                        if ((g0 || g1) && lbLeft && lbRight) off = lUp * f1374;
                    } else if (wh[0xB3] != 0 && lbLeft && lbRight) {
                        off = lUp * f1374;
                    }
                    apply_force(Fa, Ta, M.p, off + contact, force);
                    total_lat = total_lat + force;
                } else {
                    const V3 force = wRight * latF;
                    V3 off{0.0f, 0.0f, 0.0f};
                    if (i < 2) {
                        if (g0 || g1) off = lUp * f1370;
                    } else if (wh[0xB3] != 0) {
                        off = lUp * f1370;
                    }
                    apply_force(Fa, Ta, M.p, off + contact, force);
                    total_lat = total_lat + force;
                }
                const V3 longForce = wAt * longF;
                lPoint = M.p + lUp * f136C;
                if (!f1446) apply_force(Fa, Ta, M.p, lPoint, longForce);
                else Fa = Fa + longForce;
            }
            if (static_cast<std::int8_t>(me[0x1169]) > 4) {
                SF(me, kWheel + 4 * kWs + 0x5C, F(me, kWheel + 2 * kWs + 0x5C));
                SF(me, kWheel + 5 * kWs + 0x5C, F(me, kWheel + 3 * kWs + 0x5C));
            }

            const float slip2 = dot(fwd, lRight);
            const float steer = steer_in;
            std::int32_t st = drift;
            if ((st == 1 || st == 2) && f142C > 0.5f) {
                if (st == 1) {
                    if (slip2 >= -0.01f && steer >= -0.005f) st = 0;
                } else if (slip2 <= 0.01f && steer <= 0.005f) {
                    st = 0;
                }
            }
            if ((st == 1 || st == 2) && brake < 0.5f && F(me, 0x1404) < 0.5f && steer == 0.0f && mph < 40.0f) st = 0;
            if (st != drift) SI(me, 0x1524, st);

            const V3 tq = Ta - oldT;
            const float yaw = dot(tq, lUp);
            float yt = yaw;
            const V3 other = tq - lUp * yaw;
            if (!e_dirty) Ea = L3(me, 0xE0);
            const float rate = dot(Ea, lUp);
            if (st == 2 || st == 1) {
                const float f13A4 = F(me, 0x13A4), f13D0 = F(me, 0x13D0);
                const float as = std::fabs(steer);
                const float fade = 1.0f - 0.75f * f1440;
                if (st == 2) {
                    if (steer < -0.05f) yt = fade * (f13A4 * (10000.0f * ((-steer) * as)));
                    else if (slip2 < f13D0) {
                        if (steer > 0.05f) yt = fade * (f13A4 * (5000.0f * ((-steer) * as)));
                        else yt = 1000.0f * F(me, 0x1414);
                    } else yt = 1000.0f;
                } else {
                    if (steer > 0.05f) yt = fade * (f13A4 * (10000.0f * ((-steer) * as)));
                    else if (slip2 > -f13D0) {
                        if (steer < -0.05f) yt = fade * (f13A4 * (5000.0f * ((-steer) * as)));
                        else yt = -1000.0f * F(me, 0x1414);
                    } else yt = -1000.0f;
                }
            }
            float maxr;
            if (mph < 60.0f) maxr = 800.0f;
            else if (mph < 110.0f) {
                const float t = (mph - 60.0f) / 50.0f;
                maxr = F(me, 0x139C) * (1.0f - t) + F(me, 0x1398) * t;
            } else maxr = F(me, 0x139C);
            if (f142C < 0.25f) maxr = maxr * (0.75f + f142C);
            if (yt > 0.0f && rate > maxr) yt = yt * 0.1f;
            if (yt < 0.0f && rate < -maxr) yt = yt * 0.1f;
            Ta = oldT + (other + lUp * yt);

            const V3 sidev = cross(lUp, fwd);
            const float latsum = dot(total_lat, fwd);
            if (latsum < 0.0f && (st == 1 || st == 2) && brake > 0.1f) {
                V3 counter = sidev * latsum;
                Fa = Fa + fwd * (0.0f - latsum);
                if (dot(fwd, lRight) < 0.0f) counter = counter * -1.0f;
                Fa = Fa + counter;
            }
            S3(me, 0x100, Ta);
            if (e_dirty) S3(me, 0xE0, Ea);
        } else {
            S3(me, 0xF0, Fa);
            call_regs(kLowSpeed, {self}, {dt});
            me = gp<Obj>(self)->b;
            Fa = L3(me, 0xF0);
            speed = F(me, 0xBC);
            mp = gp<M64>(W(me, 0x204))->b;
        }
        if (speed > 1.0f && F(mp, 0x24) > 0.0f) {
            const float mass = F(me, 0x1F0);
            const V4 g4 = ldv(0x004C9CC0u);
            const V3 grav{g4.x, g4.y, g4.z};
            Fa = Fa - grav * mass;
            Fa = Fa + lUp * (-20.0f * mass);
        }
        S3(me, 0xF0, Fa);
    } else {
        // ---- airborne: the self-righting springs ----
        V3 Ta = L3(me, 0x100);
        const float z0 = F(me, 0x1D8) / 2.0f;
        const float z2 = 2.0f * F(me, 0x1E8);
        struct Spring { V3 pos, dir; float k; };
        const Spring sp[4] = {{{0.0f, 0.0f, z0}, {0.0f, 1.0f, 0.0f}, 1000.0f},
                              {{0.0f, 0.0f, z0}, {1.0f, 0.0f, 0.0f}, 10.0f},
                              {{0.0f, 0.0f, z2}, {0.0f, 1.0f, 0.0f}, 1000.0f},
                              {{0.0f, 0.0f, z2}, {1.0f, 0.0f, 0.0f}, 10.0f}};
        const V3 angv = L3(me, 0xD0);
        for (int i = 0; i < 4; ++i) {
            V3 p = sp[i].pos;
            if (lbReversing) p.z = p.z * -1.0f;
            const V3 world = xform_point(M, p);
            const V3 dir = xform_vec(M, sp[i].dir);
            const float spd = dot(dir, cross(angv, world - M.p) + vel);
            apply_force(Fa, Ta, M.p, world, dir * ((-spd) * sp[i].k));
        }
        V3 Ea = L3(me, 0xE0);
        Ea = Ea - (M.a * dot(M.a, Ea)) * F(me, 0x13D8);
        const float lift = F(me, 0x1F0) * -(10.0f + (mph * (10.0f * F(me, 0x1364))) / 100.0f);
        Fa = Fa + V3{0.0f, lift, 0.0f};
        const float half1520 = 0.5f * F(me, 0x1520);
        SF(me, kWheel + 2 * kWs + 0x54, F(me, kWheel + 2 * kWs + 0x54) + half1520);
        SF(me, kWheel + 3 * kWs + 0x54, F(me, kWheel + 3 * kWs + 0x54) + half1520);
        const int n = static_cast<std::int8_t>(me[0x1169]);
        for (int k = 0; k < n; ++k) {
            std::uint8_t* wh = me + kWheel + kWs * std::uint32_t(k);
            SF(wh, 0x5C, F(wh, 0x5C) + dt * (F(wh, 0x54) / 25.0f));
            SF(wh, 0x54, 0.0f);
        }
        S3(me, 0xF0, Fa);
        S3(me, 0x100, Ta);
        S3(me, 0xE0, Ea);
    }
}

}  // namespace

// Tolerance rel 1e-2 / abs 1.0: the tyre model is stiff (the slip speeds are differences of near-equal speeds, divided
// by small slips) and the yaw torque field_100 is a sum of large, mostly cancelling wheel torques
void register_physics(std::vector<Fn>& out) {
    out.push_back({kApplyDrivingForces, "ApplyDrivingForces", &apply_driving_forces, true, 1e-2f, 1.0f});
}

}  // namespace b3native::hot
#endif
