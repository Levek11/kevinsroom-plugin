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
    float focusLowHz = 1000.0f;    // the range it works on (soft half-octave edges)
    float focusHighHz = 8000.0f;
    bool delta = false;            // hear only what is being removed
};

/** Smoother: a zero-latency resonance suppressor after the cab, in the
    spirit of Velour / soothe2.

    Velour itself works in the FFT domain, which needs ~43 ms of lookahead.
    StompBox adds no latency, so Smoother splits the job:
      - Detection runs on the side, on the most recent ~21 ms of audio: an FFT
        (Hann, 87.5% overlap), Velour's detail-vs-baseline analysis (a narrow
        "detail" spectrum against a broad 1.5-octave baseline; where detail
        sticks out past the Selectivity threshold, the excess becomes a cut,
        capped at Depth, shaped by the Focus range) and attack/release
        smoothing. Fixed, as on Velour's defaults: Selectivity 4.0, attack
        4 ms, release 60 ms, mix 100%.
      - The audio itself runs through a bank of 45 minimum-phase peaking
        filters, six per octave from 100 Hz to 16 kHz, whose cuts follow the
        detection. Overlap between neighbouring bells is compensated so the
        combined cut matches what the detection asked for. No lookahead: the
        output is never delayed; a cut lands a few ms after a sudden
        resonance appears, as on any analog-style dynamic EQ.
    Stereo: both sides get the same cuts (linked), so the image never moves.
    Delta plays only what is removed (input minus output). */
class Smoother
{
public:
    static constexpr double bandLoHz = 100.0;
    static constexpr int bandsPerOctave = 6;
    static constexpr int maxBands = 45;

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        fs = sampleRate;
        // ~21 ms analysis window at any rate: 1024 at 44.1/48 kHz.
        fftOrder = fs <= 50000.0 ? 10 : (fs <= 100000.0 ? 11 : 12);
        fftSize = 1 << fftOrder;
        hop = fftSize / 8;
        numBins = fftSize / 2 + 1;
        fft = std::make_unique<juce::dsp::FFT> (fftOrder);
        fftData.assign ((size_t) fftSize * 2, 0.0f);
        ring.assign ((size_t) fftSize, 0.0f);
        window.resize ((size_t) fftSize);
        double wsum = 0.0;
        for (int i = 0; i < fftSize; ++i)
        {
            window[(size_t) i] = 0.5f - 0.5f * (float) std::cos (2.0 * juce::MathConstants<double>::pi * i / fftSize);
            wsum += window[(size_t) i];
        }
        powerNorm = (float) (1.0 / ((wsum * 0.5) * (wsum * 0.5)));

        for (auto* v : { &powerDb, &detailDb, &envelopeDb, &scratch, &rawReduction, &smoothReduction, &state, &focusWeight, &binLog2 })
            v->assign ((size_t) numBins, 0.0f);
        prefix.assign ((size_t) numBins + 1, 0.0);
        for (int k = 0; k < numBins; ++k)
            binLog2[(size_t) k] = (float) std::log2 (std::max (1.0, k * fs / fftSize));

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
            bandBinLo[(size_t) b] = std::clamp ((int) std::floor (lo * fftSize / fs), 1, numBins - 1);
            bandBinHi[(size_t) b] = std::clamp ((int) std::ceil (hi * fftSize / fs), bandBinLo[(size_t) b], numBins - 1);
        }

        const double frame = (double) hop / fs;
        attackCoef = (float) std::exp (-frame / (attackMs * 0.001));
        releaseCoef = (float) std::exp (-frame / (releaseMs * 0.001));
        bandSmooth = 1.0 - std::exp (-(double) subBlock / (0.002 * fs));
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
        bandTarget.fill (0.0);
        wet = 0.0;
        for (auto& m : meterBandDb) m.store (0.0f);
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
            writePos = (writePos + 1) & (fftSize - 1);
            if (++hopCounter == hop) { hopCounter = 0; analyseFrame(); }

            // Band gains follow the detection, smoothly (no zipper noise)
            if (++subCounter >= subBlock) { subCounter = 0; updateBands(); }

            wet += on ? std::min (fadeStep, 1.0 - wet) : -std::min (fadeStep, wet);

            for (int c = 0; c < numCh; ++c)
            {
                const double x = c == 0 ? x0 : x1;
                double y = x;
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
    std::array<std::atomic<float>, meterPoints> meterSpectrumDb {};
    int getNumBands() const noexcept { return numBands; }
    double getBandHz (int b) const noexcept { return bandHz[(size_t) b]; }
    double getQ() const noexcept { return currentQ; }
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

    /** Sharpness -> filter Q: broad (2) .. narrow (8). */
    static double qFor (float sharpness) noexcept { return 2.0 * std::pow (4.0, (std::clamp (sharpness, 1.0f, 10.0f) - 1.0) / 9.0); }

private:
    struct Band
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, gainDb = 0.0, setDb = 0.0;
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

    void updateDetectionSettings() noexcept
    {
        const float s = std::clamp ((settings.sharpness - 1.0f) / 9.0f, 0.0f, 1.0f);
        detailWidthOct = 0.5f * std::pow (1.0f / 12.0f, s);
        thresholdDb = 1.5f + (selectivity - 1.0f) * (10.5f / 9.0f);

        const double q = qFor (settings.sharpness);
        if (q != lastQ)
        {
            lastQ = q; currentQ = q;
            // How much of a bell's cut lands on its neighbours' centres (for the
            // overlap compensation), measured on the real filter.
            const double f0 = 1000.0;
            for (int d = 1; d <= 2; ++d)
                overlap[(size_t) d - 1] = peakDb (f0 * std::pow (2.0, (double) d / bandsPerOctave), f0, q, -6.0, 48000.0) / -6.0;
            for (auto& b : bands) b.setDb = 1.0e9;   // force a coefficient update
        }
        if (settings.focusLowHz != lastFocusLo || settings.focusHighHz != lastFocusHi)
        {
            lastFocusLo = settings.focusLowHz; lastFocusHi = settings.focusHighHz;
            const float lo = std::log2 (std::max (20.0f, settings.focusLowHz));
            const float hi = std::log2 (std::max (settings.focusLowHz + 1.0f, settings.focusHighHz));
            const float edge = 0.5f;
            auto sm = [] (float x) { x = std::clamp (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); };
            for (int k = 0; k < numBins; ++k)
                focusWeight[(size_t) k] = k == 0 ? 0.0f : sm ((binLog2[(size_t) k] - (lo - edge)) / edge) * sm (((hi + edge) - binLog2[(size_t) k]) / edge);
        }
    }

    void logFrequencyAverage (const std::vector<float>& src, std::vector<float>& dst, float widthOct) noexcept
    {
        prefix[0] = 0.0;
        for (int k = 0; k < numBins; ++k) prefix[(size_t) k + 1] = prefix[(size_t) k] + src[(size_t) k];
        const float ratio = std::pow (2.0f, widthOct * 0.5f);
        for (int k = 0; k < numBins; ++k)
        {
            int lo = (int) std::floor (k / ratio), hi = (int) std::ceil (k * ratio);
            lo = std::clamp (std::min (lo, k - 1), 1, numBins - 1);
            hi = std::clamp (std::max (hi, k + 1), 1, numBins - 1);
            if (k == 0) { lo = 0; hi = 1; }
            dst[(size_t) k] = (float) ((prefix[(size_t) hi + 1] - prefix[(size_t) lo]) / (hi - lo + 1));
        }
    }

    void analyseFrame() noexcept
    {
        for (int i = 0; i < fftSize; ++i)
            fftData[(size_t) i] = ring[(size_t) ((writePos + i) & (fftSize - 1))] * window[(size_t) i];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
        fft->performFrequencyOnlyForwardTransform (fftData.data(), true);
        for (int k = 0; k < numBins; ++k)
            powerDb[(size_t) k] = 10.0f * std::log10 (fftData[(size_t) k] * fftData[(size_t) k] * powerNorm + 1.0e-20f);

        // Velour's detail-vs-baseline detection
        for (int k = 0; k < numBins; ++k) scratch[(size_t) k] = std::pow (10.0f, powerDb[(size_t) k] * 0.1f);
        logFrequencyAverage (scratch, detailDb, detailWidthOct);
        for (int k = 0; k < numBins; ++k) detailDb[(size_t) k] = 10.0f * std::log10 (detailDb[(size_t) k] + 1.0e-20f);
        logFrequencyAverage (detailDb, scratch, 1.5f);
        logFrequencyAverage (scratch, envelopeDb, 0.75f);

        const float depth = std::max (0.0f, settings.depthDb), slope = depth / 6.0f;
        for (int k = 0; k < numBins; ++k)
        {
            const float level = detailDb[(size_t) k];
            const float gate = std::clamp ((level + 90.0f) / 20.0f, 0.0f, 1.0f);
            const float excess = level - envelopeDb[(size_t) k] - thresholdDb;
            rawReduction[(size_t) k] = std::clamp (excess * slope, 0.0f, depth) * gate * focusWeight[(size_t) k];
        }
        logFrequencyAverage (rawReduction, smoothReduction, detailWidthOct * 0.5f);
        for (int k = 0; k < numBins; ++k)
        {
            const float target = std::max (smoothReduction[(size_t) k], rawReduction[(size_t) k] * 0.85f);
            float& st = state[(size_t) k];
            st = target + (st - target) * (target > st ? attackCoef : releaseCoef);
        }

        // Bin cuts -> band cuts, then compensate the bells' overlap so the
        // bank's combined cut matches the detection (a few Jacobi passes).
        std::array<double, maxBands> want {};
        for (int b = 0; b < numBands; ++b)
        {
            float m = 0.0f;
            for (int k = bandBinLo[(size_t) b]; k <= bandBinHi[(size_t) b]; ++k) m = std::max (m, state[(size_t) k]);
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

        // Display
        for (int k = 0; k < meterPoints; ++k)
        {
            const int bin = std::clamp ((int) std::lround (meterPointHz (k) * fftSize / fs), 1, numBins - 1);
            const float prev = meterSpectrumDb[(size_t) k].load (std::memory_order_relaxed);
            const float now = powerDb[(size_t) bin];
            meterSpectrumDb[(size_t) k].store (now > prev ? now : prev + 0.25f * (now - prev), std::memory_order_relaxed);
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

    static constexpr int subBlock = 16;
    // Fixed (not on the panel): Velour's defaults
    static constexpr float selectivity = 4.0f;
    static constexpr double attackMs = 4.0, releaseMs = 60.0;

    SmootherSettings settings;
    double fs = 48000.0;
    int fftOrder = 10, fftSize = 1024, hop = 128, numBins = 513, numBands = 0;
    int writePos = 0, hopCounter = 0, subCounter = 0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> fftData, ring, window;
    std::vector<float> powerDb, detailDb, envelopeDb, scratch, rawReduction, smoothReduction, state, focusWeight, binLog2;
    std::vector<double> prefix;
    float powerNorm = 1.0f, detailWidthOct = 0.2f, thresholdDb = 5.0f, attackCoef = 0.5f, releaseCoef = 0.9f;
    float lastFocusLo = -1.0f, lastFocusHi = -1.0f;
    double lastQ = -1.0, currentQ = 3.0, bandSmooth = 0.1, wet = 0.0, fadeStep = 0.001;
    std::array<double, 2> overlap {};
    std::array<double, maxBands> bandHz {}, bandTarget {};
    std::array<int, maxBands> bandBinLo {}, bandBinHi {};
    std::array<Band, maxBands> bands {};
};

} // namespace stompbox::dsp
