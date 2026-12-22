// native_hot/g2d.cpp -- native mode, MENU-30 full speed P4.2 step 1: G2D_FAST, Gt2dRenderer::_Dispatch
// 0x21A4F0 made fast and exact (see hot.h).
//   G2dDispatch 0x21A4F0  Gt2dRenderer::_Dispatch(), hand-written C
//                         0x1F3080 (0x80000000, n), the n quadwords of the Gt2d buffer (*_gau128Buffer 0x4E1950, the
// The rest of the set (RenderSpritesTex 0x219830, FlatTex 0x218D00, GouraudTex 0x2187B0, SetTexture 0x219A20, Suspend /
// Resume 0x219D50 / 0x219CA0) is later work under the same switch.
//                         scratchpad's 0x70002000 in races) copied into RenderWare's DMA stream at farFogPlane
//                         then the gp block reset
//                         _gpuNLoops 0x4E28DC = 0).
//   1  _Dispatch native (installed by hot::install even without B3NATIVE_HOT; never in "all"; the token G2dDispatch)
//   2  the check: every call runs the generated function (the reference: its effects are the run's) and, on a shadow,
//      the native's copy kernel. Before the reference: the gp block 0x4E28D8-0x4E2910, *_gpuNLoops's word and the n
//      quadwords of the buffer (n as the generated code computes it); the shadow buffer is those bytes with the EOP
//      OR applied. A pass-through hook on _rwDMAOpenVIFPkt 0x1F3080 takes its a0 / a1 (compared with 0x80000000 / n)
//      and, when the reference's call returns, farFogPlane, *_gau128Buffer, the gp block, *_gpuNLoops's word, the
//      buffer's bytes (compared with the shadow buffer: the OR and n) and b3asm::State. After the reference: the
//      kernel's packet (the shadow buffer copied by the fast path's kernel) compared qword by qword with the guest's
//      packet [farFogPlane, +16n), the kernel's farFogPlane (+16n) with the guest's, the expected gp block (the block
//      at the callee's return with _gpu64Current = the buffer, _gpuNLoops = 0, _guCurrentPrimType = 11) word by word,
//      the buffer again (nothing after the callee writes it), and b3asm::State (the fast path leaves it as the callee
//      did) with b3asm::state(). Line "[b3native] G2D_FAST check: N calls, D differ (...), S not compared, X to the
//      generated function only" at calls 1, 2, 4, .. 4096 then every 4096, at once on the first difference with its
//      window, the packet overlapping the buffer or the globals 0x4E27C0-0x4E2910, the callee moving *_gau128Buffer,
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3host/native_backend.h"
#include "b3host/host_thread.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// the callee's guest-ABI wrapper (defined in its own unit; declared as the generated _Dispatch declares it)
int b3gen_001F3080(unsigned int a0, unsigned int a1);

namespace b3g2d_fast {
using b3host::gaddr;

constexpr gaddr kDispatch = 0x0021A4F0u;
constexpr gaddr kFog = 0x004E27C0u;      // farFogPlane (the open DMA packet's write pointer)
constexpr gaddr kBufPtr = 0x004E1950u;   // Gt2dRenderer::_gau128Buffer (a pointer to the 512-qw buffer)
constexpr gaddr kCur = 0x004E28D8u;      // _gpu64Current (the gp block's first word)
constexpr gaddr kNLoops = 0x004E28DCu;   // _gpuNLoops (a pointer to the open tag's nloops word)
constexpr gaddr kPrim = 0x004E28E0u;     // _guCurrentPrimType
constexpr gaddr kGpBlock = 0x004E28D8u;
constexpr std::uint32_t kGpBytes = 0x38u;   // 0x4E28D8-0x4E2910
constexpr gaddr kGlobalsLo = kFog, kGlobalsHi = kGpBlock + kGpBytes;   // the packet must not overlap these (check)
constexpr int kMaxQw = 4096;                // the fast copy / the check: larger n takes the generated loops

using Sig = void(unsigned int, unsigned int);   // decltype(_rwDMAOpenVIFPkt) in the generated unit (extern "C")

// the copy kernel (the fast path and the check's shadow): n quadwords, forward, non-overlapping ranges
[[gnu::always_inline]] inline void copy_qw(void* dst, const void* src, int n) {
    std::memcpy(dst, src, static_cast<std::size_t>(n) * 16u);
}

// the host ranges [p, p + bytes) and [q, q + bytes) overlap
inline bool overlaps(const void* p, const void* q, std::size_t bytes) {
    const std::uintptr_t a = reinterpret_cast<std::uintptr_t>(p), b = reinterpret_cast<std::uintptr_t>(q);
    return a < b + bytes && b < a + bytes;
}

std::atomic<std::uint64_t> g_fast{0}, g_loops{0};

// ---- the fast function (as the generated wrapper: native_entry reads no parameters) ----
void dispatch_fast() {
    // the generated unit's lines 37-39, verbatim
    *(b3host::guest_global<b3host::gp<unsigned int>>(kNLoops)) |= 0x8000;
    const int n = b3host::icast<int>((b3host::icast<unsigned int>(((b3host::pcast<unsigned char>((b3host::guest_global<b3host::gp<unsigned char>>(kCur))) - b3host::pcast<unsigned char>((b3host::guest_global<b3host::gp<u_long128>>(kBufPtr)))) + 8)) >> 4));
    b3host::guest_fn_direct<Sig, 0x001F3080u, &::b3gen_001F3080>::call(0x80000000, n);
    // lines 40-42: the source and the destination as host pointers (gp -> T*: the same checked conversions)
    u_long128* src = (b3host::guest_global<b3host::gp<u_long128>>(kBufPtr));
    const gaddr gsrc = b3host::guest_global<b3host::gp<u_long128>>(kBufPtr).raw;
    int i = 0;
    u_long128* dst = b3host::guest_global<b3host::gp<u_long128>>(kFog);
    const gaddr gdst = b3host::guest_global<b3host::gp<u_long128>>(kFog).raw;
    bool fast = false;
    if (n > 0 && n <= kMaxQw && src != nullptr && dst != nullptr) [[likely]] {
        const std::uint32_t bytes = static_cast<std::uint32_t>(n) * 16u;
        // each range wholly in one window (the host bytes the loops walk are the guest's), the two apart
        if (b3host::host_pointer(gsrc, bytes) == static_cast<void*>(src) && b3host::host_pointer(gdst, bytes) == static_cast<void*>(dst) &&
            !overlaps(src, dst, bytes)) {
            copy_qw(dst, src, n);
            src += n;
            dst += n;
            i = n;
            fast = true;
        }
    }
    if (!fast) {
        // lines 43-68, verbatim: the generated loops (n <= 0: nothing; otherwise the cases the memcpy does not take)
        while (i < n - 8) {
            u_long128 a7, a6, a5, a4, a3, a2, a1, a0;
            a0 = src[0];
            a1 = src[1];
            a2 = src[2];
            a3 = src[3];
            a4 = src[4];
            a5 = src[5];
            a6 = src[6];
            a7 = src[7];
            i += 8;
            src += 8;
            dst[0] = a0;
            dst[1] = a1;
            dst[2] = a2;
            dst[3] = a3;
            dst[4] = a4;
            dst[5] = a5;
            dst[6] = a6;
            dst[7] = a7;
            dst += 8;
        }
        while (i < n) {
            *dst = *src;
            i++;
            src++;
            dst++;
        }
        if (n > 0) g_loops.fetch_add(1, std::memory_order_relaxed);
    }
    // lines 69-72, verbatim
    b3host::guest_global<b3host::gp<u_long128>>(kFog) = dst;
    (b3host::guest_global<b3host::gp<unsigned char>>(kCur)) = b3host::pcast<unsigned char>((b3host::guest_global<b3host::gp<u_long128>>(kBufPtr)));
    (b3host::guest_global<int>(kPrim)) = 11;
    (b3host::guest_global<b3host::gp<unsigned int>>(kNLoops)) = 0;
}

bool report_now(std::uint64_t n) { return n <= 4096 ? (n & (n - 1)) == 0 : n % 4096 == 0; }
bool report_fast(std::uint64_t n) { return n <= 262144 ? (n & (n - 1)) == 0 : n % 262144 == 0; }

inline bool rd32(gaddr a, std::uint32_t& v) {
    const void* p = b3host::host_pointer(a, 4);
    if (p == nullptr) return false;
    std::memcpy(&v, p, 4);
    return true;
}

// ---- the check (=2) ----
struct Check {
    int state = 0;   // 0 idle, 1 the reference running, 2 inside its _rwDMAOpenVIFPkt call, 3 taken
    int n = 0;
    bool comparable = false;   // the pre-call snapshot was taken (else only counted as not compared)
    gaddr buf = 0;             // *_gau128Buffer before the call
    gaddr nl = 0;              // *_gpuNLoops before the call
    std::uint32_t nl_exp = 0;  // its word | 0x8000
    // taken at the callee's return
    std::uint32_t a0 = 0, a1 = 0;
    gaddr f = 0, buf2 = 0;
    std::uint32_t nl_at = 0;
    bool nl_ok = false, buf_ok = false;
    std::uint8_t gp_post[kGpBytes] = {};
    b3asm::State st;
    std::vector<std::uint8_t> sh;      // the shadow buffer (the n quadwords before the call, the OR applied)
    std::vector<std::uint8_t> at;      // the buffer when the callee returned
    std::vector<std::uint8_t> out;     // the kernel's packet (the shadow)
    // totals
    std::uint64_t calls = 0, differ = 0, packet = 0, buffer = 0, gpw = 0, fogs = 0, args = 0, nlw = 0, regs = 0, skipped = 0;
    std::atomic<std::uint64_t> fallback{0};   // any thread (the calls outside the owner's window)
    bool bad = false, have_first = false, first_printed = false;
    char first[320] = {};
};
Check g_ck;
// the first caller's thread (atomic: any thread may call 0x21A4F0 / 0x1F3080; only the owner reads or writes the
// Check's other fields)
std::atomic<const b3host::HostThread*> g_owner{nullptr};
bool g_busy = false;       // the owner's only
bool g_dma_hook = false;   // the 0x1F3080 hook installed

void note(Check& c, const char* what, int word, std::uint32_t fast, std::uint32_t orig) {
    c.bad = true;
    if (c.have_first) return;
    c.have_first = true;
    std::snprintf(c.first, sizeof c.first, "call %llu: %s n %d buffer %08X packet %08X (word %d: fast %08X original %08X)",
                  (unsigned long long)(c.calls + 1), what, c.n, unsigned(c.buf), unsigned(c.f), word, unsigned(fast), unsigned(orig));
}

// bytes `fast` (the shadow) against `orig` (the guest's) quadword by quadword; the first differing word noted
std::uint64_t cmp_bytes(Check& c, const char* what, const std::uint8_t* fast, const std::uint8_t* orig, std::size_t bytes) {
    std::uint64_t d = 0;
    for (std::size_t k = 0; k < bytes; k += 16)
        if (std::memcmp(fast + k, orig + k, 16) != 0) {
            ++d;
            for (int l = 0; l < 4; ++l) {
                std::uint32_t x, y;
                std::memcpy(&x, fast + k + 4 * l, 4);
                std::memcpy(&y, orig + k + 4 * l, 4);
                if (x != y) { note(c, what, static_cast<int>(k / 4) + l, x, y); break; }
            }
        }
    return d;
}
void cmp_q(Check& c, const char* what, int k, const b3asm::Q& fast, const b3asm::Q& orig) {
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
void cmp_state(Check& c, const b3asm::State& ds, const b3asm::State& rs) {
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

// before the reference: n as the generated code computes it, the shadow buffer; false: not comparable
bool snapshot() {
    Check& c = g_ck;
    std::uint32_t cur = 0, buf = 0, nl = 0, w = 0;
    if (!rd32(kCur, cur) || !rd32(kBufPtr, buf) || !rd32(kNLoops, nl)) return false;
    c.buf = buf;
    c.nl = nl;
    c.n = static_cast<int>((cur - buf + 8u) >> 4);   // the guest addresses' difference
    if (c.n < 0 || c.n > kMaxQw) return false;
    const std::uint32_t bytes = static_cast<std::uint32_t>(c.n) * 16u;
    const void* hb = b3host::host_pointer(buf, bytes ? bytes : 1u);
    const void* hc = b3host::host_pointer(cur, 1u);
    if (hb == nullptr || hc == nullptr) return false;
    // the generated n is a host-pointer difference: the same only when both are in the buffer's window
    if (static_cast<const std::uint8_t*>(hc) - static_cast<const std::uint8_t*>(hb) != static_cast<std::ptrdiff_t>(static_cast<std::int32_t>(cur - buf))) return false;
    if (!rd32(nl, w)) return false;
    c.nl_exp = w | 0x8000u;
    c.sh.resize(bytes);
    if (bytes) std::memcpy(c.sh.data(), hb, bytes);
    if (nl >= buf && nl - buf + 4u <= bytes) std::memcpy(c.sh.data() + (nl - buf), &c.nl_exp, 4);   // the OR, as the guest's
    return true;
}

// the reference's _rwDMAOpenVIFPkt returned: what the kernel starts from
void take() {
    Check& c = g_ck;
    c.state = 3;
    std::uint32_t f = 0, b2 = 0;
    c.buf_ok = rd32(kFog, f) && rd32(kBufPtr, b2);
    c.f = f;
    c.buf2 = b2;
    c.nl_ok = rd32(c.nl, c.nl_at);
    c.st = b3asm::state();
    if (const void* g = b3host::host_pointer(kGpBlock, kGpBytes)) std::memcpy(c.gp_post, g, kGpBytes);
    else c.buf_ok = false;
    const std::size_t bytes = c.sh.size();
    c.at.resize(bytes);
    if (bytes) {
        if (const void* hb = b3host::host_pointer(c.buf, static_cast<std::uint32_t>(bytes))) std::memcpy(c.at.data(), hb, bytes);
        else c.buf_ok = false;
    }
}

// after the reference: the kernel on the shadow, compared; false: not comparable
bool compare() {
    Check& c = g_ck;
    if (!c.buf_ok || c.buf2 != c.buf) return false;
    const std::uint32_t bytes = static_cast<std::uint32_t>(c.n) * 16u;
    const void* hb = b3host::host_pointer(c.buf, bytes ? bytes : 1u);
    std::uint8_t* hp = bytes ? static_cast<std::uint8_t*>(b3host::host_pointer(c.f, bytes)) : nullptr;
    if (hb == nullptr || (bytes && hp == nullptr)) return false;
    if (bytes) {
        if (overlaps(hb, hp, bytes)) return false;
        const std::uint64_t lo = c.f, hi = static_cast<std::uint64_t>(c.f) + bytes;
        if (lo < kGlobalsHi && kGlobalsLo < hi) return false;
        if (c.nl >= c.f && static_cast<std::uint64_t>(c.nl) + 4u <= hi) return false;   // the word copied over
    }
    // the callee's arguments (the same guest_fn_direct call: a0 0x80000000, a1 n)
    if (c.a0 != 0x80000000u) { ++c.args; note(c, "_rwDMAOpenVIFPkt a0", 0, 0x80000000u, c.a0); }
    if (c.a1 != static_cast<std::uint32_t>(c.n)) { ++c.args; note(c, "_rwDMAOpenVIFPkt a1 (n)", 1, static_cast<std::uint32_t>(c.n), c.a1); }
    // the EOP OR (*_gpuNLoops's word at the callee's return)
    if (!c.nl_ok || c.nl_at != c.nl_exp) { ++c.nlw; note(c, "*_gpuNLoops word", 0, c.nl_exp, c.nl_at); }
    // the buffer at the callee's return and now against the shadow buffer
    if (bytes) {
        c.buffer += cmp_bytes(c, "buffer at the callee's return", c.sh.data(), c.at.data(), bytes);
        c.buffer += cmp_bytes(c, "buffer after the call", c.sh.data(), static_cast<const std::uint8_t*>(hb), bytes);
    }
    // the kernel's packet
    if (bytes) {
        c.out.resize(bytes);
        copy_qw(c.out.data(), c.sh.data(), c.n);
        c.packet += cmp_bytes(c, "packet", c.out.data(), hp, bytes);
    }
    // farFogPlane: the packet's end (canonical, as gp(T*) stores it)
    std::uint32_t fog = 0;
    const void* hf = b3host::host_pointer(c.f, bytes ? bytes : 1u);
    const std::uint32_t fog_exp = hf ? b3host::guest_address(static_cast<const std::uint8_t*>(hf) + bytes) : c.f + bytes;
    if (!rd32(kFog, fog) || fog != fog_exp) { ++c.fogs; note(c, "farFogPlane", -1, fog_exp, fog); }
    // the gp block: the callee's-return block with the three stores
    std::uint8_t exp[kGpBytes];
    std::memcpy(exp, c.gp_post, kGpBytes);
    const std::uint32_t cur_exp = b3host::guest_address(hb), zero = 0, eleven = 11;
    std::memcpy(exp + (kCur - kGpBlock), &cur_exp, 4);
    std::memcpy(exp + (kNLoops - kGpBlock), &zero, 4);
    std::memcpy(exp + (kPrim - kGpBlock), &eleven, 4);
    if (const void* g = b3host::host_pointer(kGpBlock, kGpBytes)) {
        for (std::uint32_t k = 0; k < kGpBytes; k += 4) {
            std::uint32_t x, y;
            std::memcpy(&x, exp + k, 4);
            std::memcpy(&y, static_cast<const std::uint8_t*>(g) + k, 4);
            if (x != y) { ++c.gpw; note(c, "gp block word (from 0x4E28D8)", static_cast<int>(k / 4), x, y); }
        }
    }
    // b3asm::State: the fast path leaves it as the callee did
    cmp_state(c, c.st, b3asm::state());
    return true;
}

void check_report() {
    const Check& c = g_ck;
    std::printf("[b3native] G2D_FAST check: %llu calls, %llu differ (%llu packet qwords, %llu buffer qwords, %llu gp-block words, "
                "%llu farFogPlane, %llu callee args, %llu NLoops words, %llu register words), %llu not compared, %llu to the "
                "generated function only%s%s\n",
                (unsigned long long)c.calls, (unsigned long long)c.differ, (unsigned long long)c.packet, (unsigned long long)c.buffer,
                (unsigned long long)c.gpw, (unsigned long long)c.fogs, (unsigned long long)c.args, (unsigned long long)c.nlw,
                (unsigned long long)c.regs, (unsigned long long)c.skipped, (unsigned long long)c.fallback.load(std::memory_order_relaxed),
                c.have_first ? "; first: " : "", c.have_first ? c.first : "");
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

void check_call(const b3host::CallArgs& a, b3host::CallResult& r, b3native::HookEntry next) {
    Check& c = g_ck;
    const b3host::HostThread* t = b3host::host_thread();
    const b3host::HostThread* owner = nullptr;
    if (g_owner.compare_exchange_strong(owner, t, std::memory_order_relaxed)) owner = t;   // else: owner holds the owner
    if (owner != t || g_busy || !g_dma_hook) {
        c.fallback.fetch_add(1, std::memory_order_relaxed);
        next(a, r);
        return;
    }
    if (c.sh.capacity() == 0) {   // the buffer's 512 quadwords (larger n grows once)
        c.sh.reserve(8192);
        c.at.reserve(8192);
        c.out.reserve(8192);
    }
    c.bad = false;
    c.f = 0;
    c.comparable = snapshot();
    int got;
    {
        WindowGuard guard;
        c.state = 1;
        next(a, r);   // the reference: its effects are the run's
        got = c.state;
    }
    ++c.calls;
    if (!c.comparable || got != 3 || !compare()) ++c.skipped;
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
    c.a0 = a.gpr[0].w[0];   // a0 (CallArgs::gpr[0] is $a0)
    c.a1 = a.gpr[1].w[0];
    next(a, r);
    take();
}

// at exit always one line for the mode (0 calls included: an item's "calls above 0" reads a line, not its absence)
void at_exit_report(int mode) {
    if (mode == 2) check_report();
    else {
        const std::uint64_t f = g_fast.load(std::memory_order_relaxed);
        std::printf("[b3native] G2D_FAST: %llu _Dispatch calls fast, %llu of them by the generated loops (n above %d, a range "
                        "not in one window or the two overlapping) (exit)\n",
                        (unsigned long long)f, (unsigned long long)g_loops.load(std::memory_order_relaxed), kMaxQw);
    }
}

}  // namespace b3g2d_fast

namespace b3native::hot {

int g2d_fast_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_G2D_FAST");
        const int v = e && *e ? std::atoi(e) : 0;
        return v == 1 || v == 2 ? v : 0;
    }();
    return m;
}

namespace {

void g2d_dispatch_native(const CallArgs& a, CallResult& r, HookEntry next) {
    namespace f = b3g2d_fast;
    if (g2d_fast_mode() == 2) {
        f::check_call(a, r, next);
        return;
    }
    // the row's own entry around the fast body (the native chain, any watch hook, IncomingScope)
    b3host::traced_entry<f::kDispatch, &b3host::native_entry<&f::dispatch_fast>>(a, r);
    const std::uint64_t total = f::g_fast.fetch_add(1, std::memory_order_relaxed) + 1;
    if (f::report_fast(total)) [[unlikely]]
        std::printf("[b3native] G2D_FAST: %llu _Dispatch calls fast, %llu of them by the generated loops (n above %d, a range "
                    "not in one window or the two overlapping)\n",
                    (unsigned long long)total, (unsigned long long)f::g_loops.load(std::memory_order_relaxed), f::kMaxQw);
}

}  // namespace

void register_g2d(std::vector<Fn>& out) {
    // zero tolerance: the generated bytes (B3NATIVE_HOT_CHECK expects 0 words)
    out.push_back({0x0021A4F0u, "G2dDispatch", &g2d_dispatch_native, false, 0.0f, 0.0f});
}

void g2d_install_report() {
    static bool once = false;
    if (once) return;
    once = true;
    std::atexit([] { b3g2d_fast::at_exit_report(g2d_fast_mode()); });
}

void g2d_check_hooks(HookTable& hooks, std::vector<Hook>& set) {
    if (!hooks.has_row(0x001F3080u)) {
        std::printf("[b3native] G2D_FAST check: 001F3080 has no native row: the check cannot run (every call to the generated function only)\n");
        return;
    }
    set.push_back(bind_hook(0x001F3080u, HookLayer::kPort, &b3g2d_fast::hook_dma, nullptr));
    b3g2d_fast::g_dma_hook = true;
    std::printf("[b3native] G2D_FAST=2: the check (the generated _Dispatch runs; the native copy kernel on a shadow, compared)\n");
}

}  // namespace b3native::hot
#endif
