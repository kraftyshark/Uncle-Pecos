// Offline tests for Uncle Pecos
#include "dsp/PecosEngine.h"
#include <chrono>
#include <cstdio>
#include <random>
#if defined(__SSE__) || defined(_M_X64) || defined(_M_IX86)
 #include <xmmintrin.h>
 #define UP_HAS_SSE 1
#endif
using namespace unclepecos;

static std::vector<float> defaults() { std::vector<float> p (NumParams); for (int i = 0; i < NumParams; ++i) p[(size_t) i] = spec (i).def; return p; }

static double bandDb (const std::vector<float>& ir, double sr, double f)
{
    std::complex<double> h = 0; const double w = 2 * kPiD * f / sr;
    for (size_t n = 0; n < ir.size(); ++n) h += (double) ir[n] * std::polar (1.0, -w * (double) n);
    return 20 * std::log10 (std::abs (h) + 1e-12);
}

int main()
{
   #ifdef UP_HAS_SSE
    _mm_setcsr (_mm_getcsr() | 0x8040);
   #endif
    int fails = 0; const double sr = 48000;
    std::mt19937 rng (9); std::uniform_real_distribution<float> u (-1, 1);

    // 1. convolver == direct convolution, zero latency
    {
        FFT fft; fft.prepare (2 * Convolver::B);
        Convolver c; c.prepare (4096, &fft);
        std::vector<float> h (3000); for (auto& v : h) v = u (rng) * 0.1f;
        c.setIR (h.data(), (int) h.size());
        std::vector<float> x (20000); for (auto& v : x) v = u (rng);
        double maxErr = 0;
        for (size_t n = 0; n < x.size(); ++n)
        {
            const float y = c.process (x[n], true);
            double ref = 0; for (size_t k = 0; k < h.size() && k <= n; ++k) ref += (double) h[k] * x[n - k];
            if (n % 7 == 0) maxErr = std::max (maxErr, std::abs (ref - y));
        }
        std::printf ("convolver vs direct: max error %.2e %s (zero latency: output aligned sample-for-sample)\n", maxErr, maxErr < 1e-3 ? "ok" : "FAIL");
        if (maxErr > 1e-3) ++fails;
    }

    // 2. body voicings
    {
        IRScratch sc; std::vector<float> ir (4096);
        sc.tail.assign (4096, 0.0f); sc.fft.prepare (8192); sc.spec.assign (8192, {});
        const char* names[5] = { "Dreadnought", "Grand Aud.", "Jumbo", "OM", "Parlor" };
        std::printf ("\nbody response (dB):    100Hz  200Hz  400Hz  800Hz   2kHz   4kHz\n");
        double low[5], high[5];
        for (int b = 0; b < 5; ++b)
        {
            auto t0 = std::chrono::steady_clock::now();
            buildBodyIR (ir, sc, 4096, sr, b, 0.75f, 0.45f, 0x1234u + (uint32_t) b);
            const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
            double d[6]; int i = 0;
            for (double f : { 100.0, 200.0, 400.0, 800.0, 2000.0, 4000.0 }) d[i++] = bandDb (ir, sr, f);
            low[b] = d[0]; high[b] = d[4] + d[5];
            std::printf ("  %-12s       %5.1f  %5.1f  %5.1f  %5.1f  %5.1f  %5.1f   (built in %.2f ms)\n", names[b], d[0], d[1], d[2], d[3], d[4], d[5], ms);
            bool finite = true; for (float v : ir) finite &= std::isfinite (v);
            if (! finite) ++fails;
        }
        const bool voiced = low[0] > low[1] && low[2] > low[4] && high[1] > high[0];
        std::printf ("  dreadnought bassier than GA: %s, GA brighter than dreadnought: %s, jumbo bassier than parlor: %s\n",
                     low[0] > low[1] ? "yes" : "NO", high[1] > high[0] ? "yes" : "NO", low[2] > low[4] ? "yes" : "NO");
        if (! voiced) ++fails;
    }

    // 3. full engine: stability, all bodies/pickups, latency 0, power bypass, CPU
    {
        PecosEngine e; e.prepare (sr); auto p = defaults();
        std::vector<float> L (256), R (256); bool finite = true; float mx = 0;
        std::uniform_real_distribution<float> u01 (0, 1);
        auto t0 = std::chrono::steady_clock::now();
        const int blocks = (int) (sr * 20 / 256);
        for (int b = 0; b < blocks; ++b)
        {
            if (b % 300 == 0)
                for (int i = 0; i < NumParams; ++i) { const auto& s = spec (i); float v = s.min + (s.max - s.min) * u01 (rng); if (s.kind == Kind::Choice || s.kind == Kind::Toggle) v = std::round (v); p[(size_t) i] = v; }
            p[Power] = 1; p[OutGain] = 0;
            for (int i = 0; i < 256; ++i) { const double t = (b * 256 + i) / sr; float x = 0.3f * (float) (std::sin (2 * kPiD * 110 * t) + 0.5 * std::sin (2 * kPiD * 220 * t)) * (float) std::exp (-std::fmod (t, 1.0) * 3); L[(size_t) i] = R[(size_t) i] = x; }
            e.process (L.data(), R.data(), 256, p.data());
            for (int i = 0; i < 256; ++i) { finite &= std::isfinite (L[(size_t) i]) && std::isfinite (R[(size_t) i]); mx = std::max (mx, std::abs (L[(size_t) i])); }
        }
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("\nengine 20 s with random settings: max %.2f %s, CPU %.1f%% of one core\n", mx, finite ? "ok" : "NAN", 100 * s / 20);
        if (! finite || mx > 6) ++fails;

        // impulse: output starts at sample 0 (zero latency)
        PecosEngine e2; e2.prepare (sr); auto p2 = defaults(); p2[Room] = 0; p2[Comp] = 0;
        std::vector<float> l2 (512, 0.0f), r2 (512, 0.0f); l2[0] = r2[0] = 1.0f;
        e2.process (l2.data(), r2.data(), 512, p2.data());
        int first = -1; for (int i = 0; i < 512; ++i) if (std::abs (l2[(size_t) i]) > 1e-4f) { first = i; break; }
        std::printf ("impulse response starts at sample %d (0 = zero latency) %s\n", first, first == 0 ? "ok" : "FAIL");
        if (first != 0) ++fails;

        PecosEngine e3; e3.prepare (sr); auto p3 = defaults(); p3[Power] = 0;
        std::vector<float> l3 (4096), r3 (4096); for (int i = 0; i < 4096; ++i) l3[(size_t) i] = r3[(size_t) i] = u (rng);
        auto ref = l3; e3.process (l3.data(), r3.data(), 4096, p3.data());
        double d = 0; for (int i = 0; i < 4096; ++i) d = std::max (d, (double) std::abs (l3[(size_t) i] - ref[(size_t) i]));
        std::printf ("power off diff %.1e\n", d); if (d > 1e-6) ++fails;
    }
    std::printf ("\n%s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails ? 1 : 0;
}
