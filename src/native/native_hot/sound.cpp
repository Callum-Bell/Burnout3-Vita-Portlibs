// native_hot/sound.cpp -- native mode, owner K2b (batch 2): the game thread's RW Audio / sound-model EE code (see
// hot.h).
//   ListenerVoiceAttrs  0x2AE520 _rwaListenerManagerCalculateVoiceAttributes(listener, voice, in, out, panMode, flags)
//   SkidModelUpdate     0x28E2E0 CB3SoundSkidModel::Update (wheels' slip / lag, the slip graphs, three voices): below.
#if B3_NATIVE_MODE
#include "hot.h"

#include "b3port/libm_overrides.h"

// _RwaListenerManagerTransformVoice's generated wrapper (gen/native_nm rwa_rwalistenermana.cpp; weak as sort.cpp's)
#if defined(_WIN32)
void b3gen_002AE3C0(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2);
#else
[[gnu::weak]] void b3gen_002AE3C0(b3host::gp<void> a0, b3host::gp<void> a1, b3host::gp<void> a2);
#endif

namespace b3native::hot {
namespace {

using b3fp::bits;

// ---------------------------------------------------------------------------------------------------------------
// _rwaListenerManagerCalculateVoiceAttributes / _rwaListenerCalculateVoiceAttributes
constexpr gaddr kManagerCalc = 0x002AE520u;
constexpr gaddr kListenerCalc = 0x00298420u;
constexpr gaddr kV3dLength = 0x00299670u;     // RwaV3dLength (a table square root)
constexpr gaddr kV3dNormalize = 0x001DE198u;  // RwV3dNormalize
constexpr gaddr kManagerMode = 0x004E1C58u;   // _listenerManagerMode
constexpr gaddr kFixedListener = 0x004E2BFCu; // _fixedModeListener
constexpr gaddr kTransformVoice = 0x002AE3C0u; // _RwaListenerManagerTransformVoice(in, virtualListener, listener)
constexpr gaddr kTwoPi = 0x004E0740u;         // D_004E0740 (the angle's turn)
constexpr gaddr kSqrtTable = 0x0049E280u;     // D_0049E280: RwaV3dLength's mantissa table (s16)

struct V3 {
    float x, y, z;
};
[[gnu::always_inline]] inline V3 ld3(const std::uint8_t* p) {
    V3 v;
    std::memcpy(&v, p, 12);
    return v;
}
[[gnu::always_inline]] inline float rdf(const std::uint8_t* p) { float f; std::memcpy(&f, p, 4); return f; }
[[gnu::always_inline]] inline void wrf(std::uint8_t* p, float f) { std::memcpy(p, &f, 4); }

// RwaV3dLength(&len, v): s = y*y + x*x + z*z, len = the table root of s (0 for s == 0)
float rwa_length(const V3& v) {
    const float s = v.y * v.y + v.x * v.x + v.z * v.z;
    if (s == 0.0f) return s;
    const std::uint32_t b = bits(s);
    std::uint32_t m = b & 0x7FFFFFu;
    const std::int16_t e = static_cast<std::int16_t>((b >> 23) - 0x7Fu);
    if (e & 1) m |= 0x800000u;
    std::int16_t t;
    std::memcpy(&t, gp<std::int16_t>(kSqrtTable + 2u * (m >> 16)), 2);
    const std::uint32_t w = (static_cast<std::uint32_t>((e >> 1) + 0x7F) << 23) |
                            (static_cast<std::uint32_t>(static_cast<std::int32_t>(t)) << 16);
    return b3fp::flt(w);
}
// RwV3dNormalize(out, in): false where retail takes its error path (len <= 0)
[[gnu::always_inline]] inline bool rw_normalize(const V3& in, V3& out) {
    const float len = b3fp::sqrt(in.x * in.x + in.y * in.y + in.z * in.z);
    if (!(0.0f < len)) return false;
    const float f = b3fp::div(1.0f, len);
    out = {in.x * f, in.y * f, in.z * f};
    return true;
}
[[gnu::always_inline]] inline float clamp01(float x) {   // func_00298420_inl1
    if (x < 0.0f) return 0.0f;
    return x <= 1.0f ? x : 1.0f;
}

// 0x2AE520: a0 listener, a1 voice, a2 in, a3 out, a4 panMode, a5 flags
void listener_voice_attrs(const CallArgs& a, CallResult& r, HookEntry next) {
    const std::uint32_t mode = ldw(kManagerMode);
    const gaddr listener = arg(a, 0), gin = arg(a, 2), gout = arg(a, 3);
    const std::uint32_t pan = arg(a, 4), flags = arg(a, 5);
    const auto* st = static_cast<const std::uint8_t*>(b3host::host_pointer(listener + 0x40u, 0x48));
    const auto* in = static_cast<const std::uint8_t*>(b3host::host_pointer(gin, 0x20));
    auto* out = static_cast<std::uint8_t*>(b3host::host_pointer(gout, 0x20));
    if (mode == 3 || !st || !in || !out) [[unlikely]] {
        next(a, r);
        return;
    }
    // mode 2 (the race's: a fixed virtual listener): _RwaListenerManagerTransformVoice(in, fixed, listener) first, kept
    // (dispatched: guest code, its cost charged by dispatch)
    if (mode == 2) {
        if (&::b3gen_002AE3C0 == nullptr) [[unlikely]] { next(a, r); return; }
        ::b3gen_002AE3C0(b3host::gp<void>::from_raw(gin), b3host::gp<void>::from_raw(ldw(kFixedListener)),
                         b3host::gp<void>::from_raw(listener));
    }
    const V3 pos = ld3(st + 0x00), vel = ld3(st + 0x0C), up = ld3(st + 0x18), at = ld3(st + 0x24), right = ld3(st + 0x30);
    const float rolloff = rdf(st + 0x3C), doppler = rdf(st + 0x40), dfac = rdf(st + 0x44);
    const V3 ip = ld3(in + 0x00), iv = ld3(in + 0x0C);
    const float imin = rdf(in + 0x18), imax = rdf(in + 0x1C);
    V3 d{ip.x - pos.x, ip.y - pos.y, ip.z - pos.z};
    float len = rwa_length(d);
    unsigned normalizes = 0;
    // the results, written only when retail would (no write before every early exit is decided)
    bool w_freq = false, w_vol = false, w_pan = false;
    float freq = 0, vol = 0, ang = 0, pan2 = 0, pan3 = 0;
    if (flags & 2) {
        w_freq = true;
        if (len == 0.0f) {
            freq = 1.0f;
        } else {
            V3 n;
            ++normalizes;
            if (!rw_normalize(d, n)) [[unlikely]] { next(a, r); return; }
            const float vy = iv.y - vel.y, vx = iv.x - vel.x, vz = iv.z - vel.z;
            float v = doppler * (vy * n.y + vx * n.x + vz * n.z);
            if (!(v <= 150.0f)) v = 150.0f;
            else if (v < -150.0f) v = -150.0f;
            const float c = 340.0f * dfac;
            freq = b3fp::div(c, c + v);
        }
    }
    if (flags & 1) {
        w_vol = true;
        if (!(len <= imax)) vol = 0.0f;
        else if (len < imin) vol = 1.0f;
        else {
            len = len - imin;
            const float range = imax - imin;
            const float acc = 0.0f + range;
            vol = b3fp::div(range - len, acc + len * rolloff);
        }
    }
    if (flags & 4) {
        w_pan = true;
        d.y = at.y;
        if (d.x == 0.0f && d.y == 0.0f && d.z == 0.0f) {
            d = at;
        } else {
            ++normalizes;
            V3 n;
            if (!rw_normalize(d, n)) [[unlikely]] { next(a, r); return; }
            d = n;
        }
        pan2 = clamp01(0.5f - 0.5f * (d.y * right.y + d.x * right.x + d.z * right.z));
        pan3 = clamp01(0.5f - 0.5f * (d.y * at.y + d.x * at.x + d.z * at.z));
        float c = d.y * at.y + d.x * at.x + d.z * at.z;
        if (!(c <= 1.0f)) c = 1.0f;
        if (c < -1.0f) c = -1.0f;
        ang = b3port::libm::func_0011E328(c);   // retail's acosf: its value and its cost (add_cost)
        const float cz = d.x * at.y - d.y * at.x;
        const float cx = d.y * at.z - d.z * at.y;
        const float cy = d.z * at.x - d.x * at.z;
        if (!(cy * up.y + cx * up.x + cz * up.z <= 0.0f)) ang = ldf(kTwoPi) - ang;
        if (pan == 3) pan2 = (pan2 - 0.5f) * 0.5f + 0.5f;
        else if (pan == 2) pan2 = (pan2 - 0.5f) * 0.0f + 0.5f;
    }
    if (w_freq) wrf(out + 4, freq);
    if (w_vol) wrf(out + 0, vol);
    if (w_pan) {
        wrf(out + 12, pan2);
        wrf(out + 16, pan3);
        wrf(out + 8, ang);
    }
    charge(B3HOT_COST(kListenerCalc) + B3HOT_COST(kV3dLength) + normalizes * B3HOT_COST(kV3dNormalize));
}

// ---------------------------------------------------------------------------------------------------------------
// CB3SoundSkidModel::Update(const CB3Wheel**, float, CGtV3d, CGtV3d, CGtSoundVirtualVoice**, CGtV3d, bool, float*,
// float*, bool, bool, bool) 0x28E2E0.
constexpr gaddr kSkidUpdate = 0x0028E2E0u;
constexpr gaddr kCalcVolumeOutput = 0x0028E120u;
constexpr gaddr kParamsConstruct = 0x00388A90u;
constexpr gaddr kCalcFrequency = 0x00389580u, kGetLength = 0x003894D0u;
constexpr gaddr kIsPlaying = 0x00387980u, kStop = 0x00387A40u, kVoiceUpdate = 0x003884D0u, kStart = 0x00387A90u;
constexpr gaddr kWheelModeMul = 0x0049C550u, kSkidGraphs = 0x0049C470u;   // _garWheelModeMultiplers, _gaSkidGraphs (72-byte rows)

[[gnu::always_inline]] inline std::uint8_t* hb(gaddr a, std::uint32_t n) {
    void* p = b3host::host_pointer(a, n);
    if (!p) [[unlikely]] b3host::fatal("native_hot: guest access outside RAM / scratchpad");
    return static_cast<std::uint8_t*>(p);
}
[[gnu::always_inline]] inline float sclamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
// a two-point graph at g (x0, y0, x1, y1, then the next 8 bytes, which retail reads past the end when t >= x1): the
// interpolated y at t (clamped to [x0, x1])
inline float graph_at(gaddr g, float p) {
    const auto* q = hb(g, 24);
    const float t = sclamp(p, rdf(q + 0), rdf(q + 8));
    const unsigned i = (t >= rdf(q + 0) && t < rdf(q + 8)) ? 0u : 1u;
    const float xa = rdf(q + 8 * i), ya = rdf(q + 8 * i + 4), xb = rdf(q + 8 * i + 8), yb = rdf(q + 8 * i + 12);
    const float d = xb - xa;
    if (0.0f == d) return ya;
    return 0.0f + ya + ((t - xa) / d) * (yb - ya);
}

void skid_update(const CallArgs& a, CallResult& r, HookEntry next) {
    const gaddr self = arg(a, 0), wheels = arg(a, 1), voices = arg(a, 4), gpos = arg(a, 5), lags = arg(a, 7);
    const bool left = (arg(a, 6) & 0xFFu) != 0;
    const bool crash = (ldw(a.sp + 8) & 0xFFu) != 0, p10 = (ldw(a.sp + 16) & 0xFFu) != 0, negate = (ldw(a.sp + 24) & 0xFFu) != 0;
    float speed = farg(a, 0);
    if (negate) speed = -speed;
    const float lag_min = ldf(0x004E1BE0u), lag_max = ldf(0x004E1BE4u), max_slip = ldf(0x004E1C00u), max_spin = ldf(0x004E1C04u);
    float total = 0.0f;
    for (unsigned i = 0; i < 2; ++i) {
        const gaddr w = ldw(wheels + 4 * i);
        const auto* wb = hb(w, 0xB4);
        float slip;
        if (wb[0xB3] != 0) {
            std::uint32_t mode;
            std::memcpy(&mode, wb + 0x78, 4);
            slip = (0.0f + speed - (rdf(wb + 0x5C) / 6.2831855f) * (6.2831855f * rdf(wb + 0x50))) * ldf(kWheelModeMul + 4 * mode);
            if (slip > 0.0f) slip *= speed * ldf(0x004E1BFCu);
        } else {
            slip = 0.0f;
        }
        const gaddr lg = lags + 4 * i;
        const float l = ldf(lg);
        const float nl = l + sclamp(slip - l, lag_min, lag_max);
        const float v = nl > 0.0f ? sclamp(nl, 0.0f, max_slip) : -sclamp(-nl, 0.0f, max_spin);
        stf(lg, v);
        float m;
        switch (wb[0xB0]) {
        case 0x14: case 8: case 9: case 6: case 1: case 2: case 3: case 0xC: case 0xD: case 0x11: m = 1.0f; break;
        case 7: case 0xA: case 0xB: case 0x13: m = 0.5f; break;
        default: m = 0.0f; break;
        }
        float vm = v;
        vm *= m;
        total += vm;
    }
    float s = total > 0.0f ? sclamp(total, 0.0f, max_slip) : -sclamp(-total, 0.0f, max_spin);
    const V3 pos = ld3(hb(gpos, 12));
    b3host::GuestStackFrame frame(0x50);
    const gaddr pa = frame.addr();
    auto* pp = hb(pa, 0x50);
    std::memset(pp, 0, 0x50);
    auto put = [pp](unsigned off, std::uint32_t v) { std::memcpy(pp + off, &v, 4); };
    for (unsigned j = 0; j < 3; ++j) {
        // CGtSoundVoiceParams::Construct
        put(0x00, 0x800000u); put(0x04, 0x800000u); put(0x08, 0x800000u);
        put(0x0C, 0); put(0x10, 0); put(0x14, 0); put(0x18, 0);
        wrf(pp + 0x1C, -1.0f); wrf(pp + 0x20, -1.0f); wrf(pp + 0x24, -1.0f);
        put(0x28, 0x800000u); put(0x34, 0);
        wrf(pp + 0x38, 50.0f); wrf(pp + 0x3C, 15.0f);
        put(0x40, 0xFFFFFFFFu);
        pp[0x44] = 0; pp[0x45] = 0; pp[0x46] = 0;
        charge(B3HOT_COST(kParamsConstruct));
        pp[0x44] = p10 ? 5 : 7;
        float vol = 1.0f;
        const gaddr wave = ldw(self + 4 * j);
        float freq = std::bit_cast<float>(call_regs(kCalcFrequency, {wave}).f0);
        const unsigned k = (j + (left ? 1u : 0u)) ? 0u : 3u;
        const std::int32_t sel = static_cast<std::int8_t>(*gp<std::uint8_t>(self + 0x34 + 4 * k));
        unsigned m = 0;
        if (!(s >= 0.0f)) {
            s = -s;
            m = 1;
        }
        const gaddr e = kSkidGraphs + 72u * j;
        vol = vol * graph_at(e + 8 + 32 * m, s);   // CalcVolumeOutput(s, vol): vol *= r
        charge(B3HOT_COST(kCalcVolumeOutput));
        freq += graph_at(e + 8 + 32 * m + 16 + 16 * static_cast<std::uint32_t>(sel), s);
        freq += left ? ldf(0x004E1BF4u) : ldf(0x004E1BF8u);
        if (crash) vol *= ldf(0x004E1BE8u);
        wrf(pp + 0x24, freq);
        wrf(pp + 0x1C, vol);
        wrf(pp + 0x00, pos.x);
        wrf(pp + 0x04, pos.y);
        wrf(pp + 0x08, pos.z);
        const gaddr voice = ldw(voices + 4 * j);
        if ((std::bit_cast<std::uint32_t>(vol) & 0x7F800000u) < 0x37800001u) {
            if (call_regs(kIsPlaying, {voice}).v0.w[0] & 0xFFu) call_regs(kStop, {voice});
        } else if (call_regs(kIsPlaying, {voice}).v0.w[0] & 0xFFu) {
            call_regs(kVoiceUpdate, {voice, pa});
        } else {
            pp[0x45] = 1;
            put(0x18, wave);
            // CGtRandom::Random (this + 0x50: high, low), then % GetLength (divu: a zero divisor leaves the dividend in
            // HI)
            std::uint32_t hi, lo;
            std::memcpy(&hi, gp<std::uint32_t>(self + 0x50), 4);
            std::memcpy(&lo, gp<std::uint32_t>(self + 0x54), 4);
            hi = (hi << 16) + static_cast<std::uint32_t>(static_cast<std::int32_t>(hi) >> 16);   // mnHigh is an int: >> arithmetic
            hi += lo;
            lo += hi;
            std::memcpy(gp<std::uint32_t>(self + 0x50), &hi, 4);
            std::memcpy(gp<std::uint32_t>(self + 0x54), &lo, 4);
            const std::uint32_t len = call_regs(kGetLength, {wave}).v0.w[0];
            put(0x40, len ? hi % len : hi);
            call_regs(kStart, {voice, pa});
        }
    }
    (void)next;
    r = CallResult{};
}

// ---------------------------------------------------------------------------------------------------------------
// CGtSoundVoiceManager::Update(float vol, float pitch, float, float dt) 0x389100 (a0 this, f12..f15).
constexpr gaddr kVoiceManagerUpdate = 0x00389100u;
constexpr gaddr kVvUpdate4 = 0x00388080u, kUpdatePause = 0x003873C0u;
constexpr gaddr kRealUpdate = 0x00385A00u, kRealIsPlaying = 0x003855F0u, kRealStop = 0x00385680u;
constexpr gaddr kSetParamReal = 0x002947F0u, kSetTrigger = 0x002979E0u, kSetWave = 0x00297930u;
constexpr gaddr kVoiceScales = 0x01EA4B00u;   // D_01EA4B00: (pitch, volume) scale a voice group, 8 bytes
constexpr gaddr kMasterPitch = 0x004E2E84u, kMasterVolume = 0x004E2E88u, kMaxActive = 0x004E1E68u;

// CGtSoundVirtualVoice::IsPlaying (0x387980 / func_003884D0_inl1): may set field_0
inline bool vv_is_playing(std::uint8_t* v) {
    const std::uint8_t st = v[0x2C];
    switch (st) {
    case 0: case 1: case 3: {
        const std::uint8_t f = v[0x2F];
        gaddr og;
        std::memcpy(&og, v + 4, 4);
        const std::uint8_t* o = hb(og, 0x8B);
        if ((f & 64) == 0) return (o[0x8A] & 2) != 0;
        if ((f & 128) != 0 && (o[0x8A] & 2) == 0 && st == 0) v[0x00] = 1;
        return (f & 128) != 0;
    }
    case 2: return (v[0x2F] & 8) != 0;
    default: return false;
    }
}
inline void set_real(gaddr h, std::uint32_t param, float x) { call_regs(kSetParamReal, {h, param, 1u}, {x}); }

// CGtSoundVirtualVoice::Update(float, float, float, float dt) 0x388080 on the voice at guest va
inline void vv_update4(gaddr va, float dt) {
    std::uint8_t* v = hb(va, 0x34);
    v[0x2F] = v[0x2F] & 0xDF;
    if (v[0x2C] == 0) {
        const gaddr e = kVoiceScales + 8u * v[0x2E];
        const float vol_scale = ldf(e + 4), pitch_scale = ldf(e);
        const gaddr og = ldw(va + 4);
        std::uint8_t* o = hb(og, 0x8B);
        const float f18 = rdf(v + 0x18), f14 = rdf(v + 0x14);
        const float pitch = (v[0x2F] & 0x10) != 0 ? f18 * pitch_scale : pitch_scale * (f18 * ldf(kMasterPitch));
        wrf(o + 0x78, pitch);
        gaddr h;
        std::memcpy(&h, o + 0x60, 4);
        if (h != 0) set_real(h, 6, pitch);
        float vol = v[0x31] != 0 ? f14 * vol_scale : vol_scale * (f14 * ldf(kMasterVolume));
        vol = sclamp(vol, 0.0f, 1.0f);
        o[0x85] = static_cast<std::uint8_t>(255.0f * vol);
        std::memcpy(&h, o + 0x60, 4);
        if (h != 0) set_real(h, 7, vol);
        const std::uint8_t fl = v[0x2F];
        if ((fl & 2) != 0) {
            const float t = rdf(v + 0x28) - dt;
            wrf(v + 0x28, t);
            if (t < 0.0f) {
                call_regs(kSetTrigger, {og, 1u});
                v[0x2F] = v[0x2F] & 0xFD;
                v[0x2F] = v[0x2F] & 0xFE;
            }
        } else if ((v[0x2F] & 4) != 0) {
            const float rem = rdf(v + 0x1C);
            if (rem > 0.0f) {
                if ((o[0x8A] & 2) != 0) {
                    const float rr = b3fp::div(static_cast<float>(o[0x85]), 255.0f) * b3fp::div(rem, rdf(v + 0x20));
                    o[0x85] = static_cast<std::uint8_t>(255.0f * rr);
                    std::memcpy(&h, o + 0x60, 4);
                    if (h != 0) set_real(h, 7, rr);
                    wrf(v + 0x1C, rdf(v + 0x1C) - dt);
                } else {
                    v[0x2F] = v[0x2F] & 0xFB;
                }
            } else {
                call_regs(kSetTrigger, {og, 0u});
                call_regs(kSetWave, {og, 0u});
                v[0x2C] = 0;
                wrf(v + 0x28, 0.0f);
                v[0x2F] = v[0x2F] & 1;
                v[0x2F] = v[0x2F] & 0xFB;
            }
        }
    }
    if (!vv_is_playing(v) && (v[0x2F] & 0x80) != 0) v[0x2F] = v[0x2F] & 0x7F;
    const std::uint8_t ps = v[0x2C];
    if (ps == 1 || ps == 3) call_regs(kUpdatePause, {va});
    else charge(B3HOT_COST(kUpdatePause));
}

void voice_manager_update(const CallArgs& a, CallResult& r, HookEntry) {
    const gaddr self = arg(a, 0);
    const float p0 = farg(a, 0), p1 = farg(a, 1), p2 = farg(a, 2), p3 = farg(a, 3);
    stf(kMasterPitch, p1);
    stf(kMasterVolume, p0);
    std::uint8_t* m = hb(self, 0x1E40);
    std::int32_t n = 0;
    std::memcpy(m + 0x1E3C, &n, 4);
    for (unsigned i = 0; i < 16; ++i) {
        const gaddr v = self + 0x1A00u + 0x20u * i + 4u;
        call_regs(kRealUpdate, {v}, {p0, p1, p2, p3});
        const bool playing = (call_regs(kRealIsPlaying, {v}).v0.w[0] & 0xFFu) != 0;
        if (!(playing || (m[0x1A00 + 0x20 * i + 0x1F] & 1) > 0)) {
            call_regs(kRealStop, {v});
            std::memcpy(&n, m + 0x1E3C, 4);
            m[0x1E24 + n] = static_cast<std::uint8_t>(i);
            ++n;
            std::memcpy(m + 0x1E3C, &n, 4);
        }
    }
    std::int32_t c = 0;
    std::memcpy(m + 0x1E38, &c, 4);
    const std::uint32_t cost_update = B3HOT_COST(kVvUpdate4), cost_playing = B3HOT_COST(kIsPlaying);
    for (unsigned j = 0; j < 128; ++j) {
        const gaddr va = self + 0x34u * j + 4u;
        vv_update4(va, p3);
        charge(cost_update);
        const bool playing = vv_is_playing(m + 0x34 * j + 4);
        charge(cost_playing);
        if (!(playing || (m[0x34 * j + 0x33] & 1) > 0)) {
            std::memcpy(&c, m + 0x1E38, 4);
            m[0x1D44 + c] = static_cast<std::uint8_t>(j);
            ++c;
            std::memcpy(m + 0x1E38, &c, 4);
        }
    }
    for (unsigned k = 0; k < 16; ++k) {
        const gaddr o = kVoiceScales + 8u * k;
        std::uint8_t* e = m + 0x1C04 + 0x14 * k;
        const float e10 = rdf(e + 0x10), ec = rdf(e + 0xC);
        gaddr p;
        std::memcpy(&p, e + 8, 4);
        if (!(e10 < 0.0f) && !(ec <= 0.0f)) {
            const float t = 1.0f - b3fp::div(e10, ec);
            const float e0 = rdf(e), e4 = rdf(e + 4);
            stf(o, e0 + t * (ldf(p) - e0));
            stf(o + 4, e4 + t * (ldf(p + 4) - e4));
            wrf(e + 0x10, rdf(e + 0x10) - p3);
        } else if (p != 0) {
            stf(o, ldf(p));
            stf(o + 4, ldf(p + 4));
        }
    }
    (void)p2;
    r = CallResult{};
}

}  // namespace

void register_sound(std::vector<Fn>& out) {
    out.push_back({kManagerCalc, "ListenerVoiceAttrs", &listener_voice_attrs, true});
    out.push_back({kSkidUpdate, "SkidModelUpdate", &skid_update, true});
    out.push_back({kVoiceManagerUpdate, "VoiceManagerUpdate", &voice_manager_update, true});
}

}  // namespace b3native::hot
#endif
