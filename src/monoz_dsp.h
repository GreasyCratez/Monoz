// monoz_dsp.h - the building blocks of Monoz: band-limited oscillators, the filter models, the colour stage,
// envelopes, the 2x decimator and the two effects. Everything is plain C++ with no allocation after prepare().
//
// SPDX-License-Identifier: MIT (all code here is original to GreasyCratez; the Russian filter is our own model
// from Pimp 1.5.0; the half-band coefficients are the public-domain 12th-order polyphase all-pass design).
#ifndef MONOZ_DSP_H
#define MONOZ_DSP_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace mz {

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }

// tanh, 7th-order Pade: within 1e-4 of tanh over +-4.9, no library call.
inline float fastTanh(float x)
{
    x = clampf(x, -4.9f, 4.9f);
    const float x2 = x * x;
    const float a = x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2)));
    const float b = 135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f));
    return clampf(a / b, -1.0f, 1.0f);
}

// 2^x for audio-rate modulation, x within +-12.
inline float fastExp2(float x)
{
    static const float kPow[25] = {
        1.0f / 4096, 1.0f / 2048, 1.0f / 1024, 1.0f / 512, 1.0f / 256, 1.0f / 128, 1.0f / 64, 1.0f / 32, 1.0f / 16,
        1.0f / 8, 1.0f / 4, 1.0f / 2, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096 };
    x = clampf(x, -11.99f, 11.99f);
    const float fl = std::floor(x);
    const float f = x - fl;
    const float p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * 0.0096181f + 0.0013333f * f * f)));
    return p * kPow[(int)fl + 12];
}

// Asymmetric clipper (a diode pair that does not match).
inline float diodeClip(float x) { return x >= 0.0f ? fastTanh(x * 1.15f) * 0.92f : fastTanh(x * 0.9f) * 1.05f; }

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float bi() { return (float)(int32_t)next() * (1.0f / 2147483648.0f); }       // -1..1
    inline float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }           // 0..1
};

// ------------------------------------------------------------------------------------------------------------
// 2x decimator: two chains of six first-order all-passes (a steep polyphase half-band, > 90 dB stop band).
// ------------------------------------------------------------------------------------------------------------
struct Halfband
{
    float xa[6] = {}, ya[6] = {}, xb[6] = {}, yb[6] = {}, odd = 0.0f;
    void reset() { for (int i = 0; i < 6; ++i) xa[i] = ya[i] = xb[i] = yb[i] = 0.0f; odd = 0.0f; }
    // s0 = the earlier of the two oversampled values, s1 = the later one.
    inline float process(float s0, float s1)
    {
        static const float ka[6] = { 0.036681502163648017f, 0.2746317593794541f, 0.56109896978791948f,
                                     0.769741833862266f, 0.8922608180038789f, 0.962094548378084f };
        static const float kb[6] = { 0.13654762463195771f, 0.42313861743656667f, 0.6775400499741616f,
                                     0.839889624849638f, 0.9315419599631839f, 0.9878163707328971f };
        float a = s0, b = odd;
        odd = s1;
        for (int i = 0; i < 6; ++i) {
            const float y = ka[i] * (a - ya[i]) + xa[i];
            xa[i] = a; ya[i] = y; a = y;
            const float z = kb[i] * (b - yb[i]) + xb[i];
            xb[i] = b; yb[i] = z; b = z;
        }
        return 0.5f * (a + b);
    }
    void flush()
    {
        for (int i = 0; i < 6; ++i) {
            if (std::fabs(ya[i]) < 1.0e-20f) ya[i] = 0.0f;
            if (std::fabs(yb[i]) < 1.0e-20f) yb[i] = 0.0f;
        }
    }
};

// ------------------------------------------------------------------------------------------------------------
// Oscillator: saw + pulse + triangle from one phase, and a divide-by-two (or four) square sub-oscillator
// clocked by the phase reset, as a flip-flop on the board would be. Every step is band-limited with a
// two-sample polynomial correction (polyBLEP), including the step a hard sync makes. One sample of latency.
// ------------------------------------------------------------------------------------------------------------
struct Osc
{
    float phase = 0.0f;
    float zMain = 0.0f, zSub = 0.0f;         // one-sample delays (the correction reaches one sample back)
    float ff1 = 1.0f, ff2 = 1.0f;            // flip-flops
    bool pulseHi = true;
    bool wrapped = false;                    // set by tick(): the phase reset in this sample ...
    float wrapFrac = 0.0f;                   // ... this long ago, in samples (0..1)

    void reset(float ph) { phase = ph; zMain = zSub = 0.0f; ff1 = ff2 = 1.0f; pulseHi = true; wrapped = false; }

    // gSaw / gPulse / gTri: level of each wave (0 = off). subDiv4: the sub is two octaves down instead of one.
    // syncNow: reset the phase, syncFrac samples ago (the master's wrapFrac).
    inline void tick(float inc, float pw, float gSaw, float gPulse, float gTri, bool subDiv4,
                     bool syncNow, float syncFrac, float& outMain, float& outSub)
    {
        float cur = 0.0f, prev = 0.0f, curS = 0.0f, prevS = 0.0f;
        inc = clampf(inc, 1.0e-7f, 0.49f);
        phase += inc;
        wrapped = false;
        if (phase >= 1.0f) {
            phase -= 1.0f;
            if (phase >= 1.0f) phase = 0.0f;
            const float d = clampf(phase / inc, 0.0f, 1.0f);
            const float e = 1.0f - d;
            wrapped = true;
            wrapFrac = d;
            float h = -2.0f * gSaw;                                   // the saw falls
            if (!pulseHi) { h += 2.0f * gPulse; pulseHi = true; }     // the pulse rises
            prev += 0.5f * h * d * d;
            cur -= 0.5f * h * e * e;
            // the divider
            ff1 = -ff1;
            float hs = 0.0f;
            if (!subDiv4) hs = 2.0f * ff1;
            else if (ff1 > 0.0f) { ff2 = -ff2; hs = 2.0f * ff2; }
            prevS += 0.5f * hs * d * d;
            curS -= 0.5f * hs * e * e;
        }
        if (syncNow) {
            const float d = clampf(syncFrac, 0.0f, 1.0f);
            const float e = 1.0f - d;
            const float np = clampf(d * inc, 0.0f, 0.999f);
            float h = 2.0f * (np - phase) * gSaw;
            const bool nh = np < pw;
            if (nh != pulseHi) { h += (nh ? 2.0f : -2.0f) * gPulse; pulseHi = nh; }
            prev += 0.5f * h * d * d;
            cur -= 0.5f * h * e * e;
            phase = np;
        }
        if (pulseHi && phase >= pw) {                                 // the pulse falls
            const float d = clampf((phase - pw) / inc, 0.0f, 1.0f);
            const float e = 1.0f - d;
            const float h = -2.0f * gPulse;
            prev += 0.5f * h * d * d;
            cur -= 0.5f * h * e * e;
            pulseHi = false;
        }
        float naive = gSaw * (2.0f * phase - 1.0f);
        naive += gPulse * ((pulseHi ? 1.0f : -1.0f) - (2.0f * pw - 1.0f));     // no DC at any width
        naive += gTri * (1.0f - 4.0f * std::fabs(phase - 0.5f));
        outMain = zMain + prev;
        zMain = naive + cur;
        outSub = zSub + prevS;
        zSub = (subDiv4 ? ff2 : ff1) + curS;
    }
};

// ------------------------------------------------------------------------------------------------------------
// Filter model 1: four OTA integrator stages in a row with a resonance loop round all four (the 24 dB
// "integrated-circuit" low-pass of late-70s monosynths; and, tapped after stage two, the 2-pole / 4-pole
// chip of the 2000s desktop mono).
//
// How it is solved: the loop has no unit delay (zero-delay feedback). Each sample, the linear circuit is
// solved for the stage-4 output, the resonance amp clips that value, and then the four stages run with
// their own non-linearity, which sits where it does in an OTA: on the DIFFERENCE between a stage's input
// and its output. So a stage slews when it is asked to move too fast, the resonance peak compresses
// instead of clipping, and the self-oscillation settles to a near sine. Nothing boosts the input as
// resonance rises unless `comp` says so: the bass thins out as on the hardware.
// ------------------------------------------------------------------------------------------------------------
struct CascadeVoicing
{
    float inGain, sat, comp, fbSat, head, kMax, outGain, bias;
    int tap;            // 2 or 4 poles
    float tuneOct;      // this unit's cutoff trim
};

inline const CascadeVoicing& cascadeVoicing(int model)
{
    static const CascadeVoicing k[5] = {
        //  in    sat   comp  fbSat  head  kMax  out   bias  tap  tune
        { 1.00f, 2.40f, 0.00f, 0.55f, 2.6f, 4.9f, 1.00f, 0.00f, 4,  0.00f },   // Crisp 24: clear and bright
        { 0.90f, 3.20f, 0.22f, 0.80f, 3.6f, 4.5f, 1.05f, 0.00f, 4, -0.25f },   // Round 24: another unit, darker, softer
        { 2.60f, 1.60f, 0.45f, 0.45f, 1.5f, 4.7f, 0.55f, 0.06f, 4,  0.00f },   // Driven 24: mixer pushed into the chip
        { 1.25f, 2.00f, 0.12f, 0.50f, 2.2f, 3.3f, 1.00f, 0.12f, 2,  0.00f },   // Cascade 12: no self-oscillation
        { 1.25f, 2.00f, 0.12f, 0.50f, 2.2f, 4.7f, 1.10f, 0.12f, 4,  0.00f },   // Cascade 24
    };
    return k[model < 0 ? 0 : (model > 4 ? 4 : model)];
}

struct Cascade
{
    float s[4] = {};
    void reset() { s[0] = s[1] = s[2] = s[3] = 0.0f; }

    // res 0..1 -> loop gain. Self-oscillation starts near 62 % (kSelf = 4), as on the hardware.
    static inline float loopGain(const CascadeVoicing& v, float res)
    {
        if (v.tap == 2) return res * v.kMax;                       // the 2-pole tap never reaches oscillation
        const float k = res < 0.62f ? res * (4.0f / 0.62f) : 4.0f + (res - 0.62f) * ((v.kMax - 4.0f) / 0.38f);
        return std::min(k, v.kMax);
    }

    inline float tick(const CascadeVoicing& v, float x, float g, float k)
    {
        const float G = g / (1.0f + g);
        // the summing stage in front of the chip runs out of headroom well above a single oscillator's level
        const float head = v.head;
        const float in = head * fastTanh(x * v.inGain * (1.0f + v.comp * k) * (1.0f / head)) + v.bias;
        const float G2 = G * G, G4 = G2 * G2;
        const float sum = (1.0f - G) * (((s[0] * G + s[1]) * G + s[2]) * G + s[3]);
        const float y4 = (G4 * in + sum) / (1.0f + k * G4);
        const float fb = v.fbSat * fastTanh(y4 / v.fbSat);
        float y = in - k * fb;
        const float inv = 1.0f / v.sat;
        float y2 = 0.0f;
        for (int i = 0; i < 4; ++i) {
            const float d = v.sat * fastTanh((y - s[i]) * inv);
            const float w = G * d;
            y = w + s[i];
            s[i] = y + w;
            if (i == 1) y2 = y;
        }
        return (v.tap == 2 ? y2 : y) * v.outGain;
    }
    void flush()
    {
        for (float& q : s) if (std::fabs(q) < 1.0e-18f) q = 0.0f;
        if (!std::isfinite(s[0] + s[1] + s[2] + s[3])) reset();
    }
};

// ------------------------------------------------------------------------------------------------------------
// Filter model 2: the "Russian" 12 dB filter. Two op-amp integrators with no capacitors: the op-amps' own
// slew limit sets the cutoff. So the integrators distort more the higher the cutoff and the louder the
// signal, the resonance pulls its own pitch down as it grows, and everything stops hard at the supply rails.
//   Overload  the input op-amp clips, lopsided
//   Scream    the damping goes negative at full resonance: unstable, rail-to-rail howl
//   Starve    lower supply: earlier slew limit, lower rails
// ------------------------------------------------------------------------------------------------------------
struct Russian
{
    float s[2] = {}, bpPrev = 0.0f, hpPrev = 0.0f;
    float ruIn = 1.0f, ruOut = 1.0f, ruSlew = 0.5f, ruRail = 1.6f, ruRmin = 0.03f;
    bool ruHot = false;

    void reset() { s[0] = s[1] = bpPrev = hpPrev = 0.0f; }
    void set(bool overload, bool scream, float starve)
    {
        starve = clampf(starve, 0.0f, 1.0f);
        ruHot = overload;
        ruIn = overload ? 3.2f : 1.0f;
        ruSlew = 0.5f + 3.0f * starve;
        ruRail = 1.6f * (1.0f - 0.8f * starve);
        ruRmin = scream ? -0.035f : 0.03f;
        ruOut = overload ? 0.36f + 0.44f * starve : 1.0f + 0.1f * starve;
    }
    inline float tick(float x, float g, float res, bool band)
    {
        float in = x * ruIn;
        if (ruHot) in = diodeClip(in) * 1.5f;
        const float q = 1.0f - res;
        const float R = ruRmin + (1.0f - ruRmin) * q * q;
        const float sl = ruSlew * (0.3f + 2.0f * std::min(g, 1.5f));
        const float gt1 = g / (1.0f + sl * std::fabs(hpPrev));
        const float gt2 = g / (1.0f + sl * std::fabs(bpPrev));
        const float den = std::max(1.0f + 2.0f * R * gt1 + gt1 * gt2, 0.2f);
        const float hp = (in - (2.0f * R + gt2) * s[0] - s[1]) / den;
        const float bp = gt1 * hp + s[0];
        const float lp = gt2 * bp + s[1];
        s[0] = clampf(bp + gt1 * hp, -ruRail, ruRail);
        s[1] = clampf(lp + gt2 * bp, -ruRail, ruRail);
        hpPrev = clampf(hp, -8.0f, 8.0f);
        bpPrev = clampf(bp, -ruRail, ruRail);
        if (band) return bpPrev * std::sqrt(2.0f * std::max(R, 0.05f)) * 1.4f * ruOut;
        return clampf(lp, -ruRail, ruRail) * ruOut;
    }
    void flush()
    {
        if (std::fabs(s[0]) < 1.0e-18f) s[0] = 0.0f;
        if (std::fabs(s[1]) < 1.0e-18f) s[1] = 0.0f;
        if (!std::isfinite(s[0] + s[1] + bpPrev + hpPrev)) reset();
    }
};

// One filter socket: holds whichever model the GUTS page plugged in.
enum { kFiltCrisp = 0, kFiltRound, kFiltDriven, kFiltCascade12, kFiltCascade24, kFiltRusLP, kFiltRusBP, kFiltCount };

struct FilterSlot
{
    int model = 0;
    Cascade c;
    Russian r;
    const CascadeVoicing* v = &cascadeVoicing(0);
    void reset() { c.reset(); r.reset(); }
    void setModel(int m)
    {
        m = m < 0 ? 0 : (m >= kFiltCount ? kFiltCount - 1 : m);
        if (m != model) reset();
        model = m;
        if (m <= kFiltCascade24) v = &cascadeVoicing(m);
    }
    bool russian() const { return model >= kFiltRusLP; }
    float tuneOct() const { return russian() ? 0.0f : v->tuneOct; }
    // res01 for the Russian, loop gain for the cascades: resonance(res01) gives the right one.
    float resonance(float res01) const { return russian() ? res01 : Cascade::loopGain(*v, res01); }
    inline float tick(float x, float g, float reso)
    {
        if (model >= kFiltRusLP) return r.tick(x, g, reso, model == kFiltRusBP);
        return c.tick(*v, x, g, reso);
    }
    void flush() { c.flush(); r.flush(); }
};

// ------------------------------------------------------------------------------------------------------------
// Colour: one grit stage. Runs at the oversampled rate so the harmonics it makes fold back far less.
// ------------------------------------------------------------------------------------------------------------
enum { kColOff = 0, kColTape, kColTube, kColDiode, kColFold, kColFuzz, kColCrush };

struct Color
{
    int type = 0;
    float g = 1.0f, makeup = 1.0f, lpCoef = 1.0f, lowG = 1.0f, highG = 1.0f, tiltCoef = 0.1f;
    float crushStep = 1.0f, crushQ = 4096.0f, tubeDc = 0.0f;
    float lp = 0.0f, tilt = 0.0f, dcX = 0.0f, dcY = 0.0f, held = 0.0f, crushPh = 0.0f, dcCoef = 0.9995f;

    void reset() { lp = tilt = dcX = dcY = held = crushPh = 0.0f; }
    void set(int t, float amt, float tone, float fs2)
    {
        type = t;
        amt = clampf(amt, 0.0f, 1.0f);
        tone = clampf(tone, 0.0f, 1.0f);
        dcCoef = 1.0f - 2.0f * 3.14159265f * 8.0f / fs2;
        tiltCoef = 1.0f - std::exp(-2.0f * 3.14159265f * 1200.0f / fs2);
        lowG = tone <= 0.5f ? 1.0f : 1.0f - (tone - 0.5f) * 1.3f;
        highG = tone <= 0.5f ? tone * 2.0f : 1.0f + (tone - 0.5f) * 1.6f;
        lpCoef = 1.0f;
        switch (t) {
            case kColTape:
                g = 1.0f + 6.0f * amt; makeup = 1.0f / (1.0f + 0.42f * (g - 1.0f));
                lpCoef = 1.0f - std::exp(-2.0f * 3.14159265f * (14000.0f - 9000.0f * amt) / fs2);
                break;
            case kColTube:
                g = 1.0f + 10.0f * amt; makeup = 1.15f / (1.0f + 0.30f * (g - 1.0f));
                tubeDc = fastTanh(0.25f);
                break;
            case kColDiode: g = 1.0f + 14.0f * amt; makeup = 1.0f / (1.0f + 0.22f * (g - 1.0f)); break;
            case kColFold:  g = 1.0f + 7.0f * amt; makeup = 0.9f; break;
            case kColFuzz:  g = 4.0f + 60.0f * amt; makeup = 0.62f; break;
            case kColCrush:
                crushStep = 1.0f / (1.0f + 26.0f * amt * amt);
                crushQ = std::exp2(12.0f - 8.5f * amt);
                g = 1.0f; makeup = 1.0f;
                break;
            default: g = 1.0f; makeup = 1.0f; break;
        }
    }
    inline float tick(float x)
    {
        float y;
        switch (type) {
            case kColTape: {
                y = fastTanh(g * x) * makeup * (g > 1.0f ? 1.0f + 0.25f * (1.0f - 1.0f / g) : 1.0f);
                lp += lpCoef * (y - lp);
                y = lp;
            } break;
            case kColTube: {
                const float t = g * x + 0.25f;
                y = (t >= 0.0f ? fastTanh(t) : fastTanh(t * 0.6f) * (1.0f / 0.6f) * 0.8f) - tubeDc;
                y *= makeup;
            } break;
            case kColDiode: {
                const float t = g * x;
                y = (t >= 0.0f ? t / std::sqrt(1.0f + t * t) : 0.7f * t / std::sqrt(0.49f + t * t)) * makeup;
            } break;
            case kColFold: {
                float p = g * x * 0.25f + 0.25f;
                p -= std::floor(p);
                const float tri = 1.0f - 4.0f * std::fabs(p - 0.5f);
                y = tri * (1.5f - 0.5f * tri * tri) * makeup;
            } break;
            case kColFuzz: {
                const float a = g * x;
                y = fastTanh(a + 0.25f * std::fabs(a)) * makeup;
            } break;
            case kColCrush: {
                crushPh += crushStep;
                if (crushPh >= 1.0f) { crushPh -= 1.0f; held = std::floor(x * crushQ + 0.5f) / crushQ; }
                y = held;
            } break;
            default: return x;
        }
        // tone: tilt round 1.2 kHz
        tilt += tiltCoef * (y - tilt);
        y = lowG * tilt + highG * (y - tilt);
        // the coupling capacitor after the stage
        const float o = y - dcX + dcCoef * dcY;
        dcX = y; dcY = o;
        return o;
    }
    void flush()
    {
        if (std::fabs(lp) < 1.0e-18f) lp = 0.0f;
        if (std::fabs(tilt) < 1.0e-18f) tilt = 0.0f;
        if (std::fabs(dcY) < 1.0e-18f) dcY = 0.0f;
        if (!std::isfinite(lp + tilt + dcX + dcY + held)) reset();
    }
};

// ------------------------------------------------------------------------------------------------------------
// Envelope: capacitor curves (the attack charges toward a level above the top, so it arrives with a corner;
// decay and release are exponential). Four models, picked on the GUTS page.
// ------------------------------------------------------------------------------------------------------------
enum { kEnvNormal = 0, kEnvSnappy, kEnvOneShot, kEnvPiano };

struct Env
{
    float v = 0.0f;
    int stage = 0;          // 0 idle, 1 attack, 2 decay / sustain, 3 release
    int model = 0;
    void reset() { v = 0.0f; stage = 0; }
    void gateOn() { stage = 1; }
    void gateOff() { if (model != kEnvOneShot && stage != 0) stage = 3; }
    bool idle() const { return stage == 0; }
    // dt seconds; a, d, r in seconds; s 0..1
    inline float tick(float dt, float a, float d, float s, float r)
    {
        switch (stage) {
            case 1: {
                const float over = model == kEnvSnappy ? 1.6f : 1.25f;
                const float tau = a / std::log(over / (over - 1.0f));
                v += (over - v) * (1.0f - std::exp(-dt / std::max(tau, 1.0e-4f)));
                if (v >= 1.0f) { v = 1.0f; stage = 2; }
            } break;
            case 2: {
                float tau = d * (1.0f / 3.0f);
                float target = s;
                if (model == kEnvSnappy) {
                    const float span = std::max(1.0f - s, 0.05f);
                    const float up = clampf((v - s) / span, 0.0f, 1.0f);
                    tau *= 0.3f + 0.9f * (1.0f - up);                 // fast off the top, slower into the sustain
                } else if (model == kEnvPiano) {
                    if (v <= s + 0.02f) { target = 0.0f; tau = d * 2.5f + 0.5f; }   // the held note dies away
                }
                v = target + (v - target) * std::exp(-dt / std::max(tau, 1.0e-4f));
                if (model == kEnvOneShot && v <= s + 0.01f) stage = 3;
                if (model == kEnvPiano && v < 1.0e-4f) { v = 0.0f; stage = 0; }
            } break;
            case 3: {
                const float tau = r * (1.0f / 3.0f);
                v *= std::exp(-dt / std::max(tau, 1.0e-4f));
                if (v < 1.0e-4f) { v = 0.0f; stage = 0; }
            } break;
            default: break;
        }
        return v;
    }
};

// ------------------------------------------------------------------------------------------------------------
// Delay in the manner of a bucket-brigade line: the time glides when it changes, the repeats lose top and
// bottom each pass and saturate softly, and a slow wobble moves the two sides apart.
// ------------------------------------------------------------------------------------------------------------
struct BbdDelay
{
    std::vector<float> buf;
    int mask = 0, w = 0;
    float fs = 48000.0f, cur = 4800.0f, lp = 0.0f, hp = 0.0f, lfo = 0.0f;

    // Memory is taken once (constructor), for up to 2.1 s at 96 kHz; prepare() never allocates.
    void allocate()
    {
        buf.assign((size_t)1 << 18, 0.0f);
        mask = (1 << 18) - 1;
    }
    void prepare(float sampleRate)
    {
        fs = sampleRate;
        if (buf.empty()) allocate();
        reset();
    }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0f); w = 0; lp = hp = 0.0f; cur = fs * 0.3f; }
    inline float tap(float d) const
    {
        const float rp = (float)w - d;
        const float fl = std::floor(rp);
        const float fr = rp - fl;
        const int i = (int)fl;
        const float a = buf[(size_t)(i & mask)], b = buf[(size_t)((i + 1) & mask)];
        return a + fr * (b - a);
    }
    // in: mono. time in seconds, fb 0..1, mod 0..1, tone 0..1. Writes the wet signal.
    inline void process(float in, float time, float fb, float mod, float tone, float& wetL, float& wetR)
    {
        const float target = std::min(clampf(time, 0.004f, 2.0f) * fs, (float)mask - 8.0f);
        cur += (target - cur) * (1.0f / (0.05f * fs));               // 50 ms glide: the pitch bends, as a BBD clock would
        lfo += 0.63f / fs;
        if (lfo >= 1.0f) lfo -= 1.0f;
        const float tri = 1.0f - 4.0f * std::fabs(lfo - 0.5f);
        const float dep = mod * 0.0028f * fs;
        const float dl = clampf(cur + dep * tri, 2.0f, (float)mask - 4.0f);
        const float dr = clampf(cur * 0.985f - dep * tri, 2.0f, (float)mask - 4.0f);
        wetL = tap(dl);
        wetR = tap(dr);
        const float lc = 1.0f - std::exp(-2.0f * 3.14159265f * (900.0f * std::exp2(tone * 3.8f)) / fs);
        lp += lc * (wetL - lp);
        hp += (2.0f * 3.14159265f * 110.0f / fs) * (lp - hp);
        const float back = fastTanh((lp - hp) * fb * 1.05f);
        buf[(size_t)w] = in + back;
        w = (w + 1) & mask;
        if (std::fabs(lp) < 1.0e-18f) lp = 0.0f;
        if (std::fabs(hp) < 1.0e-18f) hp = 0.0f;
    }
};

// ------------------------------------------------------------------------------------------------------------
// Plate-style reverb: two input all-passes into four cross-coupled delay lines with damping.
// ------------------------------------------------------------------------------------------------------------
struct Plate
{
    static constexpr int kN = 8, kLineMax = 11001, kApMax = 1025;     // enough for 192 kHz
    std::vector<float> line[kN], ap[2];
    int len[kN] = {}, pos[kN] = {}, apLen[2] = {}, apPos[2] = {};
    float damp[kN] = {}, gain[kN] = {}, dampCoef = 0.5f, fs = 48000.0f, norm = 0.2f;

    void allocate()
    {
        for (int i = 0; i < kN; ++i) line[i].assign((size_t)kLineMax, 0.0f);
        for (int i = 0; i < 2; ++i) ap[i].assign((size_t)kApMax, 0.0f);
    }
    void prepare(float sampleRate)                                 // no allocation once allocate() has run
    {
        fs = sampleRate;
        if (line[0].empty()) allocate();
        static const float ms[kN] = { 23.1f, 29.7f, 31.9f, 37.1f, 41.9f, 43.3f, 47.3f, 53.9f };
        static const float apMs[2] = { 5.1f, 1.73f };
        for (int i = 0; i < kN; ++i) len[i] = std::min(kLineMax, std::max(8, (int)(ms[i] * 0.001f * fs)) | 1);
        for (int i = 0; i < 2; ++i) apLen[i] = std::min(kApMax, std::max(4, (int)(apMs[i] * 0.001f * fs)) | 1);
        reset();
        set(2.0f, 0.5f);
    }
    void reset()
    {
        for (int i = 0; i < kN; ++i) { std::fill(line[i].begin(), line[i].end(), 0.0f); pos[i] = 0; damp[i] = 0.0f; }
        for (int i = 0; i < 2; ++i) { std::fill(ap[i].begin(), ap[i].end(), 0.0f); apPos[i] = 0; }
    }
    void set(float rt60, float tone)
    {
        for (int i = 0; i < kN; ++i) gain[i] = std::pow(10.0f, -3.0f * ((float)len[i] / fs) / std::max(rt60, 0.1f));
        norm = 1.1f * std::sqrt(std::max(1.0f - gain[3] * gain[3], 1.0e-4f));     // a long tail is not a louder one
        dampCoef = 1.0f - std::exp(-2.0f * 3.14159265f * (1200.0f * std::exp2(clampf(tone, 0.0f, 1.0f) * 3.6f)) / fs);
    }
    inline void process(float in, float& wetL, float& wetR)
    {
        float x = in;
        for (int i = 0; i < 2; ++i) {
            const float d = ap[i][(size_t)apPos[i]];
            const float y = d - 0.6f * x;
            ap[i][(size_t)apPos[i]] = x + 0.6f * y;
            if (++apPos[i] >= apLen[i]) apPos[i] = 0;
            x = y;
        }
        float o[kN], sum = 0.0f;
        for (int i = 0; i < kN; ++i) {
            damp[i] += dampCoef * (line[i][(size_t)pos[i]] - damp[i]);
            if (std::fabs(damp[i]) < 1.0e-18f) damp[i] = 0.0f;
            o[i] = damp[i] * gain[i];
            sum += o[i];
        }
        sum *= 2.0f / (float)kN;                                      // Householder: every line feeds every other
        for (int i = 0; i < kN; ++i) {
            line[i][(size_t)pos[i]] = x + o[i] - sum;
            if (++pos[i] >= len[i]) pos[i] = 0;
        }
        wetL = (o[0] - o[2] + o[4] - o[6]) * norm;
        wetR = (o[1] - o[3] + o[5] - o[7]) * norm;
    }
};

} // namespace mz

#endif // MONOZ_DSP_H
