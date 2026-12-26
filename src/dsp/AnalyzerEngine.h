#pragma once

#include "BandAuditionFilter.h"
#include "LevelDynamicsMeter.h"
#include "LoudnessMeter.h"
#include "MeteringMath.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <vector>

namespace obelisk::analyzer::dsp
{
struct MeterSnapshot
{
    LoudnessSnapshot loudness {};
    LevelDynamicsSnapshot levels {};
    bool auditionActive = false;
};

/**
 * Real-time audio-thread DSP coordinator for MONOLITH ANALYZER.
 * Pure C++ headless engine (zero UI dependencies, zero locks, zero heap allocs in processBlock).
 * Audio -> UI spectrum samples flow through a lock-free AbstractFifo.
 */
class AnalyzerEngine
{
public:
    static constexpr int kFifoCapacity = 65536;

    AnalyzerEngine();

    void prepare(double sampleRate, int maxBlockSize, int numChannels) noexcept;
    void reset() noexcept;

    /**
     * Bit-transparent passthrough when audition.isAnyBandFiltered() == false.
     * Applies 7-band Solo/Mute filtering only when at least one S or M button is active.
     */
    void processBlock(juce::AudioBuffer<float>& buffer, const AuditionState& audition) noexcept;

    void setVuReferenceDb(float refDb) noexcept;
    void setUseTruePeak(bool enableTruePeak) noexcept;
    void setRmsIntegrationMs(float ms) noexcept;
    void resetPeakHold(int channelIndex) noexcept;
    void resetOver(int channelIndex) noexcept;
    void resetLoudness() noexcept;

    MeterSnapshot getSnapshot() const noexcept;
    int copyLoudnessHistory(float* dest, int maxPoints) const noexcept;

    /** Drains stereo frames from the lock-free audio FIFO into destination buffers (UI thread). */
    int pullStereoFromFifo(float* destL, float* destR, int maxSamples) noexcept;

private:
    void publishAtomics(bool auditionActive) noexcept;

    double sampleRate = 48000.0;
    LoudnessMeter loudnessMeter;
    LevelDynamicsMeter levelMeter;
    BandAuditionFilter auditionFilter;

    // Lock-free SPSC ring buffer for Spectrum / SPD / Phase Scope (pre-allocated in constructor)
    juce::AbstractFifo audioFifo { kFifoCapacity };
    std::vector<float> fifoL;
    std::vector<float> fifoR;

    // Pending UI-triggered reset flags (lock-free audio-safe consumption)
    std::atomic<int> pendingPeakHoldReset { -2 }; // -2=none, -1=all, 0=L, 1=R, 2=Sum
    std::atomic<int> pendingOverReset { -2 };     // -2=none, -1=all, 0=L, 1=R
    std::atomic<bool> pendingLoudnessReset { false };
    std::atomic<float> atomicVuRefDb { -18.0f };
    std::atomic<bool> atomicUseTruePeak { true };
    std::atomic<float> atomicRmsMs { 300.0f };

    // Lock-free telemetry atomics for UI polling
    std::atomic<float> outMomentaryLufs { -70.0f };
    std::atomic<float> outShortTermLufs { -70.0f };
    std::atomic<float> outIntegratedLufs { -70.0f };
    std::atomic<float> outMaxMomentaryLufs { -70.0f };
    std::atomic<float> outMaxShortTermLufs { -70.0f };
    std::atomic<float> outLraLu { 0.0f };

    std::atomic<float> outSamplePeakL { -140.0f };
    std::atomic<float> outSamplePeakR { -140.0f };
    std::atomic<float> outSamplePeakSum { -140.0f };
    std::atomic<float> outTruePeakL { -140.0f };
    std::atomic<float> outTruePeakR { -140.0f };
    std::atomic<float> outTruePeakSum { -140.0f };
    std::atomic<float> outPeakHoldL { -140.0f };
    std::atomic<float> outPeakHoldR { -140.0f };
    std::atomic<float> outPeakHoldSum { -140.0f };
    std::atomic<float> outRmsL { -140.0f };
    std::atomic<float> outRmsR { -140.0f };
    std::atomic<float> outRmsSum { -140.0f };
    std::atomic<float> outMidRms { -140.0f };
    std::atomic<float> outSideRms { -140.0f };
    std::atomic<float> outMidPercent { 100.0f };
    std::atomic<float> outCorrelation { 1.0f };
    std::atomic<float> outCorrLow { 1.0f };
    std::atomic<float> outCorrMid { 1.0f };
    std::atomic<float> outCorrHigh { 1.0f };
    std::atomic<float> outLrBalanceDb { 0.0f };
    std::atomic<float> outCrestDb { 0.0f };
    std::atomic<float> outDrDb { 0.0f };
    std::atomic<float> outVuDb { -24.0f };
    std::atomic<float> outPpmDb { -24.0f };
    std::atomic<bool> outOverL { false };
    std::atomic<bool> outOverR { false };
    std::atomic<bool> outAuditionActive { false };
};
} // namespace obelisk::analyzer::dsp
