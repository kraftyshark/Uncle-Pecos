// Uncle Pecos - electric-to-acoustic guitar simulator
// Header-only, no framework dependency (unit-testable on its own).
//
//  electric in -> pickup correction -> [MIC path]   string shimmer -> body IR convolution (2 virtual mics, stereo)
//                                   -> [PIEZO path] under-saddle piezo voicing
//              -> blend -> Bass/Mid/Treble -> compressor -> room -> width -> mix / output
//
// The body impulse responses are synthesised from a modal model of each guitar body
// (air resonance, top/back plate modes, dense wood modes and a short diffuse tail)
// and applied with a zero-latency partitioned convolver.
#pragma once

#include "ParamTable.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace unclepecos
{

constexpr double kPiD = 3.14159265358979323846;
inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

//==============================================================================
struct Coeffs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

// type: 0 low shelf, 1 peak, 2 high shelf, 3 high-pass, 4 low-pass
inline Coeffs design (int type, double sr, double f, double gainDb = 0.0, double q = 0.7071)
{
    f = std::clamp (f, 5.0, 0.45 * sr);
    const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPiD * f / sr;
    const double cw = std::cos (w), sw = std::sin (w), alpha = sw / (2.0 * q);
    double b0, b1, b2, a0, a1, a2;
    switch (type)
    {
        case 1:  b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A; a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; break;
        case 3:  b0 = (1 + cw) * 0.5; b1 = -(1 + cw); b2 = b0; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case 4:  b0 = (1 - cw) * 0.5; b1 = 1 - cw; b2 = b0; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        case 0:
        {
            const double sq = 2.0 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) - (A - 1) * cw + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sq);
            a0 = (A + 1) + (A - 1) * cw + sq;       a1 = -2 * ((A - 1) + (A + 1) * cw);    a2 = (A + 1) + (A - 1) * cw - sq;
            break;
        }
        default:
        {
            const double sq = 2.0 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1) + (A - 1) * cw + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sq);
            a0 = (A + 1) - (A - 1) * cw + sq;       a1 = 2 * ((A - 1) - (A + 1) * cw);      a2 = (A + 1) - (A - 1) * cw - sq;
            break;
        }
    }
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set (const Coeffs& c) { b0 = (float) c.b0; b1 = (float) c.b1; b2 = (float) c.b2; a1 = (float) c.a1; a2 = (float) c.a2; }
    void clear() { z1 = z2 = 0; }
    inline float process (float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

//==============================================================================
class FFT
{
public:
    void prepare (int size)
    {
        N = size;
        int bits = 0; while ((1 << bits) < N) ++bits;
        bitrev.resize ((size_t) N);
        for (int i = 0; i < N; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); bitrev[(size_t) i] = r; }
        tw.resize ((size_t) N / 2);
        for (int i = 0; i < N / 2; ++i) tw[(size_t) i] = std::polar (1.0f, (float) (-2.0 * kPiD * i / N));
    }
    void transform (std::complex<float>* a, bool inverse) const noexcept
    {
        for (int i = 0; i < N; ++i) { const int j = bitrev[(size_t) i]; if (j > i) std::swap (a[i], a[j]); }
        for (int len = 2; len <= N; len <<= 1)
        {
            const int half = len >> 1, stride = N / len;
            for (int i = 0; i < N; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = tw[(size_t) (j * stride)];
                    if (inverse) w = std::conj (w);
                    const auto u = a[i + j], t = a[i + j + half] * w;
                    a[i + j] = u + t; a[i + j + half] = u - t;
                }
        }
    }
    int size() const { return N; }
private:
    int N = 0;
    std::vector<int> bitrev;
    std::vector<std::complex<float>> tw;
};

//==============================================================================
// Zero-latency uniformly-partitioned convolver: the first B taps run as a direct
// FIR, the rest as FFT partitions computed one block ahead.
class Convolver
{
public:
    static constexpr int B = 128;

    void prepare (int maxIrLength, const FFT* sharedFft)
    {
        fft = sharedFft;
        maxK = (maxIrLength + B - 1) / B;
        head.assign ((size_t) B, 0.0f);
        headHist.assign ((size_t) B, 0.0f);
        parts.assign ((size_t) maxK * 2 * B, {});
        fdl.assign ((size_t) maxK * 2 * B, {});
        prev.assign ((size_t) B, 0.0f); cur.assign ((size_t) B, 0.0f); tail.assign ((size_t) B, 0.0f);
        work.assign ((size_t) 2 * B, {}); acc.assign ((size_t) 2 * B, {});
        reset();
    }

    void reset()
    {
        std::fill (headHist.begin(), headHist.end(), 0.0f);
        std::fill (fdl.begin(), fdl.end(), std::complex<float> {});
        std::fill (prev.begin(), prev.end(), 0.0f); std::fill (cur.begin(), cur.end(), 0.0f); std::fill (tail.begin(), tail.end(), 0.0f);
        hpos = 0; pos = 0; fdlPos = 0;
    }

    // Loads a new impulse response (no allocation)
    void setIR (const float* ir, int length) noexcept
    {
        length = std::min (length, maxK * B);
        K = (length + B - 1) / B;
        for (int i = 0; i < B; ++i) head[(size_t) i] = i < length ? ir[i] : 0.0f;
        for (int k = 1; k < K; ++k)
        {
            auto* P = &parts[(size_t) k * 2 * B];
            for (int i = 0; i < 2 * B; ++i) P[i] = { (i < B && k * B + i < length) ? ir[k * B + i] : 0.0f, 0.0f };
            fft->transform (P, false);
        }
    }

    // compute = false keeps the input history up to date but skips the (silent) output
    inline float process (float x, bool compute) noexcept
    {
        headHist[(size_t) hpos] = x;
        float y = 0.0f;
        if (compute)
        {
            int idx = hpos;
            for (int i = 0; i < B; ++i) { y += head[(size_t) i] * headHist[(size_t) idx]; idx = (idx - 1) & (B - 1); }
            y += tail[(size_t) pos];
        }
        hpos = (hpos + 1) & (B - 1);
        cur[(size_t) pos] = x;
        if (++pos == B)
        {
            pos = 0;
            endOfBlock (compute);
        }
        return y;
    }

private:
    void endOfBlock (bool compute) noexcept
    {
        // spectrum of [previous block, current block] into the frequency-domain delay line
        auto* X = &fdl[(size_t) fdlPos * 2 * B];
        for (int i = 0; i < B; ++i) { X[i] = { prev[(size_t) i], 0.0f }; X[i + B] = { cur[(size_t) i], 0.0f }; }
        fft->transform (X, false);
        std::copy (cur.begin(), cur.end(), prev.begin());

        if (compute && K > 1)
        {
            std::fill (acc.begin(), acc.end(), std::complex<float> {});
            for (int k = 1; k < K; ++k)
            {
                const int slot = ((fdlPos - (k - 1)) % maxK + maxK) % maxK;
                const auto* Xs = &fdl[(size_t) slot * 2 * B];
                const auto* H = &parts[(size_t) k * 2 * B];
                for (int i = 0; i < 2 * B; ++i) acc[(size_t) i] += Xs[i] * H[i];
            }
            fft->transform (acc.data(), true);
            const float norm = 1.0f / (float) (2 * B);
            for (int i = 0; i < B; ++i) tail[(size_t) i] = acc[(size_t) (i + B)].real() * norm;
        }
        else std::fill (tail.begin(), tail.end(), 0.0f);
        fdlPos = (fdlPos + 1) % maxK;
    }

    const FFT* fft = nullptr;
    int maxK = 1, K = 1, hpos = 0, pos = 0, fdlPos = 0;
    std::vector<float> head, headHist, prev, cur, tail;
    std::vector<std::complex<float>> parts, fdl, work, acc;
};

//==============================================================================
// Modal body models
struct Mode { float f, q, a; };

inline const std::vector<Mode>& bodyModes (int body)
{
    static const std::vector<Mode> dread = {   // big air resonance, strong top mode, scooped mids (Martin D-style)
        { 98, 12, 1.30f }, { 122, 14, .45f }, { 196, 18, .90f }, { 232, 20, .45f }, { 285, 22, .30f }, { 370, 25, .24f }, { 440, 28, .18f },
        { 525, 30, .15f }, { 610, 30, .14f }, { 720, 32, .16f }, { 850, 35, .17f }, { 1000, 35, .19f }, { 1180, 40, .18f }, { 1400, 40, .16f },
        { 1650, 45, .15f }, { 1950, 45, .14f }, { 2300, 50, .14f }, { 2700, 50, .13f }, { 3200, 55, .10f }, { 3900, 60, .07f } };
    static const std::vector<Mode> ga = {      // tight bass, even mids, sparkling upper mids/treble (Taylor GA-style)
        { 108, 14, .85f }, { 134, 15, .30f }, { 212, 18, .50f }, { 258, 20, .30f }, { 320, 22, .22f }, { 405, 24, .21f }, { 495, 26, .22f },
        { 590, 28, .24f }, { 700, 30, .24f }, { 830, 32, .25f }, { 990, 35, .27f }, { 1180, 38, .28f }, { 1400, 40, .28f }, { 1680, 42, .27f },
        { 2000, 45, .26f }, { 2400, 48, .24f }, { 2900, 50, .21f }, { 3400, 55, .18f }, { 4100, 60, .14f }, { 5000, 65, .09f } };
    static const std::vector<Mode> jumbo = {   // huge low end and bloom
        { 92, 11, 1.50f }, { 116, 13, .70f }, { 184, 16, .80f }, { 220, 18, .45f }, { 270, 20, .32f }, { 350, 24, .26f }, { 430, 26, .22f },
        { 520, 28, .20f }, { 640, 30, .18f }, { 780, 32, .17f }, { 940, 35, .16f }, { 1120, 38, .15f }, { 1350, 40, .14f }, { 1600, 42, .13f },
        { 1900, 45, .12f }, { 2300, 50, .11f }, { 2800, 52, .09f }, { 3400, 56, .06f } };
    static const std::vector<Mode> om = {      // balanced, focused, sweet
        { 112, 14, .80f }, { 140, 15, .40f }, { 220, 18, .45f }, { 268, 20, .28f }, { 335, 22, .24f }, { 420, 24, .26f }, { 510, 26, .25f },
        { 615, 28, .24f }, { 730, 30, .24f }, { 870, 33, .23f }, { 1030, 36, .22f }, { 1230, 38, .21f }, { 1460, 40, .20f }, { 1750, 42, .18f },
        { 2100, 46, .16f }, { 2500, 50, .14f }, { 3000, 55, .12f }, { 3700, 60, .08f } };
    static const std::vector<Mode> parlor = {  // small, dry, woody, mid-forward
        { 128, 15, .30f }, { 158, 16, .18f }, { 245, 18, .55f }, { 300, 20, .45f }, { 370, 22, .42f }, { 460, 24, .42f }, { 560, 26, .40f },
        { 670, 28, .38f }, { 800, 30, .36f }, { 950, 33, .32f }, { 1120, 36, .28f }, { 1330, 38, .24f }, { 1580, 40, .20f }, { 1880, 44, .17f },
        { 2250, 48, .14f }, { 2700, 52, .10f } };
    switch (body) { case 1: return ga; case 2: return jumbo; case 3: return om; case 4: return parlor; default: return dread; }
}

// Builds a body impulse response for one virtual mic.
// micPos: 0 = soundhole (boomy), 1 = 12th fret (string/top detail)
// scratch buffers are pre-allocated by the caller (no allocation on the audio thread)
struct IRScratch { std::vector<float> tail; std::vector<std::complex<float>> spec; FFT fft; };

inline void buildBodyIR (std::vector<float>& ir, IRScratch& scratch, int length, double sr, int body, float amount, float micPos, uint32_t seed)
{
    std::fill (ir.begin(), ir.begin() + length, 0.0f);
    uint32_t rng = seed;
    auto rnd = [&rng] { rng = rng * 1664525u + 1013904223u; return (float) ((rng >> 8) & 0xffff) / 65535.0f; };

    // direct string/top radiation (how much "zing" each body passes straight through)
    static const float directByBody[5] = { 1.0f, 1.45f, 0.95f, 1.2f, 1.0f };
    ir[0] = (0.55f + 0.3f * micPos) * directByBody[std::clamp (body, 0, 4)];

    // resonant modes (recursive oscillator per mode = cheap)
    for (const auto& m : bodyModes (body))
    {
        float a = m.a * amount;
        if (m.f < 160.0f)       a *= 1.45f - 0.85f * micPos;     // soundhole mic hears more air resonance
        else if (m.f > 900.0f)  a *= 0.75f + 0.55f * micPos;     // fret mic hears more top detail
        const double fJit = m.f * (1.0 + (rnd() - 0.5) * 0.02);
        const double w = 2.0 * kPiD * fJit / sr;
        const double decay = std::exp (-kPiD * fJit / (m.q * sr));
        const double ph = rnd() * 2.0 * kPiD;
        // y[n] = r^n sin(wn + ph) via a damped rotation
        double re = std::cos (ph), im = std::sin (ph);
        const double cr = std::cos (w) * decay, ci = std::sin (w) * decay;
        const double gain = a * 0.28 * w;                     // equal peak height regardless of frequency
        for (int n = 1; n < length; ++n)
        {
            const double nre = re * cr - im * ci, nim = re * ci + im * cr;
            re = nre; im = nim;
            ir[(size_t) n] += (float) (gain * im);
            if (std::abs (re) + std::abs (im) < 1e-6) break;
        }
    }

    // dense, short "woody" diffuse tail
    auto& tail = scratch.tail;
    const double tau = 0.016 * sr;
    for (int n = 0; n < length; ++n) tail[(size_t) n] = (rnd() * 2.0f - 1.0f) * (float) std::exp (-n / tau);
    Biquad hp, lp, pk;
    hp.set (design (3, sr, 350)); lp.set (design (4, sr, 7000)); pk.set (design (1, sr, 2800, 6.0, 0.8));
    for (int n = 0; n < length; ++n)
        ir[(size_t) n] += 0.05f * amount * (0.6f + 0.6f * micPos) * pk.process (lp.process (hp.process (tail[(size_t) n])));

    // gentle fade-out of the last 10%
    const int fade = length / 10;
    for (int n = length - fade; n < length; ++n) ir[(size_t) n] *= (float) (length - n) / (float) fade;

    // normalise: average log-magnitude 80 Hz .. 8 kHz = 0 dB (FFT of the IR)
    auto& X = scratch.spec;
    const int nfft = scratch.fft.size();
    for (int i = 0; i < nfft; ++i) X[(size_t) i] = { i < length ? ir[(size_t) i] : 0.0f, 0.0f };
    scratch.fft.transform (X.data(), false);
    double sumDb = 0; int count = 0;
    for (double f = 80; f < 8000; f *= 1.06)
    {
        const int bin = (int) std::lround (f / sr * nfft);
        sumDb += 20.0 * std::log10 (std::abs (X[(size_t) bin]) + 1e-9); ++count;
    }
    const float norm = (float) std::pow (10.0, -(sumDb / count) / 20.0);
    for (auto& v : ir) v *= norm;
}

//==============================================================================
class PecosEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        irLen = 1024; while (irLen < (int) (0.09 * sr)) irLen <<= 1;    // ~90 ms of body
        fft.prepare (2 * Convolver::B);
        for (auto& c : conv) c.prepare (irLen, &fft);
        irScratch.assign ((size_t) irLen, 0.0f);
        scratch.tail.assign ((size_t) irLen, 0.0f);
        scratch.fft.prepare (2 * irLen);
        scratch.spec.assign ((size_t) (2 * irLen), {});
        er.assign ((size_t) (0.1 * sr) + 8, 0.0f);
        static const float tL[6] = { 6.1f, 11.3f, 17.9f, 23.3f, 31.7f, 41.9f }, tR[6] = { 7.4f, 12.9f, 19.6f, 26.1f, 35.2f, 45.7f };
        static const float gT[6] = { 0.5f, -0.4f, 0.33f, -0.26f, 0.2f, -0.15f };
        for (int i = 0; i < 6; ++i) { erL[i] = (int) (tL[i] * 0.001 * sr); erR[i] = (int) (tR[i] * 0.001 * sr); erG[i] = gT[i]; }
        roomHpL.set (design (3, sr, 200)); roomHpR.set (design (3, sr, 200));
        roomLpL.set (design (4, sr, 5000)); roomLpR.set (design (4, sr, 5000));
        zingHp1.set (design (3, sr, 2500)); zingHp2.set (design (3, sr, 3200));
        piezoChain[0].set (design (3, sr, 70));
        piezoChain[1].set (design (1, sr, 1100, 4.5, 1.3));
        piezoChain[2].set (design (1, sr, 3200, 3.0, 2.0));
        piezoChain[3].set (design (2, sr, 7000, 4.0));
        piezoChain[4].set (design (4, sr, 12000));
        fadeStep = 1.0f / (0.04f * (float) sr);
        powerStep = 1.0f / (0.02f * (float) sr);
        compAtk = 1.0f - std::exp (-1.0f / (0.005f * (float) sr));
        compRel = 1.0f - std::exp (-1.0f / (0.12f * (float) sr));
        prepared = true;
        reset();
    }

    void reset()
    {
        for (auto& c : conv) c.reset();
        for (auto& b : pickupEq) b.clear();
        for (auto& b : piezoChain) b.clear();
        for (auto& b : toneL) b.clear();
        for (auto& b : toneR) b.clear();
        zingHp1.clear(); zingHp2.clear(); roomHpL.clear(); roomHpR.clear(); roomLpL.clear(); roomLpR.clear();
        std::fill (er.begin(), er.end(), 0.0f); erPos = 0;
        compEnv = 0; active = 0; fade = 1.0f; fading = false;
        loadedKey = -1; lastPickup = -1; lastTone[0] = lastTone[1] = lastTone[2] = -99;
        first = true;
    }

    void process (float* L, float* R, int n, const float* p) noexcept
    {
        if (! prepared) return;
        if (first) { powerGain = p[Power] > 0.5f ? 1.0f : 0.0f; }
        updateBody (p);
        updateFilters (p);
        first = false;

        const float strings = p[Strings], piezo = p[Piezo], width = p[Width] * 2.0f, room = p[Room];
        const float comp = p[Comp], mix = p[Mix], og = dbToGain (p[OutGain]);
        const bool powerOn = p[Power] > 0.5f;
        const float thrDb = -10.0f - 20.0f * comp, ratio = 1.0f + 5.0f * comp, makeup = dbToGain (comp * 7.0f);

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = R[i];
            float x = 0.5f * (inL + inR);

            // 1. remove the electric pickup's colour
            for (auto& b : pickupEq) x = b.process (x);

            // 2a. MIC path: bronze-string shimmer + body convolution (two virtual mics)
            float sh = zingHp1.process (x);
            sh = zingHp2.process (std::tanh (sh * 4.0f) * 0.25f);
            const float micIn = x + sh * strings * 1.6f;
            const int a = active, b = 1 - active;
            float mL = conv[(size_t) (a * 2)].process (micIn, true), mR = conv[(size_t) (a * 2 + 1)].process (micIn, true);
            if (fading)
            {
                const float nL = conv[(size_t) (b * 2)].process (micIn, true), nR = conv[(size_t) (b * 2 + 1)].process (micIn, true);
                mL += (nL - mL) * (1.0f - fade); mR += (nR - mR) * (1.0f - fade);
                fade -= fadeStep;
                if (fade <= 0.0f) { fade = 1.0f; fading = false; active = b; }
            }
            else
            {
                conv[(size_t) (b * 2)].process (micIn, false); conv[(size_t) (b * 2 + 1)].process (micIn, false);
            }

            // 2b. PIEZO path
            float pz = x;
            for (auto& bq : piezoChain) pz = bq.process (pz);
            pz = std::tanh (pz * 1.4f) / 1.4f;

            float l = mL * (1.0f - piezo) + pz * piezo;
            float r = mR * (1.0f - piezo) + pz * piezo;

            // 3. tone controls
            for (auto& bq : toneL) l = bq.process (l);
            for (auto& bq : toneR) r = bq.process (r);

            // 4. compressor (stereo linked)
            const float det = std::max (std::abs (l), std::abs (r));
            compEnv += (det > compEnv ? compAtk : compRel) * (det - compEnv);
            if (comp > 0.001f)
            {
                const float envDb = 20.0f * std::log10 (compEnv + 1e-9f);
                const float over = envDb - thrDb;
                const float gr = over > 0.0f ? dbToGain (-over * (1.0f - 1.0f / ratio)) : 1.0f;
                l *= gr * makeup; r *= gr * makeup;
            }

            // 5. small room
            const float mono = 0.5f * (l + r);
            er[(size_t) erPos] = mono;
            if (room > 0.001f)
            {
                float rl = 0, rr = 0;
                const int sz = (int) er.size();
                for (int k = 0; k < 6; ++k) { rl += erG[k] * er[(size_t) ((erPos - erL[k] + sz) % sz)]; rr += erG[k] * er[(size_t) ((erPos - erR[k] + sz) % sz)]; }
                l += roomLpL.process (roomHpL.process (rl)) * room * 0.8f;
                r += roomLpR.process (roomHpR.process (rr)) * room * 0.8f;
            }
            erPos = (erPos + 1) % (int) er.size();

            // 6. width
            const float m = 0.5f * (l + r), s = 0.5f * (l - r) * width;
            l = m + s; r = m - s;

            // 7. mix / output / power
            float oL = (inL + (l - inL) * mix) * og, oR = (inR + (r - inR) * mix) * og;
            oL = std::isfinite (oL) ? std::clamp (oL, -8.0f, 8.0f) : 0.0f;
            oR = std::isfinite (oR) ? std::clamp (oR, -8.0f, 8.0f) : 0.0f;
            powerGain = std::clamp (powerGain + (powerOn ? powerStep : -powerStep), 0.0f, 1.0f);
            L[i] = inL + (oL - inL) * powerGain;
            R[i] = inR + (oR - inR) * powerGain;
        }
    }

private:
    void updateBody (const float* p) noexcept
    {
        // quantise continuous controls so dragging doesn't rebuild every block
        const int body = std::clamp ((int) std::lround (p[Body]), 0, 4);
        const int amt = (int) std::lround (p[BodyAmt] * 40.0f), pos = (int) std::lround (p[MicPos] * 40.0f);
        const int key = body * 10000 + amt * 100 + pos;
        if (key == loadedKey || fading) return;

        const int target = first ? active : 1 - active;
        const float a = (float) amt / 40.0f, mp = (float) pos / 40.0f;
        buildBodyIR (irScratch, scratch, irLen, sr, body, a, mp, 0x1234u + (uint32_t) body);
        conv[(size_t) (target * 2)].setIR (irScratch.data(), irLen);
        buildBodyIR (irScratch, scratch, irLen, sr, body, a, std::min (1.0f, mp + 0.35f), 0x9876u + (uint32_t) body);
        conv[(size_t) (target * 2 + 1)].setIR (irScratch.data(), irLen);
        if (! first) { fading = true; fade = 1.0f; }
        loadedKey = key;
    }

    void updateFilters (const float* p) noexcept
    {
        const int pickup = std::clamp ((int) std::lround (p[Pickup]), 0, 3);
        if (pickup != lastPickup)
        {
            lastPickup = pickup;
            // inverse of each pickup's resonant peak / treble roll-off, minus the electric mid-hump
            static const float cfg[4][6] = {
                // peakHz  peakDb  q    shelfHz shelfDb  midDb
                { 4500, -4.0f, 1.5f, 7000,  6.0f, -2.0f },   // single coil
                { 2500, -6.0f, 1.2f, 5000,  9.0f, -3.0f },   // humbucker
                { 3500, -5.0f, 1.3f, 6000,  7.0f, -2.5f },   // P-90
                { 2000, -1.5f, 1.0f, 8000,  2.0f, -1.0f },   // active / clean
            };
            const auto* c = cfg[pickup];
            pickupEq[0].set (design (1, sr, c[0], c[1], c[2]));
            pickupEq[1].set (design (2, sr, c[3], c[4]));
            pickupEq[2].set (design (1, sr, 450, c[5], 0.8));
            pickupEq[3].set (design (3, sr, 55));
        }
        if (p[Bass] != lastTone[0] || p[Mid] != lastTone[1] || p[Treble] != lastTone[2])
        {
            lastTone[0] = p[Bass]; lastTone[1] = p[Mid]; lastTone[2] = p[Treble];
            const auto c0 = design (0, sr, 120, p[Bass]), c1 = design (1, sr, 700, p[Mid], 0.8), c2 = design (2, sr, 4500, p[Treble]);
            toneL[0].set (c0); toneL[1].set (c1); toneL[2].set (c2);
            toneR[0].set (c0); toneR[1].set (c1); toneR[2].set (c2);
        }
    }

    double sr = 48000.0;
    bool prepared = false, first = true;
    int irLen = 4096;
    FFT fft;
    std::array<Convolver, 4> conv;     // [set A: L, R], [set B: L, R]
    std::vector<float> irScratch;
    IRScratch scratch;
    int active = 0, loadedKey = -1, lastPickup = -1;
    bool fading = false;
    float fade = 1.0f, fadeStep = 0.001f;
    float lastTone[3] { -99, -99, -99 };

    std::array<Biquad, 4> pickupEq;
    std::array<Biquad, 5> piezoChain;
    std::array<Biquad, 3> toneL, toneR;
    Biquad zingHp1, zingHp2, roomHpL, roomHpR, roomLpL, roomLpR;
    std::vector<float> er; int erPos = 0; int erL[6] {}, erR[6] {}; float erG[6] {};
    float compEnv = 0, compAtk = 0.1f, compRel = 0.01f;
    float powerGain = 1.0f, powerStep = 0.001f;
};

} // namespace unclepecos
