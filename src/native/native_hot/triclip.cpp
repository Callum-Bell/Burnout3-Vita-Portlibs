// native_hot/triclip.cpp -- native mode, RACE-GT TriClip: func_00272EA0 0x272EA0 (tri, -, planes, out, normal)
//   - MAC: the only flag reads are pairs 366 and 374 (vi5 / vi4 = MAC & vi15 = 128)
//   - Q: the only reads are pairs 382 / 418, each the cycle its own DIV (375 / 411, latency 7) commits
//   - CLIP / P: never written. Branches read VI registers written two or more pairs earlier
#if B3_NATIVE_MODE
#include "hot.h"

#include "platform_vu0.h"
#include "vu0_aot_rt.h"

#include "b3host/dataflow.h"
#include "b3host/fenv.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>

namespace b3native::hot {
namespace {

namespace fr = b3fp::vufast;
using vu0aot::fold_addz;
using vu0aot::lane_mac;
using vu0aot::mac_to_status;

constexpr gaddr kTriClip = 0x00272EA0u;
constexpr gaddr kVu0Image = 0x004787D0u;          // vu_game_004787D0: the collision programs
constexpr std::uint32_t kOne = 0x3F800000u;       // vf0.w
constexpr std::int32_t kMaxPlanes = 64;
constexpr std::uint32_t kOutMax = 3u + 64u;       // out entries checked before a call (and saved by the =2 check)
constexpr bool kStatus = B3_VU0_STATUS != 0;
// STATUS's sticky bits are every push's here (push): the generated program keeps every push only without
// B3_VU0_DEAD_FLAGS, which vu0_aot_rt.h ties to !B3_VU0_STATUS; a build that set both would differ
static_assert(!(B3_VU0_STATUS) || !(B3_VU0_DEAD_FLAGS), "triclip.cpp: B3_VU0_STATUS with B3_VU0_DEAD_FLAGS: sticky STATUS bits differ");
constexpr std::uint32_t kMaxPairs = 4096u * 64u;  // Vu0Unit::call's limit (the generated program's cycle_limit)
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif

using u16 = std::uint16_t;
using u32 = std::uint32_t;

// the VU0 registers the launches read and write (b3asm::State's VF / ACC / Q / VI; vf0 and vi0 read as constants)
struct Regs {
    u32 vf[32][4];
    u32 acc[4];
    u32 q;
    u16 vi[16];
};
// one call's flag / Q state (see the head): the last MAC push, STATUS's ORed pushes and Q bits, the last RSQRT's
// operand
struct Run {
    u32 mac = 0;
    u32 macor = 0;
    u32 qs = 0, qsor = 0;
    u32 rsqrt_d = 0;
    std::uint64_t pairs347 = 0;
    std::uint32_t launches347 = 0;
};

[[gnu::always_inline]] inline u32* qw(u32* mem, u32 a) { return mem + (a & 255u) * 4u; }
[[gnu::always_inline]] inline void load4(u32* d, const u32* m) { std::memcpy(d, m, 16); }
[[gnu::always_inline]] inline void store4(u32* m, const u32* v) { std::memcpy(m, v, 16); }
// a flag push (an FMAC result's MAC bits): only STATUS's sticky bits gather them all
[[gnu::always_inline]] inline void push(Run& run, u32 m) {
    if constexpr (kStatus) run.macor |= m;
    else (void)run, (void)m;
}
[[gnu::always_inline]] inline u32 mac3(u32 u0, u32 u1, u32 u2) { return lane_mac(u0, 0) | lane_mac(u1, 1) | lane_mac(u2, 2); }
// DIV (vf0.w / d) and RSQRT (vf0.w / sqrt d): their STATUS I / D bits (the generated program's tests)
[[gnu::always_inline]] inline void div_status(Run& run, u32 d) {
    if constexpr (kStatus) {
        u32 st = 0;
        if ((fr::clamp(d) & 0x7FFFFFFFu) == 0) st = (fr::clamp(kOne) & 0x7FFFFFFFu) ? 0x20u : 0x10u;
        run.qs = st;
        run.qsor |= st;
    } else {
        (void)run, (void)d;
    }
}
[[gnu::always_inline]] inline void rsqrt_status(Run& run, u32 d) {
    if constexpr (kStatus) {
        u32 st = 0;
        if ((fr::clamp(d) & 0x7FFFFFFFu) == 0) st = 0x20u;
        else if (d & 0x80000000u) st = 0x10u;
        run.qs = st;
        run.qsor |= st;
    } else {
        (void)run, (void)d;
    }
}

// entry 338 (9 pairs): the triangle to qwords 0-2, vf2 = vf2 - vf2, vi1 = 3, vi13 = 0, vi14 = 128
[[gnu::always_inline]] inline void launch338(Regs& r, u32* mem, Run& run) {
    auto& vf = r.vf;
    store4(qw(mem, 0u), vf[1]);
    store4(qw(mem, 1u), vf[2]);
    const u32 u0 = fr::sub(vf[2][0], vf[2][0]), u1 = fr::sub(vf[2][1], vf[2][1]), u2 = fr::sub(vf[2][2], vf[2][2]),
              u3 = fr::sub(vf[2][3], vf[2][3]);
    store4(qw(mem, 2u), vf[3]);
    vf[2][0] = u0;
    vf[2][1] = u1;
    vf[2][2] = u2;
    vf[2][3] = u3;
    const u32 m = mac3(u0, u1, u2) | lane_mac(u3, 3);
    push(run, m);
    run.mac = m;
    r.vi[1] = 3u;
    r.vi[13] = 0u;
    r.vi[14] = 128u;
}

// entry 347 (one plane, vf1 = (n.xyz, w)): the polygon at vi13 (vi1 vertices) clipped into vi14's buffer; vi6 / vi1 =
// the count, the buffers swapped; the pairs it ran
[[gnu::noinline]] u32 launch347(Regs& r, u32* mem, Run& run) {
    auto& vf = r.vf;
    auto& vi = r.vi;
    auto& acc = r.acc;
    vi[7] = u16(vi[1] - 1u);
    vi[12] = u16(vi[7] + vi[13]);
    // 349: vadd.xyz vf2, vf2, vf1 (the normals' sum) | lq vf18, 0(vi12) (the last vertex)
    {
        const u32 u0 = fr::add(vf[2][0], vf[1][0]), u1 = fr::add(vf[2][1], vf[1][1]), u2 = fr::add(vf[2][2], vf[1][2]);
        load4(vf[18], qw(mem, vi[12]));
        vf[2][0] = u0;
        vf[2][1] = u1;
        vf[2][2] = u2;
        push(run, mac3(u0, u1, u2));
    }
    vi[15] = 128u;
    vi[6] = vi[14];
    vi[8] = 0u;
    // 353: vmul.xyz vf5, vf1, vf18 | iadd vi12, vi8, vi13
    {
        const u32 u0 = fr::mul(vf[1][0], vf[18][0]), u1 = fr::mul(vf[1][1], vf[18][1]), u2 = fr::mul(vf[1][2], vf[18][2]);
        vi[12] = u16(vi[8] + vi[13]);
        vf[5][0] = u0;
        vf[5][1] = u1;
        vf[5][2] = u2;
        push(run, mac3(u0, u1, u2));
    }
    // 354: vf21.x = vf0.w (+0 + x) | vf4 = vf18
    {
        const u32 u0 = fold_addz(kOne);
        load4(vf[4], vf[18]);
        vf[21][0] = u0;
        push(run, lane_mac(u0, 0));
    }
    // 355: vf19.xyz = vf2 * vf2 | lq vf6, 0(vi12) (the first vertex)
    {
        const u32 u0 = fr::mul(vf[2][0], vf[2][0]), u1 = fr::mul(vf[2][1], vf[2][1]), u2 = fr::mul(vf[2][2], vf[2][2]);
        load4(vf[6], qw(mem, vi[12]));
        vf[19][0] = u0;
        vf[19][1] = u1;
        vf[19][2] = u2;
        push(run, mac3(u0, u1, u2));
    }
    // 357-360: vf5.x = (vf5.x + vf5.y) + vf21.x * vf5.z; vf19.x likewise (ACC.x through)
    acc[0] = fr::add(vf[5][0], vf[5][1]);
    push(run, lane_mac(acc[0], 0));
    vf[5][0] = fr::madd(acc[0], vf[21][0], vf[5][2]);
    push(run, lane_mac(vf[5][0], 0));
    acc[0] = fr::add(vf[19][0], vf[19][1]);
    push(run, lane_mac(acc[0], 0));
    vf[19][0] = fr::madd(acc[0], vf[21][0], vf[19][2]);
    push(run, lane_mac(vf[19][0], 0));
    // 361: vf7.xyz = vf1 * vf6
    {
        const u32 u0 = fr::mul(vf[1][0], vf[6][0]), u1 = fr::mul(vf[1][1], vf[6][1]), u2 = fr::mul(vf[1][2], vf[6][2]);
        vf[7][0] = u0;
        vf[7][1] = u1;
        vf[7][2] = u2;
        push(run, mac3(u0, u1, u2));
    }
    // 362: vf20.x = vf5.x - vf1.w (the last vertex's distance; MAC read at 366)
    vf[20][0] = fr::sub(vf[5][0], vf[1][3]);
    push(run, lane_mac(vf[20][0], 0));
    // 363: vf3.x = vf5.x
    vf[3][0] = fold_addz(vf[5][0]);
    push(run, lane_mac(vf[3][0], 0));
    // 365: acc.x = vf7.x + vf7.y
    acc[0] = fr::add(vf[7][0], vf[7][1]);
    push(run, lane_mac(acc[0], 0));
    // 366: vf7.x = acc.x + vf21.x * vf7.z | vi5 = MAC (362's push) & vi15
    {
        const u32 u0 = fr::madd(acc[0], vf[21][0], vf[7][2]);
        vi[5] = u16(lane_mac(vf[20][0], 0) & vi[15]);
        vf[7][0] = u0;
        push(run, lane_mac(u0, 0));
    }
    // 367: vf9.x = the same madd (ACC.x and vf7.z unchanged) | vi3 = vi5
    {
        const u32 u0 = fr::madd(acc[0], vf[21][0], vf[7][2]);
        vi[3] = vi[5];
        vf[9][0] = u0;
        push(run, lane_mac(u0, 0));
    }
    // 368: vf8.xyz = vf6.xyz (+0 + x)
    {
        const u32 u0 = fold_addz(vf[6][0]), u1 = fold_addz(vf[6][1]), u2 = fold_addz(vf[6][2]);
        vf[8][0] = u0;
        vf[8][1] = u1;
        vf[8][2] = u2;
        push(run, mac3(u0, u1, u2));
    }
    // 369: vf24.w = vf1.w - vf3.x
    vf[24][3] = fr::sub(vf[1][3], vf[3][0]);
    push(run, lane_mac(vf[24][3], 3));
    // 370: vf20.x = vf7.x - vf1.w (the first vertex's distance; MAC read at 374)
    vf[20][0] = fr::sub(vf[7][0], vf[1][3]);
    push(run, lane_mac(vf[20][0], 0));
    // 371: vf25.x = vf7.x - vf3.x
    vf[25][0] = fr::sub(vf[7][0], vf[3][0]);
    push(run, lane_mac(vf[25][0], 0));
    u32 now = 25;
    for (;;) {
        // 372: vf7.x = vf9.x | vi8 += 1
        {
            const u32 u0 = fold_addz(vf[9][0]);
            vi[8] = u16(vi[8] + 1u);
            vf[7][0] = u0;
            push(run, lane_mac(u0, 0));
        }
        // 373: vf6.xyz = vf8.xyz | vi12 = vi8 + vi13
        {
            const u32 u0 = fold_addz(vf[8][0]), u1 = fold_addz(vf[8][1]), u2 = fold_addz(vf[8][2]);
            vi[12] = u16(vi[8] + vi[13]);
            vf[6][0] = u0;
            vf[6][1] = u1;
            vf[6][2] = u2;
            push(run, mac3(u0, u1, u2));
        }
        // 374: vi4 = MAC (370's / 405's push: vf20.x) & vi15
        vi[4] = u16(lane_mac(vf[20][0], 0) & vi[15]);
        // 375: div Q = vf0.w / vf25.x (read at 382 only, on a crossing)
        const u32 d25 = vf[25][0];
        div_status(run, d25);
        // 376: vf3.x = vf7.x | the branch vi4 == vi3 (no crossing)
        const bool cross = vi[4] != vi[3];
        {
            const u32 u0 = fold_addz(vf[7][0]);
            vf[3][0] = u0;
            push(run, lane_mac(u0, 0));
        }
        // 377: lq vf8, 0(vi12) (the next vertex)
        load4(vf[8], qw(mem, vi[12]));
        now += 6;
        if (cross) {
            const u32 q = fr::vu_div(kOne, d25);
            // 381: vf9.xyz = vf1 * vf8
            {
                const u32 u0 = fr::mul(vf[1][0], vf[8][0]), u1 = fr::mul(vf[1][1], vf[8][1]), u2 = fr::mul(vf[1][2], vf[8][2]);
                vf[9][0] = u0;
                vf[9][1] = u1;
                vf[9][2] = u2;
                push(run, mac3(u0, u1, u2));
            }
            // 382: vf23.w = vf24.w * Q
            vf[23][3] = fr::mul(vf[24][3], q);
            push(run, lane_mac(vf[23][3], 3));
            // 385-387: vf22.xyz = (vf4 - vf4 * t) + vf6 * t (ACC through)
            {
                const u32 u0 = fold_addz(vf[4][0]), u1 = fold_addz(vf[4][1]), u2 = fold_addz(vf[4][2]);
                acc[0] = u0;
                acc[1] = u1;
                acc[2] = u2;
                push(run, mac3(u0, u1, u2));
            }
            {
                const u32 t = vf[23][3];
                const u32 u0 = fr::msub(acc[0], vf[4][0], t), u1 = fr::msub(acc[1], vf[4][1], t), u2 = fr::msub(acc[2], vf[4][2], t);
                acc[0] = u0;
                acc[1] = u1;
                acc[2] = u2;
                push(run, mac3(u0, u1, u2));
            }
            {
                const u32 t = vf[23][3];
                const u32 u0 = fr::madd(acc[0], vf[6][0], t), u1 = fr::madd(acc[1], vf[6][1], t), u2 = fr::madd(acc[2], vf[6][2], t);
                vf[22][0] = u0;
                vf[22][1] = u1;
                vf[22][2] = u2;
                push(run, mac3(u0, u1, u2));
            }
            // 388 / 389: vf9.x = (vf9.x + vf9.y) + vf21.x * vf9.z
            acc[0] = fr::add(vf[9][0], vf[9][1]);
            push(run, lane_mac(acc[0], 0));
            vf[9][0] = fr::madd(acc[0], vf[21][0], vf[9][2]);
            push(run, lane_mac(vf[9][0], 0));
            // 391: vf4.xyz = vf6.xyz | sqi vf22, (vi6++)
            {
                const u32 u0 = fold_addz(vf[6][0]), u1 = fold_addz(vf[6][1]), u2 = fold_addz(vf[6][2]);
                store4(qw(mem, vi[6]), vf[22]);
                vi[6] = u16(vi[6] + 1u);
                vf[4][0] = u0;
                vf[4][1] = u1;
                vf[4][2] = u2;
                push(run, mac3(u0, u1, u2));
            }
            now += 14;
        } else {
            // 392: vf4.xyz = vf6.xyz | the branch vi8 == vi7 (the last vertex: its next distance not made)
            const bool last = vi[8] == vi[7];
            {
                const u32 u0 = fold_addz(vf[6][0]), u1 = fold_addz(vf[6][1]), u2 = fold_addz(vf[6][2]);
                vf[4][0] = u0;
                vf[4][1] = u1;
                vf[4][2] = u2;
                push(run, mac3(u0, u1, u2));
            }
            if (last) {
                now += 2;
            } else {
                // 395: vf9.xyz = vf1 * vf8
                {
                    const u32 u0 = fr::mul(vf[1][0], vf[8][0]), u1 = fr::mul(vf[1][1], vf[8][1]), u2 = fr::mul(vf[1][2], vf[8][2]);
                    vf[9][0] = u0;
                    vf[9][1] = u1;
                    vf[9][2] = u2;
                    push(run, mac3(u0, u1, u2));
                }
                acc[0] = fr::add(vf[9][0], vf[9][1]);
                push(run, lane_mac(acc[0], 0));
                vf[9][0] = fr::madd(acc[0], vf[21][0], vf[9][2]);
                push(run, lane_mac(vf[9][0], 0));
                now += 10;
            }
        }
        // 402 / 403: the branch vi4 == 0 (outside: not kept) | vf24.w = vf1.w - vf3.x
        const bool keep = vi[4] != 0;
        vf[24][3] = fr::sub(vf[1][3], vf[3][0]);
        push(run, lane_mac(vf[24][3], 3));
        // 404: sqi vf6, (vi6++)
        if (keep) {
            store4(qw(mem, vi[6]), vf[6]);
            vi[6] = u16(vi[6] + 1u);
        }
        // 405 / 406: vf20.x = vf9.x - vf1.w | the branch vi8 != vi7 (loop) | vf25.x = vf9.x - vf3.x | vi3 = vi4
        const bool again = vi[8] != vi[7];
        vf[20][0] = fr::sub(vf[9][0], vf[1][3]);
        push(run, lane_mac(vf[20][0], 0));
        vf[25][0] = fr::sub(vf[9][0], vf[3][0]);
        vi[3] = vi[4];
        push(run, lane_mac(vf[25][0], 0));
        now += keep ? 5u : 4u;
        if (!again) break;
        if (now > kMaxPairs) [[unlikely]] b3host::fatal("vu0 aot: cycle limit");
    }
    // 407 / 408: vf23.x = vf5.x - vf7.x | the branch vi5 == vi4 (the closing edge does not cross) | vf24.w = vf1.w -
    // vf7.x
    const bool same = vi[5] == vi[4];
    vf[23][0] = fr::sub(vf[5][0], vf[7][0]);
    push(run, lane_mac(vf[23][0], 0));
    vf[24][3] = fr::sub(vf[1][3], vf[7][0]);
    u32 mac = lane_mac(vf[24][3], 3);
    push(run, mac);
    now += 2;
    if (!same) {
        // 411: div Q = vf0.w / vf23.x; 418: vf23.w = vf24.w * Q
        const u32 d23 = vf[23][0];
        div_status(run, d23);
        const u32 q = fr::vu_div(kOne, d23);
        vf[23][3] = fr::mul(vf[24][3], q);
        push(run, lane_mac(vf[23][3], 3));
        // 421-423: vf22.xyz = (vf4 - vf4 * t) + vf18 * t
        {
            const u32 u0 = fold_addz(vf[4][0]), u1 = fold_addz(vf[4][1]), u2 = fold_addz(vf[4][2]);
            acc[0] = u0;
            acc[1] = u1;
            acc[2] = u2;
            push(run, mac3(u0, u1, u2));
        }
        {
            const u32 t = vf[23][3];
            const u32 u0 = fr::msub(acc[0], vf[4][0], t), u1 = fr::msub(acc[1], vf[4][1], t), u2 = fr::msub(acc[2], vf[4][2], t);
            acc[0] = u0;
            acc[1] = u1;
            acc[2] = u2;
            push(run, mac3(u0, u1, u2));
        }
        {
            const u32 t = vf[23][3];
            const u32 u0 = fr::madd(acc[0], vf[18][0], t), u1 = fr::madd(acc[1], vf[18][1], t), u2 = fr::madd(acc[2], vf[18][2], t);
            vf[22][0] = u0;
            vf[22][1] = u1;
            vf[22][2] = u2;
            mac = mac3(u0, u1, u2);
            push(run, mac);
        }
        // 427: sqi vf22, (vi6++)
        store4(qw(mem, vi[6]), vf[22]);
        vi[6] = u16(vi[6] + 1u);
        now += 19;
    }
    // 428-430: the branch vi5 == 0 (the last vertex outside) | vi7 = vi13 | sqi vf18, (vi6++)
    const bool keep_last = vi[5] != 0;
    vi[7] = vi[13];
    if (keep_last) {
        store4(qw(mem, vi[6]), vf[18]);
        vi[6] = u16(vi[6] + 1u);
    }
    now += keep_last ? 3u : 2u;
    // 431: rsqrt Q = vf0.w / sqrt(vf19.x) (made by the caller for the last launch only); 432-435: the count, the swap
    run.rsqrt_d = vf[19][0];
    rsqrt_status(run, vf[19][0]);
    vi[6] = u16(vi[6] - vi[14]);
    vi[1] = vi[6];
    vi[13] = vi[14];
    vi[14] = vi[7];
    now += 6;
    run.mac = mac;
    return now;
}

// 338, then 347 a plane until fewer than 3 vertices remain; the last RSQRT; the last count (int16, as the EE's short).
// Runs inside the float environment clip_env sets (a separate function, not inlined into it: ps2float_hw.h).
[[gnu::noinline]] int clip_body(Regs& r, u32* mem, const std::uint8_t* planes, std::int32_t count, Run& run) {
    launch338(r, mem, run);
    int n = 0;
    for (std::int32_t i = 0; i < count; ++i) {
        std::memcpy(r.vf[1], planes + 16 * i, 16);   // qmtc2 vf1 (the whole register)
        run.pairs347 += launch347(r, mem, run);
        ++run.launches347;
        n = static_cast<std::int16_t>(r.vi[6]);     // cfc2 vi6, the EE's short
        if (n < 3) break;
    }
    r.q = fr::vu_rsqrt(kOne, run.rsqrt_d);
    return n;
}
int clip_env(Regs& r, u32* mem, const std::uint8_t* planes, std::int32_t count, Run& run) {
    [[maybe_unused]] std::optional<b3host::Ps2FloatEnv> fenv;   // as Vu0Unit's run_generated
#if defined(B3HOST_HAVE_PS2_FLOAT_ENV)
    if (fr::kHw) fenv.emplace();
#endif
    return clip_body(r, mem, planes, count, run);
}

// the call's operands, taken (and range-checked) before anything is written
struct Args {
    gaddr out, pn;
    unsigned char* tri;        // host_base(tri) (the lqc2s mask it)
    const std::uint8_t* planes;
    std::int32_t count;
};
enum class Why { kOk, kUpload, kUnit, kPlanes, kRange, kDataflow };
Why take(const CallArgs& a, Args& t) {
    if (kDataflow) return Why::kDataflow;
    if (vu0_current_code() != kVu0Image) return Why::kUpload;
    if (!platform::vu0_triclip_ready()) return Why::kUnit;
    const gaddr tri = arg(a, 0), head = arg(a, 2);
    t.out = arg(a, 3);
    t.pn = arg(a, 4);
    const auto* h = static_cast<const std::uint8_t*>(b3host::host_pointer(head, 8));
    if (!h) return Why::kRange;
    std::uint32_t planes;
    std::memcpy(&t.count, h, 4);
    std::memcpy(&planes, h + 4, 4);
    if (t.count <= 0 || t.count > kMaxPlanes) return Why::kPlanes;
    t.planes = static_cast<const std::uint8_t*>(b3host::host_pointer(planes, 16u * std::uint32_t(t.count)));
    t.tri = static_cast<unsigned char*>(b3host::host_pointer(tri, 1));
    if (!t.planes || !t.tri || !b3host::host_pointer(tri & ~15u, 48)) return Why::kRange;
    if (t.out == 0 || !b3host::host_pointer(t.out & ~15u, 16u * kOutMax)) return Why::kRange;
    if (t.pn != 0 && !b3host::host_pointer(t.pn, 16)) return Why::kRange;
    return Why::kOk;
}

// the whole call on the real state; `account`: the launch counters too (not in the =2 check's native run)
std::int32_t run_native(const Args& t, bool account) {
    b3asm::State& s = b3asm::state();
    vu0aot::Core& c = platform::vu0_core();
    u32* mem = reinterpret_cast<u32*>(platform::vu0_data_bytes());
    static_assert(sizeof(Regs::vf) == sizeof(b3asm::State::vf) && sizeof(b3asm::State::vf[0]) == 16);
    static_assert(sizeof(Regs::vi) == sizeof(b3asm::State::vi));
    Regs r;
    std::memcpy(r.vf, s.vf, sizeof r.vf);
    std::memcpy(r.vi, s.vi, sizeof r.vi);
    for (unsigned l = 0; l < 4; ++l) r.acc[l] = s.acc.w[l];
    r.q = s.q;
    // lqc2 vf1 / vf2 / vf3, 0x0 / 0x10 / 0x20(tri)
    {
        const b3asm::Q v1 = b3asm::ldq(t.tri + 0), v2 = b3asm::ldq(t.tri + 16), v3 = b3asm::ldq(t.tri + 32);
        std::memcpy(r.vf[1], v1.w, 16);
        std::memcpy(r.vf[2], v2.w, 16);
        std::memcpy(r.vf[3], v3.w, 16);
    }
    Run run;
    const int n = clip_env(r, mem, t.planes, t.count, run);
    // the registers out as Vu0Unit's regs_out leaves them (vf1-vf31, vi1-vi15, ACC, Q; I / R unchanged)
    std::memcpy(&s.vf[1], &r.vf[1], 31 * sizeof s.vf[0]);
    std::memcpy(&s.vi[1], &r.vi[1], 15 * sizeof s.vi[0]);
    for (unsigned l = 0; l < 4; ++l) s.acc.w[l] = r.acc[l];
    s.q = r.q;
    std::uint64_t pairs = 9u + run.pairs347;
    std::uint32_t tpc = 437u;
    std::uint64_t n442 = 0, n447 = 0;
    bool out437 = false;
    if (n >= 3) {
        if (t.pn != 0) {   // vwaitq; qmtc2 vf4 = vf2 (the EE's q); vmulq.xyz vf4, vf4, Q; *pn = vf4
            s.vf[4] = s.vf[2];
            s.vf[4] = b3asm::vmul<7>(s.vf[4], s.vf[4], b3asm::splat(s.q));
            std::memcpy(b3host::host_pointer(t.pn, 16), &s.vf[4], 16);
        }
        // 437: vf1-vf3 = the first three vertices, vi6 = vi13 + 3; their sqc2s
        out437 = true;
        {
            const u16 v13 = s.vi[13];
            std::memcpy(s.vf[1].w, qw(mem, u32(v13) + 0u), 16);
            std::memcpy(s.vf[2].w, qw(mem, u32(v13) + 1u), 16);
            std::memcpy(s.vf[3].w, qw(mem, u32(v13) + 2u), 16);
            s.vi[6] = v13;
            s.vi[6] = u16(s.vi[6] + 3u);
            b3asm::stq(b3asm::mem(t.out, 0, 16), s.vf[1]);
            b3asm::stq(b3asm::mem(t.out + 16u, 0, 16), s.vf[2]);
            b3asm::stq(b3asm::mem(t.out + 32u, 0, 16), s.vf[3]);
            tpc = 442u;
        }
        int i = 3;
        gaddr o = t.out + 48u;
        for (; i < n - 2; i += 3) {   // 442: three more
            const u16 v6 = s.vi[6];
            std::memcpy(s.vf[1].w, qw(mem, u32(v6) + 0u), 16);
            std::memcpy(s.vf[2].w, qw(mem, u32(v6) + 1u), 16);
            std::memcpy(s.vf[3].w, qw(mem, u32(v6) + 2u), 16);
            s.vi[6] = u16(v6 + 3u);
            b3asm::stq(b3asm::mem(o, 0, 16), s.vf[1]);
            b3asm::stq(b3asm::mem(o, 16, 16), s.vf[2]);
            b3asm::stq(b3asm::mem(o, 32, 16), s.vf[3]);
            o += 48u;
            ++n442;
            tpc = 447u;
        }
        for (; i < n; i++) {   // 447: one more
            const u16 v6 = s.vi[6];
            std::memcpy(s.vf[1].w, qw(mem, u32(v6)), 16);
            s.vi[6] = u16(v6 + 1u);
            b3asm::stq(b3asm::mem(o, 0, 16), s.vf[1]);
            o += 16u;
            ++n447;
            tpc = 452u;
        }
        pairs += 5u * (1u + n442 + n447);
    }
    // the settled state as the launches leave it
    c.mac = run.mac;
    if constexpr (kStatus)
        c.status = (c.status & ~0x3Fu) | mac_to_status(run.mac) | (mac_to_status(run.macor) << 6) | run.qs | (run.qsor << 6);
    c.tpc = tpc;
    c.stats.pairs += pairs;
    c.stats.cycles += pairs;
    if (account) {
        platform::vu0_account(338u, 1u, 9u);
        platform::vu0_account(347u, run.launches347, run.pairs347);
        if (out437) platform::vu0_account(437u, 1u, 5u);
        platform::vu0_account(442u, n442, 5u * n442);
        platform::vu0_account(447u, n447, 5u * n447);
    }
    return n >= 3 ? n : 0;
}

// ---- the switch, the counts, the =2 check ----
bool g_skip = false;   // VU0BSkip's test first (install: TriClip took VU0BSkip's hook)
struct Counts {
    std::uint64_t calls = 0, native = 0, skipped = 0, refused[6] = {};
    std::uint64_t checks = 0, differ = 0, ret_bad = 0, regs_bad = 0, core_bad = 0, data_bad = 0, ram_bad = 0, unsaved = 0;
    unsigned printed = 0;
};
Counts g_n;

void summary(const char* when) {
    const Counts& c = g_n;
    std::printf("[b3native] TriClip (B3NATIVE_TRICLIP %d)%s: %llu calls, %llu native, %llu skipped (VU0BSkip's test); refused: "
                "%llu upload, %llu VU0 unit, %llu plane count, %llu range, %llu dataflow\n",
                triclip_mode(), when, (unsigned long long)c.calls, (unsigned long long)c.native, (unsigned long long)c.skipped,
                (unsigned long long)c.refused[1], (unsigned long long)c.refused[2], (unsigned long long)c.refused[3],
                (unsigned long long)c.refused[4], (unsigned long long)c.refused[5]);
    if (triclip_mode() == 2)
        std::printf("[b3native] TriClip check%s: %llu calls compared, %llu differ (return %llu, VU0 registers %llu, VU0 settled "
                    "state %llu, VU0 data %llu, out / normal %llu); %llu with more than %u vertices out (not all saved)\n",
                    when, (unsigned long long)c.checks, (unsigned long long)c.differ, (unsigned long long)c.ret_bad,
                    (unsigned long long)c.regs_bad, (unsigned long long)c.core_bad, (unsigned long long)c.data_bad,
                    (unsigned long long)c.ram_bad, (unsigned long long)c.unsaved, unsigned(kOutMax));
    std::fflush(stdout);
}
void at_exit_summary() { summary(" (end)"); }
void install_summary_once() {
    static const bool once = [] {
        std::atexit(at_exit_summary);
        return true;
    }();
    (void)once;
}

// the first difference between two runs' VU0 registers, or nullptr
const char* regs_differ(const b3asm::State& a, const b3asm::State& b, unsigned& at) {
    for (unsigned k = 1; k < 32; ++k)
        for (unsigned l = 0; l < 4; ++l)
            if (a.vf[k].w[l] != b.vf[k].w[l]) { at = k * 4 + l; return "vf (reg*4+lane)"; }
    for (unsigned k = 1; k < 16; ++k)
        if (a.vi[k] != b.vi[k]) { at = k; return "vi"; }
    for (unsigned l = 0; l < 4; ++l)
        if (a.acc.w[l] != b.acc.w[l]) { at = l; return "ACC lane"; }
    at = 0;
    if (a.q != b.q) return "Q";
    if (a.i != b.i) return "I";
    if (a.r != b.r) return "R";
    return nullptr;
}
const char* core_differ(const vu0aot::Core& a, const vu0aot::Core& b) {
    if (a.mac != b.mac) return "MAC";
    if (a.status != b.status) return "STATUS";
    if (a.clip != b.clip) return "CLIP";
    if (a.P != b.P) return "P";
    if (a.tpc != b.tpc) return "tpc";
    if (std::memcmp(&a.stats, &b.stats, sizeof a.stats) != 0) return "counters";
    return nullptr;
}
void detail(const char* what, unsigned at, std::uint32_t nv, std::uint32_t gv) {
    if (g_n.printed >= 12) return;
    ++g_n.printed;
    std::printf("[b3native] TriClip check: call %llu differs: %s %u native %08X generated %08X\n", (unsigned long long)g_n.calls,
                what, at, unsigned(nv), unsigned(gv));
}

void check(const Args& t, const CallArgs& a, CallResult& r, HookEntry next) {
    b3asm::State& s = b3asm::state();
    vu0aot::Core& c = platform::vu0_core();
    std::uint8_t* data = platform::vu0_data_bytes();
    unsigned char* outh = static_cast<unsigned char*>(b3host::host_pointer(t.out & ~15u, 16u * kOutMax));
    unsigned char* pnh = t.pn ? static_cast<unsigned char*>(b3host::host_pointer(t.pn, 16)) : nullptr;
    // the state before (static: off the game thread's stack; one game thread calls)
    static b3asm::State s0, sn;
    static vu0aot::Core c0, cn;
    static std::uint8_t d0[4096], dn[4096], out0[16 * kOutMax], outn[16 * kOutMax];
    std::uint8_t pn0[16] = {}, pnn[16] = {};
    s0 = s;
    c0 = c;
    std::memcpy(d0, data, 4096);
    std::memcpy(out0, outh, sizeof out0);
    if (pnh) std::memcpy(pn0, pnh, 16);
    // the native run, its results kept aside, the state put back
    const std::int32_t rn = run_native(t, false);
    sn = s;
    cn = c;
    std::memcpy(dn, data, 4096);
    std::memcpy(outn, outh, sizeof outn);
    if (pnh) std::memcpy(pnn, pnh, 16);
    if (rn > std::int32_t(kOutMax)) ++g_n.unsaved;
    s = s0;
    c = c0;
    std::memcpy(data, d0, 4096);
    std::memcpy(outh, out0, sizeof out0);
    if (pnh) std::memcpy(pnh, pn0, 16);
    // the generated function: the result kept
    next(a, r);
    ++g_n.checks;
    bool bad = false;
    if (r.v0.w[0] != std::uint32_t(rn) || r.v0.w[1] != (rn < 0 ? 0xFFFFFFFFu : 0u)) {
        ++g_n.ret_bad;
        bad = true;
        detail("v0", 0, std::uint32_t(rn), r.v0.w[0]);
    }
    unsigned at = 0;
    if (const char* w = regs_differ(sn, s, at)) {
        ++g_n.regs_bad;
        bad = true;
        detail(w, at, 0, 0);
    }
    if (const char* w = core_differ(cn, c)) {
        ++g_n.core_bad;
        bad = true;
        detail(w, 0, w[0] == 'M' ? cn.mac : w[0] == 'S' ? cn.status : w[0] == 't' ? cn.tpc : 0,
               w[0] == 'M' ? c.mac : w[0] == 'S' ? c.status : w[0] == 't' ? c.tpc : 0);
    }
    if (std::memcmp(dn, data, 4096) != 0) {
        ++g_n.data_bad;
        bad = true;
        for (unsigned k = 0; k < 4096; k += 4)
            if (std::memcmp(dn + k, data + k, 4) != 0) {
                std::uint32_t x, y;
                std::memcpy(&x, dn + k, 4);
                std::memcpy(&y, data + k, 4);
                detail("VU0 data byte", k, x, y);
                break;
            }
    }
    if (std::memcmp(outn, outh, sizeof outn) != 0 || (pnh && std::memcmp(pnn, pnh, 16) != 0)) {
        ++g_n.ram_bad;
        bad = true;
        detail("out / normal", 0, 0, 0);
    }
    if (bad) ++g_n.differ;
    if ((g_n.checks & (g_n.checks - 1)) == 0 && g_n.checks >= 16) summary("");
}

void triclip(const CallArgs& a, CallResult& r, HookEntry next) {
    ++g_n.calls;
    if (g_skip && vu0b_try_skip(a, r, next)) {
        ++g_n.skipped;
        return;
    }
    Args t{};
    const Why why = take(a, t);
    if (why != Why::kOk) {
        ++g_n.refused[static_cast<int>(why)];
        next(a, r);
        return;
    }
    if (triclip_mode() == 2) [[unlikely]] {
        check(t, a, r, next);
        return;
    }
    ++g_n.native;
    ret_int(r, run_native(t, true));
}

}  // namespace

int triclip_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_TRICLIP");
        const int v = e && *e ? std::atoi(e) : 0;
        return v == 1 || v == 2 ? v : 0;
    }();
    return m;
}

void triclip_set_skip(bool on) {
    g_skip = on;
    std::printf("[b3native] TriClip (B3NATIVE_TRICLIP %d): func_00272EA0's VU0 clip (entries 338 / 347 / 437 / 442 / 447) as one "
                "exact host function%s%s\n",
                triclip_mode(), on ? "; VU0BSkip's test first (its hook taken)" : "",
                triclip_mode() == 2 ? "; the check: the generated function kept, every call compared" : "");
    install_summary_once();   // the end line (calls, native, skipped, refused; =2: the check's)
}

void register_triclip(std::vector<Fn>& out) { out.push_back({kTriClip, "TriClip", &triclip, false, 0.0f, 0.0f}); }

}  // namespace b3native::hot
#endif
