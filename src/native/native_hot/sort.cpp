// native_hot/sort.cpp -- native mode, owner K2b (batch 2): qsort of the physics manager's interval ends (see hot.h).
//   QsortEnds  0x125338 qsort(base, n, 8, func_001B9820): CB3PhysicsManager::Update's sort of its interval ends
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3host/plain_row.h"

#include <algorithm>
#include <cstdio>

// the comparator's generated wrapper (defined in the game units; weak as platform_crt.cpp declares it)
#if defined(_WIN32)
int b3gen_001B9820(b3host::gp<void> a0, b3host::gp<void> a1);
#else
[[gnu::weak]] int b3gen_001B9820(b3host::gp<void> a0, b3host::gp<void> a1);
#endif

namespace b3native::hot {
namespace {

constexpr gaddr kQsort = 0x00125338u;
constexpr gaddr kKeyCmp = 0x001B9820u;

// platform::qsort_key: ref::lt(a, b) == (key(a) < key(b)) for every pair of bit patterns
[[gnu::always_inline]] inline std::int32_t key_of(std::uint32_t b) {
    const std::uint32_t e = b & 0x7F800000u;
    if (e == 0) return 0;
    const std::int32_t mag = e == 0x7F800000u ? 0x7F7FFFFF : static_cast<std::int32_t>(b & 0x7FFFFFFFu);
    return (b >> 31) ? -mag : mag;
}

struct Rec {
    std::int32_t key;
    std::uint32_t lo, hi;   // the 8 record bytes
};

// B&M on host indices; cmp(x, y) = key[x] < key[y] ? -1 : 1 (never 0, so the equal-key runs stay empty)
struct Sorter {
    Rec* v;
    std::uint64_t compares = 0;
    [[gnu::always_inline]] bool lt(std::uint32_t x, std::uint32_t y) {   // cmp(x, y) < 0
        ++compares;
        return v[x].key < v[y].key;
    }
    [[gnu::always_inline]] void swap(std::uint32_t x, std::uint32_t y) { std::swap(v[x], v[y]); }
    void vecswap(std::uint32_t x, std::uint32_t y, std::uint32_t n) {   // disjoint ranges (as retail's r = min(...))
        for (std::uint32_t k = 0; k < n; ++k) std::swap(v[x + k], v[y + k]);
    }
    std::uint32_t med3(std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        return lt(a, b) ? (lt(b, c) ? b : (lt(a, c) ? c : a))
                        : (!lt(b, c) ? b : (lt(a, c) ? a : c));   // cmp(b, c) > 0 <=> !lt(b, c)
    }
    void insertion(std::uint32_t a, std::uint32_t n) {
        for (std::uint32_t pm = a + 1; pm < a + n; ++pm)
            for (std::uint32_t pl = pm; pl > a && !lt(pl - 1, pl); --pl) swap(pl, pl - 1);
    }
    void sort(std::uint32_t a, std::uint32_t n) {
        for (;;) {
            if (n < 7) { insertion(a, n); return; }
            std::uint32_t pm = a + n / 2;
            if (n > 7) {
                std::uint32_t pl = a, pn = a + n - 1;
                if (n > 40) {
                    const std::uint32_t d = n / 8;
                    pl = med3(pl, pl + d, pl + 2 * d);
                    pm = med3(pm - d, pm, pm + d);
                    pn = med3(pn - 2 * d, pn - d, pn);
                }
                pm = med3(pl, pm, pn);
            }
            swap(a, pm);
            std::uint32_t pa = a + 1, pb = pa, pc = a + n - 1, pd = pc;
            bool swapped = false;
            for (;;) {
                // cmp(pb, a) <= 0 <=> lt(pb, a) (no 0); cmp(pc, a) >= 0 <=> !lt(pc, a)
                while (pb <= pc && lt(pb, a)) ++pb;
                while (pb <= pc && !lt(pc, a)) --pc;
                if (pb > pc) break;
                swap(pb, pc);
                swapped = true;
                ++pb;
                --pc;
            }
            if (!swapped) { insertion(a, n); return; }
            const std::uint32_t pn = a + n;
            std::uint32_t r = std::min(pa - a, pb - pa);
            if (r > 0) vecswap(a, pb - r, r);
            r = std::min(pd - pc, pn - pd - 1);
            if (r > 0) vecswap(pb, pn - r, r);
            if ((r = pb - pa) > 1) sort(a, r);
            if ((r = pd - pc) > 1) { a = pn - r; n = r; continue; }
            return;
        }
    }
};

// 0x125338: a0 base, a1 n, a2 es, a3 cmp
void qsort_ends(const CallArgs& a, CallResult& r, HookEntry next) {
    const gaddr base = arg(a, 0), cmp = arg(a, 3);
    const std::uint32_t n = arg(a, 1), es = arg(a, 2);
    const b3host::NativeOverride* row = cmp == kKeyCmp && es == 8 ? b3host::plain_row<kKeyCmp, &::b3gen_001B9820>() : nullptr;
    auto* p = row && n != 0 && !b3host::detail::g_windows.record_stores && n < (1u << 24)
                  ? static_cast<std::uint8_t*>(b3host::host_pointer(base, n * 8u))
                  : nullptr;
    if (p == nullptr) {   // another comparator / size, observed comparator, recorded stores: the platform's sort
        next(a, r);
        return;
    }
    thread_local std::vector<Rec> buf;
    buf.resize(n);
    for (std::uint32_t i = 0; i < n; ++i) {
        std::memcpy(&buf[i].lo, p + 8u * i, 4);
        std::memcpy(&buf[i].hi, p + 8u * i + 4, 4);
        buf[i].key = key_of(buf[i].lo);
    }
    Sorter s{buf.data()};
    s.sort(0, n);
    for (std::uint32_t i = 0; i < n; ++i) {
        std::memcpy(p + 8u * i, &buf[i].lo, 4);
        std::memcpy(p + 8u * i + 4, &buf[i].hi, 4);
    }
    if (row->cost != 0) charge(static_cast<std::uint32_t>(s.compares * row->cost));
    r = CallResult{};
}

}  // namespace

void register_sort(std::vector<Fn>& out) {
    out.push_back({kQsort, "QsortEnds", &qsort_ends, true, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
