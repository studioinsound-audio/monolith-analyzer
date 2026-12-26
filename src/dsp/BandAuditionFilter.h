#pragma once

#include "MeteringMath.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

namespace obelisk::analyzer::dsp
{
struct AuditionState
{
    std::array<bool, kRegionCount> solo {};
    std::array<bool, kRegionCount> mute {};

    bool sweepActive = false;
    float sweepFreqHz = 1000.0f;
    float sweepQ = 4.0f;

    bool isAnyBandFiltered() const noexcept
    {
        if (sweepActive)
            return true;
        for (int i = 0; i < kRegionCount; ++i)
        {
            if (solo[static_cast<size_t>(i)] || mute[static_cast<size_t>(i)])
                return true;
        }
        return false;
    }

    float targetGainForBand(int bandIdx) const noexcept
    {
        if (bandIdx < 0 || bandIdx >= kRegionCount)
            return 1.0f;

        bool anySolo = false;
        for (bool s : solo)
        {
            if (s)
            {
                anySolo = true;
                break;
            }
        }

        const size_t idx = static_cast<size_t>(bandIdx);
        if (anySolo)
            return (solo[idx] && !mute[idx]) ? 1.0f : 0.0f;
        return mute[idx] ? 0.0f : 1.0f;
    }
};

/**
 * 7-band phase-aligned Linkwitz-Riley 4th-order (LR4) crossover with allpass
 * compensation for auditioning Solo/Mute across 10 Hz - 40 kHz.
 * Zero heap allocations and zero locks inside process().
 */
class BandAuditionFilter
{
public:
    static constexpr int kSplitCount = kRegionCount - 1; // 6 splits -> 7 bands

    BandAuditionFilter() = default;

    void prepare(double sampleRate, int maxChannels = 2) noexcept;
    void reset() noexcept;

    /** Applies 7-band Solo/Mute filtering in-place when audition is active. */
    void process(juce::AudioBuffer<float>& buffer, const AuditionState& audition) noexcept;

private:
    static BiquadState makeButterworthLp2(double fc, double fs) noexcept;
    static BiquadState makeButterworthHp2(double fc, double fs) noexcept;
    static BiquadState makeAllpass2(double fc, double fs) noexcept;
    static BiquadState makeBandPass2(double fc, double q, double fs) noexcept;

    void updateSweepCoeffs(double fc, double q) noexcept;

    double sampleRate = 48000.0;
    int preparedChannels = 2;

    // [channel][split]: 2 cascaded Butterworth 2nd-order LP + 2 HP for LR4
    std::array<std::array<BiquadState, kSplitCount>, 2> lpStageA {};
    std::array<std::array<BiquadState, kSplitCount>, 2> lpStageB {};
    std::array<std::array<BiquadState, kSplitCount>, 2> hpStageA {};
    std::array<std::array<BiquadState, kSplitCount>, 2> hpStageB {};

    // Phase-alignment 2nd-order allpasses: band b needs allpasses for splits s = b+1 .. kSplitCount-1
    std::array<std::array<std::array<BiquadState, kSplitCount>, kRegionCount>, 2> allpassChain {};

    // Narrow-band Ctrl+Drag sweep audition cascaded RBJ bandpass
    std::array<BiquadState, 2> bpStageA {};
    std::array<BiquadState, 2> bpStageB {};
    double lastSweepFreqHz = -1.0;
    double lastSweepQ = -1.0;
    bool wasSweepActive = false;

    std::array<juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>, kRegionCount> bandGains {};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> sweepMix { 0.0f };
    bool wasFiltering = false;
};
} // namespace obelisk::analyzer::dsp
