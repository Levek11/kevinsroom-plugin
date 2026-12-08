#pragma once

// Smoother (post-cab resonance suppressor) tests. Included from DspTest.cpp,
// which provides check().

#include "dsp/Smoother.h"

namespace smoothertests
{
using stompbox::dsp::Smoother;
using stompbox::dsp::SmootherSettings;

/** Pinkish noise (-3 dB/oct) plus an optional ringing resonance at hz. */
inline std::vector<float> testSignal (double fs, int n, double resHz, double resLevel, unsigned seed = 1)
{
    std::vector<float> x ((size_t) n);
    juce::Random rnd ((juce::int64) seed);
    double b0 = 0, b1 = 0, b2 = 0;
    for (int i = 0; i < n; ++i)
    {
        const double w = rnd.nextFloat() * 2.0 - 1.0;   // Paul Kellet's economy pink filter
        b0 = 0.99765 * b0 + w * 0.0990460;
        b1 = 0.96300 * b1 + w * 0.2965164;
        b2 = 0.57000 * b2 + w * 1.0526913;
        double v = 0.06 * (b0 + b1 + b2 + w * 0.1848);
        if (resHz > 0.0) v += resLevel * std::sin (2.0 * juce::MathConstants<double>::pi * resHz * i / fs);
        x[(size_t) i] = (float) v;
    }
    return x;
}

inline void run (Smoother& s, std::vector<float>& l, std::vector<float>& r, int numCh = 2)
{
    for (size_t i = 0; i < l.size(); i += 256)
    {
        float* ch[2] = { l.data() + i, r.data() + i };
        s.process (ch, numCh, (int) std::min<size_t> (256, l.size() - i));
    }
}

/** Energy (dB) of x - y in a 1/6-octave band around hz, measured over [a, b). */
inline double bandDb (const std::vector<float>& x, int a, int b, double hz, double fs)
{
    // Goertzel at hz, Hann windowed
    const double w = 2.0 * juce::MathConstants<double>::pi * hz / fs, c = 2.0 * std::cos (w);
    double s1 = 0, s2 = 0;
    for (int i = a; i < b; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * (i - a) / (b - a));
        const double s0 = x[(size_t) i] * win + c * s1 - s2; s2 = s1; s1 = s0;
    }
    return 10.0 * std::log10 (s1 * s1 + s2 * s2 - c * s1 * s2 + 1e-30);
}

template <typename Check>
inline void run (Check check)
{
    std::cout << "\nSmoother (after the cab)\n";
    const double fs = 48000.0;
    const int n = (int) (fs * 2.0);

    // Off = bit-exact pass-through
    {
        Smoother s; s.prepare (fs, 256);
        auto l = testSignal (fs, n, 3000.0, 0.2), r = l, ref = l;
        run (s, l, r);
        check (l == ref && r == ref, "Smoother: off = untouched");
    }

    SmootherSettings on; on.on = true;   // defaults: depth 6, sharpness 4, focus 100 Hz-16 kHz

    // A ringing 3 kHz resonance gets cut; the rest of the tone barely moves.
    {
        Smoother s; s.prepare (fs, 256); s.setSettings (on);
        auto l = testSignal (fs, n, 3000.0, 0.25), r = l, dry = l;
        run (s, l, r);
        const int a = n / 2, b = n;
        const double res = bandDb (l, a, b, 3000.0, fs) - bandDb (dry, a, b, 3000.0, fs);
        double worstElse = 0.0;
        for (double hz : { 500.0, 1200.0, 1800.0, 5000.0, 7000.0 })
            worstElse = std::max (worstElse, std::abs (bandDb (l, a, b, hz, fs) - bandDb (dry, a, b, hz, fs)));
        std::cout << "    3 kHz resonance: " << juce::String (res, 1) << " dB (depth 6); elsewhere worst change "
                  << juce::String (worstElse, 1) << " dB\n";
        check (res < -4.0 && res > -8.0, "Smoother: cuts a ringing resonance by about the DEPTH setting");
        check (worstElse < 1.5, "Smoother: leaves the rest of the tone alone");
    }

    // Nothing harsh (plain pink noise): almost nothing happens.
    {
        Smoother s; s.prepare (fs, 256); s.setSettings (on);
        auto l = testSignal (fs, n, 0.0, 0.0, 7), r = l, dry = l;
        run (s, l, r);
        double err = 0, ref = 0;
        for (int i = n / 2; i < n; ++i) { err += std::pow (l[(size_t) i] - dry[(size_t) i], 2.0); ref += std::pow (dry[(size_t) i], 2.0); }
        const double changeDb = 10.0 * std::log10 (err / ref + 1e-30);
        check (changeDb < -20.0, "Smoother: a smooth spectrum passes nearly untouched (difference "
               + juce::String (changeDb, 1) + " dB below the signal)");
    }

    // Outside the focus range: untouched.
    {
        auto narrow = on; narrow.focusLowHz = 1000.0f; narrow.focusHighHz = 8000.0f;
        Smoother s; s.prepare (fs, 256); s.setSettings (narrow);
        auto l = testSignal (fs, n, 350.0, 0.25), r = l, dry = l;
        run (s, l, r);
        const double res = bandDb (l, n / 2, n, 350.0, fs) - bandDb (dry, n / 2, n, 350.0, fs);
        check (std::abs (res) < 0.5, "Smoother: a resonance outside FOCUS (350 Hz) is left alone ("
               + juce::String (res, 2) + " dB)");
    }

    // Zero latency: an impulse comes out at sample 0.
    {
        Smoother s; s.prepare (fs, 256); s.setSettings (on);
        auto l = testSignal (fs, n, 3000.0, 0.25), r = l;
        run (s, l, r);   // let it settle into cutting
        std::vector<float> a (4096, 0.0f), b (4096, 0.0f);
        a[0] = b[0] = 1.0f;
        float* ch[2] = { a.data(), b.data() };
        s.process (ch, 2, 4096);
        int peak = 0;
        for (int i = 1; i < 4096; ++i) if (std::abs (a[(size_t) i]) > std::abs (a[(size_t) peak])) peak = i;
        check (peak == 0, "Smoother: zero latency (impulse peak at sample " + juce::String (peak) + ")");
    }

    // Reaction time: a resonance that starts suddenly is mostly cut within ~25 ms.
    {
        Smoother s; s.prepare (fs, 256); s.setSettings (on);
        auto quiet = testSignal (fs, n, 0.0, 0.0, 3);
        auto withRes = testSignal (fs, n, 3000.0, 0.25, 3);
        const int onset = n / 2;
        std::vector<float> l ((size_t) n), r;
        for (int i = 0; i < n; ++i) l[(size_t) i] = i < onset ? quiet[(size_t) i] : withRes[(size_t) i];
        r = l; auto dry = l;
        run (s, l, r);
        const int w = (int) (0.010 * fs);
        auto cutAt = [&] (double ms)
        {
            const int a = onset + (int) (ms * 0.001 * fs);
            return bandDb (l, a, a + w, 3000.0, fs) - bandDb (dry, a, a + w, 3000.0, fs);
        };
        const double c10 = cutAt (5.0), c25 = cutAt (25.0), c100 = cutAt (100.0);
        std::cout << "    reaction to a sudden resonance: " << juce::String (c10, 1) << " dB at 5-15 ms, "
                  << juce::String (c25, 1) << " dB at 25-35 ms, " << juce::String (c100, 1) << " dB at 100 ms\n";
        check (c25 < 0.7 * c100, "Smoother: catches a sudden resonance within ~25 ms");
    }

    // Delta: what's removed + what's left = the input, exactly.
    {
        Smoother s1, s2; s1.prepare (fs, 256); s2.prepare (fs, 256);
        auto del = on; del.delta = true;
        s1.setSettings (on); s2.setSettings (del);
        auto l1 = testSignal (fs, n, 3000.0, 0.25), r1 = l1, l2 = l1, r2 = l1, dry = l1;
        run (s1, l1, r1); run (s2, l2, r2);
        double worst = 0;
        for (int i = (int) (0.05 * fs); i < n; ++i) worst = std::max (worst, (double) std::abs (l1[(size_t) i] + l2[(size_t) i] - dry[(size_t) i]));
        check (worst < 1e-5, "Smoother: DELTA plays exactly what's removed");
    }

    // Stereo linked; stable at extremes.
    {
        Smoother s; s.prepare (fs, 256);
        auto ex = on; ex.depthDb = 20.0f; ex.sharpness = 10.0f; ex.focusLowHz = 100.0f; ex.focusHighHz = 16000.0f;
        s.setSettings (ex);
        auto l = testSignal (fs, n, 2500.0, 0.6), r = testSignal (fs, n, 4100.0, 0.6, 9);
        auto l0 = l, r0 = r;
        run (s, l, r);
        bool finite = true; float pk = 0;
        for (int i = 0; i < n; ++i) { finite = finite && std::isfinite (l[(size_t) i]) && std::isfinite (r[(size_t) i]); pk = std::max (pk, std::abs (l[(size_t) i])); }
        // Linked: both sides cut at both resonances
        const double lAt4k = bandDb (l, n / 2, n, 4100.0, fs) - bandDb (l0, n / 2, n, 4100.0, fs);
        const double rAt2k = bandDb (r, n / 2, n, 2500.0, fs) - bandDb (r0, n / 2, n, 2500.0, fs);
        check (finite && pk < 2.0f, "Smoother: stable at full depth and sharpness");
        check (lAt4k < -3.0 && rAt2k < -3.0, "Smoother: stereo linked (both sides get the same cuts)");
    }

    // Precision: a ring that falls between two of the fixed bells (3.3 kHz,
    // between 3175 and 3564 Hz) is cut on the spot, not smeared over a wide area.
    {
        Smoother s; s.prepare (fs, 256); s.setSettings (on);
        auto l = testSignal (fs, n, 3330.0, 0.25, 5), r = l, dry = l;
        run (s, l, r);
        const int a = n / 2, b = n;
        const double res = bandDb (l, a, b, 3330.0, fs) - bandDb (dry, a, b, 3330.0, fs);
        double side = 0.0;
        for (double hz : { 3330.0 / std::pow (2.0, 1.0 / 3.0), 3330.0 * std::pow (2.0, 1.0 / 3.0) })
            side = std::min (side, bandDb (l, a, b, hz, fs) - bandDb (dry, a, b, hz, fs));
        std::cout << "    3.33 kHz ring (between bells): " << juce::String (res, 1) << " dB on it, "
                  << juce::String (side, 1) << " dB a third of an octave away\n";
        check (res < -4.0 && side > -3.0, "Smoother: cuts a ring between the fixed bells precisely");
    }

    // Low mids: a boxy 240 Hz ring is found (the long analysis) and cut,
    // without hollowing out 170 Hz or 340 Hz.
    {
        Smoother s; s.prepare (fs, 256); s.setSettings (on);
        auto l = testSignal (fs, n, 240.0, 0.25, 11), r = l, dry = l;
        run (s, l, r);
        const int a = n / 2, b = n;
        const double res = bandDb (l, a, b, 240.0, fs) - bandDb (dry, a, b, 240.0, fs);
        const double side = std::min (bandDb (l, a, b, 170.0, fs) - bandDb (dry, a, b, 170.0, fs),
                                      bandDb (l, a, b, 340.0, fs) - bandDb (dry, a, b, 340.0, fs));
        std::cout << "    240 Hz ring: " << juce::String (res, 1) << " dB on it, " << juce::String (side, 1) << " dB half an octave away\n";
        check (res < -4.0 && side > -2.0, "Smoother: catches a boxy low-mid ring precisely");
    }

    // A ring that glides (vibrato) is followed without clicks or blow-ups.
    {
        Smoother s; s.prepare (fs, 256); s.setSettings (on);
        auto l = testSignal (fs, n, 0.0, 0.0, 13);
        double ph = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double hz = 2000.0 * std::pow (2.0, 0.08 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.0 * i / fs));
            ph += 2.0 * juce::MathConstants<double>::pi * hz / fs;
            l[(size_t) i] += (float) (0.25 * std::sin (ph));
        }
        auto r = l, dry = l;
        run (s, l, r);
        bool ok = true; double worstStep = 0.0;
        for (int i = 1; i < n; ++i)
        {
            ok = ok && std::isfinite (l[(size_t) i]);
            worstStep = std::max (worstStep, (double) std::abs ((l[(size_t) i] - dry[(size_t) i]) - (l[(size_t) i - 1] - dry[(size_t) i - 1])));
        }
        check (ok && worstStep < 0.1, "Smoother: follows a gliding ring smoothly (largest step in the cut "
               + juce::String (worstStep, 3) + ")");
    }

    // Other sample rates: still catches the ring, stays clean.
    for (double rate : { 44100.0, 96000.0, 192000.0 })
    {
        Smoother s; s.prepare (rate, 256); s.setSettings (on);
        const int m = (int) (rate * 1.5);
        auto l = testSignal (rate, m, 3330.0, 0.25, 21), r = l, dry = l;
        run (s, l, r);
        bool finite = true;
        for (auto v : l) finite = finite && std::isfinite (v);
        const double res = bandDb (l, m / 2, m, 3330.0, rate) - bandDb (dry, m / 2, m, 3330.0, rate);
        check (finite && res < -4.0, "Smoother at " + juce::String (rate / 1000.0, 1) + " kHz: works (" + juce::String (res, 1) + " dB on the ring)");
    }

    // CPU
    {
        Smoother s; s.prepare (fs, 256); s.setSettings (on);
        auto l = testSignal (fs, n, 3000.0, 0.25), r = l;
        const auto t0 = juce::Time::getHighResolutionTicks();
        run (s, l, r);
        const double load = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0) / (n / fs);
        std::cout << "    Smoother CPU: " << juce::String (load * 100.0, 2) << "% of one core\n";
    }
}
} // namespace smoothertests
