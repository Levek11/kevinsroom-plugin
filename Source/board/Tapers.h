#pragma once

#include <cmath>

// Knob-to-value mappings for the Suppressor and Para Tone, shared by the DSP
// and the close-up readouts so what you read is what you hear.

namespace stompbox::board::tapers
{

/** Two-segment log sweep: lo at 0, mid at noon, hi at 10 (matches knob legends). */
inline double sweep (double v, double lo, double mid, double hi) noexcept
{
    return v < 0.5 ? lo * std::pow (mid / lo, 2.0 * v) : mid * std::pow (hi / mid, 2.0 * (v - 0.5));
}

// --- Suppressor (EHX Silencer) ---------------------------------------------------
/** THRESH: fully left = gate always open (returns false); then -80 .. -15 dBFS. */
inline bool gateThreshold (double v, double& db) noexcept
{
    if (v <= 0.002) return false;
    db = -80.0 + 65.0 * v;
    return true;
}
/** REDUCTION: +4 dB fully left .. -70 dB fully right (how far a closed gate turns down). */
inline double gateReductionDb (double v) noexcept { return 4.0 - 74.0 * v; }
/** RELEASE: 8 ms .. 4 s. */
inline double gateReleaseSeconds (double v) noexcept { return 0.008 * std::pow (500.0, v); }

// --- Para Tone (Empress ParaEq MKII Deluxe) --------------------------------------
/** Q: wide (1, ~1.5 octaves) .. medium at noon (2.5) .. narrow (4, ~1/3 octave). */
inline double bandQ (double v) noexcept { return sweep (v, 1.0, 2.5, 4.0); }
inline double lowFreq (double v) noexcept  { return 35.0 * std::pow (500.0 / 35.0, v); }
inline double midFreq (double v) noexcept  { return 250.0 * std::pow (20.0, v); }
inline double highFreq (double v) noexcept { return 1000.0 * std::pow (20.0, v); }
inline double bandGainDb (double v) noexcept { return (v - 0.5) * 30.0; }   // +-15 dB, flat at noon
/** LOW CUT (12 dB/oct high-pass): 10 Hz .. 80 at noon .. 330 Hz. */
inline double lowCutHz (double v) noexcept { return sweep (v, 10.0, 80.0, 330.0); }
/** HIGH CUT (12 dB/oct low-pass): 1.5 kHz .. 3 kHz at noon .. 22 kHz. */
inline double highCutHz (double v) noexcept { return sweep (v, 1500.0, 3000.0, 22000.0); }
inline double shelfDb (double v) noexcept { return (v - 0.5) * 30.0; }      // +-15 dB
inline double boostDb (double v) noexcept { return 30.0 * v; }              // 0 .. +30 dB

} // namespace stompbox::board::tapers
