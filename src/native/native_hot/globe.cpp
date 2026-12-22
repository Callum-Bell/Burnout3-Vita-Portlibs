// native_hot/globe.cpp -- native mode, FE-60 WP-2: the World Tour globe's game-thread render made fast and exact (see
// hot.h).
//   GlobeRender 0x3B2EE0
//                         (inclusive; RenderLinelist 0x364920 3.4-3.9 ms and RenderTristrip 0x365040 4.2-5.1 ms of it,
//                         both its callees), ~35 ms its own: ~8,450 calls of the unit's inl4 (Interpolate +
//                         TransformPoint + Interpolate on by-value CGtV3d copies
//                         (a TLS read per vertex), the 0x4E2EC8 pointer reloaded and checked at 29 sites.
//   1  the fast path below (also when "GlobeRender" is named in B3NATIVE_HOT; never in "all")
//   2  the check: every call runs the generated function (the reference: its effects and result are the run's) and a
//      side-effect-free dry run of the fast kernel; pass-through hooks on DrawInvisiblePolys 0x3B2830 (its return opens
//      the window: the dry kernel is run there, on a shadow of the vertex buffer seeded from the guest's),
//      RenderLinelist 0x364920 / RenderTristrip 0x365040 (each batch the reference hands them compared, kind, count,
//      pointer and every byte, with the dry run's) and DrawGlobeHalo 0x3B17F0 (closes the window: the whole 66-vertex
//      buffer compared with the shadow). Line "[b3native] GLOBE_FAST check: N calls, D differ (B batches, V vertices,
//      W words differ)" at calls 1, 2, 4, .. 4096 then every 4096, at once on the first difference with its details.
//      What =2 proves: the kernel alone (its only writes are the vertex buffer: every batch and the whole buffer are
//      compared). It does not run render(): not its copied prologue / state calls / epilogue, the arena stores of m /
//      B3NATIVE_HOT_CHECK=1 on the PC (a whole-RAM diff). TODO: one render() for both modes, the callees replaced by
//     -ffp-contract=off (REQ_FLAGS), no NEON float arithmetic (GCC vectorises none without -funsafe-math).
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3host/native_backend.h"
#include "b3host/host_thread.h"

#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// the direct callees' guest-ABI wrappers (defined in their own units; declared as the generated unit declares them)
int b3gen_001F3080(unsigned int a0, unsigned int a1);
void b3gen_00219CA0();
void b3gen_00219D50();
void b3gen_00223130(b3host::gp<void> self, int a0);
void b3gen_00364920(b3host::gp<void> a0, int a1);
void b3gen_00365040(b3host::gp<void> a0, int a1);
void b3gen_00365230(float a0);
void b3gen_00365370(bool a0);
void b3gen_00365450(b3host::gp<void> self, bool a0);
void b3gen_00365460(bool a0);
void b3gen_00365510(b3host::gp<void> a0);
void b3gen_003655A0(b3host::gp<void> self);
void b3gen_00365640();
void b3gen_003B17F0(b3host::gp<void> a0, std::uint64_t a1, float a2);
void b3gen_003B2830(b3host::gp<void> a0);

#include "b3/GameShared/GameClasses/Graphical/2d/Gt2dObject.h"
#include "b3/GtMathPs2Quat.h"
#include "b3/GtMathPs2Trig.h"

namespace b3globe_fast {
using namespace GtMathPs2;
using b3host::gaddr;

// ---- the unit's types (lines 45-114) ----
struct RwRGBA { unsigned char red, green, blue, alpha; };

struct CB3Im3dVertex {
    CGtV4d field_0;
    ps2f field_10;
    ps2f field_14;
    RwRGBA field_18;
    unsigned char pad_1C[4];
};

struct UnkStruct_003B2EE0_d {
    ps2f field_0;
    ps2f field_4;
    ps2f field_8;
    unsigned short field_C;
    unsigned short field_E;
    unsigned short field_10;
    unsigned short field_12;
    unsigned char field_14;
    unsigned char field_15;
    unsigned char field_16;
    signed char field_17;
};

class CGtTexture;
class CB3GraphicsManager { public: void BuildCustomCameraData(int); };
#define D_00665EC0 (b3host::guest_global<CB3GraphicsManager>(0x00665EC0u))
#define D_00667050 (b3host::guest_global<int>(0x00667050u))
namespace B3Im3d {
void BeginRendering();
void EndRendering();
void SetAlphaTestThreshold(ps2f);
void SetTexture(CGtTexture *);
void SetZWrite(bool);
void SetLineAntialiasing(bool);
void SetBackfaceCull(bool);
void RenderLinelist(const CB3Im3dVertex *, int);
void RenderTristrip(const CB3Im3dVertex *, int);
}
#define D_01EA4608 (b3host::guest_global<b3host::gp<CGtTexture>>(0x01EA4608u))
#define D_01EA460C (b3host::guest_global<b3host::gp<CGtTexture>>(0x01EA460Cu))
#define D_01EA4614 (b3host::guest_global<b3host::gp<CGtTexture>>(0x01EA4614u))
#define D_01EA4618 (b3host::guest_global<b3host::gp<CGtTexture>>(0x01EA4618u))
#define kRight (b3host::guest_global<CGtV3d>(0x004CA0E0u))
#define kUp (b3host::guest_global<CGtV3d>(0x004CA0F0u))
extern "C" void _rwDMAOpenVIFPkt(unsigned int, int);
#define _rwDMAOpenVIFPkt (b3host::guest_fn_direct<decltype(_rwDMAOpenVIFPkt), 0x001F3080u, &::b3gen_001F3080>::call)

struct UnkStruct_003B2EE0_pkt { u_long128 field_0; u_long128 field_10; };
struct UnkStruct_003B2EE0_fog { b3host::gp<UnkStruct_003B2EE0_pkt> field_0; };
#define farFogPlane (b3host::guest_global<UnkStruct_003B2EE0_fog>(0x004E27C0u))

class CB3Globe2dObject {
public:
    static void DrawInvisiblePolys(CGtV3d);
    static void DrawGlobeHalo(CGtV3d, RwRGBA, ps2f);
};

}  // namespace b3globe_fast

template <> struct b3host::abi::lone_float<b3globe_fast::RwRGBA> { static constexpr int value = 0; };   // as the unit's

namespace b3globe_fast {

// ---- the unit's callee bodies (lines 398-424: call_direct, the same template arguments) ----
inline void suspend_2d() { b3host::call_direct<void, 0x00219D50u, &::b3gen_00219D50>(); }   // Gt2dRenderer::Suspend
inline void resume_2d() { b3host::call_direct<void, 0x00219CA0u, &::b3gen_00219CA0>(); }    // Gt2dRenderer::Resume
inline void CB3Globe2dObject::DrawGlobeHalo(GtMathPs2::CGtV3d p0, RwRGBA p1, b3host::ps2f p2) {
    b3host::call_direct<void, 0x003B17F0u, &::b3gen_003B17F0>(b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1), b3host::stub_arg<decltype(p2)>(p2));
}
inline void CB3Globe2dObject::DrawInvisiblePolys(GtMathPs2::CGtV3d p0) {
    b3host::call_direct<void, 0x003B2830u, &::b3gen_003B2830>(b3host::stub_arg<decltype(p0)>(p0));
}
inline void CB3GraphicsManager::BuildCustomCameraData(int p0) {
    b3host::call_direct<void, 0x00223130u, &::b3gen_00223130>(b3host::ptr_arg(this), b3host::stub_arg<decltype(p0)>(p0));
}
inline void B3Im3d::SetTexture(CGtTexture* p0) { b3host::call_direct<void, 0x00365510u, &::b3gen_00365510>(b3host::stub_arg<decltype(p0)>(p0)); }
inline void B3Im3d::EndRendering() { b3host::call_direct<void, 0x003655A0u, &::b3gen_003655A0>(); }
inline void B3Im3d::BeginRendering() { b3host::call_direct<void, 0x00365640u, &::b3gen_00365640>(); }
inline void B3Im3d::RenderLinelist(CB3Im3dVertex const* p0, int p1) {
    b3host::call_direct<void, 0x00364920u, &::b3gen_00364920>(b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1));
}
inline void B3Im3d::RenderTristrip(CB3Im3dVertex const* p0, int p1) {
    b3host::call_direct<void, 0x00365040u, &::b3gen_00365040>(b3host::stub_arg<decltype(p0)>(p0), b3host::stub_arg<decltype(p1)>(p1));
}
inline void B3Im3d::SetBackfaceCull(bool p0) { b3host::call_direct<void, 0x00365450u, &::b3gen_00365450>(b3host::stub_arg<decltype(p0)>(p0)); }
inline void B3Im3d::SetLineAntialiasing(bool p0) { b3host::call_direct<void, 0x00365370u, &::b3gen_00365370>(b3host::stub_arg<decltype(p0)>(p0)); }
inline void B3Im3d::SetAlphaTestThreshold(b3host::ps2f p0) { b3host::call_direct<void, 0x00365230u, &::b3gen_00365230>(b3host::stub_arg<decltype(p0)>(p0)); }
inline void B3Im3d::SetZWrite(bool p0) { b3host::call_direct<void, 0x00365460u, &::b3gen_00365460>(b3host::stub_arg<decltype(p0)>(p0)); }

// ---- the unit's inl1 (lines 116-129), verbatim ----
static inline RwRGBA func_003B2EE0_inl1(const CGtV4d &c, b3host::ps2_ulong k)
{
    CGtV4d s = c * 128.0f;
    u_long128 i, lim, m, h;
    unsigned int b;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(s.mData); /* vftoi0.xyzw %0, %1 */ _o0 = b3asm::vftoi<15, 0>(_o0, _o1); b3asm::vf_out(i, _o0); } while (0);
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(k); /* pextlh %0, $0, %1 */ _o0 = b3asm::pextlh(b3asm::Q{}, _o1); b3asm::gpr_out(lim, _o0); } while (0);
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(i); b3asm::Q _o2 = b3asm::gpr_in(lim); /* pminw %0, %1, %2 */ _o0 = b3asm::pminw(_o1, _o2); b3asm::gpr_out(m, _o0); } while (0);
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(m); /* ppach %0, $0, %1 */ _o0 = b3asm::ppach(b3asm::Q{}, _o1); b3asm::gpr_out(h, _o0); } while (0);
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(h); /* ppacb %0, $0, %1 */ _o0 = b3asm::ppacb(b3asm::Q{}, _o1); b3asm::gpr_out(b, _o0); } while (0);
    union { unsigned int u; RwRGBA c; } r;
    r.u = b;
    return r.c;
}

// ---- the kernel ----
constexpr int kPts = 33 * 65;                       // one grid's points (2,145)
constexpr std::uint32_t kCyl = 0x8610u;             // field_8610: kPts * 16
constexpr std::uint32_t kPlane = 0x10C20u;          // field_10C20
constexpr std::uint32_t kVerts = 0x19230u;          // field_19230[66]
constexpr std::uint32_t kVertBytes = 66u * 32u;
constexpr std::uint32_t kStructBytes = kVerts + kVertBytes;
constexpr gaddr kStaticPtr = 0x004E2EC8u;           // CB3Globe2dObject::gmpStaticGlobeData

// the operations' constants, opaque to the compiler (no x + 0 / x * 1 folded: FZ flushes a denormal operand there)
volatile float g_k0 = 0.0f, g_k1 = 1.0f, g_k100 = 100.0f;

struct Kern {
    gaddr g;                  // gmpStaticGlobeData (guest)
    const std::uint8_t* G;    // its host bytes (the three grids)
    std::uint8_t* vb;         // the vertex buffer written (the guest's field_19230, or the check's shadow)
    float R[3], U[3], A[3], P[3];   // m (mRight, mUp, mAt, mPos) xyz
    float ou[3], orr[3];            // offUp, offRight
    float shape, zero, one, hundred;
    std::uint32_t wbits;            // the position's w word after SetW(w)
};

// the per-call memo (game thread only: the fast path refuses other threads): final position words, valid when the stamp
// is this call's
alignas(16) std::uint32_t g_pm[kPts][4];
std::uint32_t g_ps[kPts];
alignas(16) std::uint32_t g_hm[kPts][4];
std::uint32_t g_hs[kPts];
std::uint32_t g_stamp = 0;

[[gnu::always_inline]] inline float ldfl(const std::uint8_t* p) { float f; std::memcpy(&f, p, 4); return f; }
[[gnu::always_inline]] inline std::uint32_t fbits(float f) { return std::bit_cast<std::uint32_t>(f); }

void kern_init(Kern& K, gaddr g, const std::uint8_t* G, std::uint8_t* vb, const CGtMatrix3x4& m, const CGtV3d& offUp,
               const CGtV3d& offRight, ps2f shape, ps2f w) {
    K.g = g;
    K.G = G;
    K.vb = vb;
    const b3native::hot::V4 r = b3native::hot::from_q(m.mRight.mData), u = b3native::hot::from_q(m.mUp.mData),
                            a = b3native::hot::from_q(m.mAt.mData), p = b3native::hot::from_q(m.mPos.mData),
                            ou = b3native::hot::from_q(offUp.mData), orr = b3native::hot::from_q(offRight.mData);
    K.R[0] = r.x; K.R[1] = r.y; K.R[2] = r.z;
    K.U[0] = u.x; K.U[1] = u.y; K.U[2] = u.z;
    K.A[0] = a.x; K.A[1] = a.y; K.A[2] = a.z;
    K.P[0] = p.x; K.P[1] = p.y; K.P[2] = p.z;
    K.ou[0] = ou.x; K.ou[1] = ou.y; K.ou[2] = ou.z;
    K.orr[0] = orr.x; K.orr[1] = orr.y; K.orr[2] = orr.z;
    K.shape = static_cast<float>(shape);
    K.zero = g_k0;
    K.one = g_k1;
    K.hundred = g_k100;
    // inl3's v.field_0.SetW(w), on a quad of the same type (the same overload, the same operations)
    CGtV4d t4(b3vu::splat(0.0f));
    t4.SetW(w);
    K.wbits = fbits(b3native::hot::from_q(t4.mData).w);
    if (++g_stamp == 0) {   // the stamp wrapped: every memo entry stale
        std::memset(g_ps, 0, sizeof g_ps);
        std::memset(g_hs, 0, sizeof g_hs);
        g_stamp = 1;
    }
}

// inl4 then inl3's position (unit lines 133-148): sph / cyl / pl the point's three grid quads
void eval_p(const Kern& K, const std::uint8_t* sph, const std::uint8_t* cyl, const std::uint8_t* pl, std::uint32_t* out) {
    const float z = K.zero, one = K.one;
    float I[3];
    for (int i = 0; i < 3; ++i) {
        // Interpolate(cyl + offUp, sph, 1.0f): ACC = a + vf0x; ACC -= a * 1; r = ACC + sph * 1
        const float a = ldfl(cyl + 4 * i) + K.ou[i];
        float acc = a + z;
        const float pa = a * one;
        acc = acc - pa;
        const float pb = ldfl(sph + 4 * i) * one;
        I[i] = acc + pb;
    }
    for (int i = 0; i < 3; ++i) {
        // TransformPoint(m, I): R * I.x; + U * I.y; + A * I.z; + Pos * vf0w
        float t = K.R[i] * I[0];
        const float tu = K.U[i] * I[1];
        t = t + tu;
        const float ta = K.A[i] * I[2];
        t = t + ta;
        const float tp = K.P[i] * one;
        t = t + tp;
        // (plane + offUp + offRight) * 100 + m.mPos
        float q = ldfl(pl + 4 * i) + K.ou[i];
        q = q + K.orr[i];
        q = q * K.hundred;
        q = q + K.P[i];
        // Interpolate(t, q, shape): ACC = t + vf0x; ACC -= t * shape; r = ACC + q * shape
        float acc = t + z;
        const float ps = t * K.shape;
        acc = acc - ps;
        const float qs = q * K.shape;
        const float o = acc + qs;
        out[i] = fbits(z + o);   // vadd.xyz v, vf0, p
    }
    out[3] = K.wbits;
}
// inl5's TransformPoint(m, sphere point), then inl3's position
void eval_h(const Kern& K, const std::uint8_t* sph, std::uint32_t* out) {
    const float sx = ldfl(sph), sy = ldfl(sph + 4), sz = ldfl(sph + 8);
    for (int i = 0; i < 3; ++i) {
        float t = K.R[i] * sx;
        const float tu = K.U[i] * sy;
        t = t + tu;
        const float ta = K.A[i] * sz;
        t = t + ta;
        const float tp = K.P[i] * K.one;
        t = t + tp;
        out[i] = fbits(K.zero + t);
    }
    out[3] = K.wbits;
}

// the position of grid point k = r * 65 + c (c up to 65: (r, 65) is (r + 1, 0) in every grid, as the generated indexing
// reads it); k == kPts: (32, 65), whose plane point is the vertex buffer's first quad, read now
[[gnu::always_inline]] inline const std::uint32_t* point(const Kern& K, int k, std::uint32_t* tmp) {
    if (k < kPts) [[likely]] {
        if (g_ps[k] != g_stamp) {
            eval_p(K, K.G + 16 * k, K.G + kCyl + 16 * k, K.G + kPlane + 16 * k, g_pm[k]);
            g_ps[k] = g_stamp;
        }
        return g_pm[k];
    }
    eval_p(K, K.G + 16 * k, K.G + kCyl + 16 * k, K.vb + 16 * (k - kPts), tmp);
    return tmp;
}
// the highlight's sphere point at flat index k (inside the sphere grid for every cell 0..64; else the guest bytes
// there)
[[gnu::always_inline]] inline const std::uint32_t* hpoint(const Kern& K, int k, std::uint32_t* tmp) {
    if (k >= 0 && k < kPts) [[likely]] {
        if (g_hs[k] != g_stamp) {
            eval_h(K, K.G + 16 * k, g_hm[k]);
            g_hs[k] = g_stamp;
        }
        return g_hm[k];
    }
    eval_h(K, static_cast<const std::uint8_t*>(b3host::host_pointer_checked(K.g + static_cast<std::uint32_t>(16 * k), 16u)), tmp);
    return tmp;
}
// inl3's stores into vertex n: the position quad, the colour word (u / v by put_uv)
[[gnu::always_inline]] inline void put(const Kern& K, int n, const std::uint32_t* pos, std::uint32_t col) {
    std::uint8_t* v = K.vb + 32 * n;
    std::memcpy(v, pos, 16);
    std::memcpy(v + 0x18, &col, 4);
}
[[gnu::always_inline]] inline void put_uv(const Kern& K, int n, ps2f u, ps2f v) {
    std::memcpy(K.vb + 32 * n + 0x10, &u, 4);
    std::memcpy(K.vb + 32 * n + 0x14, &v, 4);
}
[[gnu::always_inline]] inline std::uint32_t rgba_word(RwRGBA c) { std::uint32_t w; std::memcpy(&w, &c, 4); return w; }

// unit lines 249-307: meridians, polar ends, parallels (n is 0 on entry and on return)
template <class S> void wire(const Kern& K, S& s, int parity, int limit, RwRGBA line, int& n) {
    const std::uint32_t col = rgba_word(line);
    std::uint32_t tmp[4];
    for (int c = parity; c < 65; c += 2) {
        if (c < limit)
            continue;
        for (int r = 2; r < 30; r++) {
            put(K, n, point(K, r * 65 + c, tmp), col);
            put(K, n + 1, point(K, (r + 1) * 65 + c, tmp), col);
            n += 2;
        }
        if (n > 0) {
            s.lines(n);
            n = 0;
        }
    }
    for (int c = parity; c < 65; c += 4) {
        if (c < limit)
            continue;
        for (int r = 0; r < 2; r++) {
            put(K, n, point(K, r * 65 + c, tmp), col);
            put(K, n + 1, point(K, (r + 1) * 65 + c, tmp), col);
            n += 2;
        }
        for (int r = 30; r < 32; r++) {
            put(K, n, point(K, r * 65 + c, tmp), col);
            put(K, n + 1, point(K, (r + 1) * 65 + c, tmp), col);
            n += 2;
        }
        if (n > 0) {
            s.lines(n);
            n = 0;
        }
    }
    for (int r = 0; r < 33; r += 2) {
        for (int c = 0; c < 64; c++) {
            if (c < limit)
                continue;
            put(K, n, point(K, r * 65 + c, tmp), col);
            put(K, n + 1, point(K, r * 65 + c + 1, tmp), col);
            n += 2;
            if (n >= 64) {
                s.lines(n);
                n = 0;
            }
        }
        if (n > 0) {
            s.lines(n);
            n = 0;
        }
    }
}

// unit lines 320-345: the textured surface (at most 66 vertices a strip: n <= 2 carried only when a column adds 2)
template <class S> void surface(const Kern& K, S& s, int cell, int rowLimit, RwRGBA surfRgba, int& n) {
    const std::uint32_t col = rgba_word(surfRgba);
    std::uint32_t tmp[4];
    ps2f vrow[33];
    for (int r = 0; r < 33; r++)
        if (r >= rowLimit)
            vrow[r] = (ps2f)(32 - r) / 32.0f;
    for (int c = 0; c < 65; c++) {
        ps2f u0 = (ps2f)(cell + 64 - (c + 1)) / 64.0f;
        ps2f u1 = (ps2f)(cell + 64 - c) / 64.0f;
        for (int r = 0; r < 33; r++) {
            if (r < rowLimit)
                continue;
            put(K, n, point(K, r * 65 + c + 1, tmp), col);
            put_uv(K, n, u0, vrow[r]);
            put(K, n + 1, point(K, r * 65 + c, tmp), col);
            put_uv(K, n + 1, u1, vrow[r]);
            n += 2;
        }
        if (n > 2) {
            s.strip(n);
            n = 0;
        }
    }
}

// unit lines 152-178: one highlighted region (rows 8 or 16)
template <class S> void highlight(const Kern& K, S& s, CGtTexture *tex, int base, int row0, int rows, ps2f vs, RwRGBA hl, int& n) {
    s.texture(tex);
    const std::uint32_t col = rgba_word(hl);
    std::uint32_t tmp[4];
    ps2f vrow[17];
    for (int r = 0; r <= rows; r++)
        vrow[r] = b3host::ee_div((ps2f)(rows - r), vs);
    for (int c = 0; c < 16; c++) {
        ps2f u0 = (ps2f)(16 - (c + 1)) / 16.0f;
        ps2f u1 = (ps2f)(16 - c) / 16.0f;
        for (int r = 0; r <= rows; r++) {
            const int k = (row0 + r) * 65 + base + c;
            put(K, n, hpoint(K, k + 1, tmp), col);
            put_uv(K, n, u0, vrow[r]);
            put(K, n + 1, hpoint(K, k, tmp), col);
            put_uv(K, n + 1, u1, vrow[r]);
            n += 2;
        }
        if (n > 0) {
            s.strip(n);
            n = 0;
        }
    }
}

// the live sink: the unit's flush calls on the guest buffer
struct LiveSink {
    std::uint8_t* vb;
    void lines(int n) { B3Im3d::RenderLinelist(reinterpret_cast<const CB3Im3dVertex*>(vb), n); }
    void strip(int n) { B3Im3d::RenderTristrip(reinterpret_cast<const CB3Im3dVertex*>(vb), n); }
    void texture(CGtTexture* t) { B3Im3d::SetTexture(t); }
};

// ---- the fast path: the generated _Render (unit lines 181-384), its vertex loops replaced by the kernel ----
std::uint64_t g_fast = 0, g_fallback = 0;

void render(const CGt2dObject::CGt2dObjectSpace &space, const void *data)
{
    const UnkStruct_003B2EE0_d *d = b3host::pcast<const UnkStruct_003B2EE0_d>(data);
    ps2f alpha = (ps2f)(unsigned int)d->field_14 / 255.0f;
    CGtV4d haloCol = space.mColour;
    CGtV4d surfCol = haloCol;
    surfCol.SetW(surfCol.W() * alpha);
    if (d->field_10 != 0xFFFF)
        haloCol.SetA(0.0f);
    b3host::ps2_ulong k = 0x00FF00FFULL | (0x008000FFULL << 32);
    ps2f f = 0.75f * alpha + 0.25f;
    RwRGBA surfRgba = func_003B2EE0_inl1(surfCol, k);
    b3host::GuestLocal<RwRGBA> b3_esc_haloRgba(b3host::copy_init, func_003B2EE0_inl1(haloCol, k)); RwRGBA &haloRgba = *b3_esc_haloRgba;
    RwRGBA lineRgba = func_003B2EE0_inl1(CGtV4d(0.8156862855f * f, 0.8980392218f * f, f, 1.0f) * space.mColour, k);
    ps2f shape = b3host::ee_div((ps2f)(unsigned int)d->field_12, (ps2f)65535);
    ps2f lat = b3host::ee_div(180.0f * (ps2f)(unsigned int)d->field_C, (ps2f)65535);
    ps2f oneMinus = 1.0f - shape;
    ps2f lon = b3host::ee_div(360.0f * (ps2f)(unsigned int)d->field_E, (ps2f)65535);
    lon = 0.0f + lon - 28.125f * (b3host::ee_div((ps2f)(unsigned int)d->field_10, (ps2f)65535)) * oneMinus;
    if (lon < 0.0f)
        lon += 360.0f;

    Gt2dRenderer::EnableZTest(true);
    suspend_2d();   // Gt2dRenderer::Suspend()
    D_00665EC0.BuildCustomCameraData(-1);
    D_00667050 = 0;

    int cell = b3host::icast<int>((lon / 5.625f));
    ps2f frac = 0.0f + lon - (ps2f)cell * 5.625f;
    CGtMatrix3x4 rx;
    rx = CreateRotationMatrix3x4(kRight, 0.01745329238f * (oneMinus * (lat * -1.0f)));
    CGtMatrix3x4 ry;
    ry = CreateRotationMatrix3x4(kUp, 0.01745329238f * -frac);
    b3host::GuestLocal<CGtMatrix3x4> b3_esc_m; CGtMatrix3x4 &m = *b3_esc_m;
    m = ry * rx;
    m.mRight = m.mRight * 100.0f;
    m.mUp = m.mUp * 100.0f;
    m.mAt = m.mAt * 100.0f;
    CGtV3d pos(0.0f, 0.0f, 0.0f);   // w = 0 written, as the generated unit's zero-init gives it (not left to the flags)
    pos.SetX(d->field_0);
    pos.SetY(d->field_4);
    pos.SetZ(d->field_8);
    m.mPos = pos;

    B3Im3d::BeginRendering();
    B3Im3d::SetAlphaTestThreshold(0.0f);
    CB3Globe2dObject::DrawInvisiblePolys(m.mPos);

    int n = 0;
    ps2f t = lat / 90.0f;
    if (t > 0.875f)
        t = 0.875f;
    else if (t < -0.875f)
        t = -0.875f;
    CGtV3d offUp = kUp * -(t / 0.875f);
    CGtV3d offRight = kRight * (frac / 180.0f);
    B3Im3d::SetTexture(0);
    B3Im3d::SetZWrite(false);
    B3Im3d::SetLineAntialiasing(true);
    lineRgba.alpha = 0x80;
    int parity = cell % 2;
    int limit;
    if (d->field_15 < 0x80)
        limit = 65 - (d->field_15 * 65) / 128;
    else
        limit = 0;
    ps2f w = 0.0f;

    // the kernel: gmpStaticGlobeData read once (the entry checked it; nothing called since writes it)
    const gaddr g = b3host::load<std::uint32_t>(kStaticPtr);
    auto* G = static_cast<std::uint8_t*>(b3host::host_pointer(g, kStructBytes));
    if (g == 0 || G == nullptr) [[unlikely]]
        b3host::fatal("GLOBE_FAST: gmpStaticGlobeData changed during CB3Globe2dObject::_Render");
    Kern K;
    kern_init(K, g, G, G + kVerts, m, offUp, offRight, shape, w);
    LiveSink S{G + kVerts};
    wire(K, S, parity, limit, lineRgba, n);

    B3Im3d::SetZWrite(true);
    B3Im3d::SetLineAntialiasing(false);
    B3Im3d::SetTexture(D_01EA4608);
    n = 0;
    if (d->field_15 >= 0x80) {
        B3Im3d::SetBackfaceCull(true);
        int rowLimit;
        if (d->field_15 < 0xFF)
            rowLimit = 33 - ((d->field_15 - 0x80) * 33) / 127;
        else
            rowLimit = 0;
        w = 0.0f;   // (the kernel's w word: SetW(0.0f), as at the wireframe)
        surface(K, S, cell, rowLimit, surfRgba, n);
        ps2f h = (ps2f)(unsigned int)d->field_16 / 255.0f;
        CGtV4d hc = space.mColour;
        hc.SetW(hc.W() * h);
        surfRgba = func_003B2EE0_inl1(hc, k);
        switch (d->field_17) {
        case 0:
            highlight(K, S, D_01EA460C, 24 - (48 - cell), 16, 8, 8.0f, surfRgba, n);
            break;
        case 1:
            highlight(K, S, D_01EA4618, 24 - (3 - cell), 19, 8, 8.0f, surfRgba, n);
            break;
        case 2:
            highlight(K, S, D_01EA4614, 24 - (20 - cell), 12, 16, 16.0f, surfRgba, n);
            break;
        }
        B3Im3d::SetBackfaceCull(false);
    }
    (void)w;

    b3host::GuestLocal<ps2f> b3_esc_haloAngle; ps2f &haloAngle = *b3_esc_haloAngle;
    if (d->field_15 < 0x7F)
        haloAngle = 360.0f * (ps2f)(65 - limit) / 65.0f + frac;
    else
        haloAngle = 360.0f;
    CB3Globe2dObject::DrawGlobeHalo(m.mPos, haloRgba, haloAngle);
    B3Im3d::EndRendering();

    _rwDMAOpenVIFPkt(0x80000000, 2);
    UnkStruct_003B2EE0_pkt *p = farFogPlane.field_0;
    u_long128 q0;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(0x1000000000008001); b3asm::Q _o2 = b3asm::gpr_in(14); /* pcpyld %0, %2, %1 */ _o0 = b3asm::pcpyld(_o2, _o1); b3asm::gpr_out(q0, _o0); } while (0);
    p->field_0 = q0;
    u_long128 q1;
    do { auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(0x41001); b3asm::Q _o2 = b3asm::gpr_in(71); /* pcpyld %0, %2, %1 */ _o0 = b3asm::pcpyld(_o2, _o1); b3asm::gpr_out(q1, _o0); } while (0);
    p->field_10 = q1;
    farFogPlane.field_0 = p + 1;
    resume_2d();   // Gt2dRenderer::Resume()
    Gt2dRenderer::EnableZTest(false);
}

// the unit's guest-ABI wrapper (line 391) for native_entry
void fast_entry(b3host::gp<void> a0, b3host::gp<void> a1) {
    render(*a0.cast<const CGt2dObject::CGt2dObjectSpace>(), a1.cast<const void>());
}

// ---- the check (=2) ----
// the loop parameters from (space, data) with the prologue's own statements (unit lines 184-247, 315-319, 347-350), no
// call made, the matrix a host local
struct DryParams {
    CGtMatrix3x4 m;
    CGtV3d offUp, offRight;
    ps2f shape, w;
    int cell, parity, limit, rowLimit;
    RwRGBA line, surf, hl;
    unsigned char f15;
    signed char f17;
};
struct Batch {
    int kind;             // 0 RenderLinelist, 1 RenderTristrip
    int n;
    std::uint32_t off;    // into Check::exp
};
struct Check {
    int state = 0;        // 0 idle, 1 the reference running, 2 the window, 3 closed
    const b3host::HostThread* thread = nullptr;
    gaddr g = 0;
    DryParams P;
    alignas(16) std::uint8_t shadow[kVertBytes];
    std::vector<Batch> batches;
    std::vector<std::uint8_t> exp;
    std::size_t seen = 0;
    bool bad = false;     // this call differs
    // totals
    std::uint64_t calls = 0, differ = 0, nbatches = 0, verts = 0, words = 0;
    bool have_first = false, first_printed = false;
    char first[320] = {};
};
Check g_ck;

void dry_entry(b3host::gp<void> a0, b3host::gp<void> a1) {
    const CGt2dObject::CGt2dObjectSpace &space = *a0.cast<const CGt2dObject::CGt2dObjectSpace>();
    const UnkStruct_003B2EE0_d *d = b3host::pcast<const UnkStruct_003B2EE0_d>(a1.cast<const void>());
    DryParams &P = g_ck.P;
    ps2f alpha = (ps2f)(unsigned int)d->field_14 / 255.0f;
    CGtV4d surfCol = space.mColour;
    surfCol.SetW(surfCol.W() * alpha);
    b3host::ps2_ulong k = 0x00FF00FFULL | (0x008000FFULL << 32);
    ps2f f = 0.75f * alpha + 0.25f;
    P.surf = func_003B2EE0_inl1(surfCol, k);
    RwRGBA lineRgba = func_003B2EE0_inl1(CGtV4d(0.8156862855f * f, 0.8980392218f * f, f, 1.0f) * space.mColour, k);
    ps2f shape = b3host::ee_div((ps2f)(unsigned int)d->field_12, (ps2f)65535);
    ps2f lat = b3host::ee_div(180.0f * (ps2f)(unsigned int)d->field_C, (ps2f)65535);
    ps2f oneMinus = 1.0f - shape;
    ps2f lon = b3host::ee_div(360.0f * (ps2f)(unsigned int)d->field_E, (ps2f)65535);
    lon = 0.0f + lon - 28.125f * (b3host::ee_div((ps2f)(unsigned int)d->field_10, (ps2f)65535)) * oneMinus;
    if (lon < 0.0f)
        lon += 360.0f;
    int cell = b3host::icast<int>((lon / 5.625f));
    ps2f frac = 0.0f + lon - (ps2f)cell * 5.625f;
    CGtMatrix3x4 rx;
    rx = CreateRotationMatrix3x4(kRight, 0.01745329238f * (oneMinus * (lat * -1.0f)));
    CGtMatrix3x4 ry;
    ry = CreateRotationMatrix3x4(kUp, 0.01745329238f * -frac);
    CGtMatrix3x4 &m = P.m;
    m = ry * rx;
    m.mRight = m.mRight * 100.0f;
    m.mUp = m.mUp * 100.0f;
    m.mAt = m.mAt * 100.0f;
    CGtV3d pos(0.0f, 0.0f, 0.0f);   // w = 0 written, as the generated unit's zero-init gives it (not left to the flags)
    pos.SetX(d->field_0);
    pos.SetY(d->field_4);
    pos.SetZ(d->field_8);
    m.mPos = pos;
    ps2f t = lat / 90.0f;
    if (t > 0.875f)
        t = 0.875f;
    else if (t < -0.875f)
        t = -0.875f;
    P.offUp = kUp * -(t / 0.875f);
    P.offRight = kRight * (frac / 180.0f);
    lineRgba.alpha = 0x80;
    P.line = lineRgba;
    P.parity = cell % 2;
    if (d->field_15 < 0x80)
        P.limit = 65 - (d->field_15 * 65) / 128;
    else
        P.limit = 0;
    P.rowLimit = 0;
    if (d->field_15 >= 0x80) {
        if (d->field_15 < 0xFF)
            P.rowLimit = 33 - ((d->field_15 - 0x80) * 33) / 127;
        else
            P.rowLimit = 0;
    }
    ps2f h = (ps2f)(unsigned int)d->field_16 / 255.0f;
    CGtV4d hc = space.mColour;
    hc.SetW(hc.W() * h);
    P.hl = func_003B2EE0_inl1(hc, k);
    P.shape = shape;
    P.w = 0.0f;
    P.cell = cell;
    P.f15 = d->field_15;
    P.f17 = d->field_17;
}

void note(Check& c, const char* what, int batch, int kind, int n, int word, std::uint32_t fast, std::uint32_t orig) {
    c.bad = true;
    if (c.have_first) return;
    c.have_first = true;
    std::snprintf(c.first, sizeof c.first, "call %llu: %s (batch %d %s n %d word %d: fast %08X original %08X)",
                  (unsigned long long)(c.calls + 1), what, batch, kind == 0 ? "RenderLinelist" : kind == 1 ? "RenderTristrip" : "-",
                  n, word, unsigned(fast), unsigned(orig));
}

struct DrySink {
    std::uint8_t* vb;
    void record(int kind, int n) {
        Check& c = g_ck;
        c.batches.push_back({kind, n, static_cast<std::uint32_t>(c.exp.size())});
        c.exp.insert(c.exp.end(), vb, vb + 32 * n);
    }
    void lines(int n) { record(0, n); }
    void strip(int n) { record(1, n); }
    void texture(CGtTexture*) {}
};

// DrawInvisiblePolys returned inside the reference: the loops start next; the dry kernel on a shadow of the buffer now
void window_open() {
    Check& c = g_ck;
    c.state = 2;
    c.g = b3host::load<std::uint32_t>(kStaticPtr);
    auto* G = static_cast<std::uint8_t*>(c.g ? b3host::host_pointer(c.g, kStructBytes) : nullptr);
    if (G == nullptr) {
        note(c, "gmpStaticGlobeData null or outside RAM at the loops", -1, -1, 0, 0, 0, c.g);
        c.state = 3;
        return;
    }
    std::memcpy(c.shadow, G + kVerts, kVertBytes);
    Kern K;
    const DryParams& P = c.P;
    kern_init(K, c.g, G, c.shadow, P.m, P.offUp, P.offRight, P.shape, P.w);
    DrySink s{c.shadow};
    int n = 0;
    wire(K, s, P.parity, P.limit, P.line, n);
    n = 0;
    if (P.f15 >= 0x80) {
        surface(K, s, P.cell, P.rowLimit, P.surf, n);
        switch (P.f17) {
        case 0: highlight(K, s, nullptr, 24 - (48 - P.cell), 16, 8, 8.0f, P.hl, n); break;
        case 1: highlight(K, s, nullptr, 24 - (3 - P.cell), 19, 8, 8.0f, P.hl, n); break;
        case 2: highlight(K, s, nullptr, 24 - (20 - P.cell), 12, 16, 16.0f, P.hl, n); break;
        }
    }
}
// a batch the reference hands RenderLinelist (kind 0) / RenderTristrip (1)
void window_batch(int kind, const b3host::CallArgs& a) {
    Check& c = g_ck;
    const gaddr p = b3native::hot::arg(a, 0);
    const int n = b3native::hot::iarg(a, 1);
    const int bi = static_cast<int>(c.seen);
    ++c.nbatches;
    if (c.seen >= c.batches.size()) { note(c, "a batch the fast kernel does not make", bi, kind, n, 0, 0, 0); return; }
    const Batch& b = c.batches[c.seen++];
    if (b.kind != kind || b.n != n || p != c.g + kVerts) {
        note(c, "batch kind / count / pointer", bi, kind, n, 0, static_cast<std::uint32_t>(b.kind * 1000 + b.n), p);
        return;
    }
    c.verts += static_cast<std::uint64_t>(n);
    const auto* cur = static_cast<const std::uint8_t*>(n > 0 ? b3host::host_pointer(p, 32u * static_cast<std::uint32_t>(n)) : nullptr);
    if (n > 0 && cur == nullptr) { note(c, "batch outside RAM", bi, kind, n, 0, 0, p); return; }
    const std::uint8_t* want = c.exp.data() + b.off;
    if (n > 0 && std::memcmp(cur, want, 32u * static_cast<std::uint32_t>(n)) != 0) {
        for (int i = 0; i < 8 * n; ++i) {
            std::uint32_t x, y;
            std::memcpy(&x, want + 4 * i, 4);
            std::memcpy(&y, cur + 4 * i, 4);
            if (x != y) { ++c.words; note(c, "batch bytes", bi, kind, n, i, x, y); }
        }
    }
}
// DrawGlobeHalo called inside the reference: the loops are over; the buffer against the shadow
void window_close() {
    Check& c = g_ck;
    c.state = 3;
    if (c.seen != c.batches.size())
        note(c, "batches the reference did not make", static_cast<int>(c.seen), -1, static_cast<int>(c.batches.size()), 0, 0, 0);
    const auto* cur = static_cast<const std::uint8_t*>(b3host::host_pointer(c.g + kVerts, kVertBytes));
    if (cur == nullptr) return;
    if (std::memcmp(cur, c.shadow, kVertBytes) != 0) {
        for (std::uint32_t i = 0; i < kVertBytes / 4; ++i) {
            std::uint32_t x, y;
            std::memcpy(&x, c.shadow + 4 * i, 4);
            std::memcpy(&y, cur + 4 * i, 4);
            if (x != y) { ++c.words; note(c, "vertex buffer after the loops", -1, -1, 66, static_cast<int>(i), x, y); }
        }
    }
}
bool in_check(const Check& c) { return c.state != 0 && b3host::host_thread() == c.thread; }
void hook_inv(const b3host::CallArgs& a, b3host::CallResult& r, void*, b3native::HookEntry next) {
    next(a, r);
    if (g_ck.state == 1 && in_check(g_ck)) window_open();
}
void hook_halo(const b3host::CallArgs& a, b3host::CallResult& r, void*, b3native::HookEntry next) {
    if (g_ck.state == 2 && in_check(g_ck)) window_close();
    next(a, r);
}
void hook_lines(const b3host::CallArgs& a, b3host::CallResult& r, void*, b3native::HookEntry next) {
    if (g_ck.state == 2 && in_check(g_ck)) window_batch(0, a);
    next(a, r);
}
void hook_strip(const b3host::CallArgs& a, b3host::CallResult& r, void*, b3native::HookEntry next) {
    if (g_ck.state == 2 && in_check(g_ck)) window_batch(1, a);
    next(a, r);
}
void check_report() {
    const Check& c = g_ck;
    std::printf("[b3native] GLOBE_FAST check: %llu calls, %llu differ (%llu batches, %llu vertices, %llu words differ)%s%s\n",
                (unsigned long long)c.calls, (unsigned long long)c.differ, (unsigned long long)c.nbatches,
                (unsigned long long)c.verts, (unsigned long long)c.words, c.have_first ? "; first: " : "", c.have_first ? c.first : "");
}

// ---- the switch and the entry ----
bool g_busy = false;
const b3host::HostThread* g_owner = nullptr;

// g_busy (and the check's window state) cleared however the call leaves: a callee's HostError / NativeFault /
// MissingNative recovered by the run must not leave every later call on the fallback or the check's hooks armed
struct BusyGuard {
    BusyGuard() { g_busy = true; }
    ~BusyGuard();
    BusyGuard(const BusyGuard&) = delete;
    BusyGuard& operator=(const BusyGuard&) = delete;
};

// the fast path's (and the check's) conditions, before any write
bool usable() {
    if (g_busy) return false;
    const b3host::HostThread* t = b3host::host_thread();
    if (g_owner == nullptr) g_owner = t;
    if (t != g_owner) return false;
    const gaddr g = b3host::load<std::uint32_t>(kStaticPtr);
    return g != 0 && b3host::host_pointer(g, kStructBytes) != nullptr;
}
BusyGuard::~BusyGuard() {
    g_busy = false;
    g_ck.state = 0;
}
bool report_now(std::uint64_t n) { return n <= 4096 ? (n & (n - 1)) == 0 : n % 4096 == 0; }

void check_call(const b3host::CallArgs& a, b3host::CallResult& r, b3native::HookEntry next) {
    if (!usable()) {
        ++g_fallback;
        next(a, r);
        return;
    }
    Check& c = g_ck;
    if (c.exp.capacity() == 0) {
        c.exp.reserve(300u * 1024u);   // ~8,450 vertices a call at full reveal
        c.batches.reserve(256);
    }
    c.batches.clear();
    c.exp.clear();
    c.seen = 0;
    c.bad = false;
    c.thread = b3host::host_thread();
    {   // the parameters, before the reference runs (the trig's VU0 registers restored: no state of the dry run kept)
        b3asm::State& vs = b3asm::state();
        const b3asm::State saved = vs;
        b3host::native_entry<&dry_entry>(a, r);
        vs = saved;
    }
    {
        BusyGuard busy;   // (clears c.state too)
        c.state = 1;
        next(a, r);   // the reference: its effects and result are the run's
        if (c.state != 3)
            note(c, c.state == 1 ? "DrawInvisiblePolys never returned inside the call" : "DrawGlobeHalo never called inside the call",
                 -1, -1, 0, 0, 0, 0);
    }
    ++c.calls;
    if (c.bad) ++c.differ;
    if (report_now(c.calls) || (c.have_first && !c.first_printed)) {
        c.first_printed = c.have_first;
        check_report();
    }
}

}  // namespace b3globe_fast

namespace b3native::hot {

int globe_fast_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_GLOBE_FAST");
        const int v = e && *e ? std::atoi(e) : 0;
#if B3_PS2_FLOAT
        // the kernel's plain host floats equal b3vu's only with host floats (the stage FLOATS: B3_PS2_FLOAT=0)
        if (v) std::printf("[b3native] GLOBE_FAST=%d ignored: this build emulates the PS2 floats (B3_PS2_FLOAT=1)\n", v);
        return 0;
#else
        return v == 1 || v == 2 ? v : 0;
#endif
    }();
    return m;
}

namespace {

void globe_native(const CallArgs& a, CallResult& r, HookEntry next) {
    namespace gf = b3globe_fast;
    if (globe_fast_mode() == 2) {
        gf::check_call(a, r, next);
        return;
    }
    if (!gf::usable()) {
        ++gf::g_fallback;
        next(a, r);
        return;
    }
    {
        gf::BusyGuard busy;
        // the row's own entry around the fast body: the native chain, the watch hook (hud_capture observe_globe), the
        // parameters read as native_entry reads them (IncomingScope: the callees' pass-through registers)
        b3host::traced_entry<0x003B2EE0u, &b3host::native_entry<&gf::fast_entry>>(a, r);
    }
    ++gf::g_fast;
    if (gf::report_now(gf::g_fast))
        std::printf("[b3native] GLOBE_FAST: %llu calls fast, %llu to the generated function\n", (unsigned long long)gf::g_fast,
                    (unsigned long long)gf::g_fallback);
}

}  // namespace

void register_globe(std::vector<Fn>& out) {
#if B3_PS2_FLOAT
    (void)out;   // not exact under the PS2 float model (globe_fast_mode)
#else
    // zero tolerance: the generated statements and operations in their order (B3NATIVE_HOT_CHECK expects 0 words)
    out.push_back({0x003B2EE0u, "GlobeRender", &globe_native, false, 0.0f, 0.0f});
#endif
}

void globe_check_hooks(HookTable& hooks, std::vector<Hook>& set) {
    struct H { gaddr a; HookUserFn fn; };
    static const H hs[] = {{0x003B2830u, &b3globe_fast::hook_inv}, {0x003B17F0u, &b3globe_fast::hook_halo},
                           {0x00364920u, &b3globe_fast::hook_lines}, {0x00365040u, &b3globe_fast::hook_strip}};
    for (const H& h : hs) {
        if (!hooks.has_row(h.a)) {
            std::printf("[b3native] GLOBE_FAST check: %08X has no native row: the check cannot run\n", unsigned(h.a));
            continue;
        }
        set.push_back(bind_hook(h.a, HookLayer::kPort, h.fn, nullptr));
    }
    std::printf("[b3native] GLOBE_FAST=2: the check (the generated function runs; the fast kernel dry, compared)\n");
}

}  // namespace b3native::hot

#undef D_00665EC0
#undef D_00667050
#undef D_01EA4608
#undef D_01EA460C
#undef D_01EA4614
#undef D_01EA4618
#undef kRight
#undef kUp
#undef _rwDMAOpenVIFPkt
#undef farFogPlane
#endif
