// native_hot/sphere16.cpp -- native mode, CRASH-P SPHERE16: IntersectSphere16 (func_00273070,
// GtIntersection::IntersectSphere(CGtSphere, const CGtPolygonSoup16&, cb, void*): a sphere against a u16 polygon soup's
// triangles)
//   1: the walk below. Per triangle, when the kernels a launch would run are the native eboot's own lazy
//      B3_VU0_SPEC_CHECK, image 004787D0 in micro memory): the hit test inline (gen/native/vu0/vu0_sphere16_gen.h,
//      tools/native/vu0_sphere16.py: the lazy kernel's statements on a local register image, its vf8 / vf24 / Q stores
//      dropped), no launch machinery, no State traffic. Otherwise (another kernel, B3NM_VU0_LAZY=2, a build without
//      B3NM_VU0B): the launch per triangle as manager.cpp does it (platform::vu0_sphere_launch, else b3asm::vcallms).
//   2: the whole-RAM shadow check
//   0 (unset): off
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "platform_vu0.h"
#include "vu0_aot_rt.h"
#include "../../../gen/native/vu0/vu0_sphere16_gen.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace b3native::hot {
namespace {

constexpr gaddr kSoup16 = 0x00273070u;
constexpr gaddr kVu0Image = 0x004787D0u;
constexpr std::uint32_t kEntryFirst = 5u;    // vcallms 0x28: a polygon's first triangle (0, 1, 2), raw vertices
constexpr std::uint32_t kEntrySecond = 0u;   // vcallms 0x0: a quad's second triangle (2, 1, 3)

#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif
#if defined(B3NATIVE_VU0_SPHERE16_HIT) && B3NATIVE_VU0_SPHERE16_HIT
constexpr bool kHaveHit = true;
#else
constexpr bool kHaveHit = false;
#endif

shadow::Counts g_c{"SPHERE16", "SPHERE16", "dataflow/upload/-/-/-", &sphere16_mode};
int g_ref = 0;   // >0: inside a check's generated run (a nested call runs the generated function)
unsigned g_every = 256;

struct Stats {
    std::uint64_t walks_inline = 0, walks_launched = 0, tris_inline = 0, tris_launched = 0, hits = 0, callbacks = 0, stopped = 0,
                  kernels = 0, cross = 0, cross_bad = 0;
};
Stats g_st;

[[gnu::always_inline]] inline std::uint32_t rd_u32(const std::uint8_t* p) { std::uint32_t v; std::memcpy(&v, p, 4); return v; }
[[gnu::always_inline]] inline void wr_u32(std::uint8_t* p, std::uint32_t v) { std::memcpy(p, &v, 4); }

// one u16 vertex as the qmtc2 image: X, Y, Z in lanes 0..2 (zero-extended), lane 3 zero (manager.cpp raw_vertex)
[[gnu::always_inline]] inline u_long128 raw_vertex(const std::uint8_t* vb, gaddr verts, std::uint32_t idx) {
    const std::uint8_t* p = vb ? vb + 6u * idx : static_cast<const std::uint8_t*>(b3host::host_pointer(verts + 6u * idx, 6));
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

// the hit tests' register image (vf1-6 read, vf4-6 / vi1 written)
struct HitSt {
    u_long128 vf[7];
    std::uint16_t vi[2];
};

// a launch's inputs (vf4-6 as the EE loads them) and entry
struct Tri {
    u_long128 v4, v5, v6;
    std::uint32_t entry;
};

// the walk's constants and the kernels a launch runs now
struct Ctx {
    u_long128 sphere, rsq, shift;
    platform::Vu0KernelFn k5 = nullptr, k0 = nullptr;
    bool fast = false;
};

// the kernels the launches would run, when both are the lazy / native ones the hit tests were made from
void pick_kernels(Ctx& c) {
    c.k5 = c.k0 = nullptr;
    c.fast = false;
    if (!kHaveHit) return;
    c.k5 = platform::vu0_sphere_kernel(kEntryFirst);
    c.k0 = platform::vu0_sphere_kernel(kEntrySecond);
    c.fast = c.k5 != nullptr && c.k0 != nullptr;
}

// the inline hit test of one triangle: vi1 (the hit) and the pairs; h.vf[4..6] the kernel's vf4-6 afterwards
[[gnu::always_inline]] inline unsigned hit_test(HitSt& h, std::uint32_t entry) {
#if defined(B3NATIVE_VU0_SPHERE16_HIT) && B3NATIVE_VU0_SPHERE16_HIT
    return entry == kEntryFirst ? vu0native::hit_004787D0_5(h) : vu0native::hit_004787D0_0(h);
#else
    (void)h;
    (void)entry;
    return 0u;
#endif
}

// the real kernel on the State for one triangle, its registers loaded as the EE loads them (no counting: the triangle
// was)
inline void run_kernel(const Ctx& c, b3asm::State& s, const Tri& t) {
    s.vf[2] = c.sphere;
    s.vf[3] = c.rsq;
    s.vf[1] = c.shift;
    s.vf[4] = t.v4;
    s.vf[5] = t.v5;
    s.vf[6] = t.v6;
    (t.entry == kEntryFirst ? c.k5 : c.k0)(s, platform::vu0_core(), reinterpret_cast<std::uint32_t*>(platform::vu0_data_bytes()));
    ++g_st.kernels;
}

// the inline triangles since the State was last exact: the last one, and the last entry-0 one (vf24)
struct Pending {
    Tri last, last0;
    bool have_last = false, have_last0 = false;
};

// the State as the launches so far leave it (nothing pending afterwards)
inline void settle(const Ctx& c, b3asm::State& s, Pending& p) {
    if (!p.have_last) return;
    if (p.have_last0 && p.last.entry != kEntrySecond) run_kernel(c, s, p.last0);
    run_kernel(c, s, p.last);
    p.have_last = p.have_last0 = false;
}

// the launch counters as Vu0Unit::call counts the inline triangles (caller pc 0: b3asm::vcallms's)
struct Counted {
    std::uint64_t n5 = 0, p5 = 0, n0 = 0, p0 = 0;
    void flush() {
        if (n5) platform::vu0_account(kEntryFirst, n5, p5);
        if (n0) platform::vu0_account(kEntrySecond, n0, p0);
        n5 = p5 = n0 = p0 = 0;
    }
};

// =2: an inline hit test against the real kernel on a scratch State (its own frame: the State is ~1.3 KB)
[[gnu::noinline]] void cross_check(const Ctx& c, const Tri& t, const HitSt& h, unsigned pairs) {
    b3asm::State x;
    x.vf[2] = c.sphere;
    x.vf[3] = c.rsq;
    x.vf[1] = c.shift;
    x.vf[4] = t.v4;
    x.vf[5] = t.v5;
    x.vf[6] = t.v6;
    const unsigned n = (t.entry == kEntryFirst ? c.k5 : c.k0)(x, platform::vu0_core(), reinterpret_cast<std::uint32_t*>(platform::vu0_data_bytes()));
    ++g_st.cross;
    const bool bad = n != pairs || x.vi[1] != h.vi[1] || std::memcmp(&x.vf[4], &h.vf[4], 48) != 0;
    if (bad && g_st.cross_bad++ < 12)
        std::printf("[b3native] SPHERE16 cross-check: entry %u triangle differs: pairs %u / %u, vi1 %u / %u, vf4 %08X %08X %08X / %08X "
                    "%08X %08X, vf6 %08X %08X %08X / %08X %08X %08X (inline / kernel)\n",
                    unsigned(t.entry), pairs, n, unsigned(h.vi[1]), unsigned(x.vi[1]), unsigned(h.vf[4].w[0]), unsigned(h.vf[4].w[1]),
                    unsigned(h.vf[4].w[2]), unsigned(x.vf[4].w[0]), unsigned(x.vf[4].w[1]), unsigned(x.vf[4].w[2]),
                    unsigned(h.vf[6].w[0]), unsigned(h.vf[6].w[1]), unsigned(h.vf[6].w[2]), unsigned(x.vf[6].w[0]),
                    unsigned(x.vf[6].w[1]), unsigned(x.vf[6].w[2]));
}

// 0x273070 func_00273070(CGtSphere sphere, const CGtPolygonSoup16& soup, cb, void* data): a0 = the sphere's copy, a1 =
// &soup, a2 = the callback (guest code address), a3 = data. 1 when anything was hit; 0 also when a callback says stop.
// (The upload path -- another VU0 image current -- is the caller's: the generated function.)
void walk(const CallArgs& a, CallResult& r) {
    const b3host::detail::IncomingScope incoming(*b3host::host_thread(), a);
    const gaddr cb = arg(a, 2), data = arg(a, 3);
    Ctx c;
    std::memcpy(&c.sphere, gp<u_long128>(arg(a, 0)), 16);
    const auto* soup = static_cast<const std::uint8_t*>(b3host::host_pointer(arg(a, 1), 16));
    if (!soup) [[unlikely]] b3host::fatal("native_hot: Soup16 outside guest RAM");
    const gaddr polys = rd_u32(soup), verts = rd_u32(soup + 4);
    const float ox = float(static_cast<std::int8_t>(soup[0xA]));
    const float oy = float(static_cast<std::int8_t>(soup[0xB]));
    const float oz = float(static_cast<std::int8_t>(soup[0xC]));
    const std::uint32_t psize = soup[0xD];
    const std::uint32_t len = psize * soup[0xE];
    const float w = from_q(c.sphere).w;
    const float r2 = w * w;
    c.rsq = to_q(V4{r2, r2, r2, 0.0f});
    c.shift = to_q(V4{ox * 500.0f, oy * 500.0f, oz * 500.0f, 500.0f / 32768.0f});
    if (len == 0) { ret_int(r, 0); return; }
    const auto* pb = static_cast<const std::uint8_t*>(b3host::host_pointer(polys, len));
    if (!pb) [[unlikely]] b3host::fatal("native_hot: Soup16 polygons outside guest RAM");
    const auto* vb = static_cast<const std::uint8_t*>(b3host::host_pointer(verts, 6u * 256u));   // null: vertex by vertex
    pick_kernels(c);
    ++(c.fast ? g_st.walks_inline : g_st.walks_launched);
    const bool check = sphere16_mode() == 2;
    // the result local (zero-initialised as the generated one): normal +0x10, vertices +0x20 / +0x30 / +0x40, polygon
    // +0x60, triangle +0x64, vertex array +0x68 (0x70 bytes)
    alignas(16) std::uint8_t res[0x70] = {};
    b3asm::State& s = b3asm::state();
    HitSt h;
    h.vf[1] = c.shift;
    h.vf[2] = c.sphere;
    h.vf[3] = c.rsq;
    Pending pend;
    Counted cnt;
    u_long128 prev5{}, prev6{};   // the result local's +0x30 / +0x40 (entry 0's vf5 / vf4)
    std::int32_t any = 0;
    std::uint32_t tri = 0, off = 0;
    while (off < len) {
        const std::uint8_t* p = pb + off;
        Tri t;
        if (tri == 0) {
            t.v4 = raw_vertex(vb, verts, p[0]);
            t.v5 = raw_vertex(vb, verts, p[1]);
            t.v6 = raw_vertex(vb, verts, p[2]);
            t.entry = kEntryFirst;
        } else {
            t.v4 = prev6;
            t.v5 = prev5;
            t.v6 = raw_vertex(vb, verts, p[3]);
            t.entry = kEntrySecond;
        }
        std::uint32_t hit;
        if (c.fast) {
            h.vf[4] = t.v4;
            h.vf[5] = t.v5;
            h.vf[6] = t.v6;
            const unsigned n = hit_test(h, t.entry);
            if (t.entry == kEntryFirst) { ++cnt.n5; cnt.p5 += n; } else { ++cnt.n0; cnt.p0 += n; }
            ++g_st.tris_inline;
            if (check) [[unlikely]] cross_check(c, t, h, n);
            pend.last = t;
            pend.have_last = true;
            if (t.entry == kEntrySecond) {
                pend.last0 = t;
                pend.have_last0 = true;
            }
            hit = h.vi[1];
            if (hit & 0xFFFFu) {
                settle(c, s, pend);   // the State exact: the callback and the result local read it
                prev5 = s.vf[5];
                prev6 = s.vf[6];
            } else {
                prev5 = h.vf[5];
                prev6 = h.vf[6];
            }
        } else {
            s.vf[2] = c.sphere;
            s.vf[3] = c.rsq;
            s.vf[1] = c.shift;
            s.vf[4] = t.v4;
            s.vf[5] = t.v5;
            s.vf[6] = t.v6;
            if (!platform::vu0_sphere_launch(s, t.entry)) b3asm::vcallms(s, t.entry);
            ++g_st.tris_launched;
            hit = b3asm::cfc2_vi(s, 1);
            prev5 = s.vf[5];
            prev6 = s.vf[6];
        }
        if (hit & 0xFFFFu) {
            ++g_st.hits;
            std::memcpy(res + 0x10, &s.vf[8], 16);
            std::memcpy(res + 0x20, &s.vf[4], 16);
            std::memcpy(res + 0x30, &s.vf[5], 16);
            std::memcpy(res + 0x40, &s.vf[6], 16);
            wr_u32(res + 0x60, polys + off);
            wr_u32(res + 0x64, tri);
            wr_u32(res + 0x68, verts);
            cnt.flush();
            ++g_st.callbacks;
            bool go;
            {
                b3host::GuestStackFrame f(sizeof res);
                std::memcpy(gp<std::uint8_t[sizeof res]>(f.addr()), res, sizeof res);
                go = (b3host::call_guest<bool>(cb, f.addr(), data));
            }
            if (!go) {
                ++g_st.stopped;
                ret_int(r, 0);
                return;
            }
            any = 1;
            pick_kernels(c);   // the callback may have changed the VU0 image (nothing pending now: the State was exact)
        }
        if (p[3] < 0xFFu && tri == 0) {
            tri = 1;
        } else {
            off += psize;
            tri = 0;
        }
    }
    settle(c, s, pend);
    cnt.flush();
    ret_int(r, any);
}

void at_exit() {
    shadow::summary(g_c, " (end)");
    const Stats& s = g_st;
    std::printf("[b3native] SPHERE16 walk (end): %llu walks inline, %llu launched; triangles %llu inline, %llu launched; %llu hits, "
                "%llu callbacks (%llu stopped the walk); %llu kernels run for the State; cross-check %llu triangles, %llu differ\n",
                (unsigned long long)s.walks_inline, (unsigned long long)s.walks_launched, (unsigned long long)s.tris_inline,
                (unsigned long long)s.tris_launched, (unsigned long long)s.hits, (unsigned long long)s.callbacks,
                (unsigned long long)s.stopped, (unsigned long long)s.kernels, (unsigned long long)s.cross,
                (unsigned long long)s.cross_bad);
}

// the hook at 0x273070
void sphere16_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    ++g_c.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    if (kDataflow) {
        ++g_c.refused[1];
        next(a, r);
        return;
    }
    if (vu0_current_code() != kVu0Image) {   // the upload path (DMA waits): the generated function, as manager.cpp
        ++g_c.refused[2];
        next(a, r);
        return;
    }
    if (sphere16_mode() == 2 && g_c.calls % g_every == 0) [[unlikely]] {   // a sampled call: checked when it can be
        if (!detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(g_c, a, r, next, g_ref, 200000u, [&](CallResult& rn) { walk(a, rn); }))
            return;
        ++g_c.skipped;
    }
    ++g_c.native;
    walk(a, r);
}

}  // namespace

int sphere16_mode() {
    static const int m = shadow::env_mode("B3NATIVE_SPHERE16");
    return m;
}
void sphere16_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_SPHERE16_CHECK_EVERY", 256);
        Ctx c;
        pick_kernels(c);
        std::printf("[b3native] SPHERE16 (B3NATIVE_SPHERE16 %d): IntersectSphere16 0x273070 as a host walk (in place of IntersectSphere), "
                    "the triangles' VU0 test inline where the launch runs the lazy / native kernels of image 004787D0 entries 5 / 0 "
                    "(hit tests %s; at the install: %s)%s%s\n",
                    sphere16_mode(), kHaveHit ? "compiled in" : "not in this build (B3NM_VU0B): every triangle launched",
                    c.fast ? "inline" : "launched (the image is loaded later, or another kernel)",
                    kDataflow ? " (B3_DATAFLOW build: every call refused)" : "",
                    sphere16_mode() == 2 ? "; the check: whole guest RAM, the generated function kept, and every inline triangle "
                                           "against the real kernel" : "");
        if (sphere16_mode() == 2) std::printf("[b3native] SPHERE16 check: every %u-th call\n", g_every);
        std::atexit(at_exit);
        return true;
    }();
    (void)once;
}

// hot.h: the hook's calls (native / refused: dataflow, the upload path), the walks inline (each triangle's test inline:
// the lazy / native kernels current) or launched, their triangles and hits
void sphere16_counters(std::uint64_t vblank) {
    static Stats last;
    static std::uint64_t last_calls = 0, last_native = 0, last_up = 0;
    const Stats& s = g_st;
    std::printf("[b3native] SPHERE16 at VBlank %llu: %llu calls (+%llu), %llu native (+%llu), %llu on the upload path (+%llu); walks "
                "%llu inline (+%llu), %llu launched (+%llu); triangles %llu inline (+%llu), %llu launched (+%llu); %llu hits (+%llu); "
                "%llu kernels run for the State (+%llu)\n",
                (unsigned long long)vblank, (unsigned long long)g_c.calls, (unsigned long long)(g_c.calls - last_calls),
                (unsigned long long)g_c.native, (unsigned long long)(g_c.native - last_native), (unsigned long long)g_c.refused[2],
                (unsigned long long)(g_c.refused[2] - last_up), (unsigned long long)s.walks_inline,
                (unsigned long long)(s.walks_inline - last.walks_inline), (unsigned long long)s.walks_launched,
                (unsigned long long)(s.walks_launched - last.walks_launched), (unsigned long long)s.tris_inline,
                (unsigned long long)(s.tris_inline - last.tris_inline), (unsigned long long)s.tris_launched,
                (unsigned long long)(s.tris_launched - last.tris_launched), (unsigned long long)s.hits,
                (unsigned long long)(s.hits - last.hits), (unsigned long long)s.kernels, (unsigned long long)(s.kernels - last.kernels));
    last = s;
    last_calls = g_c.calls;
    last_native = g_c.native;
    last_up = g_c.refused[2];
}

void register_sphere16(std::vector<Fn>& out) {
    out.push_back({kSoup16, "Sphere16", &sphere16_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
