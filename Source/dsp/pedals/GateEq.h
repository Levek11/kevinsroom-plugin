#pragma once

#include "Pedal.h"
#include "board/Tapers.h"

// Suppressor (EHX Silencer noise gate) and Para Tone (Empress ParaEq MKII Deluxe).

namespace stompbox::dsp
{

//==============================================================================
/** Suppressor: an inline noise gate. A fast peak detector watches the signal
    (both sides linked in stereo); above THRESH the gate opens in about half a
    millisecond, and once the signal falls 4 dB below it (hysteresis, so it
    never chatters) it closes over the RELEASE time, down to the REDUCTION
    level. THRESH fully left = always open; REDUCTION fully left (+4 dB) even
    boosts what it would have gated, as on the Silencer. */
class Suppressor final : public Pedal
{
public:
    Suppressor()
        : iRelease (control ("suppressor", "release")), iThreshold (control ("suppressor", "threshold")),
          iReduction (control ("suppressor", "reduction"))
    {
    }

    void prepare (double sampleRate, int) override
    {
        fs = sampleRate;
        detA = 1.0 - std::exp (-1.0 / (0.0002 * fs));
        detR = 1.0 - std::exp (-1.0 / (0.010 * fs));
        fadeStep = 1.0 / (0.010 * fs);
        reset();
    }

    void reset() override { env = 0.0; gainDb = 0.0; open = true; wet = 0.0; }

    /** out[0] = 1 while the gate is open. */
    int telemetry (float* out) const noexcept override { out[0] = openFlag.load() ? 1.0f : 0.0f; return 1; }

    void process (float* const* ch, int numCh, int n, const float* v, bool on, const PedalContext&) noexcept override
    {
        const double target = on ? 1.0 : 0.0;
        if (wet == 0.0 && target == 0.0) { env = 0.0; gainDb = 0.0; open = true; openFlag.store (true); return; }

        double thrDb = 0.0;
        const bool active = board::tapers::gateThreshold (v[iThreshold], thrDb);
        const double redDb = board::tapers::gateReductionDb (v[iReduction]);
        const double span = std::max (1.0, std::abs (redDb));
        const double closeStep = span / (board::tapers::gateReleaseSeconds (v[iRelease]) * fs);   // closes in RELEASE
        const double openStep = span / (0.0005 * fs);                                             // opens in 0.5 ms

        for (int i = 0; i < n; ++i)
        {
            double level = 0.0;
            for (int c = 0; c < numCh; ++c) level = std::max (level, (double) std::abs (ch[c][i]));
            env += (level > env ? detA : detR) * (level - env);

            if (! active) open = true;
            else
            {
                const double envDb = 20.0 * std::log10 (env + 1.0e-12);
                if (! open && envDb > thrDb) open = true;
                else if (open && envDb < thrDb - 4.0) open = false;
            }

            const double want = open ? 0.0 : redDb;
            if (gainDb < want) gainDb = std::min (want, gainDb + (open ? openStep : closeStep));
            else if (gainDb > want) gainDb = std::max (want, gainDb - (open ? openStep : closeStep));
            const double g = std::pow (10.0, gainDb / 20.0);

            wet = target > wet ? std::min (target, wet + fadeStep) : std::max (target, wet - fadeStep);
            const double k = 1.0 + wet * (g - 1.0);   // bypass crossfade
            for (int c = 0; c < numCh; ++c) ch[c][i] = (float) (ch[c][i] * k);
        }
        openFlag.store (open);
    }

private:
    const int iRelease, iThreshold, iReduction;
    double fs = 48000.0, detA = 0.1, detR = 0.001, env = 0.0, gainDb = 0.0, wet = 0.0, fadeStep = 0.002;
    bool open = true;
    std::atomic<bool> openFlag { true };
};

//==============================================================================
/** Para Tone: three fully parametric peaking bands (continuous Q 1..4,
    +-15 dB), a 12 dB/oct low cut (10-330 Hz) and high cut (1.5-22 kHz), gentle
    Baxandall-style low (200 Hz) and high (1.5 kHz) shelves, +-15 dB, and a
    clean 0..+30 dB boost. Chain: low cut -> low shelf -> low, mid, high bands
    -> high shelf -> high cut -> boost. Everything centred = flat; low cut fully
    left and high cut fully right = out of the circuit. Mono or stereo. */
class ParaTone final : public CleanPedal
{
public:
    ParaTone()
    {
        static const char* const ids[14] = { "lowQ", "lowFreq", "lowGain", "midQ", "midFreq", "midGain",
                                             "highQ", "highFreq", "highGain", "lowCut", "highCut", "lowShelf", "highShelf", "boost" };
        for (size_t k = 0; k < 14; ++k) idx[k] = control ("paraTone", ids[k]);
    }

protected:
    void setRate (double r) override { rate = r; last.fill (-1.0f); }
    void resetModel() override { for (auto& c : st) for (auto& f : c.f) f.reset(); last.fill (-1.0f); }

    void setControls (const float* v) noexcept override
    {
        using namespace board::tapers;
        bool changed = false;
        for (size_t k = 0; k < 14; ++k)
            if (v[idx[k]] != last[k]) { last[k] = v[idx[k]]; changed = true; }
        boost = std::pow (10.0, boostDb (last[13]) / 20.0);
        if (! changed) return;

        const double nyq = 0.45 * rate;
        lowCutOn = last[9] > 0.002f;
        highCutOn = last[10] < 0.998f;
        for (auto& c : st)
        {
            c.f[0].setHighpass (lowCutHz (last[9]), 0.7071, rate);
            c.f[1].setLowShelf (200.0, shelfDb (last[11]), rate, 0.5);
            c.f[2].setPeak (std::min (nyq, lowFreq (last[1])),  bandQ (last[0]), bandGainDb (last[2]), rate);
            c.f[3].setPeak (std::min (nyq, midFreq (last[4])),  bandQ (last[3]), bandGainDb (last[5]), rate);
            c.f[4].setPeak (std::min (nyq, highFreq (last[7])), bandQ (last[6]), bandGainDb (last[8]), rate);
            c.f[5].setHighShelf (1500.0, shelfDb (last[12]), rate, 0.5);
            c.f[6].setLowpass (std::min (nyq, highCutHz (last[10])), 0.7071, rate);
        }
    }

    double tick (double x, int c) noexcept override
    {
        auto& f = st[(size_t) c].f;
        if (lowCutOn) x = f[0].process (x);
        for (size_t k = 1; k < 6; ++k) x = f[k].process (x);
        if (highCutOn) x = f[6].process (x);
        return x * boost;
    }

private:
    struct Chan { std::array<Biquad, 7> f; };
    std::array<Chan, 2> st;
    std::array<int, 14> idx {};
    std::array<float, 14> last {};
    double rate = 48000.0, boost = 1.0;
    bool lowCutOn = false, highCutOn = false;
};

} // namespace stompbox::dsp
