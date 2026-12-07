// Inline per-sample processing for Royal30Amp (included from Royal30.h).

namespace stompbox::dsp
{

// The measurement rig (not the plugin) builds with ROYAL30_TUNABLE so it can
// adjust the gain staging at run time while matching the captures.
// (ROYAL30_PARAM is defined in Tubes.h)

namespace royal30
{
    // Gain staging between stages (volts -> volts). These stand in for the
    // mixing resistors and the input sensitivity of each following stage.
    ROYAL30_PARAM double topBoostMix   = 0.094;  // tone stack out -> V3 grid, via mixing network
    ROYAL30_PARAM double normalMix     = 0.091;  // Normal volume -> V3 grid
    ROYAL30_PARAM double piInputScale  = 0.546;  // master -> PI grid
    ROYAL30_PARAM double piGain        = 25.0;   // long-tailed pair, per side
    ROYAL30_PARAM double powerScale    = 1.0 / 27.5; // PI plate volts -> normalised EL84 drive
    ROYAL30_PARAM double sagAmount     = 0.28;   // GZ34 rectifier + cathode bias "bloom"
    // The AC30's broad upper-mid/treble lift: part of it comes before the
    // output stage clips (so it shapes the distortion), the rest after.
    ROYAL30_PARAM double presenceDb    = 13.0;   // total lift at ~6 kHz
    ROYAL30_PARAM double presencePreDb = 8.66;   // ...of which this much sits before the PI
    constexpr double channelFadeMs = 15.0;

    // Pot tapers (decades of range), fitted to the real amp
    constexpr double volumeTaper = 1.85, trebleTaper = 2.11, bassTaper = 1.74;
}

inline double Royal30Amp::process (double x) noexcept
{
    using namespace royal30;

    // --- Channels -----------------------------------------------------------
    // Both preamps only run together during a channel-switch crossfade.
    double mix = 0.0;
    const bool runTB = channelWeight > 0.0;
    const bool runNormal = channelWeight < 1.0;

    if (runTB)
    {
        double a = v1TopBoost.process (x);
        a = v2TopBoost.process (volumeTopBoost.process (a));
        a = cathodeFollower (a);
        a = toneStack.process (a);
        mix += channelWeight * a * topBoostMix;
    }

    if (runNormal)
    {
        double n = v1Normal.process (x);
        n = volumeNormal.process (n);
        mix += (1.0 - channelWeight) * n * normalMix;
    }

    const double targetWeight = tb ? 1.0 : 0.0;
    if (channelWeight != targetWeight)
    {
        channelWeight += (tb ? channelFadeStep : -channelFadeStep);
        channelWeight = std::clamp (channelWeight, 0.0, 1.0);
        if (channelWeight == 0.0) { v1TopBoost.reset(); volumeTopBoost.reset(); v2TopBoost.reset(); toneStack.reset(); }
        if (channelWeight == 1.0) { v1Normal.reset(); volumeNormal.reset(); }
    }

    // --- Mixer stage, master, phase inverter -----------------------------
    double v = v3Mixer.process (mix) * masterGain;
    v = presencePre.process (v);
    v = lowCut.process (v);   // the tight AC30 low end, before the PI (so it shapes the breakup)
    v = piCoupling.highpass (v) * piInputScale;
    double piOut = TubeCurves::get().phaseInv (v) * piGain;

    // Cut control: pot + cap across the PI outputs, a variable treble cut.
    piOut = cutNetwork.process (piOut);

    // --- Power amp with sag -----------------------------------------------
    double drive = powerCoupling.highpass (piOut) * powerScale;
    drive /= (1.0 + sagAmount * sagEnv);
    double out = TubeCurves::get().powerAmp (drive);

    const double level = std::abs (out);
    sagEnv += (level > sagEnv ? sagAttack : sagRelease) * (level - sagEnv);
    out *= (1.0 - 0.1 * sagEnv);

    // --- Output transformer into the load (no negative feedback): the rest
    // of the AC30's broad upper-mid/treble lift ------------------------------
    out = otLowpass.process (out);
    out = presence.process (out);
    return out;
}

} // namespace stompbox::dsp
