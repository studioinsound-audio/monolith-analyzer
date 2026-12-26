#pragma once

#include "MeteringMath.h"
#include <array>

namespace obelisk::analyzer::dsp
{
struct LevelDynamicsSnapshot
{
    float samplePeakDbL = -140.0f;
    float samplePeakDbR = -140.0f;
    float samplePeakDbSum = -140.0f;

    float truePeakDbL = -140.0f;
    float truePeakDbR = -140.0f;
    float truePeakDbSum = -140.0f;

    float peakHoldDbL = -140.0f;
    float peakHoldDbR = -140.0f;
    float peakHoldDbSum = -140.0f;

    float rmsDbL = -140.0f;
    float rmsDbR = -140.0f;
    float rmsDbSum = -140.0f;

    float midRmsDb = -140.0f;
    float sideRmsDb = -140.0f;
    float midPercent = 100.0f;

    float correlation = 1.0f;
    float corrLow = 1.0f;   // < 250 Hz
    float corrMid = 1.0f;   // 250 Hz .. 4 kHz
    float corrHigh = 1.0f;  // > 4 kHz
    float lrBalanceDb = 0.0f; // 3s L/R energy balance (+ = R louder, - = L louder)

    float crestFactorDb = 0.0f;
    float dynamicRangeDb = 0.0f;

    float vuDb = -24.0f;
    float ppmDb = -24.0f;

    bool overL = false;
    bool overR = false;
};

/**
 * Real-time lock-free Peak, 4x True Peak (ITU-R BS.1770-4), OVER (>3 consecutive 0 dBFS),
 * RMS, Sum (L+R-6dB), Mid/Side, Phase Correlation, Crest Factor, Dynamic Range, VU & PPM.
 */
class LevelDynamicsMeter
{
public:
    LevelDynamicsMeter() = default;

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    void setVuReferenceDb(float refDb) noexcept;
    void setUseTruePeak(bool enableTruePeak) noexcept;
    void setRmsIntegrationMs(float ms) noexcept;

    void resetPeakHold(int channelIndex) noexcept; // 0=L, 1=R, 2=Sum, -1=all
    void resetOver(int channelIndex) noexcept;     // 0=L, 1=R, -1=all

    void process(const float* left, const float* right, int numSamples, int numChannels) noexcept;

    LevelDynamicsSnapshot getSnapshot() const noexcept;

private:
    static constexpr int kTapsPerPhase = 12;
    static constexpr int kOversampleFactor = 4;

    void initTruePeakCoeffs() noexcept;
    float processTruePeakSample(int ch, float sample) noexcept;

    double sampleRate = 48000.0;
    float vuReferenceDb = -18.0f;
    bool useTruePeak = true;
    float rmsIntegrationMs = 300.0f;

    // 4-phase polyphase windowed-sinc FIR tables (zero heap allocations)
    std::array<std::array<float, kTapsPerPhase>, kOversampleFactor> tpCoeffs {};
    std::array<std::array<float, kTapsPerPhase>, 2> tpDelayLine {};
    std::array<int, 2> tpDelayIdx {};

    float rmsCoeff = 0.999f;
    float peakDecayCoeff = 0.9995f;
    float corrCoeff = 0.999f;
    float balanceCoeff = 0.9999f;
    float vuCoeff = 0.999f;
    float ppmAttackCoeff = 0.95f;
    float ppmReleaseCoeff = 0.9998f;
    float drSlowCoeff = 0.9999f;

    double rmsSqL = 0.0;
    double rmsSqR = 0.0;
    double rmsSqSum = 0.0;
    double rmsSqMid = 0.0;
    double rmsSqSide = 0.0;

    double corrCross = 0.0;
    double corrSqL = 0.0;
    double corrSqR = 0.0;

    // Multiband correlation splitters (<250, 250..4k, >4k) + 3s L/R balance
    std::array<BiquadState, 2> mbLp250 {};
    std::array<BiquadState, 2> mbHp250 {};
    std::array<BiquadState, 2> mbLp4000 {};
    std::array<BiquadState, 2> mbHp4000 {};
    std::array<double, 3> mbCorrCross {};
    std::array<double, 3> mbCorrSqL {};
    std::array<double, 3> mbCorrSqR {};
    double balSqL = 0.0;
    double balSqR = 0.0;

    float samplePeakLinL = 0.0f;
    float samplePeakLinR = 0.0f;
    float samplePeakLinSum = 0.0f;
    float truePeakLinL = 0.0f;
    float truePeakLinR = 0.0f;
    float truePeakLinSum = 0.0f;

    float peakHoldDbL = -140.0f;
    float peakHoldDbR = -140.0f;
    float peakHoldDbSum = -140.0f;

    int consecutiveOverL = 0;
    int consecutiveOverR = 0;
    bool overL = false;
    bool overR = false;

    float vuEnvLin = 0.0f;
    float ppmEnvLin = 0.0f;
    float drUpperDb = -140.0f;
    float drLowerDb = -140.0f;
};
} // namespace obelisk::analyzer::dsp
