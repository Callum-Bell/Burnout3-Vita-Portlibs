// native_hot/worldsphere.cpp -- native mode, CRASH-P WORLDSPHERE: the world-triangle sphere query
//   CacheWorldTris  0x1ABE70 CB3CollidingBody::CacheWorldTriangles (hooked; its row's cost stays with dispatch)
//   WorldSphere     0x3BE9B0 func_003BE9B0, CGtCollisionKDTree::IntersectSphere
//   inline:  func_00301B00 (CB3StreamedTrack::IntersectSphereWithUnit), func_003BE9B0
//            what dispatch would run at 0x273070) and the callback func_001ABFC0 (the triangle cache), each where its
//            row is what dispatch / call_direct would run unobserved (b3host::direct_row / hot_direct_row), its row's
//            static cost charged after its body as dispatch charges it; otherwise the generated call (fn-time's rows,
//   kept:    TestPosition 0x251740 (generated guest call), func_00274ED0 (float soups: the generated call)
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "platform_vu0.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3/GtMath.h"
#include "b3/GtMathPs2.h"
#include "b3/GtMathPs2Quat.h"
#include "b3/GtMathPs2Trig.h"
#include "b3/classes/UnkStruct_D_004E2704.h"

#include "b3live/core_mask.h"   // CRASH60 PARWORLD: the helpers' cores

#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <new>
#include <thread>
#include <utility>

#if defined(__vita__)
#include <pthread.h>
#include <psp2/kernel/threadmgr.h>
#endif

// the generated units' guest-ABI wrappers (defined in their own units)
void b3gen_001ABE70(b3host::gp<void> self);
bool b3gen_001ABFC0(b3host::gp<void> a0, b3host::gp<void> a1);
int b3gen_00251740(b3host::gp<void> self, b3host::gp<void> a0);
int b3gen_00301B00(b3host::gp<void> a0, unsigned int a1, b3host::gp<void> a2, unsigned int a3, b3host::gp<void> a4);
void b3gen_003BE9B0(b3host::gp<void> a0, b3host::gp<void> a1, std::uint64_t a2, b3host::gp<void> a3);
int b3gen_00273070(b3host::gp<void> a0, b3host::gp<void> a1, std::uint64_t a2, b3host::gp<void> a3);
int b3gen_00274ED0(b3host::gp<void> a0, b3host::gp<void> a1, unsigned int a2, b3host::gp<void> a3);

// ---------------------------------------------------------------------------------------------------------------------
// the walk (declared ahead: the copied units call into it)
namespace b3native::hot::wsph {
struct Walk;
// func_003BE9B0's leaf calls: the u16 soup (inline walk or the generated call) and the float soup (the generated call)
void leaf16(Walk& w, const GtMathPs2::CGtSphere& ls, gaddr soup, gaddr cb, gaddr data);
void leaf_opaque_begin(Walk& w);
void leaf_opaque_end(Walk& w);
// the walk's context made in `buf` (at least 512 bytes, 16-aligned)
Walk* walk_begin(void* buf, const GtMathPs2::CGtSphere& ls, gaddr ls_addr, gaddr cb, gaddr data);
void walk_end(Walk& w);
// func_00301B00's call to func_003BE9B0: inline (true, the row's cost charged) when WorldSphere's hook is on top
bool kd_inline(gaddr tree, const GtMathPs2::CGtSphere& s, gaddr cb, gaddr data);
// B3NATIVE_WCACHE, see the head: CacheWorldTriangles' query (run(ctx), on the sphere `s`, a guest local) through the
// per-body cache; body / cache (field_200) / track (field_217's CB3StreamedTrack) / unit (field_216)
int wcache_mode();
void wcache_query(gaddr body, gaddr cache, gaddr trk, int unit, GtMathPs2::CGtSphere& s, void (*run)(void*), void* ctx);
// CRASH60 PARWORLD (B3NATIVE_PARWORLD, see its section): the same call through the helpers' results
int parworld_mode();
void parworld_query(gaddr body, gaddr cache, gaddr trk, int unit, GtMathPs2::CGtSphere& s, void (*run)(void*), void* ctx);
}  // namespace b3native::hot::wsph

// ---------------------------------------------------------------------------------------------------------------------
// func_003BE9B0 (gen/native_nm/units/func_003BE9B0.cpp), verbatim but for the leaf calls (marked)
namespace b3n_wsph_kd {
using namespace GtMathPs2;

struct CGtPolygonIntersectionResult;
typedef b3host::gfn<bool(const CGtPolygonIntersectionResult &, void *)> UnkFunc_003BE9B0_cb; /* decomp2host T14 */
struct UnkStruct_003BE9B0_n {               // [L] a KD-tree node, 8 bytes
    ps2f field_0;                          // [G] the child's bound on its parent's split axis
    unsigned short field_4;                 // internal: children pair index; leaf: soup index
    unsigned char field_6;                  // [G] split axis (read on child 0 of a pair)
    unsigned char field_7;                  // 0xFF: internal node
};
struct UnkStruct_003BE9B0_e { b3host::gp<UnkStruct_003BE9B0_n> field_0; unsigned int field_4; };   // traversal entry: node, planes-to-test mask
struct UnkStruct_003BE9B0_s { unsigned char pad_0[0x10]; };   // [L] a polygon soup (CGtPolygonSoup / CGtPolygonSoup16)
struct UnkStruct_003BE9B0_t {               // [L] CGtCollisionKDTree
    CGtV3d field_0;                         // [G] bounding box max
    CGtV3d field_10;                        // [G] bounding box min
    b3host::gp<UnkStruct_003BE9B0_n> field_20;        // nodes
    b3host::gp<UnkStruct_003BE9B0_s> field_24;        // leaf soups
    unsigned short field_28;                // [G] the root's leaf tag when the tree has no internal node
    unsigned short field_2A;                // [G] internal node count (0: the root is a leaf)
    int field_2C;                           // [G] soup kind (!= 0: CGtPolygonSoup16)
};
#define D_004CA310 (b3host::guest_global<const CGtV3d>(0x004CA310u))   // decomp2host T4: guest global
int func_00274ED0(const CGtSphere s, const UnkStruct_003BE9B0_s & soup, UnkFunc_003BE9B0_cb cb, void * data);   // decltype only
int func_00273070(const CGtSphere s, const UnkStruct_003BE9B0_s & soup, UnkFunc_003BE9B0_cb cb, void * data);   // decltype only

static inline WAxisType func_003BE9B0_inl1(WAxisType a, WAxisType b)
{
    u_long128 r;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(a.lVector); b3asm::Q _o2 = b3asm::vf_in(b.lVector); /* vmulw.w %0, %1, %2w */ _o0 = b3asm::vmul<8>(_o1, _o1, b3asm::bc<3>(_o2)); b3asm::vf_out(r, _o0); } while (0);
    return WAxisType(r);
}
static inline CGtV3d func_003BE9B0_inl2(const CGtV3d & v, WAxisType w)
{
    u_long128 r;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(v.mData); b3asm::Q _o2 = b3asm::vf_in(w.lVector); /* vaddw.xyz %0, %1, %2w */ _o0 = b3asm::vadd<7>(_o1, _o1, b3asm::bc<3>(_o2)); b3asm::vf_out(r, _o0); } while (0);
    return CGtV3d(r);
}
static inline CGtV3d func_003BE9B0_inl3(const CGtV3d & v, ps2f f)
{
    u_long128 s, r;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(f); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(s, _o0); } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(v.mData); b3asm::Q _o2 = b3asm::vf_in(s); /* vsubx.xyz %0, %1, %2x */ _o0 = b3asm::vsub<7>(_o1, _o1, b3asm::bc<0>(_o2)); b3asm::vf_out(r, _o0); } while (0);
    return CGtV3d(r);
}
static inline CGtV3d func_003BE9B0_inl4(const CGtV3d & v, ps2f f)
{
    u_long128 s, r;
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::gpr_in(f); /* qmtc2.ni %1, %0 */ _o0 = _o1; b3asm::vf_out(s, _o0); } while (0);
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = {}; b3asm::Q _o1 = b3asm::vf_in(v.mData); b3asm::Q _o2 = b3asm::vf_in(s); /* vaddx.xyz %0, %1, %2x */ _o0 = b3asm::vadd<7>(_o1, _o1, b3asm::bc<0>(_o2)); b3asm::vf_out(r, _o0); } while (0);
    return CGtV3d(r);
}
static inline ps2f func_003BE9B0_inl5(const CGtV3d & v, int axis) { return (b3host::pcast<const ps2f>(&v.mData))[axis]; }

// 0x003BE9B0
void func_003BE9B0(const UnkStruct_003BE9B0_t * self, const CGtSphere s, UnkFunc_003BE9B0_cb b3_arg_cb, void * data)
{ b3host::GuestLocal<UnkFunc_003BE9B0_cb> b3_esc_cb(b3host::copy_init, b3_arg_cb); UnkFunc_003BE9B0_cb &cb = *b3_esc_cb; /* decomp2host T31: a parameter escaping into guest memory */
    b3host::GuestLocal<CGtSphere> b3_esc_ls(b3host::copy_init, s); CGtSphere &ls = *b3_esc_ls; /* decomp2host T31: escapes into guest memory */
    CGtV3d half = (self->field_0 - self->field_10) * 0.5f;
    CGtV3d centre = self->field_10 + half;
    CGtV3d d = Max(Abs(ls.Position() - centre) - half, D_004CA310);
    ps2f lrDistSq = (ps2f)d.GetSquaredLength();
    if (!(lrDistSq < (ps2f)func_003BE9B0_inl1(ls.Radius(), ls.Radius())))
        return;
    ps2f r = (ps2f)ls.Radius();
    CGtV3d lo = ls.Position() - ls.Radius();
    CGtV3d hi = func_003BE9B0_inl2(ls.Position(), ls.Radius());
    ps2f k = 0.577f * (b3host::ee_div(1.0f, r));
    CGtV3d lo2 = func_003BE9B0_inl3(ls.Position(), k);
    CGtV3d hi2 = func_003BE9B0_inl4(ls.Position(), k);
    UnkStruct_003BE9B0_e stack[64];
    b3host::GuestLocal<UnkStruct_003BE9B0_n> b3_esc_root; UnkStruct_003BE9B0_n &root = *b3_esc_root; /* decomp2host T31: escapes into guest memory */              // field_0 and field_6 never set (an internal root reads only field_4 / field_7)
    UnkStruct_003BE9B0_e * p = stack;
    // the walk's context (the leaf calls below)
    b3native::hot::wsph::Walk* w = nullptr;
    alignas(16) unsigned char walk_buf[1024];
    if ((ps2f)self->field_10.X() <= (ps2f)hi.X() && (ps2f)self->field_10.Y() <= (ps2f)hi.Y() &&
        (ps2f)self->field_10.Z() <= (ps2f)hi.Z() && !((ps2f)self->field_0.X() < (ps2f)lo.X()) &&
        !((ps2f)self->field_0.Y() < (ps2f)lo.Y()) && !((ps2f)self->field_0.Z() < (ps2f)lo.Z())) {
        root.field_4 = 0;
        if (self->field_2A != 0)
            root.field_7 = 0xFF;
        else
            root.field_7 = b3host::icast<unsigned char>(self->field_28);
        stack[0].field_0 = &root;
        unsigned int mz = (ps2f)self->field_0.Z() <= (ps2f)hi2.Z() ? 0 : 0x20;
        unsigned int my = (ps2f)self->field_0.Y() <= (ps2f)hi2.Y() ? 0 : 8;
        unsigned int mx = (ps2f)self->field_0.X() <= (ps2f)hi2.X() ? 0 : 2;
        unsigned int nz = (ps2f)self->field_10.Z() < (ps2f)lo2.Z() ? 0x10 : 0;
        unsigned int nx = (ps2f)self->field_10.X() < (ps2f)lo2.X() ? 1 : 0;
        unsigned int ny = (ps2f)self->field_10.Y() < (ps2f)lo2.Y() ? 4 : 0;
        stack[0].field_4 = mz | (my | (mx | (nz | (nx | ny))));
        p = &stack[1];
    }
    while (p > stack) {
        p--;
        UnkStruct_003BE9B0_n * nodes = self->field_20;
        unsigned short start;
        unsigned short count;
        for (;;) {
            UnkStruct_003BE9B0_n * n = p->field_0;
            unsigned int mask = p->field_4;
            if (n->field_7 != 0xFF) {
                start = n->field_4;
                count = 1;
                break;
            }
            if (mask == 0) {
                UnkStruct_003BE9B0_n * all = self->field_20;
                UnkStruct_003BE9B0_n * first = &all[n->field_4 * 2];
                UnkStruct_003BE9B0_n * last = first;
                while (first->field_7 == 0xFF)
                    first = &all[first->field_4 * 2];
                last = last + 1;
                while (last->field_7 == 0xFF)
                    last = &all[last->field_4 * 2] + 1;
                start = first->field_4;
                count = b3host::icast<unsigned short>((last->field_4 + 1 - first->field_4));
                break;
            }
            UnkStruct_003BE9B0_n * c = &nodes[n->field_4 * 2];
            int axis = c->field_6;
            ps2f lrMin1 = c[1].field_0;
            if (!(lrMin1 <= func_003BE9B0_inl5(hi, axis))) {
                p->field_0 = c;
                continue;
            }
            p->field_0 = c + 1;
            if (c->field_0 < func_003BE9B0_inl5(lo, axis))
                continue;
            if (!(lrMin1 < func_003BE9B0_inl5(lo2, axis)))
                p->field_4 &= ~(1 << axis);
            p++;
            p->field_0 = c;
            p->field_4 = mask;
            if (c->field_0 <= func_003BE9B0_inl5(hi2, axis))
                p->field_4 &= ~(2 << axis);
        }
        // the leaf calls (func_00273070 / func_00274ED0 through guest_fn_direct)
        if (!w) w = b3native::hot::wsph::walk_begin(walk_buf, ls, b3host::guest_address(&ls), cb.raw, b3host::guest_address(data));
        for (unsigned short i = 0; i < count; i++) {
            unsigned short idx = start + i;
            if (self->field_2C != 0) {
                b3native::hot::wsph::leaf16(*w, ls, b3host::guest_address(&self->field_24[idx]), cb.raw, b3host::guest_address(data));
            } else {
                b3native::hot::wsph::leaf_opaque_begin(*w);
                b3host::guest_fn_direct<decltype(func_00274ED0), 0x00274ED0u, &::b3gen_00274ED0>::call(ls, self->field_24[idx], cb, data);
                b3native::hot::wsph::leaf_opaque_end(*w);
            }
        }
    }
    if (w) b3native::hot::wsph::walk_end(*w);   // the State as the last launches leave it
}

// CRASH60 PARWORLD (see the file's PARWORLD section): func_003BE9B0's traversal above, statement for statement, on host
// locals only (no GuestLocal, the root and the stack's node pointers on the host), so any thread may run it.
template <class Leaf>
bool kd_collect(const UnkStruct_003BE9B0_t * self, const CGtSphere & ls, Leaf && leaf)
{
    struct HE { const UnkStruct_003BE9B0_n * n; unsigned int m; };
    CGtV3d half = (self->field_0 - self->field_10) * 0.5f;
    CGtV3d centre = self->field_10 + half;
    CGtV3d d = Max(Abs(ls.Position() - centre) - half, D_004CA310);
    ps2f lrDistSq = (ps2f)d.GetSquaredLength();
    if (!(lrDistSq < (ps2f)func_003BE9B0_inl1(ls.Radius(), ls.Radius())))
        return true;
    ps2f r = (ps2f)ls.Radius();
    CGtV3d lo = ls.Position() - ls.Radius();
    CGtV3d hi = func_003BE9B0_inl2(ls.Position(), ls.Radius());
    ps2f k = 0.577f * (b3host::ee_div(1.0f, r));
    CGtV3d lo2 = func_003BE9B0_inl3(ls.Position(), k);
    CGtV3d hi2 = func_003BE9B0_inl4(ls.Position(), k);
    HE stack[64];
    UnkStruct_003BE9B0_n root{};
    HE * p = stack;
    if ((ps2f)self->field_10.X() <= (ps2f)hi.X() && (ps2f)self->field_10.Y() <= (ps2f)hi.Y() &&
        (ps2f)self->field_10.Z() <= (ps2f)hi.Z() && !((ps2f)self->field_0.X() < (ps2f)lo.X()) &&
        !((ps2f)self->field_0.Y() < (ps2f)lo.Y()) && !((ps2f)self->field_0.Z() < (ps2f)lo.Z())) {
        root.field_4 = 0;
        if (self->field_2A != 0)
            root.field_7 = 0xFF;
        else
            root.field_7 = b3host::icast<unsigned char>(self->field_28);
        stack[0].n = &root;
        unsigned int mz = (ps2f)self->field_0.Z() <= (ps2f)hi2.Z() ? 0 : 0x20;
        unsigned int my = (ps2f)self->field_0.Y() <= (ps2f)hi2.Y() ? 0 : 8;
        unsigned int mx = (ps2f)self->field_0.X() <= (ps2f)hi2.X() ? 0 : 2;
        unsigned int nz = (ps2f)self->field_10.Z() < (ps2f)lo2.Z() ? 0x10 : 0;
        unsigned int nx = (ps2f)self->field_10.X() < (ps2f)lo2.X() ? 1 : 0;
        unsigned int ny = (ps2f)self->field_10.Y() < (ps2f)lo2.Y() ? 4 : 0;
        stack[0].m = mz | (my | (mx | (nz | (nx | ny))));
        p = &stack[1];
    }
    while (p > stack) {
        p--;
        const UnkStruct_003BE9B0_n * nodes = self->field_20;
        unsigned short start;
        unsigned short count;
        for (;;) {
            const UnkStruct_003BE9B0_n * n = p->n;
            unsigned int mask = p->m;
            if (n->field_7 != 0xFF) {
                start = n->field_4;
                count = 1;
                break;
            }
            if (mask == 0) {
                const UnkStruct_003BE9B0_n * all = self->field_20;
                const UnkStruct_003BE9B0_n * first = &all[n->field_4 * 2];
                const UnkStruct_003BE9B0_n * last = first;
                while (first->field_7 == 0xFF)
                    first = &all[first->field_4 * 2];
                last = last + 1;
                while (last->field_7 == 0xFF)
                    last = &all[last->field_4 * 2] + 1;
                start = first->field_4;
                count = b3host::icast<unsigned short>((last->field_4 + 1 - first->field_4));
                break;
            }
            const UnkStruct_003BE9B0_n * c = &nodes[n->field_4 * 2];
            int axis = c->field_6;
            ps2f lrMin1 = c[1].field_0;
            if (!(lrMin1 <= func_003BE9B0_inl5(hi, axis))) {
                p->n = c;
                continue;
            }
            p->n = c + 1;
            if (c->field_0 < func_003BE9B0_inl5(lo, axis))
                continue;
            if (!(lrMin1 < func_003BE9B0_inl5(lo2, axis)))
                p->m &= ~(1 << axis);
            p++;
            p->n = c;
            p->m = mask;
            if (c->field_0 <= func_003BE9B0_inl5(hi2, axis))
                p->m &= ~(2 << axis);
        }
        for (unsigned short i = 0; i < count; i++) {
            unsigned short idx = start + i;
            if (self->field_2C == 0) return false;   // a float soup: the generated call (guest code), not here
            if (!leaf(b3host::guest_address(&self->field_24[idx]))) return false;
        }
    }
    return true;
}
#undef D_004CA310

}  // namespace b3n_wsph_kd

// ---------------------------------------------------------------------------------------------------------------------
// func_00301B00 (gen/native_nm/units/func_00301B00.cpp), verbatim but for the call to func_003BE9B0 (marked)
namespace b3n_wsph_unit {
struct CGtPolygonIntersectionResult;
struct UnkStruct_00301B00_u {
    unsigned char pad_0[0x90];
    b3host::gp<void> field_90;
};
struct UnkStruct_00301B00_t {
    unsigned char pad_0[0xC];
    int field_C;
    unsigned char pad_10[0x14];
    int field_24;
    unsigned char pad_28[0x4];
    int field_2C;
    unsigned char pad_30[0x14C];
    b3host::open_array<b3host::gp<UnkStruct_00301B00_u>> field_17C;
};
void func_003BE9B0(void *, GtMathPs2::CGtSphere, b3host::gfn<bool(const CGtPolygonIntersectionResult &, void *)>, void *);   // decltype only
struct UnkStruct_00301B00_pad {
    unsigned char field_0[0x4];
    UnkStruct_00301B00_pad() {}
    ~UnkStruct_00301B00_pad() {}
};

// 0x00301B00 (the callback and its data as guest addresses: the copy's only caller passes func_001ABFC0 and `this`)
int func_00301B00(UnkStruct_00301B00_t * self, unsigned int p0, const GtMathPs2::CGtSphere b3_arg_p1, b3host::gaddr p2, b3host::gaddr p3)
{ b3host::GuestLocal<const GtMathPs2::CGtSphere> b3_esc_p1(b3host::copy_init, b3_arg_p1); const GtMathPs2::CGtSphere &p1 = *b3_esc_p1; /* decomp2host T31: a parameter escaping into guest memory */
    UnkStruct_00301B00_pad pad;  // [G] unused local object: retail keeps 0x10 unused frame bytes (known.md N140)
    UnkStruct_00301B00_u * u;
    if (self->field_24 != self->field_2C && b3host::icast<int>(p0) == b3host::ee_mod(self->field_24, self->field_C)) {
        u = 0;
    } else {
        int idx __attribute__((uninitialized)); idx = b3host::icast<int>(p0); /* decomp2host T8 */
        if (idx >= 0 && idx < self->field_C) {
            UnkStruct_00301B00_u * x __attribute__((uninitialized)); x = self->field_17C[idx]; /* decomp2host T8 */
            if (*b3host::pcast<int>((b3host::icast<unsigned int>(x) | 0x20000000)) == 2) {
                u = x;
                goto test;
            }
            u = 0;
            goto test;
        }
        u = 0;
        goto test;
    }
test:
    if (u != 0) {
        // func_003BE9B0 inline when its hook is the entry dispatch would run, else the generated call
        if (!b3native::hot::wsph::kd_inline(u->field_90.raw, p1, p2, p3))
            b3host::guest_fn_direct<decltype(func_003BE9B0), 0x003BE9B0u, &::b3gen_003BE9B0>::call(
                u->field_90, p1, b3host::gfn<bool(const CGtPolygonIntersectionResult &, void *)>::from_raw(p2),
                static_cast<void*>(b3host::gp<void>::from_raw(p3)));
        return 1;
    }
    return 0;
}

// the unit func_00301B00 would query (its statements up to `test:`), 0 when none; its KD tree in *tree
b3host::gaddr unit_of(UnkStruct_00301B00_t * self, unsigned int p0, b3host::gaddr * tree)
{
    *tree = 0;
    if (self->field_24 != self->field_2C && b3host::icast<int>(p0) == b3host::ee_mod(self->field_24, self->field_C))
        return 0;
    int idx = b3host::icast<int>(p0);
    if (idx < 0 || idx >= self->field_C)
        return 0;
    UnkStruct_00301B00_u * x = self->field_17C[idx];
    if (*b3host::pcast<int>((b3host::icast<unsigned int>(x) | 0x20000000)) != 2)
        return 0;
    *tree = x->field_90.raw;
    return b3host::guest_address(x);
}

}  // namespace b3n_wsph_unit

// ---------------------------------------------------------------------------------------------------------------------
// func_001ABE70 (gen/native_nm/units/B3CollidingBody_001ABE70.cpp), verbatim but for the call to func_00301B00 (marked)
namespace b3n_wsph_cwt {

struct UnkStruct_001ABE70_cache { int field_0; };
struct UnkStruct_001ABE70_mat { unsigned char pad_0[0x30]; GtMathPs2::CGtV3d field_30; };
struct UnkStruct_001ABE70_trk { unsigned char pad_0[0x1CC]; };
struct UnkStruct_D_00522660_cwt {
    unsigned char pad_0[0x12A348];
    UnkStruct_001ABE70_trk field_12A348[2];
};
class CB3CollidingBody {
public:
    void CacheWorldTriangles();
    unsigned char pad_0[0x1C0];
    GtMathPs2::CGtSphere field_1C0;
    unsigned char pad_1D0[0x30];
    b3host::gp<UnkStruct_001ABE70_cache> field_200;
    b3host::gp<UnkStruct_001ABE70_mat> field_204;
    unsigned char pad_208[0xD];
    signed char field_215;
    signed char field_216;
    signed char field_217;
};
#define D_00522660 (b3host::guest_global<UnkStruct_D_00522660_cwt>(0x00522660u))   // decomp2host T4: guest global
#define D_004E2704 (b3host::guest_global<unsigned char>(0x004E2704u))   // decomp2host T4: guest global
struct UnkStruct_D_0051BA88 {
    b3host::gp<void> field_0;
    unsigned char pad_4[0xC];  // [G] size: absolute addressing needs > 8 bytes
};
#define D_0051BA88 (b3host::guest_global<UnkStruct_D_0051BA88>(0x0051BA88u))   // decomp2host T4: guest global
#define D_0051AEC0 (&b3host::guest_global<unsigned char>(0x0051AEC0u))   // decomp2host T4: guest array
signed char TestPosition__16CB3StreamedTrackFQ29GtMathPs26CGtV3d(UnkStruct_001ABE70_trk *, const GtMathPs2::CGtV3d *);   // decltype only
#define TestPosition__16CB3StreamedTrackFQ29GtMathPs26CGtV3d (b3host::guest_fn_direct<decltype(TestPosition__16CB3StreamedTrackFQ29GtMathPs26CGtV3d), 0x00251740u, &::b3gen_00251740>::call)   // decomp2host: guest call
int func_00301B00(UnkStruct_001ABE70_trk *, int, GtMathPs2::CGtSphere *, void (*)(), CB3CollidingBody *);   // decltype only
void func_001ABFC0();   // decltype only

struct UnkStruct_001ABE70_pad { u_long128 x[2]; UnkStruct_001ABE70_pad() {} ~UnkStruct_001ABE70_pad() {} };  // [G] N140 frame pad

static inline void func_001ABE70_inl1(GtMathPs2::CGtSphere & d, const GtMathPs2::CGtSphere & s)
{
    do { /* decomp2host P6: asm translated by eeasm.py */ auto& _eS = b3asm::state(); (void)_eS; b3asm::Q _o0 = b3asm::vf_in(d.mData); b3asm::Q _o1 = b3asm::vf_in(s.mData); /* vmulw.w %0, $vf0, %1w */ _o0 = b3asm::vmul<8>(_o0, b3asm::vf0(), b3asm::bc<3>(_o1)); b3asm::vf_out(d.mData, _o0); } while (0);
}

// 0x001ABE70
void CB3CollidingBody::CacheWorldTriangles()
{
    b3host::GuestLocal<GtMathPs2::CGtSphere> b3_esc_s; GtMathPs2::CGtSphere &s = *b3_esc_s; /* decomp2host T31: escapes into guest memory */
    UnkStruct_001ABE70_pad g;  // [G] N140 frame pad (retail's unused 0x20 at sp+0x20)
    field_200->field_0 = 0;
    D_004E2704 = 0;
    func_001ABE70_inl1(s, field_1C0);
    s.SetPosition(field_204->field_30);
    field_216 = TestPosition__16CB3StreamedTrackFQ29GtMathPs26CGtV3d(&D_00522660.field_12A348[field_217], &field_204->field_30);
    if (field_216 == -1 && field_215 != 1 && D_0051BA88.field_0 == D_0051AEC0) {
        field_217 = 1 - field_217;
        field_216 = TestPosition__16CB3StreamedTrackFQ29GtMathPs26CGtV3d(&D_00522660.field_12A348[field_217], &field_204->field_30);
    }
    if (field_216 >= 0) {
        auto run = [&] {
            if (const b3host::NativeOverride* n_ = b3host::direct_row<0x00301B00u, &::b3gen_00301B00>()) {
                b3n_wsph_unit::func_00301B00(reinterpret_cast<b3n_wsph_unit::UnkStruct_00301B00_t*>(&D_00522660.field_12A348[field_217]),
                                             b3host::icast<unsigned int>(int(field_216)), s, 0x001ABFC0u, b3host::guest_address(this));
                b3native::hot::charge(n_->cost);
            } else {
                b3host::guest_fn_direct<decltype(func_00301B00), 0x00301B00u, &::b3gen_00301B00>::call(
                    &D_00522660.field_12A348[field_217], field_216, &s,
                    b3host::guest_fn_direct<decltype(func_001ABFC0), 0x001ABFC0u, &::b3gen_001ABFC0>::call, this);
            }
        };
        if (b3native::hot::wsph::parworld_mode()) {   // CRASH60 PARWORLD
            b3native::hot::wsph::parworld_query(b3host::guest_address(this), field_200.raw,
                                                b3host::guest_address(&D_00522660.field_12A348[field_217]), int(field_216), s,
                                                [](void* c) { (*static_cast<decltype(run)*>(c))(); }, &run);
        } else if (b3native::hot::wsph::wcache_mode()) {   // CRASH60 WP-C WCACHE (non-exact; off by default)
            b3native::hot::wsph::wcache_query(b3host::guest_address(this), field_200.raw,
                                              b3host::guest_address(&D_00522660.field_12A348[field_217]), int(field_216), s,
                                              [](void* c) { (*static_cast<decltype(run)*>(c))(); }, &run);
        } else {
            run();
        }
    }
}
#undef TestPosition__16CB3StreamedTrackFQ29GtMathPs26CGtV3d
#undef D_0051AEC0
#undef D_0051BA88
#undef D_004E2704
#undef D_00522660

}  // namespace b3n_wsph_cwt

// ---------------------------------------------------------------------------------------------------------------------
// func_001ABFC0 (gen/native_nm/units/func_001ABFC0.cpp), verbatim (the callback: one triangle into the cache)
namespace b3n_wsph_cb {

struct UnkStruct_001ABFC0;
struct UnkStruct_001ABFC0_1;
struct UnkStruct_001ABFC0_4;
struct UnkStruct_001ABFC0_a1;
struct UnkStruct_001ABFC0_e0;

struct UnkStruct_001ABFC0_1 {
    unsigned char pad_0[0x4];
    unsigned char field_4;
};
struct UnkStruct_001ABFC0_a1 {
    unsigned char pad_0[0x200];
    b3host::gp<UnkStruct_001ABFC0_4> field_200;
};
struct UnkStruct_001ABFC0_4 {
    int field_0;
    b3host::gp<UnkStruct_001ABFC0_e0> field_4;
    b3host::gp<short> field_8;
};
struct UnkStruct_001ABFC0_e0 {
    u_long128 field_0;
    u_long128 field_10;
    u_long128 field_20;
    u_long128 field_30;
};
struct UnkStruct_001ABFC0 {
    unsigned char pad_0[0x10];
    u_long128 field_10;
    u_long128 field_20;
    u_long128 field_30;
    u_long128 field_40;
    unsigned char pad_50[0x10];
    b3host::gp<UnkStruct_001ABFC0_1> field_60;
};

#define D_004E2704 (b3host::guest_global<UnkStruct_D_004E2704>(0x004E2704u))   // decomp2host T4: guest global

// 0x001ABFC0
bool func_001ABFC0(const UnkStruct_001ABFC0 * self, UnkStruct_001ABFC0_a1 * p0)
{
    UnkStruct_001ABFC0_1 * t0 __attribute__((uninitialized)); t0 = self->field_60; /* decomp2host T8 */
    switch (t0->field_4) {
    case 32: case 36: case 35: case 34:
        return 1;
    default:
        break;
    }
    bool ok;
    if (D_004E2704.field_0 != 0) goto full;
    {
        UnkStruct_001ABFC0_4 * t1 __attribute__((uninitialized)); t1 = p0->field_200; /* decomp2host T8 */
        int t2 __attribute__((uninitialized)); t2 = t1->field_0; /* decomp2host T8 */
        if (t2 >= 96) goto full;
        UnkStruct_001ABFC0_e0 * t3 __attribute__((uninitialized)); t3 = t1->field_4; /* decomp2host T8 */
        UnkStruct_001ABFC0_e0 *e __attribute__((uninitialized)); e = &t3[t2]; /* decomp2host T8 */
        e->field_0 = self->field_20;
        e->field_10 = self->field_30;
        e->field_20 = self->field_40;
        e->field_30 = self->field_10;
        p0->field_200->field_8[t2] = *b3host::pcast<unsigned short>(&t0->field_4);
        p0->field_200->field_0 = t2 + 1;
        ok = true;
        goto done;
    }
full:
    D_004E2704.field_0 = 1;
    ok = false;
done:
    return ok;
}
#undef D_004E2704

}  // namespace b3n_wsph_cb

// ---------------------------------------------------------------------------------------------------------------------
namespace b3native::hot {
NativeFn sphere_soup16_native();   // manager.cpp: IntersectSphere's entry

namespace wsph {

constexpr gaddr kCacheWorldTris = 0x001ABE70u;
constexpr gaddr kKdSphere = 0x003BE9B0u;
constexpr gaddr kSoup16 = 0x00273070u;
constexpr gaddr kCacheCb = 0x001ABFC0u;
constexpr gaddr kVu0Image = 0x004787D0u;
constexpr std::uint32_t kEntryFirst = 5u;    // vcallms 0x28: a polygon's first triangle (0, 1, 2), raw vertices
constexpr std::uint32_t kEntrySecond = 0u;   // vcallms 0x0: a quad's second triangle (2, 1, 3)

#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif

int skip_switch() {   // B3NATIVE_WORLDSPHERE_SKIP: default 1
    static const int v = [] { const char* e = std::getenv("B3NATIVE_WORLDSPHERE_SKIP"); return e && *e == '0' ? 0 : 1; }();
    return v;
}

struct WalkStats {
    std::uint64_t queries = 0, leaves = 0, leaves_opaque = 0, polys = 0, skipped = 0, replays = 0, reruns = 0, cb_inline = 0,
                  cb_guest = 0, unsound = 0, flush_event = 0;
    std::uint64_t leaves16_gen = 0;   // u16 leaves run as the generated call (leaf16's fallback; also in leaves_opaque)
};
WalkStats g_ws;

[[gnu::always_inline]] inline std::uint32_t rd_u32(const std::uint8_t* p) { std::uint32_t v; std::memcpy(&v, p, 4); return v; }
[[gnu::always_inline]] inline void wr_u32(std::uint8_t* p, std::uint32_t v) { std::memcpy(p, &v, 4); }

// a polygon of a u16 soup with what its launches need again
struct Poly {
    u_long128 shift;        // vf1: the soup's offset x 500, the scale 500/32768
    const std::uint8_t* vb; // the vertex array (host), or null: vertex by vertex through host_pointer
    gaddr verts;            // the vertex array (guest)
    std::uint8_t idx[4];
    std::uint8_t ntri;      // the launches it had (1 or 2)
    bool valid;
};

struct Walk {
    b3asm::State* s;
    u_long128 sphere, rsq;
    gaddr ls_addr, cb, data;
    double cx, cy, cz, r;   // the skip test's sphere (r = |w|)
    bool sphere_ok;         // finite and inside +-2^20
    int skip;               // the polygon skip may be used now (recomputed after anything opaque)
    Poly pend_quad, pend_last, last_real;
    const b3host::NativeOverride* cb_row;   // func_001ABFC0's plain row, when the callback is it (inline)
};
static_assert(sizeof(Walk) <= 512, "Walk: kd's walk_buf");

// one u16 vertex as the qmtc2 image: X, Y, Z in lanes 0..2 (zero-extended), lane 3 zero (manager.cpp raw_vertex)
[[gnu::always_inline]] inline u_long128 raw_vertex(const std::uint8_t* vb, gaddr verts, std::uint32_t idx) {
    const std::uint8_t* p = vb ? vb + 6u * idx : static_cast<const std::uint8_t*>(b3host::host_pointer(verts + 6u * idx, 6));
    if (!p) [[unlikely]] b3host::fatal("native_hot: Soup16 vertex outside guest RAM");
    std::uint16_t xyz[3];
    std::memcpy(xyz, p, 6);
    u_long128 q;
    q.w[0] = xyz[0];
    q.w[1] = xyz[1];
    q.w[2] = xyz[2];
    q.w[3] = 0;
    return q;
}

[[gnu::always_inline]] inline void launch(b3asm::State& s, std::uint32_t entry) {
    if (!platform::vu0_sphere_launch(s, entry)) b3asm::vcallms(s, entry);
}

// the skip may be used: the switch, and both entries' launches pure (native / lazy kernels on image 004787D0 now)
int skip_now(const Walk& w) {
    return w.sphere_ok && skip_switch() && worldsphere_mode() != 0 && platform::vu0_sphere_pure(kEntryFirst) &&
           platform::vu0_sphere_pure(kEntrySecond);
}

// a polygon's launches, as the walk runs them, with no callback (a skipped polygon replayed, or a real one again)
void run_poly(Walk& w, const Poly& q, bool replay) {
    b3asm::State& s = *w.s;
    s.vf[2] = w.sphere;
    s.vf[3] = w.rsq;
    s.vf[1] = q.shift;
    s.vf[4] = raw_vertex(q.vb, q.verts, q.idx[0]);
    s.vf[5] = raw_vertex(q.vb, q.verts, q.idx[1]);
    s.vf[6] = raw_vertex(q.vb, q.verts, q.idx[2]);
    launch(s, kEntryFirst);
    bool hit = (b3asm::cfc2_vi(s, 1) & 0xFFFFu) != 0;
    if (q.ntri == 2) {
        const u_long128 a = s.vf[6], b = s.vf[5];   // the result's +0x40 / +0x30 (sqc2 vf6 / vf5)
        s.vf[2] = w.sphere;
        s.vf[3] = w.rsq;
        s.vf[1] = q.shift;
        s.vf[4] = a;
        s.vf[5] = b;
        s.vf[6] = raw_vertex(q.vb, q.verts, q.idx[3]);
        launch(s, kEntrySecond);
        hit = hit || (b3asm::cfc2_vi(s, 1) & 0xFFFFu) != 0;
    }
    if (replay) {
        ++g_ws.replays;
        if (hit && g_ws.unsound++ == 0)
            std::printf("[b3native] WORLDSPHERE: a skipped polygon's launch hit (the skip test is wrong): polygon verts %08X "
                        "indices %u %u %u %u\n", unsigned(q.verts), q.idx[0], q.idx[1], q.idx[2], q.idx[3]);
    } else {
        ++g_ws.reruns;
    }
}

[[gnu::always_inline]] inline bool same(const Poly& a, const Poly& b) {
    return a.verts == b.verts && std::memcmp(a.idx, b.idx, 4) == 0 && a.ntri == b.ntri && std::memcmp(&a.shift, &b.shift, 16) == 0;
}

// the State as the launches so far leave it (nothing pending afterwards)
void flush(Walk& w) {
    if (!w.pend_quad.valid && !w.pend_last.valid) return;
    if (w.pend_quad.valid) run_poly(w, w.pend_quad, true);
    if (w.pend_last.valid) {
        if (!w.pend_quad.valid || !same(w.pend_last, w.pend_quad)) run_poly(w, w.pend_last, true);
    } else if (w.last_real.valid) {
        run_poly(w, w.last_real, false);   // the last polygon was real (one triangle): its launch last again
    }
    w.pend_quad.valid = w.pend_last.valid = false;
}

// a row cost charged as dispatch charges it; a time event inside sees the State as the reference leaves it
inline void charge_walk(Walk& w, std::uint32_t cost) {
    if (w.pend_quad.valid || w.pend_last.valid) {
        b3host::NativeBackend* nb = shadow::nb();
        if (!detail::g_counting && nb->cost() + cost >= nb->time_event_) {
            ++g_ws.flush_event;
            flush(w);
        }
    }
    charge(cost);
}

// the polygon skip's test: no triangle of the polygon can be hit (see the file comment); false when it cannot decide
bool poly_misses(const Walk& w, const std::uint8_t* p, const std::uint8_t* vb, gaddr verts, const double sh[3]) {
    constexpr double kScale = 500.0 / 32768.0;
    const unsigned nv = p[3] < 0xFFu ? 4u : 3u;
    double v[4][3];
    double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
    for (unsigned j = 0; j < nv; ++j) {
        const std::uint8_t* q = vb ? vb + 6u * p[j] : static_cast<const std::uint8_t*>(b3host::host_pointer(verts + 6u * p[j], 6));
        if (!q) return false;
        std::uint16_t xyz[3];
        std::memcpy(xyz, q, 6);
        for (int k = 0; k < 3; ++k) {
            const double c = sh[k] + double(xyz[k]) * kScale;
            v[j][k] = c;
            lo[k] = std::min(lo[k], c);
            hi[k] = std::max(hi[k], c);
        }
    }
    const double c[3] = {w.cx, w.cy, w.cz};
    double d2 = 0, mag = 0, ext = 0;
    for (int k = 0; k < 3; ++k) {
        const double e = c[k] < lo[k] ? lo[k] - c[k] : c[k] > hi[k] ? c[k] - hi[k] : 0.0;
        d2 += e * e;
        mag = std::max(mag, std::max(std::fabs(c[k]), std::max(std::fabs(lo[k]), std::fabs(hi[k]))));
        ext = std::max(ext, hi[k] - lo[k]);
    }
    const double m = mag * (1.0 / 16384.0) + (ext + w.r) * (1.0 / 1024.0) + (1.0 / 1024.0);
    const double rm = w.r + m;
    if (!(d2 > rm * rm)) return false;
    // every triangle well formed: |e1 x e2|^2 >= 2^-12 |e1|^2 |e2|^2 (sine of the angle at its first vertex >= 2^-6)
    static constexpr unsigned kTri[2][3] = {{0, 1, 2}, {2, 1, 3}};
    for (unsigned t = 0; t < (nv == 4u ? 2u : 1u); ++t) {
        const double* a = v[kTri[t][0]];
        const double* b = v[kTri[t][1]];
        const double* cc = v[kTri[t][2]];
        const double e1[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const double e2[3] = {cc[0] - a[0], cc[1] - a[1], cc[2] - a[2]};
        const double x = e1[1] * e2[2] - e1[2] * e2[1], y = e1[2] * e2[0] - e1[0] * e2[2], z = e1[0] * e2[1] - e1[1] * e2[0];
        const double l1 = e1[0] * e1[0] + e1[1] * e1[1] + e1[2] * e1[2];
        const double l2 = e2[0] * e2[0] + e2[1] * e2[1] + e2[2] * e2[2];
        if (!(l1 > 0.0) || !(l2 > 0.0) || !(x * x + y * y + z * z >= (1.0 / 4096.0) * l1 * l2)) return false;
        // the other two corners too (a sliver with a fine first corner)
        const double e3[3] = {cc[0] - b[0], cc[1] - b[1], cc[2] - b[2]};
        const double l3 = e3[0] * e3[0] + e3[1] * e3[1] + e3[2] * e3[2];
        const double cr2 = x * x + y * y + z * z;   // |e1 x e2| = |e1 x e3| = |e2 x e3| (twice the area)
        if (!(l3 > 0.0) || !(cr2 >= (1.0 / 4096.0) * l1 * l3) || !(cr2 >= (1.0 / 4096.0) * l2 * l3)) return false;
    }
    return true;
}

}  // namespace wsph

// ---------------------------------------------------------------------------------------------------------------------
namespace wsph {

Walk* walk_begin(void* buf, const GtMathPs2::CGtSphere& ls, gaddr ls_addr, gaddr cb, gaddr data) {
    Walk& w = *new (buf) Walk{};
    ++g_ws.queries;
    w.s = &b3asm::state();
    std::memcpy(&w.sphere, &ls.mData, 16);
    const float wr = from_q(w.sphere).w;
    const float r2 = wr * wr;   // manager.cpp: w * w (host float, the thread's mode)
    w.rsq = to_q(V4{r2, r2, r2, 0.0f});
    w.ls_addr = ls_addr;
    w.cb = cb;
    w.data = data;
    const V4 c = from_q(w.sphere);
    w.cx = c.x;
    w.cy = c.y;
    w.cz = c.z;
    w.r = std::fabs(double(c.w));
    constexpr double kBig = 1048576.0;
    w.sphere_ok = std::fabs(w.cx) < kBig && std::fabs(w.cy) < kBig && std::fabs(w.cz) < kBig && w.r < kBig;   // NaN fails
    w.skip = skip_now(w);
    w.pend_quad.valid = w.pend_last.valid = w.last_real.valid = false;
    w.cb_row = cb == kCacheCb ? b3host::direct_row<kCacheCb, &::b3gen_001ABFC0>() : nullptr;
    return &w;
}
void walk_end(Walk& w) { flush(w); }

// a generated leaf call: the State exact before it; after it unknown to the walk (exact, nothing pending)
void leaf_opaque_begin(Walk& w) {
    ++g_ws.leaves_opaque;
    flush(w);
}
void leaf_opaque_end(Walk& w) {
    w.last_real.valid = false;
    w.skip = skip_now(w);
    w.cb_row = w.cb == kCacheCb ? b3host::direct_row<kCacheCb, &::b3gen_001ABFC0>() : nullptr;
}

// 0x273070 func_00273070(sphere, soup16, cb, data) for one leaf: manager.cpp's intersect_sphere_soup16 inline when that
// hook is what dispatch would run (its row's cost charged after, as dispatch), else the generated call
void leaf16(Walk& w, const GtMathPs2::CGtSphere& ls, gaddr soup_a, gaddr cb, gaddr data) {
    ++g_ws.leaves;
    static HotDirect hd;
    const b3host::NativeOverride* row = hd.get(kSoup16, sphere_soup16_native());
    if (!row || vu0_current_code() != kVu0Image) {   // fn-time / a mod / HOT unset, or the upload path
        ++g_ws.leaves16_gen;
        leaf_opaque_begin(w);
        b3host::guest_fn_direct<decltype(b3n_wsph_kd::func_00273070), 0x00273070u, &::b3gen_00273070>::call(
            ls, *b3host::gp<b3n_wsph_kd::UnkStruct_003BE9B0_s>::from_raw(soup_a),
            b3n_wsph_kd::UnkFunc_003BE9B0_cb::from_raw(cb), static_cast<void*>(b3host::gp<void>::from_raw(data)));
        leaf_opaque_end(w);
        return;
    }
    const auto* soup = static_cast<const std::uint8_t*>(b3host::host_pointer(soup_a, 16));
    if (!soup) [[unlikely]] b3host::fatal("native_hot: Soup16 outside guest RAM");
    const gaddr polys = rd_u32(soup), verts = rd_u32(soup + 4);
    const float ox = float(static_cast<std::int8_t>(soup[0xA]));
    const float oy = float(static_cast<std::int8_t>(soup[0xB]));
    const float oz = float(static_cast<std::int8_t>(soup[0xC]));
    const std::uint32_t psize = soup[0xD];
    const std::uint32_t len = psize * soup[0xE];
    const u_long128 shift = to_q(V4{ox * 500.0f, oy * 500.0f, oz * 500.0f, 500.0f / 32768.0f});
    if (len == 0) {
        charge_walk(w, row->cost);
        return;
    }
    const auto* pb = static_cast<const std::uint8_t*>(b3host::host_pointer(polys, len));
    if (!pb) [[unlikely]] b3host::fatal("native_hot: Soup16 polygons outside guest RAM");
    const auto* vb = static_cast<const std::uint8_t*>(b3host::host_pointer(verts, 6u * 256u));   // null: vertex by vertex
    const double sh[3] = {double(static_cast<std::int8_t>(soup[0xA])) * 500.0, double(static_cast<std::int8_t>(soup[0xB])) * 500.0,
                          double(static_cast<std::int8_t>(soup[0xC])) * 500.0};
    // the result local (zero-initialised as manager.cpp's): normal +0x10, vertices +0x20 / +0x30 / +0x40, polygon
    // +0x60, triangle +0x64, vertex array +0x68
    alignas(16) std::uint8_t res[0x70] = {};
    b3asm::State& s = *w.s;
    std::uint32_t tri = 0, off = 0;
    Poly cur;
    cur.shift = shift;
    cur.vb = vb;
    cur.verts = verts;
    cur.valid = true;
    while (off < len) {
        const std::uint8_t* p = pb + off;
        if (tri == 0) {
            std::memcpy(cur.idx, p, 4);
            cur.ntri = p[3] < 0xFFu ? 2 : 1;
            ++g_ws.polys;
            if (w.skip && poly_misses(w, p, vb, verts, sh)) {   // the polygon skip: its launches left out, kept as pending
                ++g_ws.skipped;
                w.pend_last = cur;
                if (cur.ntri == 2) w.pend_quad = cur;
                off += psize;
                continue;
            }
        }
        s.vf[2] = w.sphere;
        s.vf[3] = w.rsq;
        s.vf[1] = shift;
        if (tri == 0) {
            s.vf[4] = raw_vertex(vb, verts, p[0]);
            s.vf[5] = raw_vertex(vb, verts, p[1]);
            s.vf[6] = raw_vertex(vb, verts, p[2]);
            launch(s, kEntryFirst);
        } else {
            std::memcpy(&s.vf[4], res + 0x40, 16);
            std::memcpy(&s.vf[5], res + 0x30, 16);
            s.vf[6] = raw_vertex(vb, verts, p[3]);
            launch(s, kEntrySecond);
            w.pend_quad.valid = false;   // vf24 is this launch's
        }
        w.pend_last.valid = false;
        w.last_real = cur;
        w.last_real.ntri = static_cast<std::uint8_t>(tri + 1);
        const std::uint32_t hit = b3asm::cfc2_vi(s, 1);
        std::memcpy(res + 0x10, &s.vf[8], 16);
        std::memcpy(res + 0x20, &s.vf[4], 16);
        std::memcpy(res + 0x30, &s.vf[5], 16);
        std::memcpy(res + 0x40, &s.vf[6], 16);
        if (hit & 0xFFFFu) {
            wr_u32(res + 0x60, polys + off);
            wr_u32(res + 0x64, tri);
            wr_u32(res + 0x68, verts);
            bool go;
            if (w.cb_row) {   // func_001ABFC0 inline (reads only the result and its data; no VU0 state)
                ++g_ws.cb_inline;
                go = b3n_wsph_cb::func_001ABFC0(reinterpret_cast<const b3n_wsph_cb::UnkStruct_001ABFC0*>(res),
                                                b3host::gp<b3n_wsph_cb::UnkStruct_001ABFC0_a1>::from_raw(data));
                charge_walk(w, w.cb_row->cost);
            } else {          // the callback through call_guest, as the hot native calls it
                ++g_ws.cb_guest;
                if (tri == 0 && w.pend_quad.valid) {   // vf24 as the reference leaves it
                    run_poly(w, w.pend_quad, true);
                    w.pend_quad.valid = false;
                    Poly t = cur;
                    t.ntri = 1;
                    run_poly(w, t, false);
                }
                CallArgs a;
                const gaddr img[4] = {w.ls_addr, soup_a, cb, data};
                for (unsigned k = 0; k < 4; ++k) {
                    a.gpr[k].w[0] = img[k];
                    a.gpr[k].w[1] = (img[k] & 0x80000000u) ? 0xFFFFFFFFu : 0u;
                }
                a.n_gpr = 4;
                a.sp = b3host::backend().stack_pointer();
                const b3host::detail::IncomingScope incoming(*b3host::host_thread(), a);
                {
                    b3host::GuestStackFrame f(sizeof res);
                    std::memcpy(gp<std::uint8_t[sizeof res]>(f.addr()), res, sizeof res);
                    go = b3host::call_guest<bool>(cb, f.addr(), data);
                }
                w.last_real.valid = false;   // the callback may have launched anything: the State is its
                w.skip = skip_now(w);
                w.cb_row = nullptr;
            }
            if (!go) {
                charge_walk(w, row->cost);
                return;
            }
        }
        if (p[3] < 0xFFu && tri == 0) {
            tri = 1;
        } else {
            off += psize;
            tri = 0;
        }
    }
    charge_walk(w, row->cost);
}

}  // namespace wsph

// ---------------------------------------------------------------------------------------------------------------------
// a body's world-triangle cache reused while the body moves less than a margin. NON-EXACT; B3NATIVE_WCACHE unset / 0:
// off.
//   =1: a query whose stored record holds -- the same track (field_217's CB3StreamedTrack), unit index (field_216)
//       B3NATIVE_WCACHE_REUSE (default 15) reuses, and the new sphere inside the stored query's (|c - c0| + r <= R0 -
//       R0 / 4096 - 1/1024) -- copies the stored entries / ids back into field_200's buffers (the count, D_004E2704 0)
//       Otherwise the
//       query runs with radius r + m, m = B3NATIVE_WCACHE_M (default 0.15) x r + 0.05, and is stored (per body, 64
//       records, LRU); an inflated query that fills the cache (96 or D_004E2704) is rerun at the exact radius and not
//       stored. TestPosition always runs first (it sets field_216 / 217): a body that changed unit misses.
//   a would-reuse compares the exact list with the stored one
namespace wsph {

int wcache_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_WCACHE");
        const int v = e && *e ? std::atoi(e) : 0;
        return v == 1 || v == 2 ? v : 0;
    }();
    return m;
}

namespace {
constexpr unsigned kCacheMax = 96u, kEntry = 0x40u, kRecs = 64u;
constexpr gaddr kCacheFull = 0x004E2704u;   // D_004E2704

struct WRec {
    gaddr body = 0, u = 0, tree = 0, trk = 0;
    int unit = -1;
    float cx = 0, cy = 0, cz = 0, R = 0;
    unsigned n = 0, uses = 0;
    std::uint32_t cost = 0;
    std::uint64_t last = 0;
    alignas(16) std::uint8_t e[kCacheMax * kEntry];
    std::uint16_t id[kCacheMax];
};
struct WStats {
    std::uint64_t queries = 0, reused = 0, stored = 0, overflow = 0, no_unit = 0, not_stored = 0, missing = 0, missing_tri = 0, checks = 0,
                  aside = 0, aside_event = 0;
    gaddr bufs[8] = {};
    unsigned nbufs = 0;
    bool bufs_more = false;
};
WStats g_wc;
WRec* g_recs = nullptr;   // kRecs, allocated at the first query
bool g_recs_failed = false;
std::uint64_t g_clock = 0;
float g_m = 0.15f;
unsigned g_reuse = 15;

[[gnu::always_inline]] inline float lane(const GtMathPs2::CGtSphere& s, unsigned l) {
    std::uint32_t w[4];
    std::memcpy(w, &s.mData, 16);
    float f;
    std::memcpy(&f, &w[l], 4);
    return f;
}
[[gnu::always_inline]] inline void set_radius(GtMathPs2::CGtSphere& s, float r) {
    std::memcpy(reinterpret_cast<unsigned char*>(&s.mData) + 12, &r, 4);
}
WRec* find(gaddr body) {
    for (unsigned i = 0; i < kRecs; ++i)
        if (g_recs[i].body == body) return &g_recs[i];
    return nullptr;
}
WRec* victim() {   // an empty record, else the least recently used
    WRec* v = &g_recs[0];
    for (unsigned i = 0; i < kRecs; ++i) {
        if (g_recs[i].body == 0) return &g_recs[i];
        if (g_recs[i].last < v->last) v = &g_recs[i];
    }
    return v;
}
// +0x3C: n. (v0 - c) for centre c, as the kernel computes it (host float, -ffp-contract=off)
inline void fix_w(std::uint8_t* e, float cx, float cy, float cz) {
    float v[3], n[3];
    std::memcpy(v, e, 12);
    std::memcpy(n, e + 0x30, 12);
    const float dx = v[0] - cx, dy = v[1] - cy, dz = v[2] - cz;
    const float px = dx * n[0], py = dy * n[1], pz = dz * n[2];
    const float sxy = px + py;
    const float w = sxy + pz;
    std::memcpy(e + 0x3C, &w, 4);
}
void note_buf(gaddr b) {
    for (unsigned i = 0; i < g_wc.nbufs; ++i)
        if (g_wc.bufs[i] == b) return;
    if (g_wc.nbufs < 8) g_wc.bufs[g_wc.nbufs++] = b;
    else g_wc.bufs_more = true;
}
// the cache's current list (count clamped to 96) as host pointers
struct List {
    unsigned n;
    std::uint8_t* e;
    std::uint16_t* id;
};
List list_of(gaddr cache) {
    const std::int32_t n = b3host::load<std::int32_t>(cache);
    const gaddr ea = b3host::load<std::uint32_t>(cache + 4u), ia = b3host::load<std::uint32_t>(cache + 8u);
    List l;
    l.n = n < 0 ? 0u : n > int(kCacheMax) ? kCacheMax : unsigned(n);
    l.e = static_cast<std::uint8_t*>(b3host::host_pointer(ea, kCacheMax * kEntry));
    l.id = static_cast<std::uint16_t*>(b3host::host_pointer(ia, kCacheMax * 2u));
    if (!l.e || !l.id) [[unlikely]] b3host::fatal("native_hot: WCACHE: the triangle cache outside guest RAM");
    return l;
}
void store(gaddr body, gaddr trk, int unit, gaddr u, gaddr tree, float cx, float cy, float cz, float R, const List& l, std::uint32_t cost) {
    WRec* rec = find(body);
    if (!rec) rec = victim();
    rec->body = body;
    rec->trk = trk;
    rec->unit = unit;
    rec->u = u;
    rec->tree = tree;
    rec->cx = cx;
    rec->cy = cy;
    rec->cz = cz;
    rec->R = R;
    rec->n = l.n;
    rec->uses = 0;
    rec->cost = cost;
    rec->last = ++g_clock;
    std::memcpy(rec->e, l.e, std::size_t(l.n) * kEntry);
    std::memcpy(rec->id, l.id, std::size_t(l.n) * 2u);
    ++g_wc.stored;
}
}  // namespace

void wcache_query(gaddr body, gaddr cache, gaddr trk, int unit, GtMathPs2::CGtSphere& s, void (*run)(void*), void* ctx) {
    static const bool init = [] {
        if (const char* e = std::getenv("B3NATIVE_WCACHE_M"); e && *e) g_m = float(std::atof(e));
        if (const char* e = std::getenv("B3NATIVE_WCACHE_REUSE"); e && *e) g_reuse = unsigned(std::atoi(e));
        if (!(g_m >= 0.0f) || g_m > 4.0f) g_m = 0.15f;
        return true;
    }();
    (void)init;
    ++g_wc.queries;
    if (!g_recs && !g_recs_failed) {
        g_recs = new (std::nothrow) WRec[kRecs];
        if (!g_recs) {
            g_recs_failed = true;
            std::printf("[b3native] WCACHE: no memory for the %u records (%u KB): off\n", kRecs, unsigned(sizeof(WRec) * kRecs / 1024u));
        }
    }
    gaddr tree = 0;
    const gaddr u = g_recs ? b3n_wsph_unit::unit_of(b3host::gp<b3n_wsph_unit::UnkStruct_00301B00_t>::from_raw(trk),
                                                    b3host::icast<unsigned int>(unit), &tree)
                           : 0u;
    if (!u || !tree || worldsphere_mode() == 2 || detail::g_counting) {
        if (g_recs && !u) ++g_wc.no_unit;
        run(ctx);
        return;
    }
    note_buf(b3host::load<std::uint32_t>(cache + 4u));
    const float r = lane(s, 3), cx = lane(s, 0), cy = lane(s, 1), cz = lane(s, 2);
    WRec* rec = find(body);
    bool hit = false;
    if (rec && rec->trk == trk && rec->unit == unit && rec->u == u && rec->tree == tree && rec->uses < g_reuse && std::isfinite(r) &&
        r >= 0.0f) {
        const double dx = double(cx) - rec->cx, dy = double(cy) - rec->cy, dz = double(cz) - rec->cz;
        const double R0 = rec->R;
        hit = std::sqrt(dx * dx + dy * dy + dz * dz) + double(r) <= R0 - R0 * (1.0 / 4096.0) - (1.0 / 1024.0);
    }
    b3host::NativeBackend* nb = shadow::nb();
    const float m = g_m * r + 0.05f, Rq = r + m;
    if (wcache_mode() == 1) {
        if (hit) {   // the stored superset back into the body's cache
            const List l = list_of(cache);
            std::memcpy(l.e, rec->e, std::size_t(rec->n) * kEntry);
            std::memcpy(l.id, rec->id, std::size_t(rec->n) * 2u);
            for (unsigned i = 0; i < rec->n; ++i) fix_w(l.e + std::size_t(i) * kEntry, cx, cy, cz);
            b3host::store<std::int32_t>(cache, std::int32_t(rec->n));
            b3host::store<std::uint8_t>(kCacheFull, 0u);
            ++rec->uses;
            rec->last = ++g_clock;
            ++g_wc.reused;
            charge(rec->cost);
            return;
        }
        const std::uint64_t c0 = nb->cost(), te0 = nb->time_event_;
        set_radius(s, Rq);
        run(ctx);
        set_radius(s, r);
        const List l = list_of(cache);
        if (l.n >= kCacheMax || b3host::load<std::uint8_t>(kCacheFull) != 0) {   // full: the exact query again, not stored
            ++g_wc.overflow;
            b3host::store<std::int32_t>(cache, 0);
            b3host::store<std::uint8_t>(kCacheFull, 0u);
            run(ctx);
            return;
        }
        if (nb->time_event_ != te0 || nb->cost() < c0) { ++g_wc.not_stored; return; }
        store(body, trk, unit, u, tree, cx, cy, cz, Rq, l, std::uint32_t(nb->cost() - c0));
        return;
    }
    // =2 (dry): the game's own query first
    run(ctx);
    if (hit) {   // every exact entry in the stored superset?
        const List l = list_of(cache);
        ++g_wc.checks;
        alignas(16) static std::uint8_t fixed[kCacheMax * kEntry];   // the stored entries as a reuse would write them
        std::memcpy(fixed, rec->e, std::size_t(rec->n) * kEntry);
        for (unsigned j = 0; j < rec->n; ++j) fix_w(fixed + std::size_t(j) * kEntry, cx, cy, cz);
        for (unsigned i = 0; i < l.n; ++i) {
            bool found = false, tri = false;
            for (unsigned j = 0; j < rec->n && !found; ++j) {
                if (l.id[i] != rec->id[j] || std::memcmp(l.e + std::size_t(i) * kEntry, fixed + std::size_t(j) * kEntry, 0x3C) != 0) continue;
                tri = true;
                found = std::memcmp(l.e + std::size_t(i) * kEntry + 0x3C, fixed + std::size_t(j) * kEntry + 0x3C, 4) == 0;
            }
            if (!found) ++g_wc.missing;
            if (!tri) ++g_wc.missing_tri;
        }
        ++rec->uses;
        rec->last = ++g_clock;
        ++g_wc.reused;
        return;
    }
    // a miss: the inflated query aside, everything it changes put back
    if (nb->time_event_ < nb->cost() || nb->time_event_ - nb->cost() < 200000u) { ++g_wc.not_stored; return; }
    static b3asm::State st0;
    static vu0aot::Core core0;
    static std::uint8_t vu0[4096];
    alignas(16) static std::uint8_t e0[kCacheMax * kEntry];
    static std::uint16_t id0[kCacheMax];
    b3asm::State& st = b3asm::state();
    vu0aot::Core& core = platform::vu0_core();
    std::uint8_t* data = platform::vu0_data_bytes();
    const List l0 = list_of(cache);
    const std::int32_t n0 = b3host::load<std::int32_t>(cache);
    const std::uint8_t full0 = b3host::load<std::uint8_t>(kCacheFull);
    st0 = st;
    core0 = core;
    std::memcpy(vu0, data, 4096);
    std::memcpy(e0, l0.e, sizeof e0);
    std::memcpy(id0, l0.id, sizeof id0);
    const std::uint64_t c0 = nb->cost(), te0 = nb->time_event_;
    ++g_wc.aside;
    b3host::store<std::int32_t>(cache, 0);
    b3host::store<std::uint8_t>(kCacheFull, 0u);
    set_radius(s, Rq);
    run(ctx);
    set_radius(s, r);
    const List l = list_of(cache);
    const bool full = l.n >= kCacheMax || b3host::load<std::uint8_t>(kCacheFull) != 0;
    const bool event = nb->time_event_ != te0 || nb->cost() < c0;
    if (full) ++g_wc.overflow;
    else if (event) ++g_wc.not_stored;
    else store(body, trk, unit, u, tree, cx, cy, cz, Rq, l, std::uint32_t(nb->cost() - c0));
    std::memcpy(l.e, e0, sizeof e0);
    std::memcpy(l.id, id0, sizeof id0);
    b3host::store<std::int32_t>(cache, n0);
    b3host::store<std::uint8_t>(kCacheFull, full0);
    st = st0;
    core = core0;
    std::memcpy(data, vu0, 4096);
    if (event) ++g_wc.aside_event;   // a time event ran inside: the virtual time stays ahead (counted)
    else nb->cost_ = c0;
}

void wcache_counters(std::uint64_t vblank) {
    static std::uint64_t lq = 0;
    const WStats& w = g_wc;
    std::printf("[b3native] WCACHE at VBlank %llu (B3NATIVE_WCACHE %d, M %.2f, reuse %u): queries %llu (+%llu), reused %llu (%.1f%%), "
                "stored %llu, overflows %llu, no unit %llu, not stored (event) %llu, missing %llu (triangles %llu; in %llu would-reuse checks), "
                "dry aside runs %llu (event %llu), entry buffers %u%s distinct\n",
                (unsigned long long)vblank, wcache_mode(), double(g_m), g_reuse, (unsigned long long)w.queries,
                (unsigned long long)(w.queries - lq), (unsigned long long)w.reused,
                w.queries ? 100.0 * double(w.reused) / double(w.queries) : 0.0, (unsigned long long)w.stored,
                (unsigned long long)w.overflow, (unsigned long long)w.no_unit, (unsigned long long)w.not_stored,
                (unsigned long long)w.missing, (unsigned long long)w.missing_tri, (unsigned long long)w.checks, (unsigned long long)w.aside,
                (unsigned long long)w.aside_event, w.nbufs, w.bufs_more ? "+" : "");
    lq = w.queries;
}

void wcache_announce() {
    static const bool once = [] {
        std::printf("[b3native] WCACHE (B3NATIVE_WCACHE %d; non-exact): CacheWorldTriangles 0x1ABE70's query reused per body while "
                    "the sphere stays inside the stored inflated one (M B3NATIVE_WCACHE_M, B3NATIVE_WCACHE_REUSE)%s%s\n",
                    wcache_mode(), wcache_mode() == 2 ? "; dry: the game's query kept, the stored superset checked" : "",
                    worldsphere_mode() == 2 ? "; IGNORED with B3NATIVE_WORLDSPHERE 2 (the check)" : "");
        return true;
    }();
    (void)once;
}

// ---------------------------------------------------------------------------------------------------------------------
// CRASH60 PARWORLD. Every awake body's world-triangle sphere query (24.7 queries / 6.39 ms a step, IntersectSphere16
// 4.98 ms of it self -- the largest game-thread row left) computed AHEAD, in parallel, on helper threads
//   Kick (a pass-through hook on CB3PhysicsManager::Update 0x1B8F00): for each body that queried in the
//   last two steps (the order of its last query: the world loop's order)
//   -- field_1C0's w, the matrix's position (*(+0x204) + 0x30), by the copy's own statements -- its track (+0x217) and
//   unit (+0x216) as last seen, the unit's KD tree (func_00301B00's test: resident, status 2; u16 soups only)
//   a job. B3NATIVE_PARWORLD_THREADS helpers (default 2, cores B3NATIVE_PARWORLD_CORE "23", priority
//   B3NATIVE_PARWORLD_PRIO_AT, default the game thread's - 1
//   the query on host data only: func_003BE9B0's traversal (kd_collect, the verbatim statements on host locals)
//   leaf's polygons (the WORLDSPHERE polygon skip, a test that never drops a hit) with the native eboot's own sphere
//   kernels (entries 5 / 0, platform::vu0_sphere_kernel: pure, the State only) on a helper State, and the callback
//   func_001ABFC0's effect simulated
//   at a refusal). Nothing guest is written by a helper; guest RAM is only read (the track's KD trees and soups).
//   Use (CacheWorldTriangles' copy, after TestPosition): the body's job, when the helper is done (a running one waited
namespace pw {
constexpr unsigned kJobs = 48u;
constexpr gaddr kManagerUpdate = 0x001B8F00u;
constexpr gaddr kTracks = 0x00522660u + 0x12A348u;   // D_00522660.field_12A348[2] (CB3StreamedTrack, 0x1CC each)
enum : int { kFree = 0, kQueued, kRunning, kDone, kTaken };

struct alignas(16) Job {
    std::atomic<int> st{kFree};
    gaddr body = 0, trk = 0, u = 0, tree = 0;
    int unit = -1;
    GtMathPs2::CGtSphere s;
    bool ok = false, full = false;   // the helper's (valid at kDone)
    unsigned n = 0, leaves = 0, cbs = 0;
    alignas(16) std::uint8_t e[kCacheMax * kEntry];
    std::uint16_t id[kCacheMax];
};
struct Rec {
    gaddr body = 0;
    std::uint64_t step = 0;
    unsigned order = 0;
};
struct Stats {
    std::uint64_t steps = 0, kicks = 0, jobs = 0, used = 0, not_started = 0, late = 0, changed = 0, nojob = 0, opaque = 0, wait_ns = 0,
                  compared = 0, differ = 0, cost_differ = 0, calls = 0;
    // the "changed" miss's first failed test (track / unit / u -> unit; tree; sphere xyz -> pos; sphere w -> rad; VU0
    // image / counting -> vu), and how many of the changed were CB3BodyPartPhysics with +0x2BA == 1
    std::uint64_t changed_pos = 0, changed_rad = 0, changed_unit = 0, changed_tree = 0, changed_vu = 0, changed_part2ba1 = 0;
    std::uint64_t predicted = 0;   // B3NATIVE_PARWORLD_PREDICT: jobs whose sphere took the predicted position
    std::uint64_t predicted_rad = 0;   // B3NATIVE_PARWORLD_PREDICT_RAD: prop jobs whose sphere took the cache radius
    std::uint64_t nojob_ns = 0, here_ns = 0;   // B3NATIVE_PARWORLD_COST: the run-here queries' wall time
};

int g_mode = 0;
Job* g_jobs = nullptr;
bool g_failed = false;
int g_njobs = 0;              // the game thread's count of this step's jobs
Rec g_rec[kJobs];
std::uint64_t g_step = 0;
unsigned g_order = 0;
Stats g_st;
std::uint64_t g_wait_limit_ns = 1500000;
unsigned g_min = 2;
// CRASH60-C PARWORLD_PREDICT (B3NATIVE_PARWORLD_PREDICT 1; default 0): a CB3BodyPartPhysics (vptr
// __vt__18CB3BodyPartPhysics
// 0x4DE550, its vfunc_18 = func_00333740) with +0x2BA == 1 and +0x20E == 0 has its matrix position moved by func_00333740's
// inl0 (pos += rotate(M, field_260)) right before its CacheWorldTriangles: the kick queues the sphere at that predicted
// position (the same b3asm ops as gen/native/units/func_00333740.cpp inl1 / inl2, on locals: no State touched).
constexpr gaddr kPartVtable = 0x004DE550u;   // __vt__18CB3BodyPartPhysics (PILEUP-OPT's constant)
constexpr gaddr kPartCollide = 0x00333740u;  // its +0x18 (CB3BodyPartPhysics::CollideWithWorld)
int cost_switch() {   // B3NATIVE_PARWORLD_COST
    static const int v = [] { const char* e = std::getenv("B3NATIVE_PARWORLD_COST"); return e && *e == '1' ? 1 : 0; }();
    return v;
}
// a query run here (timed into `acc` with B3NATIVE_PARWORLD_COST 1)
inline void run_here(void (*run)(void*), void* ctx, std::uint64_t& acc) {
    if (!cost_switch()) { run(ctx); return; }
    const auto t0 = std::chrono::steady_clock::now();
    run(ctx);
    acc += std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count());
}
int predict_switch() {
    static const int v = [] { const char* e = std::getenv("B3NATIVE_PARWORLD_PREDICT"); return e && *e == '1' ? 1 : 0; }();
    return v;
}
bool g_predict = false;
// C5-RACE P1 PARWORLD_PREDICT_RAD (B3NATIVE_PARWORLD_PREDICT_RAD 1; default 0): CB3PropPhysics::CollideWithWorld
constexpr gaddr kPropVtable = 0x004DDF30u;   // __vt__14CB3PropPhysics (func_004D45E0)
constexpr gaddr kPropCollide = 0x001BDF60u;  // its +0x18 (CB3PropPhysics::CollideWithWorld)
constexpr gaddr kPropRadInc = 0x004E16C0u;   // krPropCacheSphereRadiusIncrement
int predict_rad_switch() {
    static const int v = [] { const char* e = std::getenv("B3NATIVE_PARWORLD_PREDICT_RAD"); return e && *e == '1' ? 1 : 0; }();
    return v;
}
bool g_predict_rad = false;
std::uint32_t g_c_unit = 0, g_c_kd = 0, g_c_leaf = 0, g_c_cb = 0;   // the rows' static costs
// the helpers'
platform::Vu0KernelFn g_k5 = nullptr, g_k0 = nullptr;
vu0aot::Core* g_core = nullptr;
std::uint32_t* g_data = nullptr;
std::mutex g_mu;
std::condition_variable g_cv;
std::atomic<unsigned> g_seq{0};
std::atomic<int> g_idle{0};
std::atomic<int> g_next{0}, g_n{0};
std::atomic<std::uint32_t> g_fpc{0};
std::atomic<std::uint64_t> g_helper_ns{0}, g_helper_runs{0};
int g_threads = 0;
#if defined(__vita__)
int g_base_prio = 0;
#endif
bool g_skip = true;

std::uint32_t fp_read() {
#if defined(__arm__) && defined(__ARM_FP) && (defined(__GNUC__) || defined(__clang__))
    std::uint32_t v;
    __asm__ __volatile__("vmrs %0, fpscr" : "=r"(v) : : "memory");
    return v & ~std::uint32_t{0x9F};   // the control bits, not the sticky flags
#else
    return 0;
#endif
}
void fp_write(std::uint32_t v) {
#if defined(__arm__) && defined(__ARM_FP) && (defined(__GNUC__) || defined(__clang__))
    __asm__ __volatile__("vmsr fpscr, %0" : : "r"(v) : "memory");
#else
    (void)v;
#endif
}

// one u16 leaf of a job on the helper: leaf16's polygon loop with the callback's effect simulated (false: unreadable)
bool helper_leaf(Job& j, b3asm::State& st, const Walk& w, gaddr soup_a, bool& stop) {
    stop = false;
    ++j.leaves;
    const auto* soup = static_cast<const std::uint8_t*>(b3host::host_pointer(soup_a, 16));
    if (!soup) return false;
    const gaddr polys = rd_u32(soup), verts = rd_u32(soup + 4);
    const float ox = float(static_cast<std::int8_t>(soup[0xA]));
    const float oy = float(static_cast<std::int8_t>(soup[0xB]));
    const float oz = float(static_cast<std::int8_t>(soup[0xC]));
    const std::uint32_t psize = soup[0xD];
    const std::uint32_t len = psize * soup[0xE];
    if (len == 0) return true;
    const u_long128 shift = to_q(V4{ox * 500.0f, oy * 500.0f, oz * 500.0f, 500.0f / 32768.0f});
    const auto* pb = static_cast<const std::uint8_t*>(b3host::host_pointer(polys, len));
    if (!pb) return false;
    const auto* vb = static_cast<const std::uint8_t*>(b3host::host_pointer(verts, 6u * 256u));
    const double sh[3] = {double(static_cast<std::int8_t>(soup[0xA])) * 500.0, double(static_cast<std::int8_t>(soup[0xB])) * 500.0,
                          double(static_cast<std::int8_t>(soup[0xC])) * 500.0};
    alignas(16) std::uint8_t res[0x70] = {};
    std::uint32_t tri = 0, off = 0;
    while (off < len) {
        const std::uint8_t* p = pb + off;
        if (tri == 0 && w.skip && poly_misses(w, p, vb, verts, sh)) {
            off += psize;
            continue;
        }
        st.vf[2] = w.sphere;
        st.vf[3] = w.rsq;
        st.vf[1] = shift;
        if (tri == 0) {
            for (unsigned k = 0; k < 3; ++k) {
                const std::uint8_t* q = vb ? vb + 6u * p[k] : static_cast<const std::uint8_t*>(b3host::host_pointer(verts + 6u * p[k], 6));
                if (!q) return false;
                std::uint16_t xyz[3];
                std::memcpy(xyz, q, 6);
                st.vf[4 + k].w[0] = xyz[0];
                st.vf[4 + k].w[1] = xyz[1];
                st.vf[4 + k].w[2] = xyz[2];
                st.vf[4 + k].w[3] = 0;
            }
            g_k5(st, *g_core, g_data);
        } else {
            std::memcpy(&st.vf[4], res + 0x40, 16);
            std::memcpy(&st.vf[5], res + 0x30, 16);
            const std::uint8_t* q = vb ? vb + 6u * p[3] : static_cast<const std::uint8_t*>(b3host::host_pointer(verts + 6u * p[3], 6));
            if (!q) return false;
            std::uint16_t xyz[3];
            std::memcpy(xyz, q, 6);
            st.vf[6].w[0] = xyz[0];
            st.vf[6].w[1] = xyz[1];
            st.vf[6].w[2] = xyz[2];
            st.vf[6].w[3] = 0;
            g_k0(st, *g_core, g_data);
        }
        const std::uint32_t hit = b3asm::cfc2_vi(st, 1);
        std::memcpy(res + 0x10, &st.vf[8], 16);
        std::memcpy(res + 0x20, &st.vf[4], 16);
        std::memcpy(res + 0x30, &st.vf[5], 16);
        std::memcpy(res + 0x40, &st.vf[6], 16);
        if (hit & 0xFFFFu) {
            // func_001ABFC0 on this result: the polygon's material byte (+4), the cache's 96, D_004E2704
            ++j.cbs;
            const std::uint8_t mat = p[4];
            bool go;
            if (mat == 32 || mat == 36 || mat == 35 || mat == 34) {
                go = true;
            } else if (j.full || j.n >= kCacheMax) {
                j.full = true;
                go = false;
            } else {
                std::uint8_t* e = j.e + std::size_t(j.n) * kEntry;
                std::memcpy(e + 0x00, res + 0x20, 16);
                std::memcpy(e + 0x10, res + 0x30, 16);
                std::memcpy(e + 0x20, res + 0x40, 16);
                std::memcpy(e + 0x30, res + 0x10, 16);
                std::uint16_t id;
                std::memcpy(&id, p + 4, 2);
                j.id[j.n] = id;
                ++j.n;
                go = true;
            }
            if (!go) {
                stop = true;   // the leaf ends (the walk goes on: later leaves' first hits refused again)
                return true;
            }
        }
        if (p[3] < 0xFFu && tri == 0) {
            tri = 1;
        } else {
            off += psize;
            tri = 0;
        }
    }
    return true;
}

// a job's query on the helper (host data only)
void run_job(Job& j, b3asm::State& st) {
    j.ok = false;
    j.full = false;
    j.n = j.leaves = j.cbs = 0;
    alignas(16) unsigned char wbuf[sizeof(Walk)];
    Walk& w = *new (wbuf) Walk{};
    std::memcpy(&w.sphere, &j.s.mData, 16);
    const float wr = from_q(w.sphere).w;
    const float r2 = wr * wr;
    w.rsq = to_q(V4{r2, r2, r2, 0.0f});
    const V4 c = from_q(w.sphere);
    w.cx = c.x;
    w.cy = c.y;
    w.cz = c.z;
    w.r = std::fabs(double(c.w));
    constexpr double kBig = 1048576.0;
    w.sphere_ok = std::fabs(w.cx) < kBig && std::fabs(w.cy) < kBig && std::fabs(w.cz) < kBig && w.r < kBig;
    w.skip = g_skip && w.sphere_ok;
    const auto* self = static_cast<const b3n_wsph_kd::UnkStruct_003BE9B0_t*>(b3host::host_pointer(j.tree, sizeof(b3n_wsph_kd::UnkStruct_003BE9B0_t)));
    if (!self) return;
    bool bad = false;
    const bool done = b3n_wsph_kd::kd_collect(self, j.s, [&](gaddr soup_a) -> bool {
        bool stop = false;
        if (!helper_leaf(j, st, w, soup_a, stop)) {
            bad = true;
            return false;
        }
        (void)stop;
        return true;
    });
    j.ok = done && !bad;
}

void helper_place(int index) {
#if defined(__vita__)
    unsigned mask = b3live::core_spec(std::getenv("B3NATIVE_PARWORLD_CORE"), "23").mask;
    if (mask && sceKernelChangeThreadCpuAffinityMask(SCE_KERNEL_THREAD_ID_SELF, int(mask)) < 0) mask = 0;
    int want = g_base_prio - 1;
    if (const char* e = std::getenv("B3NATIVE_PARWORLD_PRIO_AT"); e && *e) want = std::atoi(e);
    if (want >= 64 && want <= 191) sceKernelChangeThreadPriority(SCE_KERNEL_THREAD_ID_SELF, want);
    char ctext[16];
    std::printf("[b3native] PARWORLD helper %d: core %s, priority %d (the game thread's %d)\n", index, b3live::core_text(mask, ctext),
                sceKernelGetThreadCurrentPriority(), g_base_prio);
    std::fflush(stdout);
    b3live::thread_label("parworld");
#else
    (void)index;
#endif
}

void helper_run(int index) {
    helper_place(index);
    b3asm::State* st = new b3asm::State;
    unsigned seen = 0;
    for (;;) {
        {
            std::unique_lock<std::mutex> l(g_mu);
            g_idle.fetch_add(1);
            g_cv.wait(l, [&] { return g_seq.load() != seen; });
            g_idle.fetch_sub(1);
            seen = g_seq.load();
        }
        fp_write(g_fpc.load());
        for (;;) {
            const int k = g_next.fetch_add(1, std::memory_order_acq_rel);
            if (k >= g_n.load(std::memory_order_acquire)) break;
            Job& j = g_jobs[k];
            int q = kQueued;
            if (!j.st.compare_exchange_strong(q, kRunning, std::memory_order_acq_rel)) continue;
            const auto t0 = std::chrono::steady_clock::now();
            run_job(j, *st);
            g_helper_ns.fetch_add(std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count()),
                                  std::memory_order_relaxed);
            g_helper_runs.fetch_add(1, std::memory_order_relaxed);
            j.st.store(kDone, std::memory_order_release);
        }
    }
}

void start_threads() {
    int n = 2;
    if (const char* e = std::getenv("B3NATIVE_PARWORLD_THREADS"); e && *e) n = std::atoi(e);
    n = n < 1 ? 1 : n > 3 ? 3 : n;
#if defined(__vita__)
    g_base_prio = sceKernelGetThreadCurrentPriority();
#endif
    for (int i = 0; i < n; ++i) {
#if defined(__vita__)
        pthread_attr_t at;
        pthread_attr_init(&at);
        pthread_attr_setstacksize(&at, std::size_t{128} << 10);
        pthread_t th;
        static int idx[3] = {0, 1, 2};
        if (pthread_create(&th, &at, [](void* a) -> void* { helper_run(*static_cast<int*>(a)); return nullptr; }, &idx[i]) == 0) {
            pthread_detach(th);
            ++g_threads;
        }
        pthread_attr_destroy(&at);
#else
        std::thread(helper_run, i).detach();
        ++g_threads;
#endif
    }
    if (!g_threads) std::printf("[b3native] PARWORLD: no helper thread could be made (every query runs here)\n");
}

void wake() {
    g_seq.fetch_add(1);
    if (g_idle.load() > 0) {
        { std::lock_guard<std::mutex> l(g_mu); }
        g_cv.notify_all();
    }
}

std::uint32_t row_cost(gaddr a) {
    const b3host::NativeOverride* n = b3host::native_override(a);
    return n ? n->cost : 0u;
}

bool init() {
    if (g_jobs || g_failed) return g_jobs != nullptr;
    // the kernels as a launch would run them now: asked while image 004787D0 is the current one (else asked again
    // later)
    if (vu0_current_code() != kVu0Image) return false;
    g_k5 = platform::vu0_sphere_kernel(kEntryFirst);
    g_k0 = platform::vu0_sphere_kernel(kEntrySecond);
    if (!g_k5 || !g_k0) {
        static unsigned tries = 0;
        if (++tries == 600) {
            g_failed = true;
            std::printf("[b3native] PARWORLD: the sphere kernels of image 004787D0 are not the native eboot's own (B3_VU0_AOT, "
                        "B3NM_VU0B; asked at 600 steps): off\n");
        }
        g_k5 = g_k0 = nullptr;
        return false;
    }
    g_core = &platform::vu0_core();
    g_data = reinterpret_cast<std::uint32_t*>(platform::vu0_data_bytes());
    g_jobs = new (std::nothrow) Job[kJobs];
    if (!g_jobs) {
        g_failed = true;
        std::printf("[b3native] PARWORLD: no memory for %u jobs (%u KB): off\n", kJobs, unsigned(sizeof(Job) * kJobs / 1024u));
        return false;
    }
    if (const char* e = std::getenv("B3NATIVE_PARWORLD_WAIT_US"); e && *e) g_wait_limit_ns = std::uint64_t(std::atoll(e)) * 1000u;
    if (const char* e = std::getenv("B3NATIVE_PARWORLD_MIN"); e && *e) g_min = unsigned(std::atoi(e));
    if (const char* e = std::getenv("B3NATIVE_PARWORLD_SKIP"); e && *e == '0') g_skip = false;
    if (predict_switch()) {
        const auto* vt = static_cast<const std::uint8_t*>(b3host::host_pointer(kPartVtable, 0x1C));
        g_predict = vt && rd_u32(vt + 0x18) == kPartCollide;
        std::printf("[b3native] PARWORLD_PREDICT (B3NATIVE_PARWORLD_PREDICT 1; CRASH60-C): %s\n",
                    g_predict ? "on: +0x2BA == 1 parts queued at func_00333740 inl0's position"
                              : "OFF: the part vtable 0x4DE550's +0x18 is not 0x333740");
    }
    if (predict_rad_switch()) {
        const auto* vt = static_cast<const std::uint8_t*>(b3host::host_pointer(kPropVtable, 0x1C));
        g_predict_rad = vt && rd_u32(vt + 0x18) == kPropCollide && b3host::host_pointer(kPropRadInc, 4);
        std::printf("[b3native] PARWORLD_PREDICT_RAD (B3NATIVE_PARWORLD_PREDICT_RAD 1; C5-RACE P1): %s\n",
                    g_predict_rad ? "on: CB3PropPhysics jobs queued with w + krPropCacheSphereRadiusIncrement (0x4E16C0)"
                                  : "OFF: the prop vtable 0x4DDF30's +0x18 is not 0x1BDF60");
    }
    g_c_unit = row_cost(0x00301B00u);
    g_c_kd = row_cost(kKdSphere);
    g_c_leaf = row_cost(kSoup16);
    g_c_cb = row_cost(kCacheCb);
    std::printf("[b3native] PARWORLD: %u jobs (%u KB); row costs: unit %u, KD %u, leaf %u, callback %u; wait %llu us, min %u bodies, "
                "polygon skip %s\n", kJobs, unsigned(sizeof(Job) * kJobs / 1024u), g_c_unit, g_c_kd, g_c_leaf, g_c_cb,
                (unsigned long long)(g_wait_limit_ns / 1000u), g_min, g_skip ? "on" : "off");
    start_threads();
    return true;
}

// the bodies to query ahead: recorded in the last two steps, in their last order
void kick(gaddr mgr) {
    (void)mgr;
    ++g_st.steps;
    ++g_step;
    g_order = 0;
    if (!init()) return;
    // the last step's jobs retired (a running one finished first: its slot is about to be written)
    for (int k = 0; k < g_njobs; ++k) {
        Job& j = g_jobs[k];
        int q = kQueued;
        if (!j.st.compare_exchange_strong(q, kFree, std::memory_order_acq_rel) && q == kRunning)
            while (j.st.load(std::memory_order_acquire) == kRunning) {
            }
        j.st.store(kFree, std::memory_order_release);
    }
    g_njobs = 0;
    g_n.store(0, std::memory_order_release);
    if (!g_threads || vu0_current_code() != kVu0Image || detail::g_counting) return;
    int idx[kJobs];
    int ni = 0;
    for (unsigned i = 0; i < kJobs; ++i)
        if (g_rec[i].body && g_rec[i].step + 2u >= g_step) idx[ni++] = int(i);
    if (unsigned(ni) < g_min) return;
    for (int a = 1; a < ni; ++a)   // the last step's order first, then the step before's
        for (int b = a; b > 0; --b) {
            const Rec& x = g_rec[idx[b - 1]];
            const Rec& y = g_rec[idx[b]];
            if (!(y.step > x.step || (y.step == x.step && y.order < x.order))) break;
            std::swap(idx[b - 1], idx[b]);
        }
    int nj = 0;
    for (int i = 0; i < ni; ++i) {
        const gaddr body = g_rec[idx[i]].body;
        const auto* B = static_cast<const std::uint8_t*>(b3host::host_pointer(body, 0x2C0));
        if (!B) continue;
        const int unit = static_cast<std::int8_t>(B[0x216]);
        const int ti = static_cast<std::int8_t>(B[0x217]);
        if (unit < 0 || (ti != 0 && ti != 1)) continue;
        const gaddr trk = kTracks + 0x1CCu * gaddr(ti);
        gaddr tree = 0;
        const gaddr u = b3n_wsph_unit::unit_of(b3host::gp<b3n_wsph_unit::UnkStruct_00301B00_t>::from_raw(trk), b3host::icast<unsigned int>(unit), &tree);
        if (!u || !tree) continue;
        const auto* T = static_cast<const std::uint8_t*>(b3host::host_pointer(tree, 0x30));
        if (!T || rd_u32(T + 0x2C) == 0) continue;   // float soups: the generated leaf (guest code)
        std::uint32_t mat;
        std::memcpy(&mat, B + 0x204, 4);
        const auto* M = static_cast<const std::uint8_t*>(b3host::host_pointer(mat, 0x40));
        if (!M) continue;
        Job& j = g_jobs[nj];
        // the sphere as CacheWorldTriangles' copy makes it: (0, 0, 0, w) x field_1C0.w, then the matrix's position
        GtMathPs2::CGtSphere src;
        std::memcpy(&src.mData, B + 0x1C0, 16);
        if (g_predict_rad && rd_u32(B) == kPropVtable) {
            // CollideWithWorld__14CB3PropPhysicsFv's func_001BDF60_inl1(field_1C0, krPropCacheSphereRadiusIncrement):
            // qmtc2 of the float GPR, then vaddx.w D, D, $vf2x; written into field_1C0.w for its CacheWorldTriangles
            ps2f kr;
            std::memcpy(&kr, b3host::host_pointer(kPropRadInc, 4), 4);
            b3asm::Q w;
            std::memcpy(&w, &src.mData, 16);
            w = b3asm::vadd<8>(w, w, b3asm::bc<0>(b3asm::gpr_in(kr)));
            std::memcpy(&src.mData, &w, 16);
            ++g_st.predicted_rad;
        }
        GtMathPs2::CGtSphere s;
        b3n_wsph_cwt::func_001ABE70_inl1(s, src);
        GtMathPs2::CGtV3d pos;
        std::memcpy(&pos.mData, M + 0x30, 16);
        if (g_predict && rd_u32(B) == kPartVtable && B[0x2BA] == 1 && B[0x20E] == 0) {
            // func_00333740_inl0's m->mPos += inl1(*m, field_260): vmulax.xyz / vmadday.xyz / vmaddz.xyz, then vadd.xyz
            b3asm::Q right, up, at, v, acc{}, vf1{};
            std::memcpy(&right, M + 0x00, 16);
            std::memcpy(&up, M + 0x10, 16);
            std::memcpy(&at, M + 0x20, 16);
            std::memcpy(&v, B + 0x260, 16);
            acc = b3asm::vmul<7>(acc, right, b3asm::bc<0>(v));
            vf1 = up;
            acc = b3asm::vmadd<7>(acc, acc, vf1, b3asm::bc<1>(v));
            vf1 = at;
            vf1 = b3asm::vmadd<7>(vf1, acc, vf1, b3asm::bc<2>(v));
            b3asm::Q p;
            std::memcpy(&p, &pos.mData, 16);
            p = b3asm::vadd<7>(p, p, vf1);
            std::memcpy(&pos.mData, &p, 16);
            ++g_st.predicted;
        }
        s.SetPosition(pos);
        j.s = s;
        j.body = body;
        j.trk = trk;
        j.unit = unit;
        j.u = u;
        j.tree = tree;
        j.ok = false;
        j.st.store(kQueued, std::memory_order_release);
        ++nj;
    }
    g_njobs = nj;
    if (!nj) return;
    ++g_st.kicks;
    g_st.jobs += std::uint64_t(nj);
    g_fpc.store(fp_read());
    g_next.store(0, std::memory_order_release);
    g_n.store(nj, std::memory_order_release);
    wake();
}

// this body queried now (the next steps' kick takes it)
void note(gaddr body) {
    const unsigned order = g_order++;
    Rec* free_r = nullptr;
    Rec* oldest = &g_rec[0];
    for (Rec& r : g_rec) {
        if (r.body == body) {
            r.step = g_step;
            r.order = order;
            return;
        }
        if (!r.body && !free_r) free_r = &r;
        if (r.step < oldest->step) oldest = &r;
    }
    Rec& r = free_r ? *free_r : *oldest;
    r.body = body;
    r.step = g_step;
    r.order = order;
}

void hook(const CallArgs& a, CallResult& r, void*, HookEntry next) {
    kick(arg(a, 0));
    next(a, r);
}
}  // namespace pw

int parworld_mode() {
    static const int m = [] {
        const char* e = std::getenv("B3NATIVE_PARWORLD");
        const int v = e && *e ? std::atoi(e) : 0;
        return v == 1 || v == 2 ? v : 0;
    }();
    return m;
}

void parworld_query(gaddr body, gaddr cache, gaddr trk, int unit, GtMathPs2::CGtSphere& s, void (*run)(void*), void* ctx) {
    using namespace pw;
    ++g_st.calls;
    note(body);
    Job* j = nullptr;
    for (int k = 0; k < g_njobs && !j; ++k)
        if (g_jobs[k].body == body) j = &g_jobs[k];
    if (!j) {
        ++g_st.nojob;
        run_here(run, ctx, g_st.nojob_ns);
        return;
    }
    int st = j->st.load(std::memory_order_acquire);
    if (st == kQueued && j->st.compare_exchange_strong(st, kTaken, std::memory_order_acq_rel)) {
        ++g_st.not_started;
        run_here(run, ctx, g_st.here_ns);
        return;
    }
    if (st == kRunning) {
        const auto t0 = std::chrono::steady_clock::now();
        std::uint64_t waited = 0;
        for (unsigned i = 1;; ++i) {
            st = j->st.load(std::memory_order_acquire);
            if (st != kRunning) break;
            if ((i & 63u) == 0) {
                waited = std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count());
                if (waited > g_wait_limit_ns) break;
            }
        }
        if (!waited) waited = std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count());
        g_st.wait_ns += waited;
    }
    if (st != kDone) {   // still running (the next kick waits for it) or taken
        ++g_st.late;
        run_here(run, ctx, g_st.here_ns);
        return;
    }
    j->st.store(kTaken, std::memory_order_release);
    if (!j->ok) {
        ++g_st.opaque;
        run_here(run, ctx, g_st.here_ns);
        return;
    }
    gaddr tree = 0;
    const gaddr u = b3n_wsph_unit::unit_of(b3host::gp<b3n_wsph_unit::UnkStruct_00301B00_t>::from_raw(trk), b3host::icast<unsigned int>(unit), &tree);
    if (j->trk != trk || j->unit != unit || j->u != u || j->tree != tree || std::memcmp(&j->s.mData, &s.mData, 16) != 0 ||
        vu0_current_code() != kVu0Image || detail::g_counting) {
        ++g_st.changed;
        // the first failed test, in the order above, and whether the body is a +0x2BA == 1 part
        const auto* js = reinterpret_cast<const std::uint8_t*>(&j->s.mData);
        const auto* ls = reinterpret_cast<const std::uint8_t*>(&s.mData);
        if (j->trk != trk || j->unit != unit || j->u != u) ++g_st.changed_unit;
        else if (j->tree != tree) ++g_st.changed_tree;
        else if (std::memcmp(js, ls, 12) != 0) ++g_st.changed_pos;
        else if (std::memcmp(js + 12, ls + 12, 4) != 0) ++g_st.changed_rad;
        else ++g_st.changed_vu;
        if (const auto* B = static_cast<const std::uint8_t*>(b3host::host_pointer(body, 0x2C0)); B && rd_u32(B) == kPartVtable && B[0x2BA] == 1)
            ++g_st.changed_part2ba1;
        run_here(run, ctx, g_st.here_ns);
        return;
    }
    const std::uint64_t cost = std::uint64_t(g_c_unit) + g_c_kd + std::uint64_t(j->leaves) * g_c_leaf + std::uint64_t(j->cbs) * g_c_cb;
    if (g_mode == 2) {   // the check: the live query, compared
        b3host::NativeBackend* nb = shadow::nb();
        const std::uint64_t c0 = nb->cost(), te0 = nb->time_event_;
        run(ctx);
        const List l = list_of(cache);
        const std::uint8_t full = b3host::load<std::uint8_t>(kCacheFull);
        ++g_st.compared;
        bool bad = l.n != j->n || (full != 0) != j->full;
        for (unsigned i = 0; i < l.n && !bad; ++i)
            bad = l.id[i] != j->id[i] || std::memcmp(l.e + std::size_t(i) * kEntry, j->e + std::size_t(i) * kEntry, kEntry) != 0;
        const bool cbad = nb->time_event_ == te0 && nb->cost() >= c0 && nb->cost() - c0 != cost;
        if (bad && g_st.differ++ < 8)
            std::printf("[b3native] PARWORLD check: body %08X differs: live %u entries (full %u), helper %u (full %u, %u leaves, %u callbacks)\n",
                        unsigned(body), l.n, unsigned(full), j->n, unsigned(j->full), j->leaves, j->cbs);
        if (cbad && g_st.cost_differ++ < 8)
            std::printf("[b3native] PARWORLD check: body %08X cost live %llu, predicted %llu (%u leaves, %u callbacks)\n", unsigned(body),
                        (unsigned long long)(nb->cost() - c0), (unsigned long long)cost, j->leaves, j->cbs);
        return;
    }
    const List l = list_of(cache);
    std::memcpy(l.e, j->e, std::size_t(j->n) * kEntry);
    std::memcpy(l.id, j->id, std::size_t(j->n) * 2u);
    b3host::store<std::int32_t>(cache, std::int32_t(j->n));
    b3host::store<std::uint8_t>(kCacheFull, j->full ? 1u : 0u);
    ++g_st.used;
    charge(std::uint32_t(cost));
}

void parworld_counters(std::uint64_t vblank) {
    using namespace pw;
    static Stats last;
    const Stats& s = g_st;
    const std::uint64_t runs = g_helper_runs.load(), ns = g_helper_ns.load();
    std::printf("[b3native] PARWORLD at VBlank %llu (B3NATIVE_PARWORLD %d, %d helpers): steps %llu, jobs %llu (+%llu), queries %llu (+%llu), "
                "used %llu (%.1f%%; +%llu), run here: not started %llu, late %llu, changed %llu (pos %llu, rad %llu, unit %llu, tree %llu, "
                "vu %llu; part 2BA=1 %llu; +%llu), no job %llu, opaque %llu; waited %.1f ms; "
                "helper runs %llu (%.1f ms, %.1f us a run); check: compared %llu, list differs %llu, cost differs %llu; predicted %llu (+%llu); predicted rad %llu (+%llu)\n",
                (unsigned long long)vblank, g_mode, g_threads, (unsigned long long)s.steps, (unsigned long long)s.jobs,
                (unsigned long long)(s.jobs - last.jobs), (unsigned long long)s.calls, (unsigned long long)(s.calls - last.calls),
                (unsigned long long)s.used, s.calls ? 100.0 * double(s.used) / double(s.calls) : 0.0,
                (unsigned long long)(s.used - last.used), (unsigned long long)s.not_started, (unsigned long long)s.late,
                (unsigned long long)s.changed, (unsigned long long)s.changed_pos, (unsigned long long)s.changed_rad,
                (unsigned long long)s.changed_unit, (unsigned long long)s.changed_tree, (unsigned long long)s.changed_vu,
                (unsigned long long)s.changed_part2ba1, (unsigned long long)(s.changed - last.changed), (unsigned long long)s.nojob, (unsigned long long)s.opaque, double(s.wait_ns) / 1e6,
                (unsigned long long)runs, double(ns) / 1e6, runs ? double(ns) / 1e3 / double(runs) : 0.0, (unsigned long long)s.compared,
                (unsigned long long)s.differ, (unsigned long long)s.cost_differ, (unsigned long long)s.predicted,
                (unsigned long long)(s.predicted - last.predicted), (unsigned long long)s.predicted_rad,
                (unsigned long long)(s.predicted_rad - last.predicted_rad));
    if (cost_switch()) {   // B3NATIVE_PARWORLD_COST: appended as its own line
        const std::uint64_t here = s.not_started + s.late + s.changed + s.opaque, here0 = last.not_started + last.late + last.changed + last.opaque;
        std::printf("[b3native] PARWORLD at VBlank %llu run here cost (B3NATIVE_PARWORLD_COST 1): no job %llu (+%llu) %.1f ms (+%.2f ms; %.1f us a "
                    "query), not started / late / changed / opaque %llu (+%llu) %.1f ms (+%.2f ms; %.1f us a query)\n",
                    (unsigned long long)vblank, (unsigned long long)s.nojob, (unsigned long long)(s.nojob - last.nojob), double(s.nojob_ns) / 1e6,
                    double(s.nojob_ns - last.nojob_ns) / 1e6, s.nojob ? double(s.nojob_ns) / 1e3 / double(s.nojob) : 0.0,
                    (unsigned long long)here, (unsigned long long)(here - here0), double(s.here_ns) / 1e6, double(s.here_ns - last.here_ns) / 1e6,
                    here ? double(s.here_ns) / 1e3 / double(here) : 0.0);
    }
    last = s;
}

}  // namespace wsph

// ---------------------------------------------------------------------------------------------------------------------
namespace {

#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflowWs = true;
#else
constexpr bool kDataflowWs = false;
#endif

shadow::Counts g_cwt{"WORLDSPHERE CacheWorldTriangles", "WORLDSPHERE", "dataflow/-/-/-/-", &worldsphere_mode};
shadow::Counts g_kd{"WORLDSPHERE IntersectSphere", "WORLDSPHERE", "dataflow/-/-/-/-", &worldsphere_mode};
int g_ref = 0;   // >0: inside a check's generated run (a nested call runs the generated function)
unsigned g_every = 50;
std::uint64_t g_kd_direct = 0;   // func_003BE9B0 run inline from CacheWorldTriangles' copy (kd_inline)

void ws_at_exit() {
    shadow::summary(g_cwt, " (end)");
    shadow::summary(g_kd, " (end)");
    const wsph::WalkStats& s = wsph::g_ws;
    std::printf("[b3native] WORLDSPHERE walk (end): %llu queries, %llu leaves (%llu generated), %llu polygons, %llu skipped "
                "(%.1f%%), %llu replayed, %llu run again, %llu flushed before a time event; callbacks %llu inline, %llu "
                "guest; unsound %llu\n",
                (unsigned long long)s.queries, (unsigned long long)s.leaves, (unsigned long long)s.leaves_opaque,
                (unsigned long long)s.polys, (unsigned long long)s.skipped, s.polys ? 100.0 * double(s.skipped) / double(s.polys) : 0.0,
                (unsigned long long)s.replays, (unsigned long long)s.reruns, (unsigned long long)s.flush_event,
                (unsigned long long)s.cb_inline, (unsigned long long)s.cb_guest, (unsigned long long)s.unsound);
}

// the hooked functions' guest-ABI wrappers, as the generated units' (native_entry reads them)
void cwt_wrapper(b3host::gp<void> self) { self.cast<b3n_wsph_cwt::CB3CollidingBody>()->CacheWorldTriangles(); }
void kd_wrapper(b3host::gp<void> a0, b3host::gp<void> a1, std::uint64_t a2, b3host::gp<void> a3) {
    b3n_wsph_kd::func_003BE9B0(a0.cast<const b3n_wsph_kd::UnkStruct_003BE9B0_t>(), *a1.cast<::GtMathPs2::CGtSphere>(),
                               b3host::by_value<b3n_wsph_kd::UnkFunc_003BE9B0_cb>(a2), a3.cast<void>());
}

template <auto Wrapper>
void entry_common(shadow::Counts& c, const CallArgs& a, CallResult& r, HookEntry next) {
    ++c.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    if (kDataflowWs) {
        ++c.refused[1];
        next(a, r);
        return;
    }
    if (worldsphere_mode() == 2 && c.calls % g_every == 0) [[unlikely]] {   // a sampled call: checked when it can be
        if (!detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_ref, 200000u, [&](CallResult& rn) { b3host::native_entry<Wrapper>(a, rn); }))
            return;
        ++c.skipped;
    }
    ++c.native;
    b3host::native_entry<Wrapper>(a, r);
}

// 0x1ABE70 CacheWorldTriangles(this) (void)
void cwt_entry(const CallArgs& a, CallResult& r, HookEntry next) { entry_common<&cwt_wrapper>(g_cwt, a, r, next); }
// 0x3BE9B0 func_003BE9B0(tree, sphere (by its copy's address), cb, data) (void)
void kd_entry(const CallArgs& a, CallResult& r, HookEntry next) { entry_common<&kd_wrapper>(g_kd, a, r, next); }

}  // namespace

namespace wsph {
// func_00301B00's call to func_003BE9B0 (CacheWorldTriangles' copy): inline when WorldSphere's hook is what dispatch
// would run there (no check / time hook, nothing above it), its row's cost charged after it as dispatch charges it
bool kd_inline(gaddr tree, const GtMathPs2::CGtSphere& s, gaddr cb, gaddr data) {
    if (g_ref || kDataflowWs) return false;
    static HotDirect hd;
    const b3host::NativeOverride* n = hd.get(kKdSphere, &kd_entry);
    if (!n) return false;
    ++g_kd.calls;
    ++g_kd.native;
    ++g_kd_direct;
    b3n_wsph_kd::func_003BE9B0(b3host::gp<const b3n_wsph_kd::UnkStruct_003BE9B0_t>::from_raw(tree), s,
                               b3n_wsph_kd::UnkFunc_003BE9B0_cb::from_raw(cb), static_cast<void*>(b3host::gp<void>::from_raw(data)));
    charge(n->cost);
    return true;
}
}  // namespace wsph

int worldsphere_mode() {
    static const int m = shadow::env_mode("B3NATIVE_WORLDSPHERE");
    return m;
}
void worldsphere_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_WORLDSPHERE_CHECK_EVERY", 50);
        std::printf("[b3native] WORLDSPHERE (B3NATIVE_WORLDSPHERE %d): CacheWorldTriangles 0x1ABE70 and func_003BE9B0 0x3BE9B0 as "
                    "host functions (func_00301B00, func_003BE9B0, the u16 soup walk and func_001ABFC0 inline where their rows "
                    "are plain); polygon skip %s (B3NATIVE_WORLDSPHERE_SKIP)%s%s\n",
                    worldsphere_mode(), wsph::skip_switch() ? "on" : "off", kDataflowWs ? " (B3_DATAFLOW build: every call refused)" : "",
                    worldsphere_mode() == 2 ? "; the check: whole guest RAM, the generated function kept" : "");
        if (worldsphere_mode() == 2) std::printf("[b3native] WORLDSPHERE check: every %u-th call of each hook\n", g_every);
        std::atexit(ws_at_exit);
        return true;
    }();
    (void)once;
}

// hot.h: the two hooks' calls and native runs (the query's: how many came inline from CacheWorldTriangles' copy), the
// queries
void worldsphere_counters(std::uint64_t vblank) {
    static wsph::WalkStats last;
    static std::uint64_t l_cc = 0, l_cn = 0, l_kc = 0, l_kn = 0, l_kd = 0;
    const wsph::WalkStats& s = wsph::g_ws;
    const std::uint64_t leaves_in = s.leaves - s.leaves16_gen, last_in = last.leaves - last.leaves16_gen;
    std::printf("[b3native] WORLDSPHERE at VBlank %llu: CacheWorldTriangles %llu calls (+%llu), %llu native (+%llu); IntersectSphere "
                "%llu calls (+%llu), %llu native (+%llu), %llu of them inline from CacheWorldTriangles (+%llu); %llu queries (+%llu); "
                "u16 leaves %llu inline (+%llu), %llu generated (+%llu); other leaves (generated) %llu (+%llu); %llu polygons (+%llu), %llu skipped (+%llu); callbacks %llu "
                "inline (+%llu), %llu guest (+%llu)\n",
                (unsigned long long)vblank, (unsigned long long)g_cwt.calls, (unsigned long long)(g_cwt.calls - l_cc),
                (unsigned long long)g_cwt.native, (unsigned long long)(g_cwt.native - l_cn), (unsigned long long)g_kd.calls,
                (unsigned long long)(g_kd.calls - l_kc), (unsigned long long)g_kd.native, (unsigned long long)(g_kd.native - l_kn),
                (unsigned long long)g_kd_direct, (unsigned long long)(g_kd_direct - l_kd), (unsigned long long)s.queries,
                (unsigned long long)(s.queries - last.queries), (unsigned long long)leaves_in, (unsigned long long)(leaves_in - last_in),
                (unsigned long long)s.leaves16_gen, (unsigned long long)(s.leaves16_gen - last.leaves16_gen),
                (unsigned long long)(s.leaves_opaque - s.leaves16_gen),
                (unsigned long long)((s.leaves_opaque - s.leaves16_gen) - (last.leaves_opaque - last.leaves16_gen)),
                (unsigned long long)s.polys, (unsigned long long)(s.polys - last.polys), (unsigned long long)s.skipped,
                (unsigned long long)(s.skipped - last.skipped), (unsigned long long)s.cb_inline,
                (unsigned long long)(s.cb_inline - last.cb_inline), (unsigned long long)s.cb_guest,
                (unsigned long long)(s.cb_guest - last.cb_guest));
    last = s;
    l_cc = g_cwt.calls;
    l_cn = g_cwt.native;
    l_kc = g_kd.calls;
    l_kn = g_kd.native;
    l_kd = g_kd_direct;
}

// CRASH60 PARWORLD: the kick's pass-through hook on CB3PhysicsManager::Update (hot.cpp's install)
void parworld_hooks(HookTable& hooks, std::vector<Hook>& set) {
    if (wsph::parworld_mode() == 0) return;
    if (!hooks.has_row(wsph::pw::kManagerUpdate)) {
        std::printf("[b3native] PARWORLD: 001B8F00 has no native row: not installed (every query runs as before)\n");
        return;
    }
    set.push_back(bind_hook(wsph::pw::kManagerUpdate, HookLayer::kPort, &wsph::pw::hook, nullptr));
    wsph::pw::g_mode = wsph::parworld_mode();
    std::printf("[b3native] PARWORLD (B3NATIVE_PARWORLD %d; CRASH60): every awake body's world-triangle query (CacheWorldTriangles "
                "0x1ABE70) computed ahead on helper threads from CB3PhysicsManager::Update's entry, used when the live call's sphere, "
                "track, unit and KD tree equal the job's%s; the helpers start at the first step; PREDICT %d (B3NATIVE_PARWORLD_PREDICT), PREDICT_RAD %d (B3NATIVE_PARWORLD_PREDICT_RAD)\n",
                wsph::pw::g_mode, wsph::pw::g_mode == 2 ? "; the check: the live query always runs and is compared" : "",
                wsph::pw::predict_switch(), wsph::pw::predict_rad_switch());
    if (wsph::wcache_mode()) std::printf("[b3native] PARWORLD: B3NATIVE_WCACHE %d is ignored while PARWORLD is on\n", wsph::wcache_mode());
}
void parworld_counters(std::uint64_t vblank) { wsph::parworld_counters(vblank); }

void register_worldsphere(std::vector<Fn>& out) {
    out.push_back({wsph::kCacheWorldTris, "CacheWorldTris", &cwt_entry, false, 0.0f, 0.0f});
    out.push_back({wsph::kKdSphere, "WorldSphere", &kd_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
