// native_hot/hot.cpp -- see hot.h: the registry, the install (B3NATIVE_HOT) and the differential check
// (B3NATIVE_HOT_CHECK) of the hot functions made native (native mode, owner K).
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3host/native_backend.h"
#include "b3host/host_thread.h"
#include "platform_vu0.h"
#include "vu0_aot_rt.h"   // vu0aot::Core (the check's copy of the settled VU0 state)

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

namespace b3native::hot {
namespace {

struct Stats {
    std::uint64_t calls = 0, checks = 0, skipped = 0;
    std::uint64_t ret_bad = 0, cost_bad = 0, words = 0, close = 0, bad = 0, state_bad = 0, vu0mem_bad = 0;
    double max_rel = 0;
    std::uint64_t ns_native = 0, ns_gen = 0;
    std::uint64_t timed = 0, ns_timed = 0;   // B3NATIVE_HOT_TIME
    std::uint64_t line_calls = 0, line_ns = 0, line_timed = 0;   // the last HOT-ROWS line's totals
    unsigned printed = 0;
};
struct Installed {
    Fn fn;
    Stats st;
    HookEntry entry = nullptr;   // the trampoline bind_hook gave this row (what dispatch runs when it is on top)
};
std::vector<std::unique_ptr<Installed>> g_installed;
unsigned g_check_every = 0;          // 0: no check
std::uint64_t g_check_max = ~0ull;
bool g_stats = false;
int g_time = 0;                      // B3NATIVE_HOT_TIME: 1 native, 2 generated (through the same hook)
// the check's nesting: a hooked function called inside a check's native run runs native (the whole native stack is what
// is tested), inside its generated run the generated one (the reference stays pure)
enum class Mode : std::uint8_t { kNormal, kNativeRun, kGenRun };
thread_local Mode g_mode = Mode::kNormal;

std::uint32_t row_cost(gaddr a) {
    const b3host::NativeOverride* n = b3host::native_override(a);
    return n ? n->cost : 0u;
}

// ---- the check ----
// main RAM and, under B3NM_MEM, the host-local arena past it (host.h kArenaBase: the callers' arena locals, which a
// native may be handed and write)
constexpr std::uint32_t kRam = b3host::kGuestLimit;
constexpr std::uint32_t kSpr = b3host::kScratchpadSize;
std::uint64_t g_headroom = 150'000;   // virtual instructions to the next time event a check needs (B3NATIVE_HOT_CHECK=n:max:headroom)
constexpr std::uint32_t kStackMask = 0x40000;    // the guest stack below the caller's sp: dead after the return

struct Word {
    gaddr addr;
    std::uint32_t v;
};
struct Snap {
    std::vector<std::uint8_t> ram;
    std::uint8_t spr[kSpr];
    b3asm::State st;
    std::uint8_t vu0[4096];
};
Snap* g_snap = nullptr;

// the words of [cur, cur + n) that differ from [ref, ...) (whole 64-byte blocks compared first)
void diff_words(const std::uint8_t* ref, const std::uint8_t* cur, std::uint32_t n, gaddr base, std::vector<Word>& out) {
    for (std::uint32_t o = 0; o < n; o += 64) {
        if (std::memcmp(ref + o, cur + o, 64) == 0) continue;
        for (std::uint32_t k = o; k < o + 64; k += 4) {
            std::uint32_t a, b;
            std::memcpy(&a, ref + k, 4);
            std::memcpy(&b, cur + k, 4);
            if (a != b) out.push_back({base + k, b});
        }
    }
}
bool is_num(std::uint32_t b) { const std::uint32_t e = (b >> 23) & 0xFF; return e != 0xFF; }
// a float pair within tolerance (both finite; denormal / zero counted as 0); the relative error out
bool close(std::uint32_t nb, std::uint32_t gb, const Fn& f, double& rel) {
    if (nb == gb) { rel = 0; return true; }
    if (!is_num(nb) || !is_num(gb)) return false;
    auto val = [](std::uint32_t b) { return ((b >> 23) & 0xFF) == 0 ? 0.0 : double(std::bit_cast<float>(b)); };
    const double n = val(nb), g = val(gb);
    const double d = std::fabs(n - g), m = std::max(std::fabs(n), std::fabs(g));
    rel = m > 0 ? d / m : 0;
    // a word that is not a float (a pointer, a count, flags) is far outside any tolerance as a float, except small
    // integers (denormal patterns, read as 0 above): two of them must be equal (+0 and -0 are)
    if (((nb >> 23) & 0xFF) == 0 && ((gb >> 23) & 0xFF) == 0) return ((nb | gb) & 0x7FFFFFFFu) == 0 || nb == gb;
    return d <= double(f.abs_tol) + double(f.rel_tol) * m;
}

void report(const Installed& in, bool final) {
    const Stats& s = in.st;
    const double sp = s.ns_native ? double(s.ns_gen) / double(s.ns_native) : 0;
    std::fprintf(stderr,
                 "hot-check %s %08X%s: %llu calls, %llu checks (%llu skipped near a time event); return bad %llu, cost bad %llu; "
                 "%llu words differ: %llu within tolerance (max rel %.2g), %llu bad; VU0 regs bad %llu, VU0 mem bad %llu; "
                 "native %.0f ns / generated %.0f ns a call (x%.2f)\n",
                 in.fn.name, unsigned(in.fn.address), final ? " (end)" : "", (unsigned long long)s.calls,
                 (unsigned long long)s.checks, (unsigned long long)s.skipped, (unsigned long long)s.ret_bad,
                 (unsigned long long)s.cost_bad, (unsigned long long)s.words, (unsigned long long)s.close, s.max_rel,
                 (unsigned long long)s.bad, (unsigned long long)s.state_bad, (unsigned long long)s.vu0mem_bad,
                 s.checks ? double(s.ns_native) / double(s.checks) : 0.0, s.checks ? double(s.ns_gen) / double(s.checks) : 0.0, sp);
}
void detail_line(Installed& in, const char* what, gaddr a, std::uint32_t n, std::uint32_t g) {
    if (in.st.printed >= 24) return;
    ++in.st.printed;
    std::fprintf(stderr, "hot-check %s: %s %08X native %08X (%g) generated %08X (%g)\n", in.fn.name, what, unsigned(a),
                 unsigned(n), double(std::bit_cast<float>(n)), unsigned(g), double(std::bit_cast<float>(g)));
}

void check_call(Installed& in, const CallArgs& a, CallResult& r, HookEntry next) {
    auto* nb = static_cast<b3host::NativeBackend*>(&b3host::backend());
    const b3host::Windows w = b3host::detail::g_windows;
    if (!w.ram || !w.scratchpad || w.ram_size < kRam || nb->time_event_ - nb->cost() < g_headroom || nb->time_event_ < nb->cost()) {
        ++in.st.skipped;
        in.fn.fn(a, r, next);
        return;
    }
    if (!g_snap) {
        g_snap = new Snap;
        g_snap->ram.resize(kRam);
    }
    Snap& s = *g_snap;
    b3asm::State& vs = b3asm::state();
    std::uint8_t* vu0 = platform::vu0_data_bytes();
    std::memcpy(s.ram.data(), w.ram, kRam);
    std::memcpy(s.spr, w.scratchpad, kSpr);
    s.st = vs;
    std::memcpy(s.vu0, vu0, 4096);
    // the settled VU0 state (MAC / STATUS / tpc / counters) too, so the generated run starts where the native one did
    // (a native that runs the launches itself leaves it as they do)
    const vu0aot::Core core0 = platform::vu0_core();
    const gaddr sp = b3host::backend().stack_pointer();
    // the live arena: this thread's slice up to its top at the call (the callers' locals); above it the callee's own
    // arena locals (dead after the return), other slices other threads'
    gaddr arena_lo = 0, arena_hi = 0;
#if defined(B3NM_MEM) && B3NM_MEM
    if (const b3host::HostThread* ht = b3host::host_thread(); ht->arena_top != nullptr) {
        arena_hi = static_cast<gaddr>(ht->arena_top - w.ram);
        arena_lo = static_cast<gaddr>(ht->arena_end - w.ram) - b3host::kArenaSlice;
    }
#endif
    const CallResult r0 = r;

    // the native run: counted cost, its writes noted, then undone
    using clk = std::chrono::steady_clock;
    const Mode outer = g_mode;
    CallResult rn = r0;
    detail::g_counting = true;
    detail::g_counted = 0;
    g_mode = Mode::kNativeRun;
    const std::uint64_t c0 = nb->cost();
    const auto t0 = clk::now();
    in.fn.fn(a, rn, next);
    const auto t1 = clk::now();
    const std::uint64_t cost_native = detail::g_counted + (nb->cost() - c0);
    detail::g_counting = false;
    std::vector<Word> nram, nspr, nvu;
    diff_words(s.ram.data(), w.ram, kRam, 0, nram);
    diff_words(s.spr, w.scratchpad, kSpr, b3host::kScratchpadBase, nspr);
    diff_words(s.vu0, vu0, 4096, 0, nvu);
    const b3asm::State st_native = vs;
    for (const Word& x : nram) std::memcpy(w.ram + x.addr, s.ram.data() + x.addr, 4);
    std::memcpy(w.scratchpad, s.spr, kSpr);
    std::memcpy(vu0, s.vu0, 4096);
    vs = s.st;
    platform::vu0_core() = core0;

    // the generated run (the reference: its result is kept)
    g_mode = Mode::kGenRun;
    const std::uint64_t c1 = nb->cost();
    const auto t2 = clk::now();
    next(a, r);
    const auto t3 = clk::now();
    const std::uint64_t cost_gen = nb->cost() - c1;
    g_mode = outer;

    Stats& st = in.st;
    ++st.checks;
    st.ns_native += std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
    st.ns_gen += std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(t3 - t2).count());
    if (cost_native != cost_gen) {
        if (st.cost_bad++ < 4)
            std::fprintf(stderr, "hot-check %s: cost native %llu generated %llu\n", in.fn.name,
                         (unsigned long long)cost_native, (unsigned long long)cost_gen);
    }
    double rel = 0;
    if (rn.v0.w[0] != r.v0.w[0] || rn.v0.w[1] != r.v0.w[1]) { ++st.ret_bad; detail_line(in, "v0", 0, rn.v0.w[0], r.v0.w[0]); }
    if (rn.f0 != r.f0 && !close(rn.f0, r.f0, in.fn, rel)) { ++st.ret_bad; detail_line(in, "f0", 0, rn.f0, r.f0); }
    if (rn.f0 != r.f0) st.max_rel = std::max(st.max_rel, rel);

    // RAM and scratchpad: every word either run changed
    auto compare = [&](std::vector<Word>& nw, const std::uint8_t* ref, const std::uint8_t* cur, std::uint32_t n, gaddr base, bool ram) {
        std::vector<Word> gw;
        diff_words(ref, cur, n, base, gw);
        std::sort(nw.begin(), nw.end(), [](const Word& x, const Word& y) { return x.addr < y.addr; });
        std::size_t i = 0, j = 0;
        while (i < nw.size() || j < gw.size()) {
            gaddr ad;
            std::uint32_t nv, gv;
            if (j >= gw.size() || (i < nw.size() && nw[i].addr < gw[j].addr)) {
                ad = nw[i].addr; nv = nw[i].v; std::memcpy(&gv, cur + (ad - base), 4); ++i;
            } else if (i >= nw.size() || gw[j].addr < nw[i].addr) {
                ad = gw[j].addr; gv = gw[j].v; std::memcpy(&nv, ref + (ad - base), 4); ++j;
            } else {
                ad = nw[i].addr; nv = nw[i].v; gv = gw[j].v; ++i; ++j;
            }
            if (ram && ad < sp && ad >= sp - kStackMask) continue;   // the dead guest stack
            if (ram && ad >= b3host::kMainRamSize && (ad < arena_lo || ad >= arena_hi)) continue;   // dead arena / other threads'
            if (nv == gv) continue;
            ++st.words;
            double rl = 0;
            if (close(nv, gv, in.fn, rl)) { ++st.close; st.max_rel = std::max(st.max_rel, rl); }
            else { ++st.bad; detail_line(in, "word", ad, nv, gv); }
        }
    };
    compare(nram, s.ram.data(), w.ram, kRam, 0, true);
    compare(nspr, s.spr, w.scratchpad, kSpr, b3host::kScratchpadBase, false);
    {   // VU0 data memory
        std::vector<Word> gw;
        diff_words(s.vu0, vu0, 4096, 0, gw);
        std::vector<Word> all = nvu;
        all.insert(all.end(), gw.begin(), gw.end());
        for (const Word& x : all) {
            std::uint32_t nv, gv;
            nv = x.v;
            std::memcpy(&gv, vu0 + x.addr, 4);
            bool found = false;
            for (const Word& y : nvu) if (y.addr == x.addr) { nv = y.v; found = true; }
            if (!found) std::memcpy(&nv, s.vu0 + x.addr, 4);
            double rl;
            if (nv != gv && !close(nv, gv, in.fn, rl)) { ++st.vu0mem_bad; detail_line(in, "vu0 data", x.addr, nv, gv); }
        }
    }
    {   // the VU0 registers a launch reads (vf1..vf31 lanes, vi, ACC, Q, I) and the named EE registers the asm left
        for (unsigned k = 1; k < 32; ++k)
            for (unsigned l = 0; l < 4; ++l) {
                const std::uint32_t nv = st_native.vf[k].w[l], gv = vs.vf[k].w[l];
                double rl;
                if (nv != gv && !close(nv, gv, in.fn, rl)) { ++st.state_bad; detail_line(in, "vf (reg*4+lane)", k * 4 + l, nv, gv); }
            }
        for (unsigned k = 0; k < 16; ++k)
            if (st_native.vi[k] != vs.vi[k]) { ++st.state_bad; detail_line(in, "vi", k, st_native.vi[k], vs.vi[k]); }
        double rl;
        if (st_native.q != vs.q && !close(st_native.q, vs.q, in.fn, rl)) { ++st.state_bad; detail_line(in, "Q", 0, st_native.q, vs.q); }
        for (unsigned l = 0; l < 4; ++l)
            if (st_native.acc.w[l] != vs.acc.w[l] && !close(st_native.acc.w[l], vs.acc.w[l], in.fn, rl)) {
                ++st.state_bad;
                detail_line(in, "ACC lane", l, st_native.acc.w[l], vs.acc.w[l]);
            }
    }
    if ((st.checks & (st.checks - 1)) == 0 && st.checks >= 16) report(in, false);
}

void entry(const CallArgs& a, CallResult& r, void* user, HookEntry next) {
    auto& in = *static_cast<Installed*>(user);
    ++in.st.calls;
    if (g_check_every == 0) [[likely]] {
        if (g_time) [[unlikely]] {
            const auto t0 = std::chrono::steady_clock::now();
            if (g_time == 2) next(a, r);
            else in.fn.fn(a, r, next);
            in.st.ns_timed += std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count());
            ++in.st.timed;
            return;
        }
        in.fn.fn(a, r, next);
        return;
    }
    if (g_mode == Mode::kNativeRun) { in.fn.fn(a, r, next); return; }
    if (g_mode == Mode::kGenRun) { next(a, r); return; }
    if (in.st.checks < g_check_max && in.st.calls % g_check_every == 0) {
        check_call(in, a, r, next);
        return;
    }
    in.fn.fn(a, r, next);
}

void at_exit() {
    for (const auto& in : g_installed) {
        if (g_check_every) report(*in, true);
        else if (g_time)
            std::fprintf(stderr, "hot-time %s %08X %s: %llu calls, %.1f ns a call (inclusive), %.3f ms in all\n", in->fn.name,
                         unsigned(in->fn.address), g_time == 2 ? "generated" : "native", (unsigned long long)in->st.timed,
                         in->st.timed ? double(in->st.ns_timed) / double(in->st.timed) : 0.0, double(in->st.ns_timed) / 1e6);
        else if (g_stats) std::fprintf(stderr, "hot: %s %08X: %llu calls\n", in->fn.name, unsigned(in->fn.address),
                                       (unsigned long long)in->st.calls);
    }
}

}  // namespace

std::uint32_t cost_of(gaddr fn) { return row_cost(fn); }

const b3host::NativeOverride* hot_direct_row(gaddr address, NativeFn fn, HookEntry* entry) {
    if (g_check_every != 0 || g_time != 0 || g_stats) return nullptr;   // HOT_STATS counts every call (entry)
    for (const auto& in : g_installed)
        if (in->fn.address == address && in->fn.fn == fn && in->entry) {
            const b3host::NativeOverride* n = b3host::native_override(address);
            if (!n || n->entry != in->entry) return nullptr;   // another hook above it (fn-time, a mod, ...), or off
            *entry = in->entry;
            return n;
        }
    return nullptr;
}

bool install(HookTable& hooks) {
    const char* e = std::getenv("B3NATIVE_HOT");
    const int globe = globe_fast_mode();   // globe.cpp: B3NATIVE_GLOBE_FAST
    const int im3d = im3d_fast_mode();     // im3d.cpp: B3NATIVE_IM3D_FAST
    const int g2d = g2d_fast_mode();       // MENU-30 P4.2 (g2d.cpp): B3NATIVE_G2D_FAST
    const int triclip = triclip_mode();    // triclip.cpp: B3NATIVE_TRICLIP
    const int fxspawn = fxspawn_mode();    // fxspawn.cpp: B3NATIVE_FXSPAWN
    const int spline = spline_mode();      // spline.cpp: B3NATIVE_SPLINE
    const int hull = hull_mode();          // hull2.cpp: B3NATIVE_HULL
    const int hulltris = hulltris_mode();  // hull2.cpp: B3NATIVE_HULLTRIS
    const int nearest = nearest_mode();    // deform.cpp: B3NATIVE_NEAREST
    const int deform = deform_mode();      // deform2.cpp: B3NATIVE_DEFORM
    const int respond = respond_mode();    // respond.cpp: B3NATIVE_RESPOND
    const int worldsphere = worldsphere_mode();   // worldsphere.cpp: B3NATIVE_WORLDSPHERE
    const int sphere16 = sphere16_mode();         // sphere16.cpp: B3NATIVE_SPHERE16
    const int wcache = wsph::wcache_mode();       // worldsphere.cpp: B3NATIVE_WCACHE
    const int parworld = wsph::parworld_mode();   // CRASH60 PARWORLD (worldsphere.cpp): B3NATIVE_PARWORLD
    const int aisub = ai_substep_mode();          // aisub.cpp: B3NATIVE_AI_SUBSTEP
    const int crashsub = crash_substep_mode();    // crashsub.cpp: B3NATIVE_CRASH_SUBSTEP
    const int pmu = pmu_mode();                   // pmu.cpp: B3NATIVE_PMU
    const int rigvis = rigvis_mode();             // rigvis.cpp: B3NATIVE_RIGVIS
    const int camray = camray_mode();             // camray.cpp: B3NATIVE_CAMRAY
    const int stripmemo = stripmemo_mode();       // stripmemo.cpp: B3NATIVE_STRIPMEMO
    const int trafficpos = traffic_pos_mode();    // traffic.cpp: B3NATIVE_TRAFFIC_POS
    const int crashmode = crashmode_mode();       // crashmode.cpp: B3NATIVE_CRASHMODE
    const int sndtree = sndtree_mode();           // sndtree.cpp: B3NATIVE_SNDTREE
    crashmode_set_hooks(&hooks);
    if ((!e || !*e) && globe == 0 && im3d == 0 && g2d == 0 && triclip == 0 && fxspawn == 0 && spline == 0 && hull == 0 &&
        hulltris == 0 && nearest == 0 && deform == 0 && respond == 0 && worldsphere == 0 && sphere16 == 0 && wcache == 0 &&
        parworld == 0 && aisub == 0 && crashsub == 0 && pmu == 0 && rigvis == 0 && camray == 0 && stripmemo == 0 &&
        trafficpos == 0 && crashmode == 0 && sndtree == 0)
        return true;
    std::vector<Fn> all;
    register_wheels(all);
    register_physics(all);
    register_suspension(all);
    register_ai(all);
    register_traffic(all);
    register_world(all);
    register_manager(all);
    register_sort(all);
    register_sound(all);
    register_kdtree(all);
    register_sprcopy(all);
    register_hull(all);
    register_hull2(all);
    register_globe(all);
    register_im3d(all);
    register_g2d(all);
    register_triclip(all);
    register_fxspawn(all);
    register_spline(all);
    register_deform(all);
    register_deform2(all);
    register_respond(all);
    register_worldsphere(all);
    register_sphere16(all);
    register_aisub(all);
    register_crashsub(all);
    register_pmu(all);
    register_rigvis(all);
    register_camray(all);
    register_stripmemo(all);
    register_crashmode(all);
    register_sndtree(all);
    // the list: names / hex addresses, "all", "-<name>"
    std::vector<bool> on(all.size(), false);
    std::string list = e ? e : "";
    for (std::size_t p = 0; p <= list.size();) {
        std::size_t q = list.find(',', p);
        if (q == std::string::npos) q = list.size();
        std::string tok = list.substr(p, q - p);
        p = q + 1;
        if (tok.empty()) continue;
        bool drop = tok[0] == '-';
        if (drop) tok.erase(0, 1);
        bool hit = false;
        for (std::size_t k = 0; k < all.size(); ++k) {
            char hex[16];
            std::snprintf(hex, sizeof hex, "%X", unsigned(all[k].address));
            // Spline shares 0x1618C0 with traffic.cpp's func_001618C0 and takes its place when on, so the hex token
            // "1618C0" names func_001618C0 only; Spline by its name or B3NATIVE_SPLINE
            const bool by_addr = std::strcmp(all[k].name, "Spline") != 0 && std::strtoul(tok.c_str(), nullptr, 16) == all[k].address;
            const bool match = tok == "all" ? all[k].deflt : (tok == all[k].name || by_addr);
            if (match) { on[k] = !drop; hit = true; }
        }
        if (!hit && (tok == "GlobeRender" || std::strtoul(tok.c_str(), nullptr, 16) == 0x003B2EE0u)) {
            // register_globe adds no row in a B3_PS2_FLOAT=1 build; the token ignored, the rest installed
            std::printf("[b3native] HOT: '%s' ignored: GlobeRender is not in this build (B3_PS2_FLOAT=1)\n", tok.c_str());
            continue;
        }
        if (!hit) {
            std::fprintf(stderr, "native_hot: B3NATIVE_HOT: '%s' is not a hot function: nothing installed\n", tok.c_str());
            return false;
        }
    }
    if (globe)   // B3NATIVE_GLOBE_FAST=1/2: GlobeRender on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "GlobeRender") == 0) on[k] = true;
    if (im3d)   // B3NATIVE_IM3D_FAST=1/2: Im3dTristrip and Im3dLinelist on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "Im3dTristrip") == 0 || std::strcmp(all[k].name, "Im3dLinelist") == 0) on[k] = true;
    if (g2d)   // B3NATIVE_G2D_FAST=1/2: G2dDispatch on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "G2dDispatch") == 0) on[k] = true;
    if (triclip)   // B3NATIVE_TRICLIP=1/2: TriClip on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "TriClip") == 0) on[k] = true;
    if (fxspawn)   // B3NATIVE_FXSPAWN=1/2: FxPopcorn and FxSparks on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "FxPopcorn") == 0 || std::strcmp(all[k].name, "FxSparks") == 0) on[k] = true;
    if (spline)   // B3NATIVE_SPLINE=1/2: Spline on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "Spline") == 0) on[k] = true;
    if (hull)   // B3NATIVE_HULL=1/2: HullToHull on (HullMemo, the same address, off) whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k) {
            if (std::strcmp(all[k].name, "HullToHull") == 0) on[k] = true;
            if (std::strcmp(all[k].name, "HullMemo") == 0) on[k] = false;
        }
    if (hulltris)   // B3NATIVE_HULLTRIS=1/2: HullTris on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "HullTris") == 0) on[k] = true;
    if (nearest)   // B3NATIVE_NEAREST=1/2: FindPointNearestTo and NearestPointOnHull on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "FindPointNearestTo") == 0 || std::strcmp(all[k].name, "NearestPointOnHull") == 0) on[k] = true;
    if (deform)   // B3NATIVE_DEFORM=1/2: ImpactBody and CreateDeformedHull on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "ImpactBody") == 0 || std::strcmp(all[k].name, "CreateDeformedHull") == 0) on[k] = true;
    if (respond)   // B3NATIVE_RESPOND=1/2: CollideAndRespondPair on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "CollideAndRespondPair") == 0) on[k] = true;
    if (worldsphere)   // B3NATIVE_WORLDSPHERE=1/2: CacheWorldTris and WorldSphere on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "CacheWorldTris") == 0 || std::strcmp(all[k].name, "WorldSphere") == 0) on[k] = true;
    if (wcache || parworld)   // CacheWorldTris on (its copy holds them) whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "CacheWorldTris") == 0) on[k] = true;
    if (aisub)   // B3NATIVE_AI_SUBSTEP=1/2: AiSubstep on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "AiSubstep") == 0) on[k] = true;
    if (crashsub)   // B3NATIVE_CRASH_SUBSTEP=1/2: CrashSubstep on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "CrashSubstep") == 0) on[k] = true;
    if (pmu)   // B3NATIVE_PMU=1/2/3: PmuUpdate on, manager.cpp's PhysicsManagerUpdate (the same address) off
        for (std::size_t k = 0; k < all.size(); ++k) {
            if (std::strcmp(all[k].name, "PmuUpdate") == 0) on[k] = true;
            if (std::strcmp(all[k].name, "PhysicsManagerUpdate") == 0) on[k] = false;
        }
    if (rigvis || camray || stripmemo)   // CRASH-CPU cuts 1-3: RigVis / KdLine / FlatTexMemo on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k) {
            if (rigvis && std::strcmp(all[k].name, "RigVis") == 0) on[k] = true;
            if (camray && std::strcmp(all[k].name, "KdLine") == 0) on[k] = true;
            if (stripmemo && std::strcmp(all[k].name, "FlatTexMemo") == 0) on[k] = true;
        }
    if (crashmode || sndtree)   // IsCrashMode / ObjStart + ObjFinish on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k) {
            if (crashmode && std::strcmp(all[k].name, "IsCrashMode") == 0) on[k] = true;
            if (sndtree && (std::strcmp(all[k].name, "ObjStart") == 0 || std::strcmp(all[k].name, "ObjFinish") == 0)) on[k] = true;
        }
    if (trafficpos)   // B3NATIVE_TRAFFIC_POS=1: UpdatePosition on whatever the list says
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "UpdatePosition") == 0) on[k] = true;
    if (sphere16)   // B3NATIVE_SPHERE16=1/2: Sphere16 on, manager.cpp's IntersectSphere (the same address) off
        for (std::size_t k = 0; k < all.size(); ++k) {
            if (std::strcmp(all[k].name, "Sphere16") == 0) on[k] = true;
            if (std::strcmp(all[k].name, "IntersectSphere") == 0) on[k] = false;
        }
    {   // Spline and traffic.cpp's func_001618C0 hook the same address: Spline on takes its place
        bool sp = false;
        for (std::size_t k = 0; k < all.size(); ++k)
            if (std::strcmp(all[k].name, "Spline") == 0 && on[k]) sp = true;
        if (sp)
            for (std::size_t k = 0; k < all.size(); ++k)
                if (std::strcmp(all[k].name, "func_001618C0") == 0) on[k] = false;
    }
    {   // TriClip and VU0BSkip hook the same address: TriClip on takes VU0BSkip's place and its test (when it was on)
        bool tc = false, vb = false;
        for (std::size_t k = 0; k < all.size(); ++k) {
            if (std::strcmp(all[k].name, "TriClip") == 0 && on[k]) tc = true;
            if (std::strcmp(all[k].name, "VU0BSkip") == 0 && on[k]) vb = true;
        }
        if (tc) {
            triclip_set_skip(vb);
            for (std::size_t k = 0; k < all.size(); ++k)
                if (std::strcmp(all[k].name, "VU0BSkip") == 0) on[k] = false;
        }
    }
    if (const char* c = std::getenv("B3NATIVE_HOT_CHECK"); c && *c) {
        char* end = nullptr;
        g_check_every = unsigned(std::strtoul(c, &end, 10));
        if (end && *end == ':') g_check_max = std::strtoull(end + 1, &end, 10);
        if (end && *end == ':') g_headroom = std::strtoull(end + 1, nullptr, 10);
    }
    g_stats = [] { const char* s = std::getenv("B3NATIVE_HOT_STATS"); return s && *s == '1'; }();
    if (const char* t = std::getenv("B3NATIVE_HOT_TIME"); t && *t && !g_check_every)
        g_time = std::string(t) == "gen" ? 2 : 1;
    std::vector<Hook> set;
    std::vector<std::unique_ptr<Installed>> mine;
    std::string names;
    bool fx = false;   // either native installed (its install line and end summary)
    bool spl = false;  // installed (its install line and end summary)
    for (std::size_t k = 0; k < all.size(); ++k) {
        if (!on[k]) continue;
        if (!hooks.has_row(all[k].address)) {
            std::fprintf(stderr, "native_hot: %s %08X has no native row: nothing installed\n", all[k].name, unsigned(all[k].address));
            return false;
        }
        auto in = std::make_unique<Installed>();
        in->fn = all[k];
        set.push_back(bind_hook(all[k].address, HookLayer::kPort, &entry, in.get()));
        in->entry = set.back().fn;
        names += (names.empty() ? "" : ",") + std::string(all[k].name);
        if (std::strcmp(all[k].name, "FxPopcorn") == 0 || std::strcmp(all[k].name, "FxSparks") == 0) fx = true;
        if (std::strcmp(all[k].name, "Spline") == 0) spl = true;
        if (globe == 2 && std::strcmp(all[k].name, "GlobeRender") == 0) globe_check_hooks(hooks, set);
        mine.push_back(std::move(in));
    }
    if (im3d == 2) im3d_check_hooks(hooks, set);   // the check's hook on _rwDMAOpenVIFPkt (once)
    if (g2d == 2) g2d_check_hooks(hooks, set);     // G2D_FAST's own pass-through hook there (beside IM3D's when both)
    if (hull == 1) spec_hull_hooks(hooks, set);    // hull2.cpp: above RESPOND's row (installed after it)
    if (parworld) parworld_hooks(hooks, set);      // CRASH60 PARWORLD (worldsphere.cpp)
    if (set.empty()) return true;
    std::string error;
    if (!hooks.install("port:native_hot", set, &error)) {
        std::fprintf(stderr, "native_hot: the hooks were refused: %s\n", error.c_str());
        return false;
    }
    for (auto& in : mine) g_installed.push_back(std::move(in));
    if (fx) fxspawn_announce();
    if (spl) spline_announce();
    if (hull || hulltris) hull_announce();
    if (nearest) nearest_announce();
    if (deform) deform_announce();
    if (respond) respond_announce();
    if (aisub) ai_substep_announce();
    if (crashsub) crash_substep_announce();
    if (pmu) pmu_announce();
    if (rigvis) rigvis_announce();
    if (camray) camray_announce();
    if (stripmemo) stripmemo_announce();
    if (crashmode) crashmode_announce();
    if (sndtree) sndtree_announce();
    if (worldsphere) worldsphere_announce();
    if (sphere16) sphere16_announce();
    if (wcache) wsph::wcache_announce();       // CRASH60 WP-C WCACHE
    if (hullsep_mode()) hullsep_announce();    // CRASH60 WP-D HULLSEP (hull2.cpp)
    if (g2d) g2d_install_report();
    std::printf("native_hot: %zu functions native (%s)%s\n", g_installed.size(), names.c_str(),
                g_check_every ? " -- differential check on (B3NATIVE_HOT_CHECK)" : "");
    if (g_check_every || g_stats || g_time) std::atexit(at_exit);
    return true;
}

// the rows' calls during the run. HOT_TIME / HOT_STATS printed only at exit, which the Vita never reaches (no
// "hot-time" line), so P6's gate (0x1C6210 CacheWorldTriangle calls a step) had no number.
static void hot_rows_counters(std::uint64_t vblank) {
    std::string out;
    char buf[160];
    for (const auto& in : g_installed) {
        Stats& st = in->st;
        const std::uint64_t d = st.calls - st.line_calls;
        if (d) {
            if (g_time && st.timed > st.line_timed)
                std::snprintf(buf, sizeof buf, "; %s %llu +%llu %.0f ns", in->fn.name, (unsigned long long)st.calls, (unsigned long long)d,
                              double(st.ns_timed - st.line_ns) / double(st.timed - st.line_timed));
            else
                std::snprintf(buf, sizeof buf, "; %s %llu +%llu", in->fn.name, (unsigned long long)st.calls, (unsigned long long)d);
            out += buf;
        }
        st.line_calls = st.calls;
        st.line_ns = st.ns_timed;
        st.line_timed = st.timed;
    }
    std::printf("[b3native] HOT-ROWS at VBlank %llu (B3NATIVE_HOT_STATS %d, HOT_TIME %d): name calls +since the last line%s\n",
                (unsigned long long)vblank, g_stats ? 1 : 0, g_time, out.empty() ? ": none" : out.c_str());
}

// the CRASH-P counters during the run (hot.h)
void counters_line(std::uint64_t vblank) {
    if ((g_stats || g_time) && !g_check_every) hot_rows_counters(vblank);
    if (sphere16_mode()) sphere16_counters(vblank);
    if (worldsphere_mode()) worldsphere_counters(vblank);
    if (wsph::wcache_mode()) wsph::wcache_counters(vblank);   // CRASH60 WP-C
    if (wsph::parworld_mode()) parworld_counters(vblank);     // CRASH60 PARWORLD
    if (hullsep_mode()) hullsep_counters(vblank);             // CRASH60 WP-D
    if (ai_substep_mode()) ai_substep_counters(vblank);
    if (crash_substep_mode()) crash_substep_counters(vblank);
    if (pmu_mode()) pmu_counters(vblank);
    if (rigvis_mode()) rigvis_counters(vblank);
    if (camray_mode()) camray_counters(vblank);
    if (stripmemo_mode()) stripmemo_counters(vblank);
    if (crashmode_mode()) crashmode_counters(vblank);
    if (sndtree_mode()) sndtree_counters(vblank);
}

}  // namespace b3native::hot
#endif
