// vu0_spec323.h -- VU0 image 004787D0 entry 323 (IntersectFrustum: the 8 corners of a box against 6 planes;
// vcallms 0xA18 from func_0026AF50 and IntersectFrustum__14GtIntersection) as one specialised function on b3asm::State.
//   State: vf2..vf8 xyz (the corners, pairs 323-329)
//   Core (Vu0Unit::st_, the settled state later launches start from)
//   Core's VF / VI / ACC / I / Q / R are left stale: regs_in rewrites them at every generic launch and nothing reads
//   them between launches (st_ is Vu0Unit's own; the dev check copies it after regs_in).
#ifndef B3NATIVE_VU0_SPEC323_H
#define B3NATIVE_VU0_SPEC323_H

#include "vu0_aot_rt.h"
#include "b3host/eeasm.h"

#include <cstdint>

namespace b3native::vu0spec {
using namespace b3native::vu0aot;

// a value's STATUS bits as an update makes them: Z (bit 0) for a zero lane, S (bit 1) for a negative one
[[gnu::always_inline]] inline std::uint32_t zs_bits(std::uint32_t v) { return std::uint32_t((v << 1) == 0u) | ((v >> 31) << 1); }

// one corner p against the planes pl (lanes 0..NL-1): ACC = acc0, ACC -= pl[0] * p.x, ACC -= pl[1] * p.y, then the z
// msub (MAC only); sg = its masked sign bits (lane l at bit 7 - l), acc = the ACC after the y msub
template <int NL>
[[gnu::always_inline]] inline void corner323(const std::uint32_t (&pl)[4][4], const std::uint32_t* p, const std::uint32_t* acc0,
                                             std::uint32_t& sg, std::uint32_t* acc, std::uint32_t& st) {
    std::uint32_t r[NL];
    _Pragma("GCC unroll 4") for (int l = 0; l < NL; ++l) {
        const std::uint32_t a1 = fr::msub(acc0[l], pl[0][l], p[0]);
        acc[l] = fr::msub(a1, pl[1][l], p[1]);
        r[l] = fr::msub(acc[l], pl[2][l], p[2]);
        if constexpr (B3_VU0_STATUS) st |= zs_bits(a1) | zs_bits(acc[l]) | zs_bits(r[l]);
    }
    sg = 0;
    _Pragma("GCC unroll 4") for (int l = 0; l < NL; ++l) sg |= (r[l] >> 31) << (7 - l);
}

// the frustum test, pairs 272-322, which entries 323 and 330 branch to after setting the corners P (vf1..vf8 xyz) in
// `base` pairs (7 / 8); st: the corner updates' STATUS bits. Returns the launch's pair count.
[[gnu::always_inline]] inline unsigned frustum_272(b3asm::State& s, Core& c, const std::uint32_t (&P)[8][3], std::uint32_t st, unsigned base) {
    std::uint32_t pl[4][4];   // vf9, vf10, vf11, vf12 (pass 1)
    _Pragma("GCC unroll 4") for (int r = 0; r < 4; ++r)
        _Pragma("GCC unroll 4") for (int l = 0; l < 4; ++l) pl[r][l] = s.vf[9 + r].w[l];
    std::uint32_t acc0[4];   // ACC = vf12 * vf0.w (folded: clamp)
    _Pragma("GCC unroll 4") for (int l = 0; l < 4; ++l) {
        acc0[l] = fr::clamp(pl[3][l]);
        if constexpr (B3_VU0_STATUS) st |= zs_bits(acc0[l]);
    }
    // the transposed planes 5, 6 (pairs 307-314, the same values in both passes): vf9..vf12 lane x <- vf13, lane y <-
    // vf14
    std::uint32_t tx[4], ty[4];
    _Pragma("GCC unroll 4") for (int k = 0; k < 4; ++k) {
        tx[k] = fold_addz(s.vf[13].w[k]);
        ty[k] = fold_addz(s.vf[14].w[k]);
        if constexpr (B3_VU0_STATUS) st |= zs_bits(tx[k]) | zs_bits(ty[k]);
    }

    std::uint32_t acc[4], sg = 0;
    std::uint32_t and1 = 0xF0u, or1 = 0;
    _Pragma("GCC unroll 1") for (int k = 0; k < 8; ++k) {
        corner323<4>(pl, P[k], acc0, sg, acc, st);
        and1 &= sg;
        or1 |= sg;
    }
    // the writes every path makes (the corners: the entry's)
    _Pragma("GCC unroll 4") for (int k = 0; k < 4; ++k) {
        s.vf[9 + k].w[0] = tx[k];
        s.vf[9 + k].w[1] = ty[k];
    }
    c.mac = lane_mac(ty[2], 1);
    c.tpc = 323u;
    unsigned n;
    if (and1) {   // pair 313, pass 1: every corner outside one plane
        s.vi[1] = 0; s.vi[2] = 240; s.vi[3] = std::uint16_t(sg); s.vi[4] = std::uint16_t(and1);
        s.vi[5] = std::uint16_t(or1); s.vi[6] = 1;
        n = base + 46;
    } else {
        // pass 2: lanes x, y with the transposed planes; z, w equal pass 1's (and so do their STATUS bits)
        const std::uint32_t pl2[4][4] = {{tx[0], ty[0]}, {tx[1], ty[1]}, {tx[2], ty[2]}, {tx[3], ty[3]}};
        const std::uint32_t acc0b[2] = {fr::clamp(tx[3]), fr::clamp(ty[3])};
        if constexpr (B3_VU0_STATUS) st |= zs_bits(acc0b[0]) | zs_bits(acc0b[1]);
        std::uint32_t and2 = 0xC0u, or2 = or1;
        _Pragma("GCC unroll 1") for (int k = 0; k < 8; ++k) {
            corner323<2>(pl2, P[k], acc0b, sg, acc, st);
            and2 &= sg;
            or2 |= sg;
        }
        s.vi[2] = 192; s.vi[3] = std::uint16_t(sg); s.vi[4] = std::uint16_t(and2); s.vi[5] = std::uint16_t(or2); s.vi[6] = 0;
        if (and2) { s.vi[1] = 0; n = base + 88; }
        else if (or2 == 0) { s.vi[1] = 2; n = base + 92; }
        else { s.vi[1] = 1; n = base + 93; }
    }
    _Pragma("GCC unroll 4") for (int l = 0; l < 4; ++l) s.acc.w[l] = acc[l];
    if constexpr (B3_VU0_STATUS) c.status = (c.status & ~0xFu) | mac_to_status(c.mac) | (st << 6);
    c.stats.pairs += n;
    c.stats.cycles += n;
    return n;
}

// entry 323 (IntersectFrustum): the box corners (pairs 323-329: every add reads the launch's vf6 / vf7 / vf8); returns
// its pair count (the generated program's Rt::now at the end: 53 / 95 / 99 / 100)
[[gnu::noinline]] inline unsigned run_004787D0_323(b3asm::State& s, Core& c) {
    std::uint32_t st = 0;   // the sticky STATUS bits of the updates (B3_VU0_STATUS only)
    // corners (pairs 323-329: every add reads the launch's vf6 / vf7 / vf8)
    std::uint32_t P[8][3];
    _Pragma("GCC unroll 3") for (int l = 0; l < 3; ++l) {
        const std::uint32_t v1 = s.vf[1].w[l], o6 = s.vf[6].w[l], o7 = s.vf[7].w[l], o8 = s.vf[8].w[l];
        P[0][l] = v1;
        P[1][l] = fr::add(v1, o6);        // vf2
        P[3][l] = fr::add(v1, o7);        // vf4
        P[4][l] = fr::add(v1, o8);        // vf5
        P[2][l] = fr::add(P[1][l], o7);   // vf3
        P[5][l] = fr::add(P[1][l], o8);   // vf6
        P[6][l] = fr::add(P[2][l], o8);   // vf7
        P[7][l] = fr::add(P[3][l], o8);   // vf8
        if constexpr (B3_VU0_STATUS)
            for (int k = 1; k < 8; ++k) st |= zs_bits(P[k][l]);
    }
    _Pragma("GCC unroll 3") for (int l = 0; l < 3; ++l)
        for (int k = 1; k < 8; ++k) s.vf[1 + k].w[l] = P[k][l];
    return frustum_272(s, c, P, st, 7);
}

// entry 330 (IntersectFrustum, the extruded box: func 0x274AF0): vf5..vf8 = vf1..vf4 (pairs 330-333: +0 + x, xyz), then
// their y += vf1.w (pairs 334-337, lane y only); the frustum test on vf1..vf8; 54 / 96 / 100 / 101 pairs
[[gnu::noinline]] inline unsigned run_004787D0_330(b3asm::State& s, Core& c) {
    std::uint32_t st = 0;
    std::uint32_t P[8][3];
    const std::uint32_t w = s.vf[1].w[3];
    _Pragma("GCC unroll 4") for (int k = 0; k < 4; ++k) {
        _Pragma("GCC unroll 3") for (int l = 0; l < 3; ++l) {
            P[k][l] = s.vf[1 + k].w[l];
            P[4 + k][l] = fold_addz(P[k][l]);
            if constexpr (B3_VU0_STATUS) st |= zs_bits(P[4 + k][l]);
        }
        P[4 + k][1] = fr::add(P[4 + k][1], w);
        if constexpr (B3_VU0_STATUS) st |= zs_bits(P[4 + k][1]);
        _Pragma("GCC unroll 3") for (int l = 0; l < 3; ++l) s.vf[5 + k].w[l] = P[4 + k][l];
    }
    return frustum_272(s, c, P, st, 8);
}

// tools/native/track_lite.h, B3NATIVE_TRACK_LITE_VU=lean: entry 323's vi1 alone, from the bytes RenderMesh
// (func_0026AF50) loads: box rows vf1 = box+0x30, vf6 = +0x20, vf7 = +0x00, vf8 = +0x10
inline int frustum323_lean(const unsigned char* box, const unsigned char* frq) {
    const auto u32 = [](const unsigned char* p, unsigned i) { std::uint32_t v; __builtin_memcpy(&v, p + 4 * i, 4); return v; };
    std::uint32_t P[8][3];
    _Pragma("GCC unroll 3") for (int l = 0; l < 3; ++l) {   // the corners (pairs 323-329)
        const std::uint32_t v1 = u32(box + 0x30, l), o6 = u32(box + 0x20, l), o7 = u32(box, l), o8 = u32(box + 0x10, l);
        P[0][l] = v1;
        P[1][l] = fr::add(v1, o6);
        P[3][l] = fr::add(v1, o7);
        P[4][l] = fr::add(v1, o8);
        P[2][l] = fr::add(P[1][l], o7);
        P[5][l] = fr::add(P[1][l], o8);
        P[6][l] = fr::add(P[2][l], o8);
        P[7][l] = fr::add(P[3][l], o8);
    }
    std::uint32_t pl[4][4], acc0[4];   // pass 1: vf9..vf12 as loaded, ACC = vf12 * vf0.w
    _Pragma("GCC unroll 4") for (int r = 0; r < 4; ++r)
        _Pragma("GCC unroll 4") for (int l = 0; l < 4; ++l) pl[r][l] = u32(frq + 0x20 + 16 * r, l);
    _Pragma("GCC unroll 4") for (int l = 0; l < 4; ++l) acc0[l] = fr::clamp(pl[3][l]);
    std::uint32_t and1 = 0xF0u, or1 = 0;
    _Pragma("GCC unroll 1") for (int k = 0; k < 8; ++k) {
        std::uint32_t sg = 0;
        _Pragma("GCC unroll 4") for (int l = 0; l < 4; ++l) {
            const std::uint32_t a1 = fr::msub(acc0[l], pl[0][l], P[k][0]);
            const std::uint32_t a2 = fr::msub(a1, pl[1][l], P[k][1]);
            sg |= (fr::msub(a2, pl[2][l], P[k][2]) >> 31) << (7 - l);
        }
        and1 &= sg;
        or1 |= sg;
        if (and1 == 0 && or1 != 0) break;   // pass 1 cannot cull; or2 != 0 already
    }
    if (and1) return 0;
    // pass 2: lanes x, y = the transposed planes 5, 6 (fold_addz of vf13 / vf14's lanes, pairs 307-314)
    std::uint32_t pl2[4][2];
    _Pragma("GCC unroll 4") for (int k = 0; k < 4; ++k) {
        pl2[k][0] = fold_addz(u32(frq, k));
        pl2[k][1] = fold_addz(u32(frq + 0x10, k));
    }
    const std::uint32_t acc0b[2] = {fr::clamp(pl2[3][0]), fr::clamp(pl2[3][1])};
    std::uint32_t and2 = 0xC0u, or2 = or1;
    _Pragma("GCC unroll 1") for (int k = 0; k < 8; ++k) {
        std::uint32_t sg = 0;
        _Pragma("GCC unroll 2") for (int l = 0; l < 2; ++l) {
            const std::uint32_t a1 = fr::msub(acc0b[l], pl2[0][l], P[k][0]);
            const std::uint32_t a2 = fr::msub(a1, pl2[1][l], P[k][1]);
            sg |= (fr::msub(a2, pl2[2][l], P[k][2]) >> 31) << (7 - l);
        }
        and2 &= sg;
        or2 |= sg;
        if (and2 == 0 && or2 != 0) break;
    }
    if (and2) return 0;
    return or2 == 0 ? 2 : 1;
}

}  // namespace b3native::vu0spec

#endif
