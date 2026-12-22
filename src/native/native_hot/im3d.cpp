// native_hot/im3d.cpp -- native mode, MENU-30 G2: B3Im3d's two packet writers made fast and exact (see hot.h).
//   Im3dTristrip 0x365040  B3Im3d::RenderTristrip(const CB3Im3dVertex*, int)
//   Im3dLinelist 0x364920  B3Im3d::RenderLinelist(const CB3Im3dVertex*, int)
//   1  both natives below (installed by hot::install even without B3NATIVE_HOT; never in "all")
//   2  the check: every call runs the generated function (the reference: its effects are the run's) and, on a shadow,
//      the native's packet writer; a pass-through hook on _rwDMAOpenVIFPkt 0x1F3080 takes, when the reference's call
//      returns, farFogPlane (the packet's start), the VU / GPR register file, the three flags (_gbTextured, _gbBFC,
//      _gbLineAA), the input vertices and the packet's bytes as they are before the reference writes them; after the
//      reference, the shadow (seeded with those bytes, written by the native kernel from the copies) is compared qword
//      by qword with the guest's packet, the kernel's farFogPlane with the guest's, and the kernel's register file
//      (b3asm::State: vf, gpr, acc, Q, I, R, vi, fpr, sa, lo / hi, cmsar0) with b3asm::state(). Line "[b3native]
//      IM3D_FAST check: N calls (T RenderTristrip, L RenderLinelist), D differ (Q qwords, F farFogPlane, V register
//      words), S not compared" at calls 1, 2, 4, .. 4096 then every 4096, at once on the first difference with its
//      details. Not compared: the call itself (the same call made by both: RenderTristrip's dispatch with the zeroed
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3host/native_backend.h"
#include "b3host/host_thread.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// the callee's guest-ABI wrapper (defined in its own unit; declared as the generated RenderLinelist declares it)
int b3gen_001F3080(unsigned int a0, unsigned int a1);

namespace b3im3d_fast {
using b3host::gaddr;
using Q = b3asm::Q;

constexpr gaddr kFog = 0x004E27C0u;   // farFogPlane (the open packet's write pointer)
constexpr gaddr kTex = 0x004E2E24u;   // B3Im3d::_gbTextured
constexpr gaddr kBfc = 0x004E2E28u;   // B3Im3d::_gbBFC
constexpr gaddr kAa = 0x004E2E2Cu;    // B3Im3d::_gbLineAA
constexpr std::uint64_t kMaxBytes = 4u << 20;   // the Host access / the check: larger calls take the Guest access

class Vtx;   // CB3Im3dVertex, incomplete as in the generated units (the pointer converted as they convert it)

[[gnu::always_inline]] inline Q q2(std::uint64_t lo, std::uint64_t hi) {
    return b3host::make_u128(static_cast<std::uint32_t>(lo), static_cast<std::uint32_t>(lo >> 32), static_cast<std::uint32_t>(hi),
                             static_cast<std::uint32_t>(hi >> 32));
}
// pextlh $d, $0, (pextlb $d, $0, sx32(lw)): the word's four bytes zero-extended to words
[[gnu::always_inline]] inline Q expand(std::uint32_t c) {
    return b3host::make_u128(c & 0xFFu, (c >> 8) & 0xFFu, (c >> 16) & 0xFFu, c >> 24);
}
[[gnu::always_inline]] inline std::uint32_t min_s(std::uint32_t x, std::uint32_t m) {   // pminw's lane (signed)
    return static_cast<std::int32_t>(x) < static_cast<std::int32_t>(m) ? x : m;
}
// expand, paddw $d, $d, $d, pminw $d, $d, {FF, FF, FF, 80} (RenderTristrip's untextured colour)
[[gnu::always_inline]] inline Q clamp_strip(std::uint32_t c) {
    return b3host::make_u128(min_s(2u * (c & 0xFFu), 0xFFu), min_s(2u * ((c >> 8) & 0xFFu), 0xFFu),
                             min_s(2u * ((c >> 16) & 0xFFu), 0xFFu), min_s(2u * (c >> 24), 0x80u));
}
// expand, paddw, pminw against {FF, FF, 0, 0} (RenderLinelist's untextured colour: its mask m is a ps2_ulong)
[[gnu::always_inline]] inline Q clamp_lines(std::uint32_t c) {
    return b3host::make_u128(min_s(2u * (c & 0xFFu), 0xFFu), min_s(2u * ((c >> 8) & 0xFFu), 0xFFu), min_s(2u * ((c >> 16) & 0xFFu), 0u),
                             min_s(2u * (c >> 24), 0u));
}

// ---- the accesses ----
// Guest: the generated code's, one by one (b3asm::mem: the window decode, fatal outside RAM / scratchpad; lq / sq /
// lqc2 / sqc2 ignore the low four address bits; RenderLinelist's C stores of u_long128 through gp do not)
struct GuestIo {
    Q lq(gaddr a) const { return b3asm::ldq(b3asm::mem(a, 0, 16)); }
    std::uint32_t lw(gaddr a) const { return b3asm::ld<std::uint32_t>(b3asm::mem(a, 0, 4)); }
    void sq(gaddr a, const Q& v) const { b3asm::stq(b3asm::mem(a, 0, 16), v); }
    void sd16(gaddr a, const Q& v) const { *b3host::gp<u_long128>::from_raw(a) = v; }
    std::uint8_t lbu(gaddr a) const { return b3asm::ld<std::uint8_t>(b3asm::mem(a, 0, 1)); }
    bool lbool(gaddr a) const { return b3host::guest_global<bool>(a); }
};
// Host: the input (gi..) and the packet (go..) as host bytes, both 16-aligned in guest terms and wholly in one window
// (so the masked and the plain stores are the same bytes)
struct HostIo {
    gaddr gi;
    const std::uint8_t* hi;
    gaddr go;
    std::uint8_t* ho;
    const std::uint8_t* flags;
    Q lq(gaddr a) const { Q v; std::memcpy(&v, hi + (a - gi), 16); return v; }
    std::uint32_t lw(gaddr a) const { std::uint32_t v; std::memcpy(&v, hi + (a - gi), 4); return v; }
    void sq(gaddr a, const Q& v) const { std::memcpy(ho + (a - go), &v, 16); }
    void sd16(gaddr a, const Q& v) const { std::memcpy(ho + (a - go), &v, 16); }
    std::uint8_t lbu(gaddr a) const { return flags ? flags[(a - kTex) / 4u] : GuestIo{}.lbu(a); }
    bool lbool(gaddr a) const { return flags ? flags[(a - kTex) / 4u] != 0 : GuestIo{}.lbool(a); }
};

[[gnu::always_inline]] inline std::uint32_t strip_count(int n) { return n > 0 ? static_cast<std::uint32_t>(n) : 1u; }
[[gnu::always_inline]] inline std::uint32_t lines_iters(int n) { return n > 0 ? (static_cast<std::uint32_t>(n) + 1u) / 2u : 1u; }
inline std::uint64_t strip_in_bytes(int n) { return 32ull * strip_count(n); }
inline std::uint64_t strip_out_bytes(int n) { return 32ull + 48ull * strip_count(n) + 80ull; }
inline std::uint64_t lines_in_bytes(int n) { return 64ull * lines_iters(n) + 32ull; }   // the last pair reads to +0x60
inline std::uint64_t lines_out_bytes(int n) { return 32ull + 96ull * lines_iters(n) + 64ull; }

// ---- the kernels: everything after the _rwDMAOpenVIFPkt call but the farFogPlane store; the new farFogPlane back ----
// RenderTristrip (unit lines 41-155): v the vertices, f farFogPlane as loaded after the call
template <class Io>
gaddr strip_body(const Io& io, b3asm::State& vs, gaddr v, int n, gaddr f) {
    const std::uint32_t s2 = 3u * static_cast<std::uint32_t>(n);   // sll v0, s1, 1; addu s2, v0, s1
    // sq a1, 0(a3): pcpyld(0, sx32((s2 + 1) | 0x10000000))
    io.sq(f, q2(b3asm::sx32((s2 + 1u) | 0x10000000u), 0));
    // sq v1, 0x10(a3): pcpyld(((s2 << 16 | 0x6C008000) << 32) | 0x01000303, 0x05000000 << 32)
    io.sq(f + 16u, q2(0x0500000000000000ull, (static_cast<std::uint64_t>((s2 << 16) | 0x6C008000u) << 32) | 0x01000303u));
    gaddr o = f + 32u;
    const std::uint32_t count = strip_count(n);
    if (io.lbu(kTex) != 0) {   // lbu v1, _gbTextured; beqz
        Q uv = vs.vf[1];
        for (std::uint32_t i = 0; i < count; ++i, v += 32u, o += 48u) {
            const std::uint32_t c = io.lw(v + 24u);   // lw v1, 0x18(t7)
            uv = io.lq(v + 16u);                      // lqc2 vf1, 0x10(t7)
            const Q pos = io.lq(v);                   // lq a1, 0(t7)
            uv = b3asm::vftoi<3, 12>(uv, uv);         // vftoi12.xy vf1, vf1
            io.sq(o, pos);
            io.sq(o + 16u, uv);
            io.sq(o + 32u, expand(c));
        }
        vs.vf[1] = uv;
    } else {
        for (std::uint32_t i = 0; i < count; ++i, v += 32u, o += 48u) {
            const std::uint32_t c = io.lw(v + 24u);   // lw a1, 0x18(t7)
            const Q pos = io.lq(v);                   // lq a2, 0(t7)
            io.sq(o, pos);
            io.sq(o + 32u, clamp_strip(c));
        }
    }
    io.sq(o, q2(0x10000000u, 0x10000000u));                       // pcpyld v1, v1 (v1 = 0x10000000)
    io.sq(o + 16u, q2(0x10000002u, 0x6C0203F401000404ull));       // pcpyld a2 (0x6C0203F4 << 32 | 0x01000404), t0
    const std::uint64_t tex = io.lbu(kTex);                        // lbu t2, _gbTextured
    io.sq(o + 32u, q2(((((tex << 4) | 0x4Cu) << 15) | 0x30004000u) << 32, 0x412u));
    io.sq(o + 48u, q2(static_cast<std::uint64_t>(io.lbu(kBfc)) << 32, 0));   // lbu v1, _gbBFC; pcpyld 0, v1 << 32
    io.sq(o + 64u, q2(0x10000000u, (0x17000000ull << 32) | (static_cast<std::uint32_t>(n) | 0x04000000u)));
    return o + 80u;
}
// RenderLinelist (unit lines 37-52): v the vertices, p farFogPlane.field_0 as read after the call
template <class Io>
gaddr lines_body(const Io& io, b3asm::State& vs, gaddr v, int n, gaddr p) {
    const std::uint32_t q = 3u * static_cast<std::uint32_t>(n);
    io.sd16(p, q2(b3asm::sx32((q + 1u) | 0x10000000u), 0));
    io.sd16(p + 16u, q2(0x0500000000000000ull, (static_cast<std::uint64_t>((q << 16) | 0x6C008000u) << 32) | 0x01000303u));
    p += 32u;
    const std::uint32_t iters = lines_iters(n);
    if (io.lbool(kTex)) {
        Q f1 = vs.vf[1], f2 = vs.vf[2], f3 = vs.vf[3], f4 = vs.vf[4], g4 = vs.gpr[4];
        for (std::uint32_t i = 0; i < iters; ++i, v += 64u, p += 96u) {
            f1 = io.lq(v);         // lqc2 vf1, 0x0
            f3 = io.lq(v + 48u);   // lqc2 vf3, 0x30
            f2 = io.lq(v + 32u);   // lqc2 vf2, 0x20
            f4 = io.lq(v + 80u);   // lqc2 vf4, 0x50
            f2 = b3asm::vftoi<3, 12>(f2, f2);
            f4 = b3asm::vftoi<3, 12>(f4, f4);
            g4 = expand(io.lw(v + 24u));   // lw a0, 0x18; pextlb; pextlh
            io.sq(p + 32u, g4);
            g4 = expand(io.lw(v + 56u));   // lw a0, 0x38 (after the store above, as the asm)
            io.sq(p + 80u, g4);
            io.sq(p, f1);
            io.sq(p + 16u, f2);
            io.sq(p + 48u, f3);
            io.sq(p + 64u, f4);
        }
        vs.vf[1] = f1;
        vs.vf[2] = f2;
        vs.vf[3] = f3;
        vs.vf[4] = f4;
        vs.gpr[4] = g4;
    } else {
        Q f1 = vs.vf[1], f2 = vs.vf[2], g5 = vs.gpr[5];
        for (std::uint32_t i = 0; i < iters; ++i, v += 64u, p += 96u) {
            f1 = io.lq(v);         // lqc2 vf1, 0x0
            f2 = io.lq(v + 32u);   // lqc2 vf2, 0x20
            g5 = clamp_lines(io.lw(v + 24u));
            io.sq(p + 32u, g5);
            g5 = clamp_lines(io.lw(v + 56u));
            io.sq(p + 80u, g5);
            io.sq(p, f1);
            io.sq(p + 48u, f2);
        }
        vs.vf[1] = f1;
        vs.vf[2] = f2;
        vs.gpr[5] = g5;
    }
    io.sd16(p, q2(0x10000002u, 0x6C0203F401000404ull));
    b3host::ps2_ulong prim;
    if (io.lbool(kAa))
        prim = (static_cast<b3host::ps2_long>(static_cast<int>(io.lbool(kTex))) << 4) | 0xC9;
    else
        prim = (static_cast<b3host::ps2_long>(static_cast<int>(io.lbool(kTex))) << 4) | 0x49;
    io.sd16(p + 16u, q2(((prim << 15) | 0x30004000u) << 32, 0x412u));
    io.sd16(p + 32u, q2(static_cast<b3host::ps2_ulong>(io.lbool(kBfc)) << 32, 1u));
    io.sd16(p + 48u, q2(0x10000000u, 0x1700000000000000ull | (static_cast<std::uint32_t>(n) | 0x04000000u)));
    return p + 64u;
}

// the Host access when v (in bytes) and f (out bytes) are 16-aligned and each wholly in one window
inline bool host_io(HostIo& io, gaddr v, std::uint64_t in, gaddr f, std::uint64_t out) {
    if (((v | f) & 15u) != 0 || in > kMaxBytes || out > kMaxBytes) return false;
    const void* hi = b3host::host_pointer(v, static_cast<std::uint32_t>(in));
    void* ho = b3host::host_pointer(f, static_cast<std::uint32_t>(out));
    if (hi == nullptr || ho == nullptr) return false;
    io = HostIo{v, static_cast<const std::uint8_t*>(hi), f, static_cast<std::uint8_t*>(ho), nullptr};
    return true;
}

std::atomic<std::uint64_t> g_strips{0}, g_lines{0}, g_guest{0};

// ---- the fast functions (as the generated wrappers: native_entry reads the parameters) ----
void strip_fast(const Vtx* p0, int p1) {
    b3asm::State& vs = b3asm::state();
    const gaddr v = b3host::guest_address(p0);
    const std::uint32_t s2 = 3u * static_cast<std::uint32_t>(p1);
    // addiu sp, sp, -0x40; sd ra, 0x30(sp); sq s2, 0x20(sp); sq s1, 0x10(sp); sq s0, 0(sp): the local file's zeros
    const gaddr sp = static_cast<gaddr>(b3asm::sx32(b3host::backend().stack_pointer())) - 64u;
    const Q z{};
    b3asm::st<std::uint64_t>(b3asm::mem(sp, 48, 8), 0);
    b3asm::stq(b3asm::mem(sp, 32, 16), z);
    b3asm::stq(b3asm::mem(sp, 16, 16), z);
    b3asm::stq(b3asm::mem(sp, 0, 16), z);
    {   // jal _rwDMAOpenVIFPkt / addiu a1, s2, 7: the generated call
        b3host::CallArgs a_;
        b3asm::set32(a_.gpr[1], s2 + 7u);
        a_.n_gpr = 8;
        a_.sp = sp;
        b3host::CallResult r_;
        b3host::detail::dispatch(0x001F3080u, a_, r_);
    }
    const gaddr f = static_cast<gaddr>(b3asm::ld<std::int32_t>(b3asm::mem(kFog, 0, 4)));   // lw a3, farFogPlane
    HostIo io{};
    gaddr end;
    if (host_io(io, v, strip_in_bytes(p1), f, strip_out_bytes(p1))) [[likely]] {
        end = strip_body(io, vs, v, p1, f);
    } else {
        end = strip_body(GuestIo{}, vs, v, p1, f);
        g_guest.fetch_add(1, std::memory_order_relaxed);
    }
    b3asm::st<std::uint32_t>(b3asm::mem(kFog, 0, 4), end);   // sw a2, farFogPlane
}
void strip_entry(b3host::gp<void> a0, int a1) { strip_fast(a0.cast<const Vtx>(), a1); }

void lines_fast(const Vtx* v0, int n) {
    b3asm::State& vs = b3asm::state();
    const gaddr v = b3host::guest_address(v0);
    const int q = static_cast<int>(3u * static_cast<std::uint32_t>(n));
    b3host::guest_fn_direct<void(int, int), 0x001F3080u, &::b3gen_001F3080>::call(0, static_cast<int>(static_cast<std::uint32_t>(q) + 6u));
    const gaddr p = b3asm::ld<std::uint32_t>(b3asm::mem(kFog, 0, 4));   // farFogPlane.field_0
    HostIo io{};
    gaddr end;
    if (host_io(io, v, lines_in_bytes(n), p, lines_out_bytes(n))) [[likely]] {
        end = lines_body(io, vs, v, n, p);
    } else {
        end = lines_body(GuestIo{}, vs, v, n, p);
        g_guest.fetch_add(1, std::memory_order_relaxed);
    }
    b3asm::st<std::uint32_t>(b3asm::mem(kFog, 0, 4), end);   // farFogPlane.field_0 = p + 4
}
void lines_entry(b3host::gp<void> a0, int a1) { lines_fast(a0.cast<const Vtx>(), a1); }

bool report_now(std::uint64_t n) { return n <= 4096 ? (n & (n - 1)) == 0 : n % 4096 == 0; }
bool report_fast(std::uint64_t n) { return n <= 262144 ? (n & (n - 1)) == 0 : n % 262144 == 0; }

// ---- the check (=2) ----
struct Check {
    int state = 0;   // 0 idle, 1 the reference running, 2 inside its _rwDMAOpenVIFPkt call, 3 taken, 4 taken
    const b3host::HostThread* thread = nullptr;
    int kind = 0;    // 0 RenderLinelist, 1 RenderTristrip
    gaddr v = 0;
    int n = 0;
    gaddr f = 0;     // farFogPlane after the call
    std::uint8_t flags[3] = {};
    b3asm::State st;   // the register file after the call (the kernel's start)
    std::vector<std::uint8_t> in, out;
    // totals
    std::uint64_t calls = 0, strips = 0, lines = 0, differ = 0, qwords = 0, fogs = 0, regs = 0, skipped = 0;
    std::atomic<std::uint64_t> fallback{0};   // any thread (the calls outside the owner's window)
    bool bad = false, have_first = false, first_printed = false;
    char first[320] = {};
};
Check g_ck;
// the first caller's thread (atomic: any thread may call 0x365040 / 0x364920 / 0x1F3080; only the owner reads or writes
// the Check's other fields)
std::atomic<const b3host::HostThread*> g_owner{nullptr};
bool g_busy = false;   // the owner's only
bool g_dma_hook = false;   // the 0x1F3080 hook installed

void note(Check& c, const char* what, int word, std::uint32_t fast, std::uint32_t orig) {
    c.bad = true;
    if (c.have_first) return;
    c.have_first = true;
    std::snprintf(c.first, sizeof c.first, "call %llu: %s %s n %d at %08X (word %d: fast %08X original %08X)",
                  (unsigned long long)(c.calls + 1), c.kind ? "RenderTristrip" : "RenderLinelist", what, c.n, unsigned(c.f), word,
                  unsigned(fast), unsigned(orig));
}

// the reference's _rwDMAOpenVIFPkt returned: what the kernel starts from
void take() {
    Check& c = g_ck;
    c.f = b3asm::ld<std::uint32_t>(b3asm::mem(kFog, 0, 4));
    c.st = b3asm::state();
    c.flags[0] = b3asm::ld<std::uint8_t>(b3asm::mem(kTex, 0, 1));
    c.flags[1] = b3asm::ld<std::uint8_t>(b3asm::mem(kBfc, 0, 1));
    c.flags[2] = b3asm::ld<std::uint8_t>(b3asm::mem(kAa, 0, 1));
    const std::uint64_t ib = c.kind ? strip_in_bytes(c.n) : lines_in_bytes(c.n);
    const std::uint64_t ob = c.kind ? strip_out_bytes(c.n) : lines_out_bytes(c.n);
    HostIo io{};
    if (!host_io(io, c.v, ib, c.f, ob)) {
        c.state = 4;
        return;
    }
    c.in.resize(static_cast<std::size_t>(ib));
    c.out.resize(static_cast<std::size_t>(ob));
    std::memcpy(c.in.data(), io.hi, c.in.size());
    std::memcpy(c.out.data(), io.ho, c.out.size());
    c.state = 3;
}

void cmp_q(Check& c, const char* what, int k, const Q& fast, const Q& orig) {
    for (int l = 0; l < 4; ++l)
        if (fast.w[l] != orig.w[l]) {
            ++c.regs;
            note(c, what, k * 4 + l, fast.w[l], orig.w[l]);
        }
}
void cmp_w(Check& c, const char* what, int k, std::uint32_t fast, std::uint32_t orig) {
    if (fast != orig) {
        ++c.regs;
        note(c, what, k, fast, orig);
    }
}
// after the reference: the kernel on the copies, compared
void compare() {
    Check& c = g_ck;
    b3asm::State ds = c.st;
    HostIo io{c.v, c.in.data(), c.f, c.out.data(), c.flags};
    const gaddr end = c.kind ? strip_body(io, ds, c.v, c.n, c.f) : lines_body(io, ds, c.v, c.n, c.f);
    const auto* cur = static_cast<const std::uint8_t*>(b3host::host_pointer(c.f, static_cast<std::uint32_t>(c.out.size())));
    if (cur == nullptr) {
        note(c, "packet no longer in one window", -1, 0, c.f);
        return;
    }
    for (std::size_t k = 0; k < c.out.size(); k += 16)
        if (std::memcmp(c.out.data() + k, cur + k, 16) != 0) {
            ++c.qwords;
            for (int l = 0; l < 4; ++l) {
                std::uint32_t x, y;
                std::memcpy(&x, c.out.data() + k + 4 * l, 4);
                std::memcpy(&y, cur + k + 4 * l, 4);
                if (x != y) { note(c, "packet", static_cast<int>(k / 4) + l, x, y); break; }
            }
        }
    const std::uint32_t fog = b3asm::ld<std::uint32_t>(b3asm::mem(kFog, 0, 4));
    if (fog != end) {
        ++c.fogs;
        note(c, "farFogPlane", -1, end, fog);
    }
    const b3asm::State& rs = b3asm::state();
    for (int k = 0; k < 32; ++k) cmp_q(c, "vf (reg*4+lane)", k, ds.vf[k], rs.vf[k]);
    for (int k = 0; k < 32; ++k) cmp_q(c, "gpr (reg*4+lane)", k, ds.gpr[k], rs.gpr[k]);
    cmp_q(c, "ACC lane", 0, ds.acc, rs.acc);
    cmp_w(c, "Q", 0, ds.q, rs.q);
    cmp_w(c, "I", 0, ds.i, rs.i);
    cmp_w(c, "R", 0, ds.r, rs.r);
    for (int k = 0; k < 16; ++k) cmp_w(c, "vi", k, ds.vi[k], rs.vi[k]);
    for (int k = 0; k < 32; ++k) cmp_w(c, "fpr", k, ds.fpr[k], rs.fpr[k]);
    cmp_w(c, "sa", 0, ds.sa, rs.sa);
    const std::uint64_t d64[4] = {ds.lo, ds.hi, ds.lo1, ds.hi1}, r64[4] = {rs.lo, rs.hi, rs.lo1, rs.hi1};
    for (int k = 0; k < 4; ++k) {   // each half on its own (lo, hi, lo1, hi1: words 2k, 2k + 1)
        cmp_w(c, "lo / hi / lo1 / hi1 word", 2 * k, static_cast<std::uint32_t>(d64[k]), static_cast<std::uint32_t>(r64[k]));
        cmp_w(c, "lo / hi / lo1 / hi1 word", 2 * k + 1, static_cast<std::uint32_t>(d64[k] >> 32), static_cast<std::uint32_t>(r64[k] >> 32));
    }
    cmp_w(c, "cmsar0", 0, ds.cmsar0, rs.cmsar0);
}

void check_report() {
    const Check& c = g_ck;
    std::printf("[b3native] IM3D_FAST check: %llu calls (%llu RenderTristrip, %llu RenderLinelist), %llu differ (%llu qwords, "
                "%llu farFogPlane, %llu register words), %llu not compared, %llu to the generated function only%s%s\n",
                (unsigned long long)c.calls, (unsigned long long)c.strips, (unsigned long long)c.lines, (unsigned long long)c.differ,
                (unsigned long long)c.qwords, (unsigned long long)c.fogs, (unsigned long long)c.regs, (unsigned long long)c.skipped,
                (unsigned long long)c.fallback.load(std::memory_order_relaxed), c.have_first ? "; first: " : "", c.have_first ? c.first : "");
}

// the window cleared however the call leaves (a callee's HostError recovered by the run must not leave it armed)
struct WindowGuard {
    WindowGuard() { g_busy = true; }
    ~WindowGuard() {
        g_busy = false;
        g_ck.state = 0;
    }
    WindowGuard(const WindowGuard&) = delete;
    WindowGuard& operator=(const WindowGuard&) = delete;
};

void check_call(int kind, const b3host::CallArgs& a, b3host::CallResult& r, b3native::HookEntry next) {
    Check& c = g_ck;
    const b3host::HostThread* t = b3host::host_thread();
    const b3host::HostThread* owner = nullptr;
    if (g_owner.compare_exchange_strong(owner, t, std::memory_order_relaxed)) owner = t;   // else: owner holds the owner
    if (owner != t || g_busy || !g_dma_hook) {
        c.fallback.fetch_add(1, std::memory_order_relaxed);
        next(a, r);
        return;
    }
    if (c.in.capacity() == 0) {
        c.in.reserve(64u * 1024u);
        c.out.reserve(96u * 1024u);
    }
    c.kind = kind;
    c.v = b3native::hot::arg(a, 0);
    c.n = b3native::hot::iarg(a, 1);
    c.thread = t;
    c.bad = false;
    int got;
    {
        WindowGuard guard;
        c.state = 1;
        next(a, r);   // the reference: its effects are the run's
        got = c.state;
    }
    if (got == 3) compare();
    else if (got == 4) ++c.skipped;
    else note(c, "the _rwDMAOpenVIFPkt call was not seen", -1, 0, 0);
    ++c.calls;
    ++(kind ? c.strips : c.lines);
    if (c.bad) ++c.differ;
    if (report_now(c.calls) || (c.have_first && !c.first_printed)) {
        c.first_printed = c.have_first;
        check_report();
    }
}

void hook_dma(const b3host::CallArgs& a, b3host::CallResult& r, void*, b3native::HookEntry next) {
    Check& c = g_ck;
    // the owner test first: another thread's call never reads the owner's fields
    if (b3host::host_thread() != g_owner.load(std::memory_order_relaxed) || c.state != 1) {
        next(a, r);
        return;
    }
    c.state = 2;   // (a nested call passes through)
    next(a, r);
    take();
}

}  // namespace b3im3d_fast

namespace b3native::hot {

int im3d_fast_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_IM3D_FAST");
        const int v = e && *e ? std::atoi(e) : 0;
        return v == 1 || v == 2 ? v : 0;
    }();
    return m;
}

namespace {

template <int Kind>
void im3d_native(const CallArgs& a, CallResult& r, HookEntry next) {
    namespace f = b3im3d_fast;
    if (im3d_fast_mode() == 2) {
        f::check_call(Kind, a, r, next);
        return;
    }
    std::uint64_t total;
    if constexpr (Kind == 1) {
        // the row's own entry around the fast body (the native chain, any watch hook, IncomingScope)
        b3host::traced_entry<0x00365040u, &b3host::native_entry<&f::strip_entry>>(a, r);
        total = f::g_strips.fetch_add(1, std::memory_order_relaxed) + 1 + f::g_lines.load(std::memory_order_relaxed);
    } else {
        b3host::traced_entry<0x00364920u, &b3host::native_entry<&f::lines_entry>>(a, r);
        total = f::g_lines.fetch_add(1, std::memory_order_relaxed) + 1 + f::g_strips.load(std::memory_order_relaxed);
    }
    if (f::report_fast(total)) [[unlikely]]
        std::printf("[b3native] IM3D_FAST: %llu calls fast (%llu RenderTristrip, %llu RenderLinelist), %llu of them by the "
                    "generated accesses (packet or vertices unaligned / not in one window)\n",
                    (unsigned long long)total, (unsigned long long)f::g_strips.load(std::memory_order_relaxed),
                    (unsigned long long)f::g_lines.load(std::memory_order_relaxed),
                    (unsigned long long)f::g_guest.load(std::memory_order_relaxed));
}

}  // namespace

void register_im3d(std::vector<Fn>& out) {
    // zero tolerance: the generated values in the generated order (B3NATIVE_HOT_CHECK expects 0 words)
    out.push_back({0x00365040u, "Im3dTristrip", &im3d_native<1>, false, 0.0f, 0.0f});
    out.push_back({0x00364920u, "Im3dLinelist", &im3d_native<0>, false, 0.0f, 0.0f});
}

void im3d_check_hooks(HookTable& hooks, std::vector<Hook>& set) {
    if (!hooks.has_row(0x001F3080u)) {
        std::printf("[b3native] IM3D_FAST check: 001F3080 has no native row: the check cannot run (every call to the generated function only)\n");
        return;
    }
    set.push_back(bind_hook(0x001F3080u, HookLayer::kPort, &b3im3d_fast::hook_dma, nullptr));
    b3im3d_fast::g_dma_hook = true;
    std::printf("[b3native] IM3D_FAST=2: the check (the generated functions run; the native packet writer on a shadow, compared)\n");
}

}  // namespace b3native::hot
#endif
