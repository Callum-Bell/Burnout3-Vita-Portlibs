// native_hot/wheels.cpp -- native mode, owner K: the wheel / line collision (see hot.h).
//   IntersectLineTriangle  0x274C90 GtIntersection::IntersectLineTriangle(line, a, b, c, *u, *v, *t)
//   DoWheelLineCollision   0x1CE1A0 CB3VehiclePhysics::DoWheelLineCollision(a, b, *idx, *dist)
//   CollideWheels          0x1CDB70 CB3VehiclePhysics::CollideWheels()
#if B3_NATIVE_MODE
#include "hot.h"

#include <cfloat>

namespace b3native::hot {
namespace {

constexpr gaddr kLineTri = 0x00274C90u;
constexpr gaddr kWheelLine = 0x001CE1A0u;
constexpr gaddr kVu0Image = 0x004787D0u;   // the image entry 123 is in
constexpr std::uint32_t kEntryLineTri = 123u;   // vcallms 0x3D8

// a guest range as a host byte pointer (fatal outside RAM / scratchpad, as gp)
[[gnu::always_inline]] inline std::uint8_t* bytes(gaddr a, std::uint32_t len) {
    void* p = b3host::host_pointer(a, len);
    if (!p) [[unlikely]] b3host::fatal("native_hot: guest access outside RAM / scratchpad");
    return static_cast<std::uint8_t*>(p);
}
[[gnu::always_inline]] inline float rdf(const std::uint8_t* p) { float f; std::memcpy(&f, p, 4); return f; }
[[gnu::always_inline]] inline void wrf(std::uint8_t* p, float f) { std::memcpy(p, &f, 4); }
[[gnu::always_inline]] inline std::uint32_t rdw(const std::uint8_t* p) { std::uint32_t v; std::memcpy(&v, p, 4); return v; }
[[gnu::always_inline]] inline V4 rdv(const std::uint8_t* p) { V4 v; std::memcpy(&v, p, 16); return v; }
[[gnu::always_inline]] inline void wrv(std::uint8_t* p, const V4& v) { std::memcpy(p, &v, 16); }

// one entry-123 launch: the line (vf2 start, vf4 end) against the triangle (vf5..vf7); true: a hit, out = vf24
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

// 0x274C90 IntersectLineTriangle(const CGtLine& l, CGtV3d a, CGtV3d b, CGtV3d c, float* pu, float* pv, float* pt):
// a0 = &l, a1..a3 = the vertices (the caller's copies), t0..t2 = pu / pv / pt. 1 and the three lanes of vf24 on a hit.
void intersect_line_triangle(const CallArgs& a, CallResult& r, HookEntry next) {
    if (vu0_current_code() != kVu0Image) { next(a, r); return; }   // the upload path (rare): the generated function
    b3asm::State& s = b3asm::state();
    u_long128 l0, l1, out;
    const gaddr l = arg(a, 0);
    std::memcpy(&l0, gp<u_long128>(l), 16);
    std::memcpy(&l1, gp<u_long128>(l + 16), 16);
    if (!line_tri(s, l0, l1, arg(a, 1), arg(a, 2), arg(a, 3), out)) {
        ret_int(r, 0);
        return;
    }
    stw(arg(a, 4), out.w[0]);
    stw(arg(a, 5), out.w[1]);
    stw(arg(a, 6), out.w[2]);
    ret_int(r, 1);
}

// DoWheelLineCollision's body (the image is loaded: the caller checked): the nearest hit (its parameter along a -> b
// times |a - b|) of the line against the car's cached world triangles
bool wheel_line(gaddr self, const u_long128& l0, const u_long128& l1, std::int32_t& idx_out, float& dist_out) {
    const std::uint8_t* me = bytes(self, 0x218);
    const std::uint8_t f210 = me[0x210];
    const std::int8_t f215 = static_cast<std::int8_t>(me[0x215]);
    const bool chk = static_cast<unsigned>(f215 - 1) < 3u;
    const std::uint8_t* sp = bytes(rdw(me + 0x200), 12);
    const std::int32_t n = static_cast<std::int32_t>(rdw(sp));
    const gaddr tris = rdw(sp + 4), types = rdw(sp + 8);
    float dist = 999.0f;
    std::int32_t idx = -1;
    V4 up{};
    if (f210 != 0) up = ldv(rdw(me + 0x204) + 0x10);
    b3asm::State& s = b3asm::state();
    float* f324 = n > 0 ? gp<float>(ldw(self + 0xCC4) + 0x324) : nullptr;
    float grip = f324 ? *f324 : 0.0f;
    std::uint32_t tested = 0;
    for (std::int32_t i = 0; i < n; ++i) {
        const std::uint8_t type = *gp<std::uint8_t>(types + 2u * std::uint32_t(i));
        const gaddr t = tris + 0x40u * std::uint32_t(i);
        bool test = !chk || f210 != 0 || type == 0x26 || type <= 20;
        if (f210 != 0) {
            const V4 nn = ldv(t + 0x30);
            if ((nn.x * up.x + nn.y * up.y) + nn.z * up.z < 0.25f) test = false;
        }
        if (test) {
            u_long128 out;
            ++tested;
            if (line_tri(s, l0, l1, t, t + 0x10, t + 0x20, out)) {
                const float tt = std::bit_cast<float>(out.w[0]);
                if (tt < dist) {
                    dist = tt;
                    idx = i;
                }
            }
        }
        if (type == 0x26) grip = 0.2f;
        else if (grip == 0.2f) grip = 1.2f;
    }
    if (f324) *f324 = grip;   // 0.2 / 1.2 per triangle in the original
    charge(tested * B3HOT_COST(kLineTri));
    const V4 pa = from_q(l0), pb = from_q(l1);
    const float dx = pa.x - pb.x, dy = pa.y - pb.y, dz = pa.z - pb.z;
    dist *= std::sqrt((dx * dx + dy * dy) + dz * dz);
    idx_out = idx;
    dist_out = dist;
    return idx >= 0;
}

// 0x1CE1A0 CB3VehiclePhysics::DoWheelLineCollision(CGtV3d a, CGtV3d b, int* idx, float* dist): a0 = this, a1 / a2 =
// the two points (copies), a3 = idx, t0 = dist.
void do_wheel_line_collision(const CallArgs& a, CallResult& r, HookEntry next) {
    if (vu0_current_code() != kVu0Image) { next(a, r); return; }   // 0x274C90 would upload the image: the generated path
    const gaddr pidx = arg(a, 3), pdist = arg(a, 4);
    u_long128 l0, l1;
    std::memcpy(&l0, gp<u_long128>(arg(a, 1)), 16);
    std::memcpy(&l1, gp<u_long128>(arg(a, 2)), 16);
    stf(pdist, 999.0f);   // the stores the generated function makes first (the caller's slots)
    stw(pidx, ~0u);
    std::int32_t idx;
    float dist;
    const bool hit = wheel_line(arg(a, 0), l0, l1, idx, dist);
    stf(pdist, dist);
    stw(pidx, static_cast<std::uint32_t>(idx));
    ret_int(r, hit ? 1 : 0);
}

// the EE's float division: x / 0 gives the signed max float
[[gnu::always_inline]] inline float ee_divf(float a, float b) {
    if (b == 0.0f) [[unlikely]]
        return (std::signbit(a) != std::signbit(b)) ? -FLT_MAX : FLT_MAX;
    return a / b;
}

// 0x1CDB70 CB3VehiclePhysics::CollideWheels(): a0 = this. Per wheel (this->0x1169: 4, or 6 for the trucks; 0xC0 each
// from this->0x820): the previous contact (0x0 / 0x10) kept at 0x30 / 0x40; a vertical line through the wheel matrix
// (this->0xCC8[i]) position from the top of its travel (0x74 + 0x50) to below the bottom
void collide_wheels(const CallArgs& a, CallResult& r, HookEntry next) {
    const gaddr self = arg(a, 0);
    std::uint8_t* me = bytes(self, 0x1360);
    const int n = static_cast<std::int8_t>(me[0x1169]);
    // the upload path, or a count the generated code would read its six-entry arrays outside of (hi[1] / hi[n - 1]):
    // the generated function does the whole call
    if (vu0_current_code() != kVu0Image || n < 2 || n > 6) [[unlikely]] {
        next(a, r);
        return;
    }
    const std::uint8_t* mp = bytes(rdw(me + 0x204), 0x40);
    const V4 mr = rdv(mp), mu = rdv(mp + 0x10), ma = rdv(mp + 0x20), mpos = rdv(mp + 0x30);
    std::uint8_t* wb = me + 0x820;
    for (int i = 0; i < n; ++i) {
        std::uint8_t* w = wb + 0xC0 * i;
        std::memmove(w + 0x30, w + 0x00, 16);
        std::memmove(w + 0x40, w + 0x10, 16);
    }
    std::uint8_t* c4 = bytes(rdw(me + 0xCC4), 0x4B4);
    const float kf = rdf(me + 0xCAC), kr = rdf(me + 0xCBC);
    V4 la[6], lb[6];
    float hi[6];
    float lo1 = 0.0f, lon = 0.0f;
    for (int i = 0; i < n; ++i) {
        const std::uint8_t* w = wb + 0xC0 * i;
        const V4 p = ldv(rdw(me + 0xCC8 + 4 * i) + 0x30);
        const float k = i < 2 ? kf : kr;
        const float fa = rdf(w + 0x74), fb = rdf(w + 0x50);
        const float f14 = fa + fb;
        const float f13 = (fa - k * 0.75f) - fb;
        hi[i] = f14;
        if (i == 1) lo1 = f13;
        if (i == n - 1) lon = f13;
        V4 pa = p, pb = p;
        pa.y = 0.0f + f14;   // SetY: vaddx.y d, vf0, s
        pb.y = 0.0f + f13;
        if (static_cast<std::int8_t>(c4[0x4AC + i]) == 2) {   // lineB + (0, b / 4, 0): an xyz add
            pb.x = pb.x + 0.0f;
            pb.y = pb.y + fb * 0.25f;
            pb.z = pb.z + 0.0f;
        }
        // TransformPoint: ((R * x + U * y) + A * z) + Pos, w = Pos.w
        la[i] = V4{((mr.x * pa.x + mu.x * pa.y) + ma.x * pa.z) + mpos.x, ((mr.y * pa.x + mu.y * pa.y) + ma.y * pa.z) + mpos.y,
                   ((mr.z * pa.x + mu.z * pa.y) + ma.z * pa.z) + mpos.z, mpos.w};
        lb[i] = V4{((mr.x * pb.x + mu.x * pb.y) + ma.x * pb.z) + mpos.x, ((mr.y * pb.x + mu.y * pb.y) + ma.y * pb.z) + mpos.y,
                   ((mr.z * pb.x + mu.z * pb.y) + ma.z * pb.z) + mpos.z, mpos.w};
    }
    const float h = hi[1] > hi[n - 1] ? hi[1] : hi[n - 1];
    const float l = lo1 < lon ? lo1 : lon;
    const float range = -(h - l);
    const float dx = mu.x * range, dy = mu.y * range, dz = mu.z * range;   // dir = up * range
    float len = -1.0f;   // dir's length, taken at the first hit
    const float fmin = ldf(0x004E0698u);
    const std::uint8_t* sp = bytes(rdw(me + 0x200), 12);
    const gaddr tris = rdw(sp + 4), types = rdw(sp + 8);
    for (int i = 0; i < n; ++i) {
        std::uint8_t* w = wb + 0xC0 * i;
        std::int32_t idx = -1;
        float dist = 0.0f;
        bool hit = false;
        if (static_cast<std::int8_t>(c4[0x4AC + i]) != 3) {
            hit = wheel_line(self, to_q(la[i]), to_q(lb[i]), idx, dist);
            charge(B3HOT_COST(kWheelLine));
        }
        if (!hit) {
            w[0xB3] = 0;
            w[0xB4] = 0;
            const V4 f0 = rdv(w);
            const float f50 = rdf(w + 0x50);
            wrv(w + 0x10, V4{f0.x - mu.x * f50, f0.y - mu.y * f50, f0.z - mu.z * f50, f0.w});
            wrv(w + 0x20, mu);
        } else {
            w[0xB3] = 1;
            const V4 c = ldv(tris + 0x40u * std::uint32_t(idx) + 0x30);
            wrv(w + 0x20, c.y < fmin ? mu : c);
            std::uint16_t s;
            std::memcpy(&s, gp<std::uint16_t>(types + 2u * std::uint32_t(idx)), 2);
            const std::uint8_t t = static_cast<std::uint8_t>(s);
            if (t <= 0x14 || t == 0x26) std::memcpy(w + 0xB0, &s, 2);
            if (len < 0.0f) len = std::sqrt((dx * dx + dy * dy) + dz * dz);
            const float q = ee_divf(dist, len);
            const V4& A = la[i];
            wrv(w + 0x10, V4{A.x + dx * q, A.y + dy * q, A.z + dz * q, A.w});
            wrf(w + 0x64, rdf(w + 0x50) + (hi[i] - dist));
        }
    }
    std::memcpy(me + 0x1160, wb + 0xB0, 2);
    // the ground probe
    float best = 1000.0f;
    const V4 e{mpos.x, 0.0f + (mpos.y - 30.0f), mpos.z, mpos.w};
    const u_long128 g0 = to_q(mpos), g1 = to_q(e);
    wrf(c4 + 0x49C, 9999.0f);   // SetPlus: w = 0 + f
    const std::int32_t nt = static_cast<std::int32_t>(rdw(sp));
    b3asm::State& vs = b3asm::state();
    for (std::int32_t j = 0; j < nt; ++j) {
        const gaddr t = tris + 0x40u * std::uint32_t(j);
        u_long128 out;
        if (!line_tri(vs, g0, g1, t, t + 0x10, t + 0x20, out)) continue;
        const float tt = std::bit_cast<float>(out.w[0]);
        if (tt < best) {
            wrf(c4 + 0x49C, tt * 30.0f);
            const V4 nn = ldv(t + 0x30);
            wrf(c4 + 0x490, 0.0f + nn.x);   // SetGtV3d: vadd.xyz m, vf0, v
            wrf(c4 + 0x494, 0.0f + nn.y);
            wrf(c4 + 0x498, 0.0f + nn.z);
            std::memcpy(me + 0x1160, gp<std::uint16_t>(types + 2u * std::uint32_t(j)), 2);
            best = tt;
        }
    }
    if (nt > 0) charge(std::uint32_t(nt) * B3HOT_COST(kLineTri));
    me[0x1352] = 1;
}

}  // namespace

void register_wheels(std::vector<Fn>& out) {
    out.push_back({kLineTri, "IntersectLineTriangle", &intersect_line_triangle, false});   // not in "all": x1.0
    out.push_back({kWheelLine, "DoWheelLineCollision", &do_wheel_line_collision, true});
    out.push_back({0x001CDB70u, "CollideWheels", &collide_wheels, true});
}

}  // namespace b3native::hot
#endif
