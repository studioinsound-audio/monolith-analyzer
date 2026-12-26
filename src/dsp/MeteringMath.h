#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace obelisk::analyzer::dsp
{
inline constexpr float kMinFreqHz = 10.0f;
inline constexpr float kMaxFreqHz = 40000.0f;
inline constexpr float kAudibleMinHz = 20.0f;
inline constexpr float kAudibleMaxHz = 20000.0f;
inline constexpr int kSpectrumPoints = 384;
inline constexpr int kRegionCount = 7;

inline constexpr std::array<float, kRegionCount + 1> kRegionEdgesHz {
    20.0f, 60.0f, 250.0f, 500.0f, 2000.0f, 6000.0f, 12000.0f, 20000.0f
};

enum class WeightingCurve : int
{
    Flat = 0,
    dBA  = 1,
    dBB  = 2,
    dBC  = 3
};

/** Sanitizes NaN/Inf and subnormal noise to 0.0f (Pillar 3). */
inline float sanitizeSample(float x) noexcept
{
    return std::isfinite(x) ? x : 0.0f;
}

inline float linearToDb(float lin, float floorDb = -140.0f) noexcept
{
    const float mag = std::abs(sanitizeSample(lin));
    if (mag <= 1.0e-7f)
        return floorDb;
    return std::max(floorDb, 20.0f * std::log10(mag));
}

inline float dbToLinear(float db) noexcept
{
    if (db <= -140.0f)
        return 0.0f;
    return std::pow(10.0f, db * 0.05f);
}

/** Maps frequency [10 Hz .. 40 kHz] logarithmically to [0 .. 1]. */
inline float freqToNorm(float hz) noexcept
{
    const float clamped = std::clamp(hz, kMinFreqHz, kMaxFreqHz);
    return std::log(clamped / kMinFreqHz) / std::log(kMaxFreqHz / kMinFreqHz);
}

/** Maps normalized [0 .. 1] back to frequency [10 Hz .. 40 kHz]. */
inline float normToFreq(float norm) noexcept
{
    const float clamped = std::clamp(norm, 0.0f, 1.0f);
    return kMinFreqHz * std::pow(kMaxFreqHz / kMinFreqHz, clamped);
}

/** Returns musical pitch name (e.g. "A4", "C#2") for a given frequency in Hz. */
inline juce::String freqToMusicalNote(float hz)
{
    if (hz < 8.0f || !std::isfinite(hz))
        return {};
    static constexpr const char* kNames[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    const int midi = juce::roundToInt(69.0f + 12.0f * std::log2(hz / 440.0f));
    const int noteIdx = ((midi % 12) + 12) % 12;
    const int octave = static_cast<int>(std::floor(static_cast<float>(midi) / 12.0f)) - 1;
    return juce::String(kNames[noteIdx]) + juce::String(octave);
}

/** Visual tilt compensation around 1 kHz (e.g. 3.0 or 4.5 dB/octave). */
inline float slopeOffsetDb(float hz, float slopeDbPerOct) noexcept
{
    if (std::abs(slopeDbPerOct) < 1.0e-4f || hz <= 1.0f)
        return 0.0f;
    return slopeDbPerOct * std::log2(hz / 1000.0f);
}

/** IEC 61672-1 A / B / C weighting magnitude offset in dB at frequency f (Hz). */
inline float weightingOffsetDb(float f, WeightingCurve curve) noexcept
{
    if (curve == WeightingCurve::Flat || f <= 1.0f)
        return 0.0f;

    const double f2 = static_cast<double>(f) * static_cast<double>(f);
    constexpr double c1 = 20.598997 * 20.598997;
    constexpr double c2 = 107.65265 * 107.65265;
    constexpr double c3 = 737.86223 * 737.86223;
    constexpr double c4 = 12194.217 * 12194.217;
    constexpr double cb = 158.5 * 158.5;

    if (curve == WeightingCurve::dBA)
    {
        const double num = c4 * f2 * f2;
        const double den = (f2 + c1) * std::sqrt((f2 + c2) * (f2 + c3)) * (f2 + c4);
        const double ra = num / std::max(1.0e-30, den);
        return static_cast<float>(20.0 * std::log10(std::max(1.0e-12, ra)) + 2.0);
    }

    if (curve == WeightingCurve::dBB)
    {
        const double num = c4 * f2 * std::sqrt(f2);
        const double den = (f2 + c1) * std::sqrt(f2 + cb) * (f2 + c4);
        const double rb = num / std::max(1.0e-30, den);
        return static_cast<float>(20.0 * std::log10(std::max(1.0e-12, rb)) + 0.17);
    }

    // dBC
    const double num = c4 * f2;
    const double den = (f2 + c1) * (f2 + c4);
    const double rc = num / std::max(1.0e-30, den);
    return static_cast<float>(20.0 * std::log10(std::max(1.0e-12, rc)) + 0.06);
}

/** Direct Form II Transposed biquad filter (scalar, real-time safe). */
struct BiquadState
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void reset() noexcept
    {
        z1 = 0.0;
        z2 = 0.0;
    }

    double process(double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

/** Computes ITU-R BS.1770-4 K-weighting stage 1 (high-shelf) & stage 2 (RLB HP) for any sample rate. */
inline void computeKWeightingCoeffs(double sampleRate, BiquadState& stage1, BiquadState& stage2) noexcept
{
    const double fs = std::max(22050.0, sampleRate);

    // Stage 1: Acoustic head-related pre-filter (+3.99984 dB high-shelf)
    {
        constexpr double db = 3.999843853973347;
        constexpr double f0 = 1681.974450955533;
        constexpr double q  = 0.7071752369554196;
        const double k  = std::tan(juce::MathConstants<double>::pi * f0 / fs);
        const double vh = std::pow(10.0, db / 20.0);
        const double vb = std::pow(vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;
        stage1.b0 = (vh + vb * k / q + k * k) / a0;
        stage1.b1 = 2.0 * (k * k - vh) / a0;
        stage1.b2 = (vh - vb * k / q + k * k) / a0;
        stage1.a1 = 2.0 * (k * k - 1.0) / a0;
        stage1.a2 = (1.0 - k / q + k * k) / a0;
        stage1.reset();
    }

    // Stage 2: Revised Low-frequency B-weighting (RLB) 2nd-order high-pass
    {
        constexpr double f0 = 38.13547087602444;
        constexpr double q  = 0.5003270373238773;
        const double k  = std::tan(juce::MathConstants<double>::pi * f0 / fs);
        const double a0 = 1.0 + k / q + k * k;
        stage2.b0 = 1.0 / a0;
        stage2.b1 = -2.0 / a0;
        stage2.b2 = 1.0 / a0;
        stage2.a1 = 2.0 * (k * k - 1.0) / a0;
        stage2.a2 = (1.0 - k / q + k * k) / a0;
        stage2.reset();
    }
}
} // namespace obelisk::analyzer::dsp
