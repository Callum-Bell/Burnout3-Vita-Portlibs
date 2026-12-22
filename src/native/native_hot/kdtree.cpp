// native_hot/kdtree.cpp -- native mode, GT-1: early-outs around the collision leaves' VU0 programs (see hot.h).
//   VU0BSkip         0x272EA0 func_00272EA0(tri, -, planes, out, normal)
//                              0x2BEDB0, whose guest_fn_direct defers to dispatch once the row is hooked (plain_row.h)
// VU0BSkip (the recomp's CR4 idea, written here): the program keeps the polygon's vertices whose distance (n.x v.x +
// n.y v.y) + n.z v.z - w to a plane is not positive and the function returns 0 as soon as fewer than three remain.
//   LineNearestNoHit 0x273BF0  GtIntersection::IntersectLineNearest(line, soup16, result) (entries 113 / 170 / 114)
//   LineCbNoHit      0x273400 func_00273400(line, soup16, cb, data): every hit to a callback (entry 113 a triangle)
#if B3_NATIVE_MODE
#include "hot.h"

#include "platform_vu0.h"

#include <cstdio>
#include <cstdlib>
#include <string>

// func_00273400's generated guest-ABI wrapper (gen/native_nm; line_cb_direct)
bool b3gen_00273400(b3host::gp<void> a0, b3host::gp<void> a1, std::uint64_t a2, b3host::gp<void> a3);

namespace b3native::hot {
namespace {

constexpr gaddr kVu0B = 0x00272EA0u;
constexpr gaddr kLineNearest = 0x00273BF0u;
constexpr gaddr kLineCb = 0x00273400u;
constexpr gaddr kVu0Image = 0x004787D0u;   // vu_game_004787D0: the collision programs

struct Counts {
    std::uint64_t calls = 0, skipped = 0;
};
Counts g_vu0b, g_near, g_cb;

bool env_on(const char* name) {
    const char* e = std::getenv(name);
    return e && *e == '1';
}
// B3NATIVE_HOT_POISON=1 (every skip) / b (VU0BSkip's) / l (the line tests') / 2 (precise: below);
// B3NATIVE_HOT_POISON_REGS=<list> narrows what is overwritten ("vf2,vf21,vi14,acc,q,data"; unset: all of the entries'
// writes)
char poison_kind() {
    static const char k = [] { const char* e = std::getenv("B3NATIVE_HOT_POISON"); return e && *e ? *e : '0'; }();
    return k;
}
bool poison_on() { return poison_kind() != '0'; }
bool poison_reg(const char* name) {
    static const std::string regs = [] { const char* e = std::getenv("B3NATIVE_HOT_POISON_REGS"); return e ? "," + std::string(e) + "," : std::string(); }();
    return regs.empty() || regs.find("," + std::string(name) + ",") != std::string::npos;
}
void at_exit_counts() {
    auto line = [](const char* n, const Counts& c) {
        std::fprintf(stderr, "hot: GT-1 %s: %llu calls, %llu skipped (%.1f%%)\n", n, (unsigned long long)c.calls,
                     (unsigned long long)c.skipped, c.calls ? 100.0 * double(c.skipped) / double(c.calls) : 0.0);
    };
    line("VU0BSkip", g_vu0b);
    line("LineNearestNoHit", g_near);
    line("LineCbNoHit", g_cb);
}
[[gnu::always_inline]] inline void count(Counts& c, bool skipped) {
    static const bool stats = [] {
        const bool on = env_on("B3NATIVE_HOT_STATS");
        if (on) std::atexit(at_exit_counts);
        return on;
    }();
    if (stats) [[unlikely]] {
        ++c.calls;
        c.skipped += skipped ? 1u : 0u;
    }
}

// B3NATIVE_HOT_POISON=1 (PC proof only): what a skip leaves unlike the generated function, made loud -- the lanes of
// the VF registers, the VI registers, ACC
struct Lanes {
    unsigned reg, mask;   // VF register, lanes (bit 0 = x)
};
void poison(char kind, std::initializer_list<Lanes> vfs, std::initializer_list<unsigned> vis, bool data012) {
    if (poison_kind() != '1' && poison_kind() != kind) return;
    b3asm::State& s = b3asm::state();
    constexpr std::uint32_t kPat = 0x7E5A5A5Au;
    char nm[8];
    for (const Lanes& v : vfs) {
        std::snprintf(nm, sizeof nm, "vf%u", v.reg);
        if (poison_reg(nm))
            for (unsigned l = 0; l < 4; ++l)
                if ((v.mask >> l) & 1u) s.vf[v.reg].w[l] = kPat ^ (v.reg << 4) ^ l;
    }
    for (unsigned r : vis) {
        std::snprintf(nm, sizeof nm, "vi%u", r);
        if (poison_reg(nm)) s.vi[r] = static_cast<std::uint16_t>(0x0A5u + r);
    }
    if (poison_reg("acc"))
        for (unsigned l = 0; l < 3; ++l) s.acc.w[l] = kPat ^ l;
    if (poison_reg("q")) s.q = kPat;
    if (kind == 'l' && poison_reg("i")) s.i = kPat;
    if (data012 && poison_reg("data")) {
        std::uint8_t* d = platform::vu0_data_bytes();
        for (unsigned k = 0; k < 48; k += 4) {
            const std::uint32_t v = kPat ^ k;
            std::memcpy(d + k, &v, 4);
        }
    }
}
// x 1, y 2, z 4, w 8
constexpr unsigned X = 1, Y = 2, Z = 4, W = 8, XYZ = 7, ALL = 15;
// VU0B: the EE's loads vf1 (the triangle's first vertex, then each plane) / vf2 / vf3; entry 338: vf2; 347: the rest
void poison_vu0b() {
    poison('b', {{1, ALL}, {2, ALL}, {3, ALL}, {4, ALL}, {5, XYZ}, {6, ALL}, {7, XYZ}, {8, ALL}, {9, XYZ}, {18, ALL}, {19, XYZ},
                 {20, X}, {21, X}, {22, XYZ}, {23, X | W}, {24, W}, {25, X}},
           {1, 3, 4, 5, 6, 7, 8, 12, 13, 14, 15}, true);
}
// the line tests: the EE's loads vf2 / vf4 (the line), vf23 (shift / scale), vf5-7 / vf8-10 (packed vertices); entries
// 113 / 114 / 170: the rest
void poison_line() {
    poison('l', {{1, X | Y}, {2, ALL}, {3, XYZ}, {4, ALL}, {5, ALL}, {6, ALL}, {7, ALL}, {8, ALL}, {9, ALL}, {10, ALL}, {11, XYZ},
                 {12, XYZ}, {13, XYZ}, {14, XYZ}, {15, XYZ}, {16, X}, {17, X}, {18, X}, {19, X}, {20, XYZ}, {21, XYZ}, {22, XYZ},
                 {23, ALL}, {24, XYZ}, {25, XYZ}},
           {1, 2, 3, 8, 9}, false);
}

// B3NATIVE_HOT_POISON=2: precise -- the generated function runs (its result must be the skip's: v0 0, checked), then
// every VU0 register word and data-memory word it changed goes back to its value before the call, but poisoned
std::uint64_t g_precise_bad = 0;
void poison_precise(const CallArgs& a, HookEntry next) {
    b3asm::State& s = b3asm::state();
    std::uint8_t* d = platform::vu0_data_bytes();
    const b3asm::State before = s;
    std::uint8_t data[4096];
    std::memcpy(data, d, sizeof data);
    CallResult g{};
    next(a, g);
    if (g.v0.w[0] != 0 && g_precise_bad++ < 8) std::fprintf(stderr, "hot: GT-1 precise poison: the generated function returned %u\n", g.v0.w[0]);
    constexpr std::uint32_t kPat = 0x7E5A5A5Au;
    b3asm::State out = before;
    for (unsigned r = 1; r < 32; ++r)
        for (unsigned l = 0; l < 4; ++l)
            if (s.vf[r].w[l] != before.vf[r].w[l]) out.vf[r].w[l] = kPat ^ (r << 4) ^ l;
    for (unsigned r = 1; r < 16; ++r)
        if (s.vi[r] != before.vi[r]) out.vi[r] = static_cast<std::uint16_t>(0x0A5u + r);
    for (unsigned l = 0; l < 4; ++l)
        if (s.acc.w[l] != before.acc.w[l]) out.acc.w[l] = kPat ^ l;
    if (s.q != before.q) out.q = kPat;
    if (s.i != before.i) out.i = kPat;
    if (s.r != before.r) out.r = 0x3F8A5A5Au;
    s = out;
    for (unsigned k = 0; k < sizeof data; k += 4) {
        std::uint32_t x, y;
        std::memcpy(&x, d + k, 4);
        std::memcpy(&y, data + k, 4);
        if (x != y) {
            const std::uint32_t v = kPat ^ k;
            std::memcpy(data + k, &v, 4);
        }
    }
    std::memcpy(d, data, sizeof data);
}

// ---- VU0BSkip ----
// one plane (n.xyz, w) against the triangle's three vertices: all outside by the margin
[[gnu::always_inline]] inline bool outside(const float* q, const float (*v)[4]) {
    const double nx = q[0], ny = q[1], nz = q[2], w = q[3];
    for (int i = 0; i < 3; ++i) {
        const double a = nx * double(v[i][0]), b = ny * double(v[i][1]), c = nz * double(v[i][2]);
        const double d = (a + b) + c - w;
        const double m = (std::fabs(a) + std::fabs(b) + std::fabs(c) + std::fabs(w)) * (1.0 / 8192.0) + (1.0 / 1048576.0);
        if (!(d > m)) return false;   // a NaN is not outside
    }
    return true;
}

}  // namespace

// true: the skip taken (v0 = 0, counted, poisoned as asked); false: counted as not skipped, nothing done (the caller
// runs the clip). VU0BSkip's hook, and TriClip's first test (triclip.cpp) when TriClip took VU0BSkip's place.
bool vu0b_try_skip(const CallArgs& a, CallResult& r, HookEntry next) {
    if (vu0_current_code() != kVu0Image) { count(g_vu0b, false); return false; }   // the upload path: generated
    const auto* head = static_cast<const std::uint8_t*>(b3host::host_pointer(arg(a, 2), 8));
    const auto* tri = static_cast<const std::uint8_t*>(b3host::host_pointer(arg(a, 0) & ~15u, 48));   // lqc2: low bits masked
    if (head && tri) {
        std::int32_t n;
        std::uint32_t planes;
        std::memcpy(&n, head, 4);
        std::memcpy(&planes, head + 4, 4);
        if (n > 0 && n <= 64) {
            const auto* pl = static_cast<const std::uint8_t*>(b3host::host_pointer(planes, 16u * std::uint32_t(n)));
            if (pl) {
                float v[3][4];
                std::memcpy(v, tri, sizeof v);
                for (std::int32_t k = 0; k < n; ++k) {
                    float q[4];
                    std::memcpy(q, pl + 16 * k, 16);
                    if (outside(q, v)) {
                        count(g_vu0b, true);
                        if (poison_on()) [[unlikely]] {
                            if (poison_kind() == '2') poison_precise(a, next);
                            else poison_vu0b();
                        }
                        ret_int(r, 0);
                        return true;
                    }
                }
            }
        }
    }
    count(g_vu0b, false);
    return false;
}

namespace {
void vu0b_clip(const CallArgs& a, CallResult& r, HookEntry next) {
    if (!vu0b_try_skip(a, r, next)) next(a, r);
}

// ---- the line no-hit test ----
// the segment's box (widened) against every polygon's box; true: no launch can hit. a0 = the line (start, end), a1 =
// the soup (polygons, vertices, size, offset x / y / z, polygon size, count).
bool line_misses_soup(gaddr line, gaddr soup_a) {
    const auto* ln = static_cast<const std::uint8_t*>(b3host::host_pointer(line & ~15u, 32));   // lqc2 vf2 / vf4
    const auto* soup = static_cast<const std::uint8_t*>(b3host::host_pointer(soup_a, 16));
    if (!ln || !soup) return false;
    float s[4], e[4];
    std::memcpy(s, ln, 16);
    std::memcpy(e, ln + 16, 16);
    constexpr double kBig = 1048576.0;
    double lo[3], hi[3], mag = 0, ext = 0;
    for (int k = 0; k < 3; ++k) {
        const double a = s[k], b = e[k];
        if (!(std::fabs(a) < kBig) || !(std::fabs(b) < kBig)) return false;   // NaN fails too
        lo[k] = a < b ? a : b;
        hi[k] = a < b ? b : a;
        mag = std::max(mag, std::max(std::fabs(a), std::fabs(b)));
        ext = std::max(ext, hi[k] - lo[k]);
    }
    std::uint32_t polys, verts;
    std::memcpy(&polys, soup, 4);
    std::memcpy(&verts, soup + 4, 4);
    const double sh[3] = {double(static_cast<std::int8_t>(soup[0xA])) * 500.0, double(static_cast<std::int8_t>(soup[0xB])) * 500.0,
                          double(static_cast<std::int8_t>(soup[0xC])) * 500.0};
    const std::uint32_t psize = soup[0xD], len = psize * soup[0xE];
    if (len == 0 || psize < 4) return false;
    for (int k = 0; k < 3; ++k) mag = std::max(mag, std::fabs(sh[k]) + 1000.0);
    const double m = mag * (1.0 / 4096.0) + ext * (1.0 / 256.0) + (1.0 / 1024.0);
    for (int k = 0; k < 3; ++k) {
        lo[k] -= m;
        hi[k] += m;
    }
    const auto* pb = static_cast<const std::uint8_t*>(b3host::host_pointer(polys, len));
    const auto* vb = static_cast<const std::uint8_t*>(b3host::host_pointer(verts, 6u * 256u));
    if (!pb || !vb) return false;
    constexpr double kScale = 500.0 / 32768.0;
    for (std::uint32_t off = 0; off < len; off += psize) {
        const std::uint8_t* p = pb + off;
        const unsigned nv = p[3] < 0xFFu ? 4u : 3u;   // the second triangle (2, 1, 3) when index 3 is set
        double blo[3] = {1e300, 1e300, 1e300}, bhi[3] = {-1e300, -1e300, -1e300};
        for (unsigned j = 0; j < nv; ++j) {
            std::uint16_t xyz[3];
            std::memcpy(xyz, vb + 6u * p[j], 6);
            for (int k = 0; k < 3; ++k) {
                const double c = sh[k] + double(xyz[k]) * kScale;
                blo[k] = std::min(blo[k], c);
                bhi[k] = std::max(bhi[k], c);
            }
        }
        if (blo[0] <= hi[0] && bhi[0] >= lo[0] && blo[1] <= hi[1] && bhi[1] >= lo[1] && blo[2] <= hi[2] && bhi[2] >= lo[2])
            return false;   // this polygon may be hit
    }
    return true;
}

void line_nearest(const CallArgs& a, CallResult& r, HookEntry next) {
    if (vu0_current_code() == kVu0Image && line_misses_soup(arg(a, 0), arg(a, 1))) {
        count(g_near, true);
        if (poison_on()) [[unlikely]] {
            if (poison_kind() == '2') poison_precise(a, next);
            else poison_line();
        }
        ret_int(r, 0);   // eGtIR_Outside
        return;
    }
    count(g_near, false);
    next(a, r);
}

void line_cb(const CallArgs& a, CallResult& r, HookEntry next) {
    if (vu0_current_code() == kVu0Image && line_misses_soup(arg(a, 0), arg(a, 1))) {
        count(g_cb, true);
        if (poison_on()) [[unlikely]] {
            if (poison_kind() == '2') poison_precise(a, next);
            else poison_line();
        }
        ret_int(r, 0);   // false: no hit, no callback
        return;
    }
    count(g_cb, false);
    next(a, r);
}

}  // namespace

// camray.cpp, hot.h: a KD-tree leaf's func_00273400 without dispatch when LineCbNoHit is the hook dispatch would run
// at 0x273400 (hot_direct_row: no fn-time / mod hook above it, no HOT_CHECK / TIME / STATS) and no POISON
bool line_cb_direct(gaddr line, gaddr soup, std::uint32_t cb, gaddr ctx) {
    static HotDirect hd;
    const b3host::NativeOverride* row = hd.get(kLineCb, &line_cb);
    if (!row || poison_on()) return false;
    if (vu0_current_code() == kVu0Image && line_misses_soup(line, soup)) {
        count(g_cb, true);
    } else {
        count(g_cb, false);
        (void)::b3gen_00273400(b3host::gp<void>::from_raw(line), b3host::gp<void>::from_raw(soup), std::uint64_t(cb),
                               b3host::gp<void>::from_raw(ctx));
    }
    charge(row->cost);
    return true;
}

void register_kdtree(std::vector<Fn>& out) {
    out.push_back({kVu0B, "VU0BSkip", &vu0b_clip, true});
    out.push_back({kLineNearest, "LineNearestNoHit", &line_nearest, true});
    out.push_back({kLineCb, "LineCbNoHit", &line_cb, true});
}

}  // namespace b3native::hot
#endif
