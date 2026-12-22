// native_hot/world.cpp -- native mode, owner K: the world-triangle cache and its polygon clipping (see hot.h).
//   CacheWorldTriangle     0x1C6210 func_001C6210(self, tri, key, out): one triangle of CacheWorldTriangles
//   ClipPolyToAABB         0x2BEDC0 func_002BEDC0(out, unused, box, in): a triangle clipped to a box, X then Z then Y
//   ClipPolyBy2AxisPlanes  0x2BEEB0 func_002BEEB0(out, in, n, axis; f12 lo, f13 hi): one slab
//   GetIntervals           0x1B4AB0 CB3PhysicsManager::GetIntervals(CB3ActiveBody*): an oriented box's AABB
#if B3_NATIVE_MODE
#include "hot.h"

namespace b3native::hot {
namespace {

constexpr gaddr kCrashMode = 0x00131E40u;   // func_00131E40(&D_004EE040)
constexpr gaddr kGame = 0x004EE040u;
constexpr gaddr kClipAabb = 0x002BEDC0u;
constexpr gaddr kClipSlab = 0x002BEEB0u;

// a host pointer to `bytes` guest bytes (fatal outside RAM / scratchpad, as the generated access)
[[gnu::always_inline]] inline std::uint8_t* hp(gaddr a, std::uint32_t bytes) {
    void* p = b3host::host_pointer(a, bytes);
    if (!p) [[unlikely]] b3host::fatal("native_hot: guest access outside RAM / scratchpad");
    return static_cast<std::uint8_t*>(p);
}
[[gnu::always_inline]] inline float rf(const std::uint8_t* p, unsigned off) { float f; std::memcpy(&f, p + off, 4); return f; }
[[gnu::always_inline]] inline void wf(std::uint8_t* p, unsigned off, float f) { std::memcpy(p + off, &f, 4); }
[[gnu::always_inline]] inline V4 rv(const std::uint8_t* p) { V4 v; std::memcpy(&v, p, 16); return v; }
[[gnu::always_inline]] inline void wv(std::uint8_t* p, const V4& v) { std::memcpy(p, &v, 16); }

// ---- the PS2's chopped arithmetic ----
// binary64 -> binary32 toward zero; below 2^-126 the signed zero, overflow the signed max float
[[gnu::always_inline]] inline float chop(double d) {
    const float f = static_cast<float>(d);
    std::uint32_t b = std::bit_cast<std::uint32_t>(f);
    if (std::fabs(static_cast<double>(f)) > std::fabs(d)) [[unlikely]] --b;   // rounded away from zero: one ulp back
    const std::uint32_t e = b & 0x7F800000u;
    if (e == 0) [[unlikely]] b &= 0x80000000u;
    else if (e == 0x7F800000u) [[unlikely]] b = (b & 0x80000000u) | 0x7F7FFFFFu;
    return std::bit_cast<float>(b);
}
#if defined(B3NM_FLOATS) && B3NM_FLOATS
// B3NM_FLOATS: the game thread computes in round toward zero with flush to zero (b3host/fenv.h), so a plain binary32
// operation is the chopped one (an underflow the signed zero, an overflow the signed max float)
[[gnu::always_inline]] inline float fadd(float a, float b) { return a + b; }
[[gnu::always_inline]] inline float fsub(float a, float b) { return a - b; }
[[gnu::always_inline]] inline float fmul(float a, float b) { return a * b; }
#else
[[gnu::always_inline]] inline float fadd(float a, float b) { return chop(double(a) + double(b)); }
[[gnu::always_inline]] inline float fsub(float a, float b) { return chop(double(a) - double(b)); }
[[gnu::always_inline]] inline float fmul(float a, float b) { return chop(double(a) * double(b)); }
#endif

// the PS2's division: a zero divisor gives the signed max float (no Inf / NaN)
[[gnu::always_inline]] inline float ee_div(float a, float b) {
    if (b == 0.0f) [[unlikely]] {
        const std::uint32_t s = (std::bit_cast<std::uint32_t>(a) ^ std::bit_cast<std::uint32_t>(b)) & 0x80000000u;
        return std::bit_cast<float>(s | 0x7F7FFFFFu);
    }
    return a / b;
}

// VU min / max (vmini / vmax): a total order on the raw encodings (-0 below +0), as the reference model
[[gnu::always_inline]] inline std::int32_t okey(float f) {
    const std::int32_t b = std::bit_cast<std::int32_t>(f);
    return b ^ ((b >> 31) & 0x7FFFFFFF);
}
[[gnu::always_inline]] inline float vmin(float a, float b) { return okey(b) < okey(a) ? b : a; }
[[gnu::always_inline]] inline float vmax(float a, float b) { return okey(a) < okey(b) ? b : a; }

[[gnu::always_inline]] inline int classify(float v, float lo, float hi) { return v < lo ? 1 : (v > hi ? 2 : 0); }

// ClipPolyBy2AxisPlanes on byte arrays of quads (host pointers; in and out may be guest memory): the generated
// function's read / write order, so an overlap behaves the same.
inline int clip_slab(std::uint8_t* out, const std::uint8_t* in, int n, float lo, float hi, int axis) {
    const unsigned ax = 4u * unsigned(axis);
    int cnt = 0;
    int prev = classify(rf(in, unsigned(16 * n) + ax - 16u), lo, hi);
    for (int i = 0; i < n; ++i) {
        const std::uint8_t* pc = in + 16u * unsigned(i);
        const float v = rf(pc, ax);
        const int cur = classify(v, lo, hi);
        if (prev != cur) {
            const int j = i == 0 ? n - 1 : i - 1;
            const std::uint8_t* pp = in + 16u * unsigned(j);
            const float pv = rf(pp, ax);
            const float inv = ee_div(1.0f, fsub(v, pv));
            auto emit = [&](float bound) {
                const float t = fmul(inv, fsub(bound, pv));
                const float u = fsub(1.0f, t);
                const V4 c = rv(pc), p = rv(pp);
                V4 o;
                o.x = fadd(fmul(c.x, t), fmul(p.x, u));
                o.y = fadd(fmul(c.y, t), fmul(p.y, u));
                o.z = fadd(fmul(c.z, t), fmul(p.z, u));
                o.w = c.w;
                wv(out + 16u * unsigned(cnt++), o);
            };
            if (prev == 1) emit(lo);
            else if (prev == 2) emit(hi);
            if (cur == 1) emit(lo);
            else if (cur == 2) emit(hi);
        }
        if (cur == 0) {
            const V4 c = rv(pc);
            wv(out + 16u * unsigned(cnt++), c);
        }
        prev = cur;
    }
    return cnt;
}

// ClipPolyToAABB: the triangle `in` (3 quads) clipped by X into out, Z into tmp, Y into out. The slab bounds as the
// generated caller passes them: f12 = box->0x10 lane, f13 = box->0x00 lane (the callee's lo / hi).
inline int clip_aabb(std::uint8_t* out, const std::uint8_t* box, const std::uint8_t* in, unsigned& calls) {
    alignas(16) std::uint8_t tmp[32 * 16];
    calls = 1;
    int n = clip_slab(out, in, 3, rf(box, 0x10), rf(box, 0x00), 0);
    if (n < 3) return 0;
    calls = 2;
    n = clip_slab(tmp, out, n, rf(box, 0x18), rf(box, 0x08), 2);
    if (n < 3) return 0;
    calls = 3;
    n = clip_slab(out, tmp, n, rf(box, 0x14), rf(box, 0x04), 1);
    if (n < 3) return 0;
    return n;
}

// 0x2BEEB0 func_002BEEB0(out, in, n, axis; f12 lo, f13 hi): the clipped polygon's vertex count
void clip_poly_by_2_axis_planes(const CallArgs& a, CallResult& r, HookEntry next) {
    const gaddr out = arg(a, 0), in = arg(a, 1);
    const int n = iarg(a, 2), axis = iarg(a, 3);
    if (n <= 0 || n > 64 || static_cast<unsigned>(axis) > 3u) { next(a, r); return; }   // never seen: the generated function
    std::uint8_t* po = hp(out, 32u * unsigned(n));
    const std::uint8_t* pi = hp(in, 16u * unsigned(n));
    ret_int(r, clip_slab(po, pi, n, farg(a, 0), farg(a, 1), axis));
}

// 0x2BEDC0 func_002BEDC0(out, unused, box, in): the count (0 when fewer than 3 survive). Its ping-pong buffer is its
// own frame (dead): a host buffer here. out keeps the X pass when a later pass ends it, as in the generated function.
void clip_poly_to_aabb(const CallArgs& a, CallResult& r, HookEntry) {
    std::uint8_t* po = hp(arg(a, 0), 32u * 16u);
    const std::uint8_t* box = hp(arg(a, 2), 32u);
    const std::uint8_t* pi = hp(arg(a, 3), 48u);
    unsigned calls;
    const int n = clip_aabb(po, box, pi, calls);
    charge(calls * B3HOT_COST(kClipSlab));
    ret_int(r, n);
}

// func_00131E40(&D_004EE040) (CB3Game::IsCrashMode) inline: its own static cost charged, its virtual calls kept
// (dispatched, their costs charged by dispatch)
inline bool crash_mode() {
    charge(B3HOT_COST(kCrashMode));
    const gaddr st = ldw(kGame + 0x2DA48u);
    if (st == 0) return false;
    const gaddr gm = ldw(st + 0x1B4u);
    if (gm == 0) return false;
    auto vf = [gm](std::uint32_t slot) {
        std::int32_t v;   // crashmode.cpp: B3NATIVE_CRASHMODE on: a plain matched getter evaluated in place
        if (crashmode_mode() != 0 && getter_vcall(gm, slot, &v)) return v;
        return static_cast<std::int32_t>(call_regs(ldw(ldw(gm) + slot), {gm}).v0.w[0]);
    };
    if (vf(0x98u) == 6) return true;
    if (vf(0x9Cu) == 3) return true;
    if (vf(0x9Cu) == 4) return true;
    return vf(0x9Cu) == 5;
}

// 0x1C6210 func_001C6210(self, tri, key, out): tri = three vertices and the normal (0x30); out = the cache record
// (matrix 0x00..0x3F, sums 0x40 / 0x50 / 0x60, normal min / max 0x70 / 0x80, box 0xB0, counts 0xD0 / 0xD4, key 0xDC).
// The transformed corners and the clipped polygon are the generated function's guest-stack locals (dead): host here.
void cache_world_triangle(const CallArgs& a, CallResult&, HookEntry) {
    const gaddr self = arg(a, 0), tri = arg(a, 1), o = arg(a, 3);
    const std::uint32_t key = a.gpr[2].w[0] & 0xFFFFu;
    const std::uint8_t kb = static_cast<std::uint8_t>(key);
    if (crash_mode()) {
        if (kb == 0x26) return;
        const std::uint8_t* s = hp(self, 0x116A);
        const int cnt = static_cast<std::int8_t>(s[0x1169]);
        for (int i = 0; i < cnt; ++i)
            if (s[0x8D0 + 0xC0 * i] == 0x26) return;
    }
    std::uint8_t* ob = hp(o, 0xE0);
    const std::uint8_t* tb = hp(tri, 0x40);
    const V4 R = rv(ob), U = rv(ob + 0x10), A = rv(ob + 0x20), P = rv(ob + 0x30);
    alignas(16) V4 t[3];
    for (int i = 0; i < 3; ++i) {   // TransformPoint: ACC = R * v.x; += U * v.y; += A * v.z
        const V4 v = rv(tb + 16 * i);
        t[i].x = fadd(fadd(fadd(fmul(R.x, v.x), fmul(U.x, v.y)), fmul(A.x, v.z)), P.x);
        t[i].y = fadd(fadd(fadd(fmul(R.y, v.x), fmul(U.y, v.y)), fmul(A.y, v.z)), P.y);
        t[i].z = fadd(fadd(fadd(fmul(R.z, v.x), fmul(U.z, v.y)), fmul(A.z, v.z)), P.z);
        t[i].w = P.w;
    }
    const V4 nrm = rv(tb + 0x30);
    if (std::fabs(nrm.y) < 0.2f) {   // a steep triangle with a short edge (|dy| < 0.5, dx^2 + dz^2 < 0.2): dropped
        auto short_edge = [](const V4& p, const V4& q) {
            const float dy = fsub(p.y, q.y);
            if (std::fabs(dy) < 0.5f) {
                const float dx = fsub(p.x, q.x), dz = fsub(p.z, q.z);
                if (fadd(fmul(dx, dx), fmul(dz, dz)) < 0.2f) return true;
            }
            return false;
        };
        if (short_edge(t[0], t[1]) || short_edge(t[0], t[2]) || short_edge(t[1], t[2])) return;
    }
    alignas(16) V4 buf[32];
    unsigned calls;
    const int n = clip_aabb(reinterpret_cast<std::uint8_t*>(buf), ob + 0xB0, reinterpret_cast<const std::uint8_t*>(t), calls);
    charge(B3HOT_COST(kClipAabb) + calls * B3HOT_COST(kClipSlab));
    if (n < 3) return;
    const bool up = !(nrm.y <= 0.7f);
    float cx = buf[0].x, cy = buf[0].y, cz = buf[0].z;
    for (int i = 1; i < n; ++i) {
        cx = fadd(cx, buf[i].x);
        cy = fadd(cy, buf[i].y);
        cz = fadd(cz, buf[i].z);
    }
    const float s = ee_div(1.0f, static_cast<float>(n));
    cx = fmul(cx, s);
    cy = fmul(cy, s);
    cz = fmul(cz, s);
    if (!up) {
        for (unsigned l = 0; l < 3; ++l) {   // Min / Max (vmini / vmax .xyz; w kept)
            const float nl = l == 0 ? nrm.x : l == 1 ? nrm.y : nrm.z;
            const float mn = rf(ob, 0x70 + 4 * l), mx = rf(ob, 0x80 + 4 * l);
            wf(ob, 0x70 + 4 * l, vmin(mn, nl));
            wf(ob, 0x80 + 4 * l, vmax(mx, nl));
        }
        wf(ob, 0x40, fadd(rf(ob, 0x40), cx));
        wf(ob, 0x44, fadd(rf(ob, 0x44), cy));
        wf(ob, 0x48, fadd(rf(ob, 0x48), cz));
        std::uint32_t c;
        std::memcpy(&c, ob + 0xD0, 4);
        ++c;
        std::memcpy(ob + 0xD0, &c, 4);
    } else {
        if (!(cy <= 0.35f)) return;
        wf(ob, 0x60, fadd(rf(ob, 0x60), nrm.x));
        wf(ob, 0x64, fadd(rf(ob, 0x64), nrm.y));
        wf(ob, 0x68, fadd(rf(ob, 0x68), nrm.z));
        wf(ob, 0x50, fadd(rf(ob, 0x50), cx));
        wf(ob, 0x54, fadd(rf(ob, 0x54), cy));
        wf(ob, 0x58, fadd(rf(ob, 0x58), cz));
        std::uint32_t c;
        std::memcpy(&c, ob + 0xD4, 4);
        ++c;
        std::memcpy(ob + 0xD4, &c, 4);
    }
    if (ob[0xDC] == 0 || kb < ob[0xDC]) {   // the smallest key (by its first byte) kept, all 16 bits stored
        const std::uint16_t k16 = static_cast<std::uint16_t>(key);
        std::memcpy(ob + 0xDC, &k16, 2);
    }
}

// 0x1B4AB0 CB3PhysicsManager::GetIntervals(CB3ActiveBody* b): a0 = this (unused), a1 = b. b->0x4 = the matrix,
// b->0x8 = two extent vectors e0 / e1. Per axis k: the matrix column k times e0 and e1 lane-wise, min / max of the two,
// the lane sum (x + y) + z, into b->0x10 (min) / b->0x20 (max) lane k (0 + s, as vaddx from vf0)
inline void get_intervals_body(gaddr body) {
    std::uint8_t* b = hp(body, 0x30);
    gaddr mg, eg;
    std::memcpy(&mg, b + 4, 4);
    std::memcpy(&eg, b + 8, 4);
    const std::uint8_t* m = hp(mg, 0x40);
    const std::uint8_t* e = hp(eg, 0x20);
    const V4 R = rv(m), U = rv(m + 0x10), A = rv(m + 0x20), P = rv(m + 0x30);
    const V4 e0 = rv(e), e1 = rv(e + 0x10);
    V4 lo = rv(b + 0x10), hi = rv(b + 0x20);
    const float col[3][3] = {{R.x, U.x, A.x}, {R.y, U.y, A.y}, {R.z, U.z, A.z}};
    const float ea[3] = {e0.x, e0.y, e0.z}, eb[3] = {e1.x, e1.y, e1.z};
    float mn[3], mx[3];
    for (int k = 0; k < 3; ++k) {
        float n3[3], x3[3];
        for (int l = 0; l < 3; ++l) {
            const float pa = fmul(col[k][l], ea[l]), pb = fmul(col[k][l], eb[l]);
            n3[l] = vmin(pb, pa);   // Min(b, a)
            x3[l] = vmax(pb, pa);   // Max(b, a)
        }
        mn[k] = fadd(0.0f, fadd(fadd(n3[0], n3[1]), n3[2]));
        mx[k] = fadd(0.0f, fadd(fadd(x3[0], x3[1]), x3[2]));
    }
    lo.x = fadd(mn[0], P.x); lo.y = fadd(mn[1], P.y); lo.z = fadd(mn[2], P.z);
    hi.x = fadd(mx[0], P.x); hi.y = fadd(mx[1], P.y); hi.z = fadd(mx[2], P.z);
    wv(b + 0x10, lo);
    wv(b + 0x20, hi);
}
void get_intervals(const CallArgs& a, CallResult&, HookEntry) { get_intervals_body(arg(a, 1)); }

// TransformPoint(m, v): ACC = R * v.x; += U * v.y; += A * v.z; result = ACC + P * 1 (w = P.w)
[[gnu::always_inline]] inline V4 xform_point(const V4& R, const V4& U, const V4& A, const V4& P, const V4& v) {
    V4 t;
    t.x = fadd(fadd(fadd(fmul(R.x, v.x), fmul(U.x, v.y)), fmul(A.x, v.z)), P.x);
    t.y = fadd(fadd(fadd(fmul(R.y, v.x), fmul(U.y, v.y)), fmul(A.y, v.z)), P.y);
    t.z = fadd(fadd(fadd(fmul(R.z, v.x), fmul(U.z, v.y)), fmul(A.z, v.z)), P.z);
    t.w = P.w;
    return t;
}
// TransformVector(m, v): ACC = R * v.x; += U * v.y; result = ACC + A * v.z (w = A.w)
[[gnu::always_inline]] inline V4 xform_vector(const V4& R, const V4& U, const V4& A, const V4& v) {
    V4 t;
    t.x = fadd(fadd(fmul(R.x, v.x), fmul(U.x, v.y)), fmul(A.x, v.z));
    t.y = fadd(fadd(fmul(R.y, v.x), fmul(U.y, v.y)), fmul(A.y, v.z));
    t.z = fadd(fadd(fmul(R.z, v.x), fmul(U.z, v.y)), fmul(A.z, v.z));
    t.w = A.w;
    return t;
}

// 0x2F2E70 func_002F2E70(box, b, c, mesh, outAvg, outNormal, outId, outMin; stack sp+0 outMax, sp+8 outT): a body's
// mesh (mesh->0 triangles of 0x40: three corners and the face normal at 0x30; mesh->8 the u16 ids) taken into the box's
// frame by c, each triangle clipped to the box (ClipPolyToAABB: the native body, its calls charged)
void collide_mesh_box(const CallArgs& a, CallResult& r, HookEntry) {
    const std::uint8_t* box = hp(arg(a, 0), 0x40);
    const std::uint8_t* mb = hp(arg(a, 1), 0x40);
    const std::uint8_t* mc = hp(arg(a, 2), 0x40);
    const std::uint8_t* mesh = hp(arg(a, 3), 12);
    const gaddr out_avg = arg(a, 4), out_normal = arg(a, 5), out_id = arg(a, 6), out_min = arg(a, 7);
    const gaddr out_max = ldw(a.sp + 0), out_t = ldw(a.sp + 8);
    std::int32_t ntri;
    gaddr tris, ids;
    std::memcpy(&ntri, mesh, 4);
    std::memcpy(&tris, mesh + 4, 4);
    std::memcpy(&ids, mesh + 8, 4);
    const V4 bR = rv(mb), bU = rv(mb + 0x10), bA = rv(mb + 0x20), bP = rv(mb + 0x30);
    const V4 cR = rv(mc), cU = rv(mc + 0x10), cA = rv(mc + 0x20), cP = rv(mc + 0x30);
    V4 mn = ldv(0x004C4020u), mx = ldv(0x004C4030u);
    V4 sum_pos{0, 0, 0, 0}, sum_n{0, 0, 0, 0};
    stv(out_t, V4{0, 0, 0, ldf(out_t + 12)});   // outT->Zero(): xyz only
    bool found = false;
    int count = 0;
    unsigned clips = 0, slabs = 0;
    const std::uint8_t* tb = ntri > 0 ? hp(tris, 0x40u * unsigned(ntri)) : nullptr;
    for (int j = 0; j < ntri; ++j) {
        const std::uint8_t* tri = tb + 0x40 * j;
        alignas(16) V4 in[3];
        for (int k = 0; k < 3; ++k) in[k] = xform_point(cR, cU, cA, cP, rv(tri + 16 * k));
        alignas(16) V4 poly[32];
        unsigned calls;
        const int n = clip_aabb(reinterpret_cast<std::uint8_t*>(poly), box, reinterpret_cast<const std::uint8_t*>(in), calls);
        ++clips;
        slabs += calls;
        if (n < 3) continue;
        found = true;
        V4 s = poly[0];
        const V4 fn = rv(tri + 0x30);
        sum_n.x = fadd(sum_n.x, fn.x);
        sum_n.y = fadd(sum_n.y, fn.y);
        sum_n.z = fadd(sum_n.z, fn.z);
        for (int k = 1; k < n; ++k) {
            mn.x = vmin(mn.x, poly[k].x); mn.y = vmin(mn.y, poly[k].y); mn.z = vmin(mn.z, poly[k].z);
            mx.x = vmax(mx.x, poly[k].x); mx.y = vmax(mx.y, poly[k].y); mx.z = vmax(mx.z, poly[k].z);
            s.x = fadd(s.x, poly[k].x);
            s.y = fadd(s.y, poly[k].y);
            s.z = fadd(s.z, poly[k].z);
        }
        const float inv = b3fp::div(1.0f, static_cast<float>(n));
        s.x = fmul(s.x, inv);
        s.y = fmul(s.y, inv);
        s.z = fmul(s.z, inv);
        const V4 p = xform_point(bR, bU, bA, bP, s);
        sum_pos.x = fadd(sum_pos.x, p.x);
        sum_pos.y = fadd(sum_pos.y, p.y);
        sum_pos.z = fadd(sum_pos.z, p.z);
        ++count;
        std::uint16_t id;
        std::memcpy(&id, hp(ids + 2u * unsigned(j), 2), 2);
        std::memcpy(hp(out_id, 2), &id, 2);
    }
    charge(clips * B3HOT_COST(kClipAabb) + slabs * B3HOT_COST(kClipSlab));
    if (!found) { ret_int(r, 0); return; }
    if (out_min) stv(out_min, mn);
    if (out_max) stv(out_max, mx);
    // IsEffectivelyZero: (x*x + y*y) + 1 * z*z < 2^-32
    const float sq = fadd(fadd(fmul(sum_n.x, sum_n.x), fmul(sum_n.y, sum_n.y)), fmul(1.0f, fmul(sum_n.z, sum_n.z)));
    if (sq < 2.3283064e-10f) { ret_int(r, 0); return; }
    const float q = b3vu::q_rsqrt(1.0f, sq);
    const V4 nrm{fmul(sum_n.x, q), fmul(sum_n.y, q), fmul(sum_n.z, q), sum_n.w};
    stv(out_normal, nrm);
    const float ic = b3fp::div(1.0f, static_cast<float>(count));
    const V4 avg{fmul(sum_pos.x, ic), fmul(sum_pos.y, ic), fmul(sum_pos.z, ic), sum_pos.w};
    stv(out_avg, avg);
    const V4 n2 = xform_vector(cR, cU, cA, nrm);
    const V4 p = xform_point(cR, cU, cA, cP, avg);
    const V4 lo = rv(box), hi = rv(box + 0x10);   // mRight (min) / mUp (max)
    float l[3], h[3];
    const float nv[3] = {n2.x, n2.y, n2.z}, pv[3] = {p.x, p.y, p.z};
    const float lov[3] = {lo.x, lo.y, lo.z}, hiv[3] = {hi.x, hi.y, hi.z};
    for (int k = 0; k < 3; ++k) {
        if (nv[k] < 0.0f) {
            h[k] = fsub(0.0f, nv[k]);
            l[k] = fsub(lov[k], pv[k]);
        } else {
            l[k] = fsub(pv[k], hiv[k]);
            h[k] = nv[k];
        }
    }
    float t;
    if (fmul(l[0], h[1]) < fmul(l[1], h[0])) {
        t = fmul(l[0], h[2]) < fmul(l[2], h[0]) ? b3fp::div(l[0], h[0]) : b3fp::div(l[2], h[2]);
    } else {
        t = fmul(l[1], h[2]) < fmul(l[2], h[1]) ? b3fp::div(l[1], h[1]) : b3fp::div(l[2], h[2]);
    }
    const float tmin = ldf(0x004E068Cu);
    if (t < tmin) t = tmin;
    stv(out_t, V4{fmul(nrm.x, t), fmul(nrm.y, t), fmul(nrm.z, t), nrm.w});
    ret_int(r, 1);
}

}  // namespace

// pmu.cpp: GetIntervals' entry (for hot_direct_row) and its body on one CB3ActiveBody
NativeFn get_intervals_native() { return &get_intervals; }
void get_intervals_on(gaddr body) { get_intervals_body(body); }

void register_world(std::vector<Fn>& out) {
    out.push_back({0x002F2E70u, "CollideMeshBox", &collide_mesh_box, true});
    out.push_back({0x001C6210u, "CacheWorldTriangle", &cache_world_triangle, true});
    out.push_back({kClipAabb, "ClipPolyToAABB", &clip_poly_to_aabb, true});
    out.push_back({kClipSlab, "ClipPolyBy2AxisPlanes", &clip_poly_by_2_axis_planes, true});
    out.push_back({0x001B4AB0u, "GetIntervals", &get_intervals, true});
}

}  // namespace b3native::hot
#endif
