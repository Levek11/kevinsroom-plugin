#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <complex>
#include <atomic>
#include <vector>

namespace stompbox::dsp
{

struct SmootherSettings
{
    bool on = false;
    float depthDb = 6.0f;          // 0 .. 20: the most it will cut
    float sharpness = 4.0f;        // 1 .. 10: broad harsh regions .. single ringing tones
    float focusLowHz = 100.0f;     // the range it works on (soft half-octave edges)
    float focusHighHz = 16000.0f;
    bool delta = false;            // hear only what is being removed
};

/** Smoother: a zero-latency resonance suppressor after the cab, in the
    spirit of Velour / soothe2.

    Velour itself works in the FFT domain, which needs ~43 ms of lookahead.
    StompBox adds no latency, so Smoother splits the job:
      - Detection runs on the side, on two views of the most recent audio: a
        short ~21 ms FFT for the mids and highs (quick to react) and a long
        ~85 ms FFT for the lows and low mids (fine enough to tell apart
        resonances a few Hz apart, e.g. boxy 200-500 Hz rings), crossfaded
        between 300 Hz and 1 kHz. Each runs Velour's detail-vs-baseline
        analysis (a narrow "detail" spectrum against a broad 1.5-octave
        baseline; where detail sticks out past the Selectivity threshold, the
        excess becomes a cut, capped at Depth, shaped by the Focus range),
        then attack/release smoothing. Fixed, as on Velour's defaults:
        Selectivity 4.0, attack 4 ms, release 60 ms, mix 100%.
      - The audio runs through two sets of minimum-phase bells whose cuts
        follow the detection:
          * up to 6 movable notches that lock onto the exact frequency of the
            strongest detected peaks and glide with them (surgical cuts on
            ringing notes, wherever they fall), and
          * a fixed bank of 45 bells, six per octave from 100 Hz to 16 kHz,
            for whatever is left (broad harsh regions). Overlap between
            neighbouring bells is compensated so the combined cut matches
            what the detection asked for.
        No lookahead: the output is never delayed; a cut lands a few ms after
        a sudden resonance appears, as on any analog-style dynamic EQ.
    Stereo: both sides get the same cuts (linked), so the image never moves.
    Delta plays only what is removed (input minus output). */
class Smoother
{
public:
    static constexpr double bandLoHz = 100.0;
    static constexpr int bandsPerOctave = 6;
    static constexpr int maxBands = 45;
    static constexpr int maxNotches = 6;

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        fs = sampleRate;
        // ~21 ms short window at any rate (1024 at 44.1/48 kHz); the long one is 4x.
        const int order = fs <= 50000.0 ? 10 : (fs <= 100000.0 ? 11 : 12);
        shortV.prepare (order, fs);
        longV.prepare (order + 2, fs);
        longV.active = std::min (longV.numBins, (int) (3000.0 * longV.size / fs) + 1);   // only used below 1 kHz
        hop = shortV.size / 8;
        numBins = longV.numBins;   // the merged detection lives on the long (finer) grid

        for (auto* v : { &target, &state, &residual, &crossWeight, &notchCut })
            v->assign ((size_t) numBins, 0.0f);
        for (int k = 0; k < numBins; ++k)
        {
            const double hz = k * fs / longV.size;
            auto sm = [] (double x) { x = std::clamp (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); };
            crossWeight[(size_t) k] = (float) (1.0 - sm ((std::log2 (std::max (hz, 1.0)) - std::log2 (300.0)) / (std::log2 (1000.0) - std::log2 (300.0))));
        }

        numBands = 0;
        for (int b = 0; b < maxBands; ++b)
        {
            const double f = bandLoHz * std::pow (2.0, (double) b / bandsPerOctave);
            if (f > 0.42 * fs) break;
            bandHz[(size_t) b] = f;
            numBands = b + 1;
        }
        // Which bins each band reads its target from (+-1/12 octave around it).
        for (int b = 0; b < numBands; ++b)
        {
            const double lo = bandHz[(size_t) b] * std::pow (2.0, -0.5 / bandsPerOctave);
            const double hi = bandHz[(size_t) b] * std::pow (2.0, 0.5 / bandsPerOctave);
            bandBinLo[(size_t) b] = std::clamp ((int) std::floor (lo * longV.size / fs), 1, numBins - 1);
            bandBinHi[(size_t) b] = std::clamp ((int) std::ceil (hi * longV.size / fs), bandBinLo[(size_t) b], numBins - 1);
        }

        const double frame = (double) hop / fs;
        attackCoef = (float) std::exp (-frame / (attackMs * 0.001));
        releaseCoef = (float) std::exp (-frame / (releaseMs * 0.001));
        bandSmooth = 1.0 - std::exp (-(double) subBlock / (0.002 * fs));
        notchGlide = 1.0 - std::exp (-(double) subBlock / (0.004 * fs));
        fadeStep = 1.0 / (0.02 * fs);

        lastQ = -1.0; lastFocusLo = lastFocusHi = -1.0f;
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        std::fill (state.begin(), state.end(), 0.0f);
        writePos = hopCounter = subCounter = 0;
        for (auto& b : bands) b = {};
        for (auto& n : notches) n = {};
        bandTarget.fill (0.0);
        wet = 0.0;
        for (auto& m : meterBandDb) m.store (0.0f);
        for (auto& m : meterNotchDb) m.store (0.0f);
        for (auto& m : meterSpectrumDb) m.store (-120.0f);
    }

    void setSettings (const SmootherSettings& s) noexcept { settings = s; }

    /** In place on 1 or 2 channels. */
    void process (float* const* ch, int numCh, int n) noexcept
    {
        const bool on = settings.on;
        if (! on && wet == 0.0)
            return;

        updateDetectionSettings();

        for (int i = 0; i < n; ++i)
        {
            const float x0 = ch[0][i], x1 = numCh > 1 ? ch[1][i] : x0;

            // Detection (side path)
            ring[(size_t) writePos] = 0.5f * (x0 + x1);
            writePos = (writePos + 1) & (ringSize - 1);
            if (++hopCounter == hop) { hopCounter = 0; analyseFrame(); }

            // Bells follow the detection, smoothly (no zipper noise)
            if (++subCounter >= subBlock) { subCounter = 0; updateBands(); updateNotches(); }

            wet += on ? std::min (fadeStep, 1.0 - wet) : -std::min (fadeStep, wet);

            for (int c = 0; c < numCh; ++c)
            {
                const double x = c == 0 ? x0 : x1;
                double y = x;
                for (auto& f : notches)
                {
                    if (! f.active) continue;
                    auto& z = f.z[(size_t) c];
                    // TPT state-variable bell (stays clean while its frequency glides)
                    const double v3 = y - z[1];
                    const double v1 = f.a1 * z[0] + f.a2 * v3;
                    const double v2 = z[1] + f.a2 * z[0] + f.a3 * v3;
                    z[0] = 2.0 * v1 - z[0];
                    z[1] = 2.0 * v2 - z[1];
                    y += f.m1 * v1;
                }
                for (int b = 0; b < numBands; ++b)
                {
                    auto& f = bands[(size_t) b];
                    auto& z = f.z[(size_t) c];
                    const double out = f.b0 * y + z[0];
                    z[0] = f.b1 * y - f.a1 * out + z[1];
                    z[1] = f.b2 * y - f.a2 * out;
                    y = out;
                }
                const double processed = settings.delta ? x - y : y;
                ch[c][i] = (float) (x + wet * (processed - x));
            }
        }
    }

    // --- Display (written on the audio thread, read by the UI) -------------------
    static constexpr int meterPoints = 96;   // spectrum, log-spaced 40 Hz .. 20 kHz
    std::array<std::atomic<float>, maxBands> meterBandDb {};
    std::array<std::atomic<float>, maxNotches> meterNotchDb {}, meterNotchHz {};
    std::array<std::atomic<float>, meterPoints> meterSpectrumDb {};
    int getNumBands() const noexcept { return numBands; }
    double getBandHz (int b) const noexcept { return bandHz[(size_t) b]; }
    double getQ() const noexcept { return currentQ; }
    double getNotchQ() const noexcept { return currentNotchQ; }
    double getSampleRate() const noexcept { return fs; }
    static double meterPointHz (int k) noexcept { return 40.0 * std::pow (500.0, (double) k / (meterPoints - 1)); }

    /** The filter bank's cut shape (dB, <= 0) at hz, for given band cuts (positive dB). */
    static double responseDb (double hz, const float* bandCutDb, int count, double q, double sampleRate) noexcept
    {
        double db = 0.0;
        for (int b = 0; b < count; ++b)
            if (bandCutDb[b] > 0.01f)
                db += peakDb (hz, bandLoHz * std::pow (2.0, (double) b / bandsPerOctave), q, -bandCutDb[b], sampleRate);
        return db;
    }

    /** The movable notches' cut shape (dB, <= 0) at hz. */
    static double notchResponseDb (double hz, const float* notchHz, const float* notchCutDb, int count, double q, double sampleRate) noexcept
    {
        double db = 0.0;
        for (int k = 0; k < count; ++k)
            if (notchCutDb[k] > 0.01f && notchHz[k] > 0.0f)
                db += peakDb (hz, notchHz[k], q, -notchCutDb[k], sampleRate);
        return db;
    }

    /** Sharpness -> filter Q: broad (2) .. narrow (8). */
    static double qFor (float sharpness) noexcept { return 2.0 * std::pow (4.0, (std::clamp (sharpness, 1.0f, 10.0f) - 1.0) / 9.0); }

private:
    //==============================================================================
    /** One analysis view (FFT size) with Velour's detail-vs-baseline detection. */
    struct View
    {
        int order = 10, size = 1024, numBins = 513, active = 513;   // active: bins actually analysed
        double fs = 48000.0;
        std::unique_ptr<juce::dsp::FFT> fft;
        std::vector<float> fftData, window, powerDb, lin, detailDb, envelopeDb, scratch, raw, smooth, reduction, focus, binLog2;
        std::vector<double> prefix;
        float powerNorm = 1.0f;

        void prepare (int newOrder, double rate)
        {
            order = newOrder; size = 1 << order; numBins = size / 2 + 1; fs = rate; active = numBins;
            fft = std::make_unique<juce::dsp::FFT> (order);
            fftData.assign ((size_t) size * 2, 0.0f);
            window.resize ((size_t) size);
            double wsum = 0.0;
            for (int i = 0; i < size; ++i)
            {
                window[(size_t) i] = 0.5f - 0.5f * (float) std::cos (2.0 * juce::MathConstants<double>::pi * i / size);
                wsum += window[(size_t) i];
            }
            powerNorm = (float) (1.0 / ((wsum * 0.5) * (wsum * 0.5)));
            for (auto* v : { &powerDb, &lin, &detailDb, &envelopeDb, &scratch, &raw, &smooth, &reduction, &focus, &binLog2 })
                v->assign ((size_t) numBins, 0.0f);
            prefix.assign ((size_t) numBins + 1, 0.0);
            for (int k = 0; k < numBins; ++k)
                binLog2[(size_t) k] = (float) std::log2 (std::max (1.0, k * fs / size));
        }

        void setFocus (float loHz, float hiHz)
        {
            const float lo = std::log2 (std::max (20.0f, loHz));
            const float hi = std::log2 (std::max (loHz + 1.0f, hiHz));
            const float edge = 0.5f;
            auto sm = [] (float x) { x = std::clamp (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); };
            for (int k = 0; k < numBins; ++k)
                focus[(size_t) k] = k == 0 ? 0.0f : sm ((binLog2[(size_t) k] - (lo - edge)) / edge) * sm (((hi + edge) - binLog2[(size_t) k]) / edge);
        }

        void logFrequencyAverage (const std::vector<float>& src, std::vector<float>& dst, float widthOct) noexcept
        {
            prefix[0] = 0.0;
            for (int k = 0; k < active; ++k) prefix[(size_t) k + 1] = prefix[(size_t) k] + src[(size_t) k];
            const float ratio = std::pow (2.0f, widthOct * 0.5f);
            for (int k = 0; k < active; ++k)
            {
                int lo = (int) std::floor (k / ratio), hi = (int) std::ceil (k * ratio);
                lo = std::clamp (std::min (lo, k - 1), 1, active - 1);
                hi = std::clamp (std::max (hi, k + 1), 1, active - 1);
                if (k == 0) { lo = 0; hi = 1; }
                dst[(size_t) k] = (float) ((prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (hi - lo + 1));
            }
        }

        /** FFT of the newest `size` samples of the ring, then the cut each bin asks for (dB). */
        void analyse (const std::vector<float>& ring, int ringMask, int writePos, float detailWidthOct, float thresholdDb, float depth) noexcept
        {
            const int start = writePos - size;
            for (int i = 0; i < size; ++i)
                fftData[(size_t) i] = ring[(size_t) ((start + i) & ringMask)] * window[(size_t) i];
            std::fill (fftData.begin() + size, fftData.end(), 0.0f);
            fft->performFrequencyOnlyForwardTransform (fftData.data(), true);
            for (int k = 0; k < active; ++k)
            {
                const float p = fftData[(size_t) k] * fftData[(size_t) k] * powerNorm + 1.0e-20f;
                lin[(size_t) k] = p;
                powerDb[(size_t) k] = 10.0f * std::log10 (p);
            }

            // Velour's detail-vs-baseline detection
            logFrequencyAverage (lin, detailDb, detailWidthOct);
            for (int k = 0; k < active; ++k) detailDb[(size_t) k] = 10.0f * std::log10 (detailDb[(size_t) k] + 1.0e-20f);
            logFrequencyAverage (detailDb, scratch, 1.5f);
            logFrequencyAverage (scratch, envelopeDb, 0.75f);

            const float slope = depth / 6.0f;
            for (int k = 0; k < active; ++k)
            {
                const float level = detailDb[(size_t) k];
                const float gate = std::clamp ((level + 90.0f) / 20.0f, 0.0f, 1.0f);
                const float excess = level - envelopeDb[(size_t) k] - thresholdDb;
                raw[(size_t) k] = std::clamp (excess * slope, 0.0f, depth) * gate * focus[(size_t) k];
            }
            logFrequencyAverage (raw, smooth, detailWidthOct * 0.5f);
            for (int k = 0; k < active; ++k)
                reduction[(size_t) k] = std::max (smooth[(size_t) k], raw[(size_t) k] * 0.85f);
        }

        /** Peak frequency near hz, refined by parabolic interpolation of the power spectrum. */
        double refinePeak (double hz) const noexcept
        {
            int k = (int) std::lround (hz * size / fs);
            k = std::clamp (k, 2, active - 3);
            for (int step = 0; step < 3; ++step)   // climb to the local maximum (a bin or two)
            {
                if (powerDb[(size_t) k + 1] > powerDb[(size_t) k] && k + 1 < active - 2) ++k;
                else if (powerDb[(size_t) k - 1] > powerDb[(size_t) k] && k - 1 > 1) --k;
                else break;
            }
            const double a = powerDb[(size_t) k - 1], b = powerDb[(size_t) k], c = powerDb[(size_t) k + 1];
            const double den = a - 2.0 * b + c;
            const double d = den < 0.0 ? std::clamp (0.5 * (a - c) / den, -0.5, 0.5) : 0.0;
            return (k + d) * fs / size;
        }
    };

    struct Band
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, gainDb = 0.0, setDb = 0.0;
        std::array<std::array<double, 2>, 2> z {};
    };

    struct Notch
    {
        bool active = false;
        double hz = 1000.0, targetHz = 1000.0, gainDb = 0.0, targetDb = 0.0, setHz = 0.0, setDb = 0.0;
        double a1 = 1, a2 = 0, a3 = 0, m1 = 0;
        std::array<std::array<double, 2>, 2> z {};
    };

    static void peakCoefs (double f, double q, double db, double rate, double& b0, double& b1, double& b2, double& a1, double& a2) noexcept
    {
        const double A = std::pow (10.0, db / 40.0);
        const double w = 2.0 * juce::MathConstants<double>::pi * f / rate;
        const double al = std::sin (w) / (2.0 * q), c = std::cos (w);
        const double a0 = 1.0 + al / A;
        b0 = (1.0 + al * A) / a0; b1 = -2.0 * c / a0; b2 = (1.0 - al * A) / a0;
        a1 = -2.0 * c / a0;       a2 = (1.0 - al / A) / a0;
    }

    static double peakDb (double hz, double f, double q, double db, double rate) noexcept
    {
        double b0, b1, b2, a1, a2;
        peakCoefs (f, q, db, rate, b0, b1, b2, a1, a2);
        const std::complex<double> z1 = std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * hz / rate);
        const auto h = (b0 + b1 * z1 + b2 * z1 * z1) / (1.0 + a1 * z1 + a2 * z1 * z1);
        return 20.0 * std::log10 (std::abs (h) + 1.0e-12);
    }

    /** Cheap analog bell magnitude (dB) for planning: x = f / f0. */
    static float bellDb (double x, double q, double db) noexcept
    {
        const double A = std::pow (10.0, db / 40.0);
        const double u = (1.0 - x * x) * (1.0 - x * x);
        const double num = u + (x * A / q) * (x * A / q), den = u + (x / (A * q)) * (x / (A * q));
        return (float) (10.0 * std::log10 (num / den));
    }

    void updateDetectionSettings() noexcept
    {
        const float s = std::clamp ((settings.sharpness - 1.0f) / 9.0f, 0.0f, 1.0f);
        detailWidthOct = 0.5f * std::pow (1.0f / 12.0f, s);
        thresholdDb = 1.5f + (selectivity - 1.0f) * (10.5f / 9.0f);

        const double q = qFor (settings.sharpness);
        if (q != lastQ)
        {
            lastQ = q; currentQ = q;
            // Notches: about as wide as 1.5x the detection's detail window.
            const double bw = 1.25 * detailWidthOct;
            currentNotchQ = std::clamp (1.0 / (2.0 * std::sinh (std::log (2.0) * 0.5 * bw)), 2.5, 16.0);
            // How much of a bell's cut lands on its neighbours' centres (for the
            // overlap compensation), measured on the real filter.
            const double f0 = 1000.0;
            for (int d = 1; d <= 2; ++d)
                overlap[(size_t) d - 1] = peakDb (f0 * std::pow (2.0, (double) d / bandsPerOctave), f0, q, -6.0, 48000.0) / -6.0;
            for (auto& b : bands) b.setDb = 1.0e9;   // force a coefficient update
            for (auto& n : notches) n.setDb = 1.0e9;
        }
        if (settings.focusLowHz != lastFocusLo || settings.focusHighHz != lastFocusHi)
        {
            lastFocusLo = settings.focusLowHz; lastFocusHi = settings.focusHighHz;
            shortV.setFocus (settings.focusLowHz, settings.focusHighHz);
            longV.setFocus (settings.focusLowHz, settings.focusHighHz);
        }
    }

    void analyseFrame() noexcept
    {
        const float depth = std::max (0.0f, settings.depthDb);
        shortV.analyse (ring, ringSize - 1, writePos, detailWidthOct, thresholdDb, depth);
        if ((longTurn ^= 1) != 0)   // the lows move slower: every other frame is plenty
            longV.analyse (ring, ringSize - 1, writePos, detailWidthOct, thresholdDb, depth);

        // Merge onto the long grid: long view below ~300 Hz, short above ~1 kHz.
        for (int k = 0; k < numBins; ++k)
        {
            const float pos = k * 0.25f;   // short-view bin at the same frequency
            const int i0 = std::min ((int) pos, shortV.numBins - 2);
            const float fr = pos - i0;
            const float sv = shortV.reduction[(size_t) i0] + fr * (shortV.reduction[(size_t) i0 + 1] - shortV.reduction[(size_t) i0]);
            const float w = crossWeight[(size_t) k];
            target[(size_t) k] = w > 0.0f ? w * longV.reduction[(size_t) k] + (1.0f - w) * sv : sv;

            float& st = state[(size_t) k];
            st = target[(size_t) k] + (st - target[(size_t) k]) * (target[(size_t) k] > st ? attackCoef : releaseCoef);
        }

        planNotches (depth);

        // What the notches don't cover goes to the fixed bank.
        for (int k = 0; k < numBins; ++k)
            residual[(size_t) k] = std::max (0.0f, state[(size_t) k] - notchCut[(size_t) k]);

        // Bin cuts -> band cuts, then compensate the bells' overlap so the
        // bank's combined cut matches the detection (a few Jacobi passes).
        std::array<double, maxBands> want {};
        for (int b = 0; b < numBands; ++b)
        {
            float m = 0.0f;
            for (int k = bandBinLo[(size_t) b]; k <= bandBinHi[(size_t) b]; ++k) m = std::max (m, residual[(size_t) k]);
            want[(size_t) b] = m;
        }
        std::array<double, maxBands> g = want;
        for (int pass = 0; pass < 4; ++pass)
        {
            std::array<double, maxBands> next {};
            for (int b = 0; b < numBands; ++b)
            {
                double spill = 0.0;
                for (int d = 1; d <= 2; ++d)
                {
                    if (b - d >= 0) spill += overlap[(size_t) d - 1] * g[(size_t) (b - d)];
                    if (b + d < numBands) spill += overlap[(size_t) d - 1] * g[(size_t) (b + d)];
                }
                next[(size_t) b] = std::clamp (want[(size_t) b] - spill, 0.0, (double) depth);
            }
            for (int b = 0; b < numBands; ++b) g[(size_t) b] = 0.5 * g[(size_t) b] + 0.5 * next[(size_t) b];
        }
        bandTarget = g;

        // The bank's skirts also land on the notches' peaks: take that off the
        // notches so the total cut there stays at what the detection asked for.
        for (auto& n : notches)
        {
            if (n.targetDb <= 0.0) continue;
            double bankDb = 0.0;
            for (int b = 0; b < numBands; ++b)
                if (g[(size_t) b] > 0.01)
                    bankDb -= bellDb (n.targetHz / bandHz[(size_t) b], currentQ, -g[(size_t) b]);
            n.targetDb = std::max (0.0, n.targetDb - bankDb);
        }

        // Display: the long view's finer picture below 700 Hz
        for (int k = 0; k < meterPoints; ++k)
        {
            const double hz = meterPointHz (k);
            const auto& v = hz < 700.0 ? longV : shortV;
            const int bin = std::clamp ((int) std::lround (hz * v.size / fs), 1, v.numBins - 1);
            const float prev = meterSpectrumDb[(size_t) k].load (std::memory_order_relaxed);
            const float now = v.powerDb[(size_t) bin];
            meterSpectrumDb[(size_t) k].store (now > prev ? now : prev + 0.25f * (now - prev), std::memory_order_relaxed);
        }
    }

    /** Find the strongest detected peaks, give each a movable notch (keeping
        notches on the peaks they already follow), and work out how much of
        the detection the notches cover. */
    void planNotches (float depth) noexcept
    {
        struct Cand { double hz; float db; int bin; bool used; };
        std::array<Cand, 16> cand {};
        int nc = 0;
        const double binHz = fs / longV.size;
        const int kLo = std::max (2, (int) (40.0 / binHz)), kHi = std::min (numBins - 3, (int) (0.45 * fs / binHz));
        for (int k = kLo; k <= kHi; ++k)
        {
            const float v = state[(size_t) k];
            if (v < 0.75f || v < state[(size_t) k - 1] || v <= state[(size_t) k + 1]) continue;
            // must be the highest point within +-1/12 octave
            const int span = std::max (1, (int) (k * 0.06));
            bool isMax = true;
            for (int j = std::max (1, k - span); j <= std::min (numBins - 1, k + span) && isMax; ++j)
                isMax = state[(size_t) j] <= v;
            if (! isMax) continue;
            // keep the strongest 16
            int slot = nc < 16 ? nc++ : -1;
            if (slot < 0)
            {
                int weakest = 0;
                for (int c = 1; c < 16; ++c) if (cand[(size_t) c].db < cand[(size_t) weakest].db) weakest = c;
                if (cand[(size_t) weakest].db >= v) continue;
                slot = weakest;
            }
            cand[(size_t) slot] = { k * binHz, v, k, false };
        }
        std::sort (cand.begin(), cand.begin() + nc, [] (const Cand& a, const Cand& b) { return a.db > b.db; });
        nc = std::min (nc, maxNotches);

        // Exact frequency: from the view that resolved it best.
        for (int c = 0; c < nc; ++c)
        {
            auto& cd = cand[(size_t) c];
            cd.hz = (cd.hz < 650.0 ? longV : shortV).refinePeak (cd.hz);
        }

        // Notches already following a peak keep it (within 1/8 octave).
        std::array<bool, maxNotches> taken {};
        for (int s = 0; s < maxNotches; ++s)
        {
            auto& n = notches[(size_t) s];
            if (n.targetDb <= 0.0 && n.gainDb < 0.05) continue;
            int best = -1; double bestDist = 1.0 / 8.0;
            for (int c = 0; c < nc; ++c)
            {
                const double d = std::abs (std::log2 (cand[(size_t) c].hz / n.targetHz));
                if (! cand[(size_t) c].used && d < bestDist) { best = c; bestDist = d; }
            }
            if (best >= 0)
            {
                cand[(size_t) best].used = true; taken[(size_t) s] = true;
                n.targetHz = cand[(size_t) best].hz; n.targetDb = std::min ((double) depth, (double) cand[(size_t) best].db);
            }
            else
                n.targetDb = 0.0;   // its peak is gone: fade out where it is
        }
        // New peaks take a notch that is free (faded out).
        for (int c = 0; c < nc; ++c)
        {
            if (cand[(size_t) c].used) continue;
            for (int s = 0; s < maxNotches; ++s)
            {
                auto& n = notches[(size_t) s];
                if (taken[(size_t) s] || n.gainDb > 0.05 || n.targetDb > 0.0) continue;
                n.hz = n.targetHz = cand[(size_t) c].hz;   // silent, so it can jump straight there
                n.targetDb = std::min ((double) depth, (double) cand[(size_t) c].db);
                n.setHz = 0.0;
                taken[(size_t) s] = true;
                cand[(size_t) c].used = true;
                break;
            }
        }

        // How much of the detection the notches will take care of.
        std::fill (notchCut.begin(), notchCut.end(), 0.0f);
        for (auto& n : notches)
        {
            const double cut = std::max (n.targetDb, 0.0);
            if (cut < 0.05) continue;
            const int k0 = std::max (1, (int) (n.targetHz * 0.5 / binHz)), k1 = std::min (numBins - 1, (int) (n.targetHz * 2.0 / binHz) + 1);
            for (int k = k0; k <= k1; ++k)
                notchCut[(size_t) k] -= bellDb (k * binHz / n.targetHz, currentNotchQ, -cut);
        }
    }

    void updateBands() noexcept
    {
        for (int b = 0; b < numBands; ++b)
        {
            auto& f = bands[(size_t) b];
            f.gainDb += (bandTarget[(size_t) b] - f.gainDb) * bandSmooth;
            if (std::abs (f.gainDb - f.setDb) > 0.02)
            {
                f.setDb = f.gainDb;
                if (f.gainDb < 0.005)
                    { f.b0 = 1.0; f.b1 = f.b2 = f.a1 = f.a2 = 0.0; }
                else
                    peakCoefs (bandHz[(size_t) b], currentQ, -f.gainDb, fs, f.b0, f.b1, f.b2, f.a1, f.a2);
            }
            meterBandDb[(size_t) b].store ((float) (f.gainDb * wet), std::memory_order_relaxed);
        }
    }

    void updateNotches() noexcept
    {
        for (int s = 0; s < maxNotches; ++s)
        {
            auto& n = notches[(size_t) s];
            n.gainDb += (n.targetDb - n.gainDb) * bandSmooth;
            n.hz *= std::pow (n.targetHz / n.hz, notchGlide);   // glide in log frequency

            if (n.gainDb < 0.005 && n.targetDb <= 0.0)
            {
                if (n.active) { n.active = false; n.z = {}; n.gainDb = 0.0; }
            }
            else if (std::abs (n.gainDb - n.setDb) > 0.02 || std::abs (n.hz - n.setHz) > n.hz * 0.0005)
            {
                n.active = true;
                n.setDb = n.gainDb; n.setHz = n.hz;
                const double A = std::pow (10.0, -n.gainDb / 40.0);
                const double g = std::tan (juce::MathConstants<double>::pi * std::min (n.hz, 0.45 * fs) / fs);
                const double k = 1.0 / (currentNotchQ * A);
                n.a1 = 1.0 / (1.0 + g * (g + k)); n.a2 = g * n.a1; n.a3 = g * n.a2;
                n.m1 = k * (A * A - 1.0);
            }
            meterNotchDb[(size_t) s].store ((float) (n.active ? n.gainDb * wet : 0.0), std::memory_order_relaxed);
            meterNotchHz[(size_t) s].store ((float) n.hz, std::memory_order_relaxed);
        }
    }

    static constexpr int subBlock = 16;
    static constexpr int ringSize = 1 << 15;   // holds the long view at up to 192 kHz
    // Fixed (not on the panel): Velour's defaults
    static constexpr float selectivity = 4.0f;
    static constexpr double attackMs = 4.0, releaseMs = 60.0;

    SmootherSettings settings;
    double fs = 48000.0;
    View shortV, longV;
    int hop = 128, numBins = 2049, numBands = 0;
    int writePos = 0, hopCounter = 0, subCounter = 0, longTurn = 0;
    std::vector<float> ring = std::vector<float> ((size_t) ringSize, 0.0f);
    std::vector<float> target, state, residual, crossWeight, notchCut;
    float detailWidthOct = 0.2f, thresholdDb = 5.0f, attackCoef = 0.5f, releaseCoef = 0.9f;
    float lastFocusLo = -1.0f, lastFocusHi = -1.0f;
    double lastQ = -1.0, currentQ = 3.0, currentNotchQ = 4.0, bandSmooth = 0.1, notchGlide = 0.1, wet = 0.0, fadeStep = 0.001;
    std::array<double, 2> overlap {};
    std::array<double, maxBands> bandHz {}, bandTarget {};
    std::array<int, maxBands> bandBinLo {}, bandBinHi {};
    std::array<Band, maxBands> bands {};
    std::array<Notch, maxNotches> notches {};
};

} // namespace stompbox::dsp
