// native_hot/sprcopy.cpp -- native mode, GT-1: the effects' copy through the scratchpad (see hot.h).
//   SprCopy  0x2F34C0 func_002F34C0(dst, src, n): n bytes RAM -> RAM in 8 KB chunks
#if B3_NATIVE_MODE
#include "hot.h"

#include <cstdio>
#include <cstdlib>

namespace b3native::hot {
namespace {

constexpr gaddr kSprCopy = 0x002F34C0u;
constexpr std::uint32_t kChunk = 0x2000u;

// B3NATIVE_HOT_STATS=1: calls, the chunks they move and those copied straight, at exit
std::uint64_t g_calls = 0, g_chunks = 0, g_straight = 0;
void at_exit_counts() {
    std::fprintf(stderr, "hot: GT-1 SprCopy: %llu calls, %llu chunks, %llu copied straight\n", (unsigned long long)g_calls,
                 (unsigned long long)g_chunks, (unsigned long long)g_straight);
}
bool stats_on() {
    static const bool on = [] {
        const char* e = std::getenv("B3NATIVE_HOT_STATS");
        const bool o = e && *e == '1';
        if (o) std::atexit(at_exit_counts);
        return o;
    }();
    return on;
}

void spr_copy(const CallArgs& a, CallResult& r, HookEntry next) {
    const gaddr dst = arg(a, 0) & ~15u, src = arg(a, 1) & ~15u;
    const std::int32_t n = iarg(a, 2);
    if (stats_on()) [[unlikely]] {
        ++g_calls;
        g_chunks += n > 0 ? (std::uint32_t(n) + kChunk - 1u) / kChunk : 0u;
    }
    if (n <= std::int32_t(kChunk)) { next(a, r); return; }
    const std::uint32_t k = (std::uint32_t(n) - 1u) / kChunk;   // the chunks before the last (>= 1)
    // the last chunk's bytes (its QWC: len >> 4 quadwords) and what the call's transfers touch in RAM, from src / dst
    const std::uint32_t last = ((std::uint32_t(n) - k * kChunk) >> 4) << 4;
    const std::uint32_t span = k * kChunk + last;
    const b3host::Windows& w = b3host::detail::g_windows;
    if (!w.ram || !w.scratchpad || src >= b3host::kMainRamSize || dst >= b3host::kMainRamSize ||
        span > b3host::kMainRamSize - src || span > b3host::kMainRamSize - dst || (src < dst + span && dst < src + span)) {
        if (stats_on() && g_calls <= 4) [[unlikely]]
            std::fprintf(stderr, "hot: GT-1 SprCopy: generated for dst %08X src %08X n %d\n", unsigned(arg(a, 0)), unsigned(arg(a, 1)), int(n));
        next(a, r);
        return;
    }
    if (stats_on()) [[unlikely]] g_straight += k;
    for (std::uint32_t i = 0; i < k; ++i) std::memcpy(w.ram + dst + i * kChunk, w.ram + src + i * kChunk, kChunk);
    // the scratchpad's upper half past what the last chunk's toSPR writes keeps the chunk before it
    std::memcpy(w.scratchpad + 0x2000u + last, w.ram + src + (k - 1u) * kChunk + last, kChunk - last);
    CallArgs t = a;
    auto set = [&t](unsigned i, std::uint32_t v) {
        const std::uint64_t x = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(v)));
        t.gpr[i].w[0] = static_cast<std::uint32_t>(x);
        t.gpr[i].w[1] = static_cast<std::uint32_t>(x >> 32);
    };
    set(0, arg(a, 0) + k * kChunk);
    set(1, arg(a, 1) + k * kChunk);
    set(2, std::uint32_t(n) - k * kChunk);
    next(t, r);
}

}  // namespace

void register_sprcopy(std::vector<Fn>& out) { out.push_back({kSprCopy, "SprCopy", &spr_copy, true}); }

}  // namespace b3native::hot
#endif
