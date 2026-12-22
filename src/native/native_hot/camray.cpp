// native_hot/camray.cpp -- native mode, CRASH-CPU cut 2: the KD-tree line walk under the crash camera's collision rays
// as an exact host function. The walk serves every other line query too (AI, traffic): those gain the same.
//   KdLine 0x3BEF60  CGtCollisionKDTree::IntersectLine(line, cb, ctx) const, hooked
#if B3_NATIVE_MODE
#include "hot.h"
#include "ramcheck.h"
#include "shadow.h"

#include "b3gen/prelude.h"
#include "b3host/plain_row.h"
#include "b3/GtMathPs2.h"
#include "b3/GtMath.h"

#include <cstdio>
#include <cstdlib>

// the generated units' guest-ABI wrappers (defined in their own units; declared as the generated unit declares them)
bool b3gen_00273400(b3host::gp<void> a0, b3host::gp<void> a1, std::uint64_t a2, b3host::gp<void> a3);
bool b3gen_00275220(b3host::gp<void> a0, b3host::gp<void> a1, unsigned int a2, b3host::gp<void> a3);

namespace b3native::hot::camray {
constexpr gaddr kKdLine = 0x003BEF60u;
constexpr gaddr kLineCb16 = 0x00273400u;
#if defined(B3_DATAFLOW) && B3_DATAFLOW
constexpr bool kDataflow = true;
#else
constexpr bool kDataflow = false;
#endif
struct Stats {
    std::uint64_t calls = 0, native = 0, refused = 0, leaves = 0, leaf_hook = 0, leaf_plain = 0, leaf_gen = 0, soup32 = 0;
};
Stats g_st, g_last;
template <gaddr A, auto Fn> inline const b3host::NativeOverride* callee_row() {
#if defined(B3NM_CALLS) && B3NM_CALLS && defined(B3NM_MEM) && B3NM_MEM
    return b3host::direct_row<A, Fn>();
#else
    return nullptr;
#endif
}
}  // namespace b3native::hot::camray

// ---------------------------------------------------------------------------------------------------------------------
// the generated unit's namespace
// (b3gen_IntersectLine__18CGtCollisionKDTreeCFRC7CGtLinePFRC28CGtPolygonInterse_afbd3d9f), verbatim; the soup16 leaf
// call through `leaf16` (below)
namespace b3n_kdl {
using namespace GtMathPs2;
struct UnkStruct_003BEF60_n { ps2f field_0; unsigned short field_4; unsigned char field_6; unsigned char field_7; };
struct UnkStruct_003BEF60_e { b3host::gp<UnkStruct_003BEF60_n> field_0; ps2f field_4; ps2f field_8; };
struct UnkStruct_003BEF60_l { CGtV3d field_0; CGtV3d field_10; };
struct UnkStruct_003BEF60_t {
    CGtV3d field_0;
    CGtV3d field_10;
    b3host::gp<unsigned char> field_20;
    b3host::gp<unsigned char> field_24;
    unsigned short field_28;
    unsigned short field_2A;
    int field_2C;
};
typedef b3host::gfn<bool(const void *, void *)> UnkFunc_003BEF60_cb;
#define D_004E0DCC (b3host::guest_global<ps2f>(0x004E0DCCu))
#define D_004E0C14 (b3host::guest_global<ps2f>(0x004E0C14u))
extern "C" void IntersectLine__14GtIntersectionFRC7CGtLineRC14CGtPolygonSoupPFRC28CGtPolygonIntersectionResultPv_bPv(const UnkStruct_003BEF60_l *, const void *, UnkFunc_003BEF60_cb, void *);
#define IntersectLine__14GtIntersectionFRC7CGtLineRC14CGtPolygonSoupPFRC28CGtPolygonIntersectionResultPv_bPv (b3host::guest_fn_direct<decltype(IntersectLine__14GtIntersectionFRC7CGtLineRC14CGtPolygonSoupPFRC28CGtPolygonIntersectionResultPv_bPv), 0x00275220u, &::b3gen_00275220>::call)
extern "C" bool func_00273400(const UnkStruct_003BEF60_l *, const void *, UnkFunc_003BEF60_cb, void *);
#define func_00273400 (b3host::guest_fn_direct<decltype(func_00273400), 0x00273400u, &::b3gen_00273400>::call)

// func_00273400(line, soup, cb, ctx): kdtree.cpp's LineCbNoHit without dispatch, else its plain row straight, else the
// call
inline void leaf16(const UnkStruct_003BEF60_l *line, b3host::gp<unsigned char> soup, UnkFunc_003BEF60_cb &cb, void *ctx) {
    using namespace b3native::hot;
    ++camray::g_st.leaves;
    const gaddr l = b3host::guest_address(line), c = b3host::gp<void>(ctx).raw;
    if (line_cb_direct(l, soup.raw, cb.raw, c)) {
        ++camray::g_st.leaf_hook;
        return;
    }
    if (const b3host::NativeOverride *n = camray::callee_row<camray::kLineCb16, &::b3gen_00273400>()) {
        ++camray::g_st.leaf_plain;
        (void)::b3gen_00273400(b3host::gp<void>::from_raw(l), soup.cast<void>(), std::uint64_t(cb.raw), b3host::gp<void>::from_raw(c));
        charge(n->cost);
        return;
    }
    ++camray::g_st.leaf_gen;
    func_00273400(line, soup, cb, ctx);
}

static inline bool func_003BEF60_inl1(ps2f st, ps2f en, ps2f mx, ps2f mn, ps2f &tmin, ps2f &tmax)
{
    ps2f d = en - st;
    bool ok;
    if (GtMath::IsEffectivelyZero(d)) {
        ok = !(st < mn) && st <= mx;
    } else {
        ps2f inv = b3host::ee_div(1.0f, d);
        ps2f t0, t1;
        if (inv <= 0.0f) { t0 = inv * (mx - st); t1 = inv * (mn - st); }
        else             { t0 = inv * (mn - st); t1 = inv * (mx - st); }
        ok = false;
        if (tmin <= t1) { ok = true; if (tmax < t0) ok = false; }
        if (ok) {
            tmin = GtMath::Max(tmin, t0);
            tmax = GtMath::Min(tmax, t1);
        }
    }
    return ok;
}
void kd_line(UnkStruct_003BEF60_t *self, const UnkStruct_003BEF60_l *line, UnkFunc_003BEF60_cb b3_arg_cb, void *ctx)
{ b3host::GuestLocal<UnkFunc_003BEF60_cb> b3_esc_cb(b3host::copy_init, b3_arg_cb); UnkFunc_003BEF60_cb &cb = *b3_esc_cb;
    ps2f tmin = 0.0f;
    ps2f tmax = 1.0f;
    bool hit = false;
    if (func_003BEF60_inl1(line->field_0.X(), line->field_10.X(), self->field_0.X(), self->field_10.X(), tmin, tmax)
        && func_003BEF60_inl1(line->field_0.Y(), line->field_10.Y(), self->field_0.Y(), self->field_10.Y(), tmin, tmax)
        && func_003BEF60_inl1(line->field_0.Z(), line->field_10.Z(), self->field_0.Z(), self->field_10.Z(), tmin, tmax))
        hit = true;
    UnkStruct_003BEF60_e stack[64];
    CGtV3d inv;
    CGtV3d dir;
    CGtV3d org;
    b3host::GuestLocal<UnkStruct_003BEF60_n> b3_esc_root; UnkStruct_003BEF60_n &root = *b3_esc_root;
    UnkStruct_003BEF60_e *top = &stack[0];
    if (hit) {
        root.field_4 = 0;
        if (self->field_2A == 0) root.field_7 = b3host::icast<unsigned char>(self->field_28);
        else root.field_7 = 0xFF;
        dir = line->field_10 - line->field_0;
        org = line->field_0;
        if (GtMath::IsEffectivelyZero(dir.X())) inv.SetX(D_004E0C14); else inv.SetX(b3host::ee_div(1.0f, (ps2f)dir.X()));
        if (GtMath::IsEffectivelyZero(dir.Y())) inv.SetY(D_004E0C14); else inv.SetY(b3host::ee_div(1.0f, (ps2f)dir.Y()));
        if (GtMath::IsEffectivelyZero(dir.Z())) inv.SetZ(D_004E0C14); else inv.SetZ(b3host::ee_div(1.0f, (ps2f)dir.Z()));
        stack[0].field_0 = &root;
        stack[0].field_4 = tmin - D_004E0DCC;
        stack[0].field_8 = D_004E0DCC + tmax;
        top = &stack[1];
    }
    const ps2f *pdir = b3host::pcast<const ps2f>(&dir);
    const ps2f *porg = b3host::pcast<const ps2f>(&org);
    const ps2f *pinv = b3host::pcast<const ps2f>(&inv);
    while (&stack[0] < top) {
        UnkStruct_003BEF60_e *p = top - 1;
        for (;;) {
            UnkStruct_003BEF60_n *n = p->field_0;
            if (n->field_7 != 0xFF) break;
            ps2f *pr = b3host::pcast<ps2f>((self->field_20 + n->field_4 * 0x10));
            unsigned int ax = (b3host::pcast<unsigned char>(pr))[6];
            ps2f dd = pdir[ax];
            ps2f p1 = 0.0f + porg[ax] + p->field_8 * dd;
            ps2f p0 = 0.0f + porg[ax] + p->field_4 * dd;
            if (!(dd <= 0.0f)) {
                if (!(pr[2] <= p1)) {
                    p->field_0 = b3host::pcast<UnkStruct_003BEF60_n>(pr);
                } else if (pr[0] < p0) {
                    p->field_0 = b3host::pcast<UnkStruct_003BEF60_n>((pr + 2));
                } else {
                    UnkStruct_003BEF60_e *q = p + 1;
                    q->field_0 = b3host::pcast<UnkStruct_003BEF60_n>(pr);
                    ps2f iv = pinv[ax];
                    q->field_4 = p->field_4;
                    q->field_8 = p->field_8;
                    if (pr[0] < p1)
                        q->field_8 = q->field_8 + (0.0f + D_004E0DCC + iv * (pr[0] - p1));
                    p->field_0 = b3host::pcast<UnkStruct_003BEF60_n>((pr + 2));
                    if (!(pr[2] <= p0))
                        p->field_4 = p->field_4 + (iv * (pr[2] - p0) - D_004E0DCC);
                    p = q;
                }
            } else if (pr[0] < p1) {
                p->field_0 = b3host::pcast<UnkStruct_003BEF60_n>((pr + 2));
            } else if (!(pr[2] <= p0)) {
                p->field_0 = b3host::pcast<UnkStruct_003BEF60_n>(pr);
            } else {
                UnkStruct_003BEF60_e *q = p + 1;
                ps2f iv = pinv[ax];
                q->field_0 = b3host::pcast<UnkStruct_003BEF60_n>((pr + 2));
                q->field_4 = p->field_4;
                q->field_8 = p->field_8;
                if (!(pr[2] <= p1))
                    q->field_8 = q->field_8 + (0.0f + D_004E0DCC + iv * (pr[2] - p1));
                p->field_0 = b3host::pcast<UnkStruct_003BEF60_n>(pr);
                if (pr[0] < p0)
                    p->field_4 = p->field_4 + (iv * (pr[0] - p0) - D_004E0DCC);
                p = q;
            }
        }
        top = p;
        UnkStruct_003BEF60_n *leaf = p->field_0;
        if (self->field_2C != 0) {
            leaf16(line, self->field_24 + leaf->field_4 * 0x10, cb, ctx);
        } else {
            ++b3native::hot::camray::g_st.soup32;
            IntersectLine__14GtIntersectionFRC7CGtLineRC14CGtPolygonSoupPFRC28CGtPolygonIntersectionResultPv_bPv(line, self->field_24 + leaf->field_4 * 0x10, cb, ctx);
        }
    }
}
#undef D_004E0DCC
#undef D_004E0C14
#undef IntersectLine__14GtIntersectionFRC7CGtLineRC14CGtPolygonSoupPFRC28CGtPolygonIntersectionResultPv_bPv
#undef func_00273400
// the guest-ABI wrapper (as b3gen_003BEF60)
void kd_line_wrapper(b3host::gp<void> a0, b3host::gp<void> a1, std::uint64_t a2, b3host::gp<void> a3) {
    kd_line(a0.cast<UnkStruct_003BEF60_t>(), a1.cast<const UnkStruct_003BEF60_l>(), b3host::by_value<UnkFunc_003BEF60_cb>(a2), a3.cast<void>());
}
}  // namespace b3n_kdl

namespace b3native::hot {
namespace {
using namespace camray;
int g_mode = -1;
unsigned g_every = 64;
int g_ref = 0;
shadow::Counts g_counts{"CAMRAY", "CAMRAY", "dataflow/-/-/-/-", &camray_mode};

inline void kd_native(const CallArgs& a, CallResult& r) { b3host::native_entry<&b3n_kdl::kd_line_wrapper>(a, r); }

// 0x3BEF60 CGtCollisionKDTree::IntersectLine(this, line, cb, ctx) (void)
void kd_entry(const CallArgs& a, CallResult& r, HookEntry next) {
    shadow::Counts& c = g_counts;
    ++c.calls;
    ++g_st.calls;
    if (g_ref) [[unlikely]] { next(a, r); return; }
    if constexpr (kDataflow) {
        ++c.refused[1];
        ++g_st.refused;
        next(a, r);
        return;
    }
    if (g_mode == 2 && c.calls % g_every == 0) [[unlikely]] {
        if (!detail::g_counting && !ramcheck::g_active &&
            ramcheck::run(c, a, r, next, g_ref, 400000u, [&](CallResult& rn) { kd_native(a, rn); }))
            return;
        ++c.skipped;
    }
    ++c.native;
    ++g_st.native;
    kd_native(a, r);
}
}  // namespace

int camray_mode() {
    if (g_mode < 0) g_mode = shadow::env_mode("B3NATIVE_CAMRAY");
    return g_mode;
}
void camray_announce() {
    static const bool once = [] {
        g_every = ramcheck::env_every("B3NATIVE_CAMRAY_CHECK_EVERY", 64);
        std::printf("[b3native] CAMRAY (B3NATIVE_CAMRAY %d; CRASH-CPU cut 2): CGtCollisionKDTree::IntersectLine 0x3BEF60 as a host "
                    "function (each soup16 leaf's func_00273400 without dispatch: LineCbNoHit's test, then the generated function "
                    "straight)%s%s\n",
                    camray_mode(), kDataflow ? " (B3_DATAFLOW build: every call refused)" : "",
                    camray_mode() == 2 ? "; the check: whole guest RAM, the generated function kept" : "");
        if (camray_mode() == 2) std::printf("[b3native] CAMRAY check: every %u-th call\n", g_every);
        return true;
    }();
    (void)once;
}
void camray_counters(std::uint64_t vblank) {
    const Stats& s = g_st;
    const Stats& l = g_last;
    if (s.calls == l.calls && s.calls != 0) return;
    std::printf("[b3native] CAMRAY at VBlank %llu (B3NATIVE_CAMRAY %d): calls %llu (+%llu), native %llu, refused %llu; leaves %llu (+%llu): "
                "LineCbNoHit direct %llu, plain %llu, generated call %llu, soup (not 16) %llu; RAM check %llu, differ %llu, not checked %llu\n",
                (unsigned long long)vblank, g_mode, (unsigned long long)s.calls, (unsigned long long)(s.calls - l.calls),
                (unsigned long long)s.native, (unsigned long long)s.refused, (unsigned long long)s.leaves,
                (unsigned long long)(s.leaves - l.leaves), (unsigned long long)s.leaf_hook, (unsigned long long)s.leaf_plain,
                (unsigned long long)s.leaf_gen, (unsigned long long)s.soup32, (unsigned long long)g_counts.checks,
                (unsigned long long)g_counts.differ, (unsigned long long)g_counts.skipped);
    g_last = s;
}
void register_camray(std::vector<Fn>& out) {
    out.push_back({kKdLine, "KdLine", &kd_entry, false, 0.0f, 0.0f});
}

}  // namespace b3native::hot
#endif
