// native_hot/pmu.cpp -- native mode, STEP-CUT PMU: CB3PhysicsManager:: Update 0x1B8F00 as an exact host function (see
// hot.h). the sampler gives Update 4.9 % self on Coastal (2.9 % on Downtown).
//   - GetIntervals: world.cpp's native body called straight
//   - the end keys and the qsort call (QsortEnds) as the generated function.
//   - the sweep: the same min ends, the same open list in the same order
//   - AllowCollision: inline when its row is plain
//   - the rest
//     IncomingScope does); the native chain entry for 0x1B8F00 pushed as traced_entry does
//   Virtual time: the same charges in the same order (GetIntervals' and AllowCollision's row costs at their calls, the
//   rest dispatched; Update's own row cost by dispatch after the hook).
//   state, undone, then the generated function (kept), everything compared. (Its callees include every car's physics:
//   only calls far enough from the next time event are checked; PARWORLD / SPEC_HULL helper results are used by the run
//   that comes first.)
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3host/plain_row.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

#if defined(__ARM_NEON) && defined(__arm__)
#include <arm_neon.h>
#define B3_PMU_NEON 1
#else
#define B3_PMU_NEON 0
#endif
#ifdef __vita__
#include <psp2/kernel/processmgr.h>
#else
#include <chrono>
#endif

// AllowCollision's generated wrapper (its unit; weak as sort.cpp declares the comparator's)
#if defined(_WIN32)
bool b3gen_001B4810(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1);
#else
[[gnu::weak]] bool b3gen_001B4810(b3host::gp<void> self, b3host::gp<void> a0, b3host::gp<void> a1);
#endif

namespace b3native::hot {
namespace {

constexpr gaddr kUpdate = 0x001B8F00u;
constexpr gaddr kGetIntervals = 0x001B4AB0u;
constexpr gaddr kAllowCollision = 0x001B4810u;
constexpr gaddr kNearMiss = 0x001B3EA0u;
constexpr gaddr kCollidePair = 0x001B7220u;
constexpr gaddr kQsort = 0x00125338u;
constexpr gaddr kEndCompare = 0x001B9820u;
constexpr gaddr kCrashDirUpdate = 0x001B1CC0u;
constexpr gaddr kCrashDir = 0x0055E948u;
constexpr gaddr kImpact = 0x003DB450u;
constexpr gaddr kImpactCount = 0x0064D37Cu;

// the manager's layout (manager.cpp's, the generated unit's class)
constexpr std::uint32_t kBodies = 0x70;       // CB3ActiveBody[1224], 0x30 each
constexpr std::uint32_t kBody = 0x30;
constexpr std::uint32_t kEnds = 0xE5F0;       // interval ends, 8 each: key +0, body s16 +4, min flag u8 +6
constexpr std::uint32_t kMaxEnds = 2448;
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
constexpr int kGenOpen = 256;                 // the generated function's `short active[256]`

[[gnu::always_inline]] inline std::int32_t rd_i32(const std::uint8_t* p) { std::int32_t v; std::memcpy(&v, p, 4); return v; }
[[gnu::always_inline]] inline std::uint32_t rd_u32(const std::uint8_t* p) { std::uint32_t v; std::memcpy(&v, p, 4); return v; }
[[gnu::always_inline]] inline std::uint64_t rd_u64(const std::uint8_t* p) { std::uint64_t v; std::memcpy(&v, p, 8); return v; }
[[gnu::always_inline]] inline float rd_f(const std::uint8_t* p) { float v; std::memcpy(&v, p, 4); return v; }
[[gnu::always_inline]] inline std::int16_t rd_i16(const std::uint8_t* p) { std::int16_t v; std::memcpy(&v, p, 2); return v; }
[[gnu::always_inline]] inline void wr_u32(std::uint8_t* p, std::uint32_t v) { std::memcpy(p, &v, 4); }
[[gnu::always_inline]] inline gaddr vfn(gaddr obj, std::uint32_t slot) { return ldw(ldw(obj) + slot); }

inline std::uint64_t now_us() {
#ifdef __vita__
    return sceKernelGetProcessTimeWide();
#else
    return std::uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
#endif
}

// the thread flushes denormals (FPSCR.FZ): the NEON compares (always flushing) then equal the scalar VFP ones
inline bool fpscr_fz() {
#if B3_PMU_NEON
    std::uint32_t f;
    __asm__ volatile("vmrs %0, fpscr" : "=r"(f));
    return ((f >> 24) & 1u) != 0;
#else
    return false;
#endif
}

int g_mode = -1;
unsigned g_every = 8;
int g_ref = 0;   // >0: inside an =2 check's generated run (a nested call runs the generated function)
shadow::Counts g_counts{"PMU", "PMU", "-/-/-/-/-", &pmu_mode};

struct Stats {
    std::uint64_t calls = 0, bodies = 0, ends = 0, tests = 0, zpass = 0, pairs = 0, open_max = 0, over256 = 0, under0 = 0;
    std::uint64_t us_int = 0, us_sort = 0, us_sweep = 0, us_ref = 0, us_rest = 0;
    std::uint64_t gi_direct = 0, gi_disp = 0, ac_inline = 0, ac_disp = 0, neon = 0;
    std::uint64_t chk_calls = 0, chk_differ = 0, chk_ac_bad = 0;
};
Stats g_st, g_last;

// the open bodies: id and the four bounds, in the generated `active` array's order
struct Open {
    alignas(16) float minz[kMaxEnds + 8];
    alignas(16) float maxz[kMaxEnds + 8];
    alignas(16) float miny[kMaxEnds + 8];
    alignas(16) float maxy[kMaxEnds + 8];
    std::int16_t id[kMaxEnds + 8];
};
Open g_open;

// AllowCollision 0x1B4810, the generated statements (a, b: the two bodies' host bytes)
inline bool allow_inline(const std::uint8_t* A, const std::uint8_t* B) {
    const int sa = static_cast<std::int8_t>(A[0]);
    const int sb = static_cast<std::int8_t>(B[0]);
    if (sa == 3 && sb == 3) return false;
    if (sa == 5 && sb == 5) return false;
    auto t2 = [](int s) { return static_cast<unsigned>(s) <= 2u || s == 4 || s == 6 || s == 7; };
    auto t1 = [](int s) { return static_cast<unsigned>(s) <= 2u || s == 4; };
    auto veh = [](const std::uint8_t* X, std::uint32_t off) { return *gp<std::uint8_t>(rd_u32(X + 0xC) + off); };
    if (t2(sa) && veh(A, 0x20E) == 1 && t2(sb) && veh(B, 0x20E) == 1) return false;
    if ((t1(sa) && (veh(A, 0x1353) & 4) == 4) || (t1(sb) && (veh(B, 0x1353) & 4) == 4)) return false;
    if ((sa == 5 && sb == 3) || (sb == 5 && sa == 3)) return false;
    if ((t2(sa) && static_cast<std::int8_t>(veh(A, 0x216)) == -1) || (t2(sb) && static_cast<std::int8_t>(veh(B, 0x216)) == -1))
        return false;
    return true;
}

struct Rec {   // =3: one AllowCollision call (ia, ib, its answer) or one pair (lo, hi)
    std::int16_t a, b;
    std::int32_t v;
    bool operator!=(const Rec& o) const { return a != o.a || b != o.b || v != o.v; }
};
std::vector<Rec> g_ref_ac, g_ref_pairs, g_fast_ac, g_fast_pairs;

// =3: the generated statements' sweep on guest memory, recorded (nothing written, nothing charged)
void ref_sweep(gaddr self, const std::uint8_t* m) {
    g_ref_ac.clear();
    g_ref_pairs.clear();
    const std::uint8_t* mb = m + kBodies;
    std::int16_t active[kMaxEnds + 16];
    int n = 0, cnt = 0;
    const int ne = rd_i32(m + kNEnds);
    for (int i = 0; i < ne; ++i) {
        const std::uint8_t* e = m + kEnds + 8u * std::uint32_t(i);
        if (e[6]) {
            for (int j = 0; j < n; ++j) {
                const int ia = rd_i16(e + 4), ib = active[j];
                const std::uint8_t* A = mb + std::ptrdiff_t(kBody) * ia;
                const std::uint8_t* B = mb + std::ptrdiff_t(kBody) * ib;
                if (rd_f(A + 0x28) > rd_f(B + 0x18) && rd_f(A + 0x18) < rd_f(B + 0x28)) {
                    const bool ok = b3gen_001B4810(b3host::gp<void>::from_raw(self), b3host::gp<void>::from_raw(self + kBodies + kBody * std::uint32_t(ia)),
                                                   b3host::gp<void>::from_raw(self + kBodies + kBody * std::uint32_t(ib)));
                    g_ref_ac.push_back({std::int16_t(ia), std::int16_t(ib), ok ? 1 : 0});
                    if (ok && rd_f(A + 0x24) > rd_f(B + 0x14) && rd_f(A + 0x14) < rd_f(B + 0x24) && cnt < 0x100) {
                        g_ref_pairs.push_back({std::int16_t(ia < ib ? ia : ib), std::int16_t(ia > ib ? ia : ib), cnt});
                        ++cnt;
                    }
                }
            }
            if (n >= 0 && n < int(kMaxEnds + 16)) active[n] = rd_i16(e + 4);
            ++n;
        } else {
            const std::int16_t id = rd_i16(e + 4);
            int j;
            for (j = 0; j < n; ++j)
                if (id == active[j]) break;
            for (; j < n - 1; ++j) active[j] = active[j + 1];
            n = n - 1;
        }
    }
}

// the sweep (B3NATIVE_PMU 1 / 3), the pair count and pairs written to the manager as the generated loop does
void fast_sweep(gaddr self, std::uint8_t* m, const b3host::NativeOverride* ac_row, bool record) {
    std::uint8_t* const mb = m + kBodies;
    const gaddr bodies = self + kBodies;
    Open& o = g_open;
    const bool neon = B3_PMU_NEON && fpscr_fz();
    if (neon) ++g_st.neon;
    int n = 0;
    std::uint64_t tests = 0, zpass = 0;
    const int ne = rd_i32(m + kNEnds);
    for (int i = 0; i < ne; ++i) {
        const std::uint8_t* e = m + kEnds + 8u * std::uint32_t(i);
        const std::int16_t eid = rd_i16(e + 4);
        if (e[6]) {
            const int ia = eid;
            const std::uint8_t* A = mb + std::ptrdiff_t(kBody) * ia;
            const float amaxz = rd_f(A + 0x28), aminz = rd_f(A + 0x18), amaxy = rd_f(A + 0x24), aminy = rd_f(A + 0x14);
            auto hit = [&](int j) {   // both z tests passed for open body j: AllowCollision, then y
                ++zpass;
                const int ib = o.id[j];
                const std::uint8_t* B = mb + std::ptrdiff_t(kBody) * ib;
                bool ok;
                if (ac_row) {
                    ok = allow_inline(A, B);
                    ++g_st.ac_inline;
                    charge(ac_row->cost);
                } else {
                    ok = b3host::call_guest<int>(kAllowCollision, self, bodies + std::uint32_t(kBody * ia), bodies + std::uint32_t(kBody * ib)) != 0;
                    ++g_st.ac_disp;
                }
                if (record) {
                    g_fast_ac.push_back({std::int16_t(ia), std::int16_t(ib), ok ? 1 : 0});
                    if (ac_row && ok != b3gen_001B4810(b3host::gp<void>::from_raw(self), b3host::gp<void>::from_raw(bodies + kBody * std::uint32_t(ia)),
                                                       b3host::gp<void>::from_raw(bodies + kBody * std::uint32_t(ib))))
                        ++g_st.chk_ac_bad;
                }
                if (!ok) return;
                if (!(amaxy > o.miny[j])) return;
                if (aminy < o.maxy[j]) {
                    const std::int32_t cnt = rd_i32(m + kNPairs);
                    if (cnt < 0x100) {
                        const int hi = ia > ib ? ia : ib, lo = ia < ib ? ia : ib;
                        std::uint8_t* p = m + kPairs + kPairSize * std::uint32_t(cnt);
                        wr_u32(p + 0x28, bodies + std::uint32_t(kBody * hi));
                        wr_u32(p + 0x24, bodies + std::uint32_t(kBody * lo));
                        wr_u32(m + kNPairs, std::uint32_t(cnt + 1));
                        if (record) g_fast_pairs.push_back({std::int16_t(lo), std::int16_t(hi), cnt});
                    }
                }
            };
            int j = 0;
            if (n > 0) tests += std::uint64_t(n);
#if B3_PMU_NEON
            if (neon) {
                const float32x4_t vx = vdupq_n_f32(amaxz), vn = vdupq_n_f32(aminz);
                for (; j + 4 <= n; j += 4) {
                    const uint32x4_t c = vandq_u32(vcgtq_f32(vx, vld1q_f32(o.minz + j)), vcltq_f32(vn, vld1q_f32(o.maxz + j)));
                    const uint32x2_t h = vorr_u32(vget_low_u32(c), vget_high_u32(c));
                    if ((vget_lane_u32(h, 0) | vget_lane_u32(h, 1)) == 0) continue;
                    std::uint32_t lane[4];
                    vst1q_u32(lane, c);
                    for (int l = 0; l < 4; ++l)
                        if (lane[l]) hit(j + l);
                }
            }
#endif
            for (; j < n; ++j)
                if (amaxz > o.minz[j] && aminz < o.maxz[j]) hit(j);
            if (n >= 0 && n < int(kMaxEnds + 8)) {
                o.id[n] = eid;
                o.minz[n] = aminz;
                o.maxz[n] = amaxz;
                o.miny[n] = aminy;
                o.maxy[n] = amaxy;
            }
            ++n;
            if (std::uint64_t(n) > g_st.open_max) g_st.open_max = std::uint64_t(n);
            if (n == kGenOpen + 1) ++g_st.over256;   // the generated function's array overflows from here (never seen)
        } else {
            int j;
            for (j = 0; j < n; ++j)
                if (eid == o.id[j]) break;
            for (; j < n - 1; ++j) {
                o.id[j] = o.id[j + 1];
                o.minz[j] = o.minz[j + 1];
                o.maxz[j] = o.maxz[j + 1];
                o.miny[j] = o.miny[j + 1];
                o.maxy[j] = o.maxy[j + 1];
            }
            n = n - 1;
            if (n < 0) ++g_st.under0;   // (never seen: the generated function would write active[-1] next)
        }
    }
    g_st.tests += tests;
    g_st.zpass += zpass;
}

// 0x1B8F00 CB3PhysicsManager::Update(float dt): a0 = this, f12 = dt
void pmu_native(const CallArgs& a, CallResult& r) {
    (void)r;
    b3host::HostThread& ht = *b3host::host_thread();
    const b3host::detail::IncomingScope incoming(ht, a);   // as native_entry: callees see these
    const b3host::native_chain::Scope chain(ht, kUpdate);   // as traced_entry (the sampler's attribution)
    const gaddr self = arg(a, 0);
    const float dt = farg(a, 0);
    auto* m = static_cast<std::uint8_t*>(b3host::host_pointer(self, kManagerSize));
    if (!m) [[unlikely]] b3host::fatal("native_hot: CB3PhysicsManager outside guest RAM");
    const gaddr bodies = self + kBodies;
    std::uint8_t* const mb = m + kBodies;
    Stats& st = g_st;
    ++st.calls;
    const std::uint64_t t0 = now_us();

    // the bodies' intervals (GetIntervals straight into world.cpp's native when that is what dispatch would run)
    static HotDirect hd_gi;
    for (std::int32_t i = 0; i < rd_i32(m + kNBodies); ++i)
        if (static_cast<std::int8_t>(mb[kBody * std::uint32_t(i)]) != 5) {
            if (const b3host::NativeOverride* gi = hd_gi.get(kGetIntervals, get_intervals_native())) {
                get_intervals_on(bodies + kBody * std::uint32_t(i));
                charge(gi->cost);
                ++st.gi_direct;
            } else {
                b3host::call_guest<void>(kGetIntervals, self, bodies + kBody * std::uint32_t(i));
                ++st.gi_disp;
            }
        }
    st.bodies += std::uint64_t(rd_i32(m + kNBodies));
    const std::uint64_t t1 = now_us();
    // each end's key: the x of its body's min or max
    for (std::int32_t i = 0; i < rd_i32(m + kNEnds); ++i) {
        std::uint8_t* e = m + kEnds + 8u * std::uint32_t(i);
        const std::uint8_t* b = mb + std::ptrdiff_t(kBody) * rd_i16(e + 4);
        std::memcpy(e, b + (e[6] ? 0x10 : 0x20), 4);
    }
    b3host::call_guest<void>(kQsort, self + kEnds, static_cast<std::uint32_t>(rd_i32(m + kNEnds)), 8u, kEndCompare);
    wr_u32(m + kNPairs, 0);
    st.ends += std::uint64_t(rd_i32(m + kNEnds));
    const std::uint64_t t2 = now_us();

    // the sweep
    const b3host::NativeOverride* ac_row = b3gen_001B4810 ? b3host::plain_row<kAllowCollision, &::b3gen_001B4810>() : nullptr;
    const bool check = g_mode == 3 && b3gen_001B4810 != nullptr && rd_i32(m + kNEnds) <= std::int32_t(kMaxEnds);
    std::uint64_t t2b = t2;
    if (check) {
        ref_sweep(self, m);
        g_fast_ac.clear();
        g_fast_pairs.clear();
        t2b = now_us();
        st.us_ref += t2b - t2;
    }
    fast_sweep(self, m, ac_row, check);
    if (check) {
        ++st.chk_calls;
        bool bad = g_ref_ac.size() != g_fast_ac.size() || g_ref_pairs.size() != g_fast_pairs.size() ||
                   std::uint32_t(rd_i32(m + kNPairs)) != std::uint32_t(g_ref_pairs.size());
        for (std::size_t k = 0; !bad && k < g_ref_ac.size(); ++k) bad = g_ref_ac[k] != g_fast_ac[k];
        for (std::size_t k = 0; !bad && k < g_ref_pairs.size(); ++k) bad = g_ref_pairs[k] != g_fast_pairs[k];
        if (bad) {
            ++st.chk_differ;
            if (st.chk_differ <= 8)
                std::printf("[b3native] PMU sweep check: call %llu differs: AllowCollision calls ref %zu fast %zu, pairs ref %zu fast %zu "
                            "(count %d)\n", (unsigned long long)st.calls, g_ref_ac.size(), g_fast_ac.size(), g_ref_pairs.size(),
                            g_fast_pairs.size(), rd_i32(m + kNPairs));
        }
    }
    st.pairs += std::uint64_t(rd_i32(m + kNPairs));
    const std::uint64_t t3 = now_us();

    // the rest: manager.cpp's PhysicsManagerUpdate (the generated statements' calls and stores in order)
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
    const std::uint64_t t4 = now_us();
    st.us_int += t1 - t0;
    st.us_sort += t2 - t1;
    st.us_sweep += t3 - t2b;
    st.us_rest += t4 - t3;
}

// the hook (hot.cpp's entry calls it with the generated function as next)
void pmu_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_counts;
    ++c.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    if (g_mode == 2 && c.calls % g_every == 0) [[unlikely]] {   // a sampled call: checked when it can be
        if (!detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_ref, 3000000u, [&](CallResult& rn) { pmu_native(a, rn); }))
            return;
        ++c.skipped;
    }
    ++c.native;
    pmu_native(a, r);
}

}  // namespace

int pmu_mode() {
    if (g_mode < 0) {
        const char* e = std::getenv("B3NATIVE_PMU");
        const int v = e && *e ? std::atoi(e) : 0;
        g_mode = v >= 1 && v <= 3 ? v : 0;
    }
    // shadow::summary prints its check line for mode 2 (the whole-RAM check)
    return g_mode;
}

void pmu_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_PMU_CHECK_EVERY", 8);
        std::printf("[b3native] PMU (B3NATIVE_PMU %d; STEP-CUT): CB3PhysicsManager::Update 0x1B8F00 as a host function (GetIntervals "
                    "straight into its native, AllowCollision inline when plain, the sweep on the open bodies' bounds%s)%s%s\n",
                    g_mode, B3_PMU_NEON ? ", NEON z tests when FPSCR.FZ" : "",
                    g_mode == 2 ? "; the check: whole guest RAM, the generated function kept" : "",
                    g_mode == 3 ? "; the sweep check every call (the generated statements' sweep first, compared)" : "");
        if (g_mode == 2) std::printf("[b3native] PMU check: every %u-th call\n", g_every);
        if (!b3gen_001B4810) std::printf("[b3native] PMU: AllowCollision's wrapper is not linked: dispatched, no sweep check\n");
        return true;
    }();
    (void)once;
}

void pmu_counters(std::uint64_t vblank) {
    const Stats& s = g_st;
    const Stats& l = g_last;
    const std::uint64_t dc = s.calls - l.calls;
    const double k = dc ? 1.0 / double(dc) : 0.0;
    std::printf("[b3native] PMU at VBlank %llu (B3NATIVE_PMU %d): calls %llu (+%llu); a call: bodies %.1f, ends %.1f, open max %llu "
                "(above 256: %llu, below 0: %llu), tests %.0f, z overlaps %.1f, pairs %.2f; us a call: intervals %.1f, keys + sort "
                "%.1f, sweep %.1f (=3 reference %.1f), rest %.1f; GetIntervals direct %llu / dispatched %llu, AllowCollision inline %llu / "
                "dispatched %llu (+%llu / +%llu), NEON %llu of %llu; sweep check %llu (+%llu), differ %llu, AllowCollision "
                "differ %llu; RAM check %llu, differ %llu, not checked %llu\n",
                (unsigned long long)vblank, g_mode, (unsigned long long)s.calls, (unsigned long long)dc, double(s.bodies - l.bodies) * k,
                double(s.ends - l.ends) * k, (unsigned long long)s.open_max, (unsigned long long)s.over256,
                (unsigned long long)s.under0, double(s.tests - l.tests) * k, double(s.zpass - l.zpass) * k,
                double(s.pairs - l.pairs) * k, double(s.us_int - l.us_int) * k, double(s.us_sort - l.us_sort) * k,
                double(s.us_sweep - l.us_sweep) * k, double(s.us_ref - l.us_ref) * k,
                double(s.us_rest - l.us_rest) * k, (unsigned long long)s.gi_direct, (unsigned long long)s.gi_disp,
                (unsigned long long)s.ac_inline, (unsigned long long)s.ac_disp, (unsigned long long)(s.ac_inline - l.ac_inline),
                (unsigned long long)(s.ac_disp - l.ac_disp), (unsigned long long)(s.neon - l.neon), (unsigned long long)dc,
                (unsigned long long)s.chk_calls, (unsigned long long)(s.chk_calls - l.chk_calls), (unsigned long long)s.chk_differ,
                (unsigned long long)s.chk_ac_bad, (unsigned long long)g_counts.checks, (unsigned long long)g_counts.differ,
                (unsigned long long)g_counts.skipped);
    g_last = s;
}

void register_pmu(std::vector<Fn>& out) {
    out.push_back({kUpdate, "PmuUpdate", &pmu_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
