#pragma once

#include "MeteringMath.h"
#include <array>
#include <atomic>

namespace obelisk::analyzer::dsp
{
struct LoudnessSnapshot
{
    float momentaryLufs = -70.0f;
    float shortTermLufs = -70.0f;
    float integratedLufs = -70.0f;
    float maxMomentaryLufs = -70.0f;
    float maxShortTermLufs = -70.0f;
    float lraLu = 0.0f;
};

/**
 * Lock-free, zero-allocation ITU-R BS.1770-4 Loudness & EBU Tech 3342 LRA meter.
 * Safe for continuous real-time execution inside audio processBlock().
 */
class LoudnessMeter
{
public:
    static constexpr int kHistoryCapacity = 120;

    LoudnessMeter() = default;

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /** Feeds sanitized stereo/mono samples (if mono, pass r == l or numChannels == 1). */
    void process(const float* left, const float* right, int numSamples, int numChannels) noexcept;

    LoudnessSnapshot getSnapshot() const noexcept;
    int copyShortTermHistory(float* dest, int maxPoints) const noexcept;

private:
    static constexpr int kBlockRingSize = 30;      // 30 x 100ms = 3.0s Short-Term
    static constexpr int kHistBins = 1000;         // -70.0 .. +30.0 LUFS at 0.1 LU resolution
    static constexpr float kHistMinDb = -70.0f;
    static constexpr float kHistStepDb = 0.1f;

    void finalize100msBlock() noexcept;
    static float energyToLufs(double meanSquare) noexcept;
    static int lufsToBin(float lufs) noexcept;
    static float binToLufs(int bin) noexcept;

    double sampleRate = 48000.0;
    int samplesPer100ms = 4800;
    int blockSampleCounter = 0;

    std::array<BiquadState, 2> kStage1 {};
    std::array<BiquadState, 2> kStage2 {};

    double accumSquareL = 0.0;
    double accumSquareR = 0.0;

    std::array<double, kBlockRingSize> blockEnergies {};
    int blockWriteIdx = 0;
    int blocksFilled = 0;

    // Fixed-size gated histograms for Integrated LUFS & LRA (zero heap growth)
    std::array<uint32_t, kHistBins> gatingCounts400ms {};
    std::array<double, kHistBins> gatingEnergySum400ms {};
    std::array<uint32_t, kHistBins> lraCounts3s {};
    std::array<double, kHistBins> lraEnergySum3s {};

    int shortTermDecimCounter = 0;
    std::array<std::atomic<float>, kHistoryCapacity> historyRing {};
    std::atomic<int> historyWriteIdx { 0 };
    std::atomic<int> historyCount { 0 };

    LoudnessSnapshot current {};
};
} // namespace obelisk::analyzer::dsp
