// native_hot/manager.cpp -- native mode, owner K: the physics manager's update and the sphere / Soup16 mesh walk (see
// hot.h).
//   PhysicsManagerUpdate   0x1B8F00 CB3PhysicsManager::Update(float dt)
//   IntersectSphereSoup16  0x273070 GtIntersection::IntersectSphere(CGtSphere, const CGtPolygonSoup16&, cb, void*)
#if B3_NATIVE_MODE
#include "hot.h"

namespace b3native::hot {
namespace {

// ---------------------------------------------------------------------------------------------------------------
// CB3PhysicsManager::Update
constexpr gaddr kUpdate = 0x001B8F00u;
constexpr gaddr kGetIntervals = 0x001B4AB0u;
constexpr gaddr kAllowCollision = 0x001B4810u;
constexpr gaddr kNearMiss = 0x001B3EA0u;
constexpr gaddr kCollidePair = 0x001B7220u;
constexpr gaddr kQsort = 0x00125338u;
constexpr gaddr kEndCompare = 0x001B9820u;   // func_001B9820, the qsort comparator (a guest code address)
constexpr gaddr kCrashDirUpdate = 0x001B1CC0u;
constexpr gaddr kCrashDir = 0x0055E948u;
constexpr gaddr kImpact = 0x003DB450u;
constexpr gaddr kImpactCount = 0x0064D37Cu;

// manager layout (the unit's class)
constexpr std::uint32_t kBodies = 0x70;       // CB3ActiveBody[1224], 0x30 each
constexpr std::uint32_t kBody = 0x30;
constexpr std::uint32_t kEnds = 0xE5F0;       // interval ends, 8 each: key +0, body s16 +4, min flag u8 +6
constexpr std::uint32_t kNBodies = 0x1CB70;
constexpr std::uint32_t kNEnds = 0x1CB74;
constexpr std::uint32_t kCars = 0x1CB80, kCarSize = 0x4590;
constexpr std::uint32_t kAis = 0x256A0, kAiSize = 0x1580;
constexpr std::uint32_t kNets = 0x2C220, kNetSize = 0x1560;
constexpr std::uint32_t kProps = 0xC3900, kPropSize = 0x780;
constexpr std::uint32_t kParts = 0xD2900, kPartSize = 0x4E0;
constexpr std::uint32_t kAnys = 0xE6100;
constexpr std::uint32_t kNCars = 0xE6200, kNAis = 0xE6204, kNNets = 0xE6208, kNAnys = 0xE620C;
constexpr std::uint32_t kPairs = 0xE6210, kPairSize = 0x30;   // first body +0x24, second +0x28
constexpr std::uint32_t kNPairs = 0xE9210;
constexpr std::uint32_t kPartMask = 0xE9218, kPropMask = 0xE9220;
constexpr std::uint32_t kManagerSize = 0xE9228;

[[gnu::always_inline]] inline std::int32_t rd_i32(const std::uint8_t* p) { std::int32_t v; std::memcpy(&v, p, 4); return v; }
[[gnu::always_inline]] inline std::uint32_t rd_u32(const std::uint8_t* p) { std::uint32_t v; std::memcpy(&v, p, 4); return v; }
[[gnu::always_inline]] inline std::uint64_t rd_u64(const std::uint8_t* p) { std::uint64_t v; std::memcpy(&v, p, 8); return v; }
[[gnu::always_inline]] inline float rd_f(const std::uint8_t* p) { float v; std::memcpy(&v, p, 4); return v; }
[[gnu::always_inline]] inline std::int16_t rd_i16(const std::uint8_t* p) { std::int16_t v; std::memcpy(&v, p, 2); return v; }
[[gnu::always_inline]] inline void wr_u32(std::uint8_t* p, std::uint32_t v) { std::memcpy(p, &v, 4); }
// a virtual function's address (vptr at +0, slot offset as the decomp's vfunc_XX)
[[gnu::always_inline]] inline gaddr vfn(gaddr obj, std::uint32_t slot) { return ldw(ldw(obj) + slot); }

// 0x1B8F00: a0 = this, f12 = dt
void physics_manager_update(const CallArgs& a, CallResult& r, HookEntry next) {
    (void)r;
    (void)next;
    const b3host::detail::IncomingScope incoming(*b3host::host_thread(), a);   // as native_entry: callees see these
    const gaddr self = arg(a, 0);
    const float dt = farg(a, 0);
    auto* m = static_cast<std::uint8_t*>(b3host::host_pointer(self, kManagerSize));
    if (!m) [[unlikely]] b3host::fatal("native_hot: CB3PhysicsManager outside guest RAM");
    const gaddr bodies = self + kBodies;
    std::uint8_t* const mb = m + kBodies;

    // the bodies' intervals
    for (std::int32_t i = 0; i < rd_i32(m + kNBodies); ++i)
        if (static_cast<std::int8_t>(mb[kBody * std::uint32_t(i)]) != 5)
            b3host::call_guest<void>(kGetIntervals, self, bodies + kBody * std::uint32_t(i));
    // each end's key: the x of its body's min or max
    for (std::int32_t i = 0; i < rd_i32(m + kNEnds); ++i) {
        std::uint8_t* e = m + kEnds + 8u * std::uint32_t(i);
        const std::uint8_t* b = mb + std::ptrdiff_t(kBody) * rd_i16(e + 4);
        std::memcpy(e, b + (e[6] ? 0x10 : 0x20), 4);
    }
    b3host::call_guest<void>(kQsort, self + kEnds, static_cast<std::uint32_t>(rd_i32(m + kNEnds)), 8u, kEndCompare);
    wr_u32(m + kNPairs, 0);
    // the sweep: z / y overlap of each min end against the open intervals, the pairs queued (at most 0x100)
    std::int16_t active[2448 + 16];
    std::int32_t n = 0;
    for (std::int32_t i = 0; i < rd_i32(m + kNEnds); ++i) {
        const std::uint8_t* e = m + kEnds + 8u * std::uint32_t(i);
        if (e[6]) {
            for (std::int32_t j = 0; j < n; ++j) {
                const std::int32_t ia = rd_i16(e + 4);
                const std::int32_t ib = active[j];
                const std::uint8_t* A = mb + std::ptrdiff_t(kBody) * ia;
                const std::uint8_t* B = mb + std::ptrdiff_t(kBody) * ib;
                if (!(rd_f(A + 0x28) > rd_f(B + 0x18))) continue;
                if (!(rd_f(A + 0x18) < rd_f(B + 0x28))) continue;
                const gaddr ga = bodies + std::uint32_t(kBody * ia), gb = bodies + std::uint32_t(kBody * ib);
                if (b3host::call_guest<int>(kAllowCollision, self, ga, gb) == 0) continue;
                if (!(rd_f(A + 0x24) > rd_f(B + 0x14))) continue;
                if (rd_f(A + 0x14) < rd_f(B + 0x24)) {
                    const std::int32_t cnt = rd_i32(m + kNPairs);
                    if (cnt < 0x100) {
                        const std::int32_t hi = ia > ib ? ia : ib, lo = ia < ib ? ia : ib;
                        std::uint8_t* p = m + kPairs + kPairSize * std::uint32_t(cnt);
                        wr_u32(p + 0x28, bodies + std::uint32_t(kBody * hi));
                        wr_u32(p + 0x24, bodies + std::uint32_t(kBody * lo));
                        wr_u32(m + kNPairs, std::uint32_t(cnt + 1));
                    }
                }
            }
            active[n++] = rd_i16(e + 4);
        } else {
            const std::int16_t id = rd_i16(e + 4);
            std::int32_t j;
            for (j = 0; j < n; ++j)
                if (id == active[j]) break;
            for (; j < n - 1; ++j) active[j] = active[j + 1];
            n = n - 1;
        }
    }
    // the bodies' vehicles: vfunc_18, field_211 cleared
    for (std::int32_t i = 0; i < rd_i32(m + kNBodies); ++i) {
        const std::uint8_t* A = mb + kBody * std::uint32_t(i);
        const std::int8_t t = static_cast<std::int8_t>(A[0]);
        if (static_cast<std::uint32_t>(std::int32_t(t)) >= 3u && t != 4 && t != 6 && t != 7) continue;
        const gaddr veh = rd_u32(A + 0xC);
        if ((*gp<std::uint8_t>(veh + 0x20E) == 0 || static_cast<std::int8_t>(A[0]) == 7) && A[1] == 0)
            b3host::call_guest<void>(vfn(veh, 0x18), veh);
        *gp<std::uint8_t>(rd_u32(A + 0xC) + 0x211) = 0;
    }
    for (std::int32_t i = 0; i < rd_i32(m + kNPairs); ++i)
        b3host::call_guest<void>(kCollidePair, self, self + kPairs + kPairSize * std::uint32_t(i));
    for (std::int32_t i = 0; i < rd_i32(m + kNCars); ++i) m[kCars + kCarSize * std::uint32_t(i) + 0x1353] = 0;
    for (std::int32_t i = 0; i < rd_i32(m + kNAis); ++i) m[kAis + kAiSize * std::uint32_t(i) + 0x1353] = 0;
    for (std::int32_t i = 0; i < rd_i32(m + kNNets); ++i) m[kNets + kNetSize * std::uint32_t(i) + 0x1353] = 0;
    for (std::int32_t i = 0; i < rd_i32(m + kNAnys); ++i) *gp<std::uint8_t>(rd_u32(m + kAnys + 4u * std::uint32_t(i)) + 0x1353) = 0;
    b3host::call_guest<void>(kNearMiss, self);
    b3host::call_guest<void>(kCrashDirUpdate, kCrashDir, dt);
    for (std::int32_t i = 0; i < rd_i32(m + kNCars); ++i) {
        const gaddr o = self + kCars + kCarSize * std::uint32_t(i);
        b3host::call_guest<void>(vfn(o, 8), o, dt);
    }
    for (std::int32_t i = 0; i < rd_i32(m + kNAis); ++i) {
        const gaddr o = self + kAis + kAiSize * std::uint32_t(i);
        b3host::call_guest<void>(vfn(o, 8), o, dt);
    }
    for (std::int32_t i = 0; i < rd_i32(m + kNNets); ++i) {
        const gaddr o = self + kNets + kNetSize * std::uint32_t(i);
        b3host::call_guest<void>(vfn(o, 8), o, dt);
    }
    for (std::int32_t i = 0; i < rd_i32(m + kNAnys); ++i) {
        const gaddr o = rd_u32(m + kAnys + 4u * std::uint32_t(i));
        b3host::call_guest<void>(vfn(o, 8), o, dt);
    }
    for (std::uint32_t i = 0; i < 32; ++i)
        if ((rd_u64(m + kPropMask) >> i) & 1u) {
            const gaddr o = self + kProps + kPropSize * i;
            b3host::call_guest<void>(vfn(o, 8), o, dt);
        }
    for (std::uint32_t i = 0; i < 64; ++i)
        if ((rd_u64(m + kPartMask) >> i) & 1u) {
            const gaddr o = self + kParts + kPartSize * i;
            b3host::call_guest<void>(vfn(o, 8), o, dt);
        }
    // the vehicles' deform impacts
    for (std::int32_t i = 0; i < static_cast<std::int32_t>(ldw(kImpactCount)); ++i) {
        const gaddr v = rd_u32(mb + kBody * std::uint32_t(i) + 0xC);
        const std::uint8_t* vp = static_cast<const std::uint8_t*>(b3host::host_pointer(v, 0x13F8));
        if (!vp) [[unlikely]] b3host::fatal("native_hot: CB3VehiclePhysics outside guest RAM");
        if (vp[0x212] && rd_i32(vp + 0x198) == 1 && vp[0x210]) {
            const gaddr p = rd_u32(vp + 0x13F4);
            const std::int32_t sw = static_cast<std::int32_t>(ldw(p + 0x1914));
            const std::int32_t t = sw == 0 ? 2 : sw == 2 ? 1 : 0;
            const gaddr cc4 = rd_u32(vp + 0xCC4);
            const std::uint64_t mask = rd_u64(gp<std::uint8_t>(p + 0x1960));
            b3host::call_guest<void>(kImpact, cc4 + 0x300u, v, rd_u32(vp + 0xCC0), cc4, mask, 12, t, 1, v + 0x160u,
                                     v + 0x170u, 0, rd_f(vp + 0x194));
            *gp<std::uint8_t>(rd_u32(vp + 0xCC4) + 0x344) = 1;
        } else {
            *gp<std::uint8_t>(rd_u32(vp + 0xCC4) + 0x344) = 0;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// GtIntersection::IntersectSphere (Soup16)
constexpr gaddr kSphereSoup = 0x00273070u;
constexpr gaddr kVu0Image = 0x004787D0u;
constexpr std::uint32_t kEntryFirst = 5u;    // vcallms 0x28: a polygon's first triangle (0, 1, 2), raw vertices
constexpr std::uint32_t kEntrySecond = 0u;   // vcallms 0x0: a quad's second triangle (2, 1, 3)

// one u16 vertex as the qmtc2 image: X, Y, Z in lanes 0..2 (zero-extended), lane 3 zero
[[gnu::always_inline]] inline u_long128 raw_vertex(gaddr verts, std::uint32_t idx) {
    const auto* p = static_cast<const std::uint8_t*>(b3host::host_pointer(verts + 6u * idx, 6));
    if (!p) [[unlikely]] b3host::fatal("native_hot: Soup16 vertex outside guest RAM");
    std::uint16_t xyz[3];
    std::memcpy(xyz, p, 6);
    u_long128 q;
    q.w[0] = xyz[0];
    q.w[1] = xyz[1];
    q.w[2] = xyz[2];
    q.w[3] = 0;
    return q;
}

// 0x273070 func_00273070(CGtSphere sphere, const CGtPolygonSoup16& soup, cb, void* data): a0 = the sphere's copy, a1 =
// &soup, a2 = the callback (guest code address), a3 = data. 1 when anything was hit; 0 also when a callback says stop.
void intersect_sphere_soup16(const CallArgs& a, CallResult& r, HookEntry next) {
    if (vu0_current_code() != kVu0Image) { next(a, r); return; }   // the upload path (DMA waits): the generated function
    const b3host::detail::IncomingScope incoming(*b3host::host_thread(), a);
    const gaddr cb = arg(a, 2), data = arg(a, 3);
    u_long128 sphere;
    std::memcpy(&sphere, gp<u_long128>(arg(a, 0)), 16);
    const auto* soup = static_cast<const std::uint8_t*>(b3host::host_pointer(arg(a, 1), 16));
    if (!soup) [[unlikely]] b3host::fatal("native_hot: Soup16 outside guest RAM");
    const gaddr polys = rd_u32(soup), verts = rd_u32(soup + 4);
    const float ox = float(static_cast<std::int8_t>(soup[0xA]));
    const float oy = float(static_cast<std::int8_t>(soup[0xB]));
    const float oz = float(static_cast<std::int8_t>(soup[0xC]));
    const std::uint32_t psize = soup[0xD];
    const std::uint32_t len = psize * soup[0xE];
    const float w = from_q(sphere).w;
    const float r2 = w * w;
    const u_long128 rsq = to_q(V4{r2, r2, r2, 0.0f});
    const u_long128 shift = to_q(V4{ox * 500.0f, oy * 500.0f, oz * 500.0f, 500.0f / 32768.0f});
    if (len == 0) { ret_int(r, 0); return; }
    const auto* pb = static_cast<const std::uint8_t*>(b3host::host_pointer(polys, len));
    if (!pb) [[unlikely]] b3host::fatal("native_hot: Soup16 polygons outside guest RAM");
    // the result local (zero-initialised as the generated one): normal +0x10, vertices +0x20 / +0x30 / +0x40, polygon
    // +0x60, triangle +0x64, vertex array +0x68 (0x70 bytes)
    alignas(16) std::uint8_t res[0x70] = {};
    b3asm::State& s = b3asm::state();
    std::int32_t any = 0;
    std::uint32_t tri = 0, off = 0;
    while (off < len) {
        const std::uint8_t* p = pb + off;
        s.vf[2] = sphere;
        s.vf[3] = rsq;
        s.vf[1] = shift;
        if (tri == 0) {
            s.vf[4] = raw_vertex(verts, p[0]);
            s.vf[5] = raw_vertex(verts, p[1]);
            s.vf[6] = raw_vertex(verts, p[2]);
            b3asm::vcallms(s, kEntryFirst);
        } else {
            std::memcpy(&s.vf[4], res + 0x40, 16);
            std::memcpy(&s.vf[5], res + 0x30, 16);
            s.vf[6] = raw_vertex(verts, p[3]);
            b3asm::vcallms(s, kEntrySecond);
        }
        const std::uint32_t hit = b3asm::cfc2_vi(s, 1);
        std::memcpy(res + 0x10, &s.vf[8], 16);
        std::memcpy(res + 0x20, &s.vf[4], 16);
        std::memcpy(res + 0x30, &s.vf[5], 16);
        std::memcpy(res + 0x40, &s.vf[6], 16);
        if (hit & 0xFFFFu) {
            wr_u32(res + 0x60, polys + off);
            wr_u32(res + 0x64, tri);
            wr_u32(res + 0x68, verts);
            bool go;
            {
                b3host::GuestStackFrame f(sizeof res);
                std::memcpy(gp<std::uint8_t[sizeof res]>(f.addr()), res, sizeof res);
                go = (b3host::call_guest<bool>(cb, f.addr(), data));
            }
            if (!go) { ret_int(r, 0); return; }
            any = 1;
        }
        if (p[3] < 0xFFu && tri == 0) {
            tri = 1;
        } else {
            off += psize;
            tri = 0;
        }
    }
    ret_int(r, any);
}

}  // namespace

// worldsphere.cpp: this native's entry, so a caller that runs the walk inline can ask hot_direct_row whether it is what
// dispatch would run at 0x273070
NativeFn sphere_soup16_native() { return &intersect_sphere_soup16; }

void register_manager(std::vector<Fn>& out) {
    out.push_back({kUpdate, "PhysicsManagerUpdate", &physics_manager_update, false});   // not in "all": x0.96 under B3NM_FLOATS (PC)
    out.push_back({kSphereSoup, "IntersectSphere", &intersect_sphere_soup16, true});
}

}  // namespace b3native::hot
#endif
