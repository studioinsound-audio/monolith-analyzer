#pragma once

#include "MeteringMath.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cstdint>
#include <vector>

namespace obelisk::analyzer::dsp
{
enum class RtaResolution : int
{
    Oct1     = 0,
    Oct1_3   = 1,
    Oct1_6   = 2,
    Oct1_9   = 3,
    Ear40Hz  = 4,
    Ear20Hz  = 5,
    Ear10Hz  = 6
};

enum class RtaDetector : int
{
    Rms  = 0,
    Peak = 1
};

enum class RtaChannelMode : int
{
    SumEnergy = 0, // L+R Energy (|L|^2 + |R|^2)
    DualLR    = 1, // Independent L & R traces
    LeftOnly  = 2,
    RightOnly = 3,
    MidSide   = 4  // Mid in curve L, Side in curve R
};

enum class RtaRelease : int
{
    Ms250  = 0,
    Ms500  = 1,
    Ms1000 = 2
};

enum class RtaFftMode : int
{
    MultiRate = 0, // Hybrid: 16384 (<300 Hz) + 2048 (>=300 Hz)
    Size2048  = 1,
    Size4096  = 2,
    Size8192  = 3,
    Size16384 = 4,
    Size32768 = 5
};

enum class RtaSmoothing : int
{
    Off     = 0,
    Oct1_24 = 1,
    Oct1_12 = 2,
    Oct1_6  = 3,
    Oct1_3  = 4,
    Oct1_2  = 5
};

enum class RtaWindow : int
{
    BlackmanHarris = 0,
    Nuttall        = 1,
    Hann           = 2,
    FlatTop        = 3
};

enum class RtaReadType : int
{
    RtAvg    = 0,
    RtMax    = 1,
    AvgCumul = 2,
    MaxInf   = 3,
    RtSigma  = 4
};

enum class SpectrogramSize : int
{
    Size2048  = 0,
    Size4096  = 1,
    Size8192  = 2,
    Size16384 = 3,
    Size32768 = 4
};

enum class SpectrogramOverlap : int
{
    X2  = 0,
    X4  = 1,
    X8  = 2,
    X16 = 3
};

enum class SpectrogramWindow : int
{
    Hann           = 0,
    Hamming        = 1,
    BlackmanHarris = 2,
    FlatTop        = 3,
    None           = 4
};

enum class SpectrogramChannel : int
{
    SumLR = 0,
    Left  = 1,
    Right = 2
};

struct RtaConfig
{
    RtaResolution resolution = RtaResolution::Oct1_3;
    RtaDetector detector = RtaDetector::Rms;
    WeightingCurve weighting = WeightingCurve::Flat;
    RtaChannelMode channelMode = RtaChannelMode::SumEnergy;
    RtaRelease release = RtaRelease::Ms500;

    RtaFftMode fftMode = RtaFftMode::MultiRate;
    RtaSmoothing smoothing = RtaSmoothing::Oct1_12;
    RtaWindow window = RtaWindow::BlackmanHarris;
    float overlapPct = 75.0f;
    float slopeDbPerOct = 4.5f;
    RtaReadType readType = RtaReadType::RtAvg;
    bool align0Db = false;
};

struct SpectrogramConfig
{
    SpectrogramSize size = SpectrogramSize::Size4096;
    SpectrogramOverlap overlap = SpectrogramOverlap::X4;
    SpectrogramWindow window = SpectrogramWindow::BlackmanHarris;
    SpectrogramChannel channel = SpectrogramChannel::SumLR;
    bool hold = false;
};

/**
 * UI-thread spectral, Spectrogram, SPD (Stereo Position Display), and Phase Scope analyzer.
 * - Multi-Rate FFT (16384 sub + 2048 high) or user-selected 2048..32768
 * - SIMD windowing via juce::FloatVectorOperations
 * - Strict Nyquist (fs/2) & fractional-bin interpolation with zero <20Hz/>20kHz bleed
 * - Real P15-P85 Ghost Curve for loaded reference tracks
 */
class SpectrumAnalyzer
{
public:
    static constexpr int kMaxFftOrder = 15; // 32768 samples
    static constexpr int kMaxFftSize = 1 << kMaxFftOrder;
    static constexpr int kSpdBins = 64;
    static constexpr int kScopePoints = 512;
    static constexpr int kSpectrogramCols = 480;

    using CurveArray = std::array<float, kSpectrumPoints>;
    using SpdArray = std::array<float, kSpdBins>;
    using RegionCrestArray = std::array<float, kRegionCount>;

    SpectrumAnalyzer();

    void prepare(double sampleRate) noexcept;
    void reset() noexcept;

    /** Feeds newly drained stereo samples from the lock-free audio FIFO (message/UI thread). */
    void pushStereoSamples(const float* left, const float* right, int numSamples,
                           const RtaConfig& rtaCfg, const SpectrogramConfig& specCfg,
                           float scopePersistence01);

    /** Lightweight closed-editor FFT path (single 4096 mono-energy FFT, updates liveRawCurve only). */
    void pushStereoSamplesForIpcOnly(const float* left, const float* right, int numSamples);

    /** Synchronizes RTA curves immediately if any MODE parameter changed while playback is paused. */
    void syncRtaConfigIfChanged(const RtaConfig& rtaCfg);

    /** Clears active RTA curves, rings, and accumulators immediately (called by Reset / LIMPAR). */
    void clearLiveCurves() noexcept;

    // RTA curve accessors (10 Hz .. 40 kHz)
    const CurveArray& getLiveCurveL() const noexcept { return liveCurveL; }
    const CurveArray& getLiveCurveR() const noexcept { return liveCurveR; }
    const CurveArray& getLiveRawCurve() const noexcept { return liveRawCurve; }
    const CurveArray& getAvgMaxCurve() const noexcept;
    const RegionCrestArray& getBandCrestDb() const noexcept { return bandCrestDb; }
    double getNyquistHz() const noexcept { return sampleRate * 0.5; }

    void clearAvgMax() noexcept;
    void captureAvgMax() noexcept;
    void releaseCapture() noexcept;
    bool isAvgCaptured() const noexcept { return avgCaptured; }

    void setCapturedCurve(const CurveArray& curve) noexcept;

    // Independent Reference Track curve + P15..P85 dynamic range ("Ghost Curve")
    bool hasReferenceCurve() const noexcept { return hasReference; }
    const CurveArray& getReferenceCurve() const noexcept { return referenceCurve; }
    const CurveArray& getReferenceP15Curve() const noexcept { return referenceP15Curve; }
    const CurveArray& getReferenceP85Curve() const noexcept { return referenceP85Curve; }
    const juce::String& getReferenceName() const noexcept { return referenceName; }
    float computeAutoMatchOffsetDb() const noexcept;

    bool analyzeAudioFile(const juce::File& file);
    void setReferenceCurve(const CurveArray& curve, const juce::String& name);
    void setReferenceCurves(const CurveArray& mean, const CurveArray& p15, const CurveArray& p85, const juce::String& name);
    void clearReferenceCurve() noexcept;

    // Spectrogram history accessors (col 0 = oldest, col count-1 = newest)
    void clearSpectrogram() noexcept;
    int getSpectrogramColumnCount() const noexcept { return specColCount; }
    uint64_t getSpectrogramFrameCounter() const noexcept { return specFrameCounter; }
    uint64_t getSpectrogramClearGeneration() const noexcept { return specClearGeneration; }
    const CurveArray& getSpectrogramColumn(int ageOrderIdx) const noexcept;

    // SPD (Stereo Position Display) & Phase Scope accessors
    const SpdArray& getSpdPolarDb() const noexcept { return spdBinsDb; }
    int getScopePointCount() const noexcept { return kScopePoints; }
    float getScopeL(int idx) const noexcept { return scopeL[static_cast<size_t>(idx)]; }
    float getScopeR(int idx) const noexcept { return scopeR[static_cast<size_t>(idx)]; }

private:
    void computeRtaFrame(const RtaConfig& cfg, float dtSeconds);
    void computeSpectrogramFrame(const SpectrogramConfig& cfg);
    void updateStereoMetrics(const float* left, const float* right, int numSamples, float scopePersistence01);
    void ensureRtaWindows(int sizeLow, int sizeHigh, RtaWindow winType);
    void ensureSpecWindow(int size, SpectrogramWindow winType);
    static void fillWindow(std::vector<float>& dst, int size, RtaWindow winType, float& outGainComp) noexcept;
    static float evaluateSpecWindow(int idx, int size, SpectrogramWindow win) noexcept;
    static int getFftOrderForSpecSize(SpectrogramSize s) noexcept;
    static int getOverlapDivisor(SpectrogramOverlap ov) noexcept;

    void runFftPass(int order, const std::vector<float>& winLut, float winGainComp,
                    bool needSecondFft, bool useRightOnly, bool isMidSide,
                    std::vector<float>& workA, std::vector<float>& workB,
                    int nyquistBin);

    double sampleRate = 48000.0;

    // Shared FFT engines for orders 11..15 (2048..32768)
    std::array<std::unique_ptr<juce::dsp::FFT>, 5> ffts;

    // RTA ring & scratch buffers (heap-allocated in constructor)
    std::vector<float> rtaRingL;
    std::vector<float> rtaRingR;
    int rtaRingWrite = 0;
    int rtaHopAccum = 0;

    std::vector<float> rtaWorkLowA;
    std::vector<float> rtaWorkLowB;
    std::vector<float> rtaWorkHighA;
    std::vector<float> rtaWorkHighB;
    std::vector<float> rtaWinLow;
    std::vector<float> rtaWinHigh;
    int cachedLowSize = -1;
    int cachedHighSize = -1;
    RtaWindow cachedWinType = RtaWindow::BlackmanHarris;
    float lowWinGainComp = 2.8f;
    float highWinGainComp = 2.8f;

    CurveArray liveCurveL {};
    CurveArray liveCurveR {};
    CurveArray liveRawCurve {};
    CurveArray avgMaxCurve {};
    CurveArray cumulAvgCurve {};
    uint64_t cumulFrames = 0;
    CurveArray sigmaEmaMean {};
    CurveArray sigmaEmaVar {};
    CurveArray capturedCurve {};
    bool avgCaptured = false;

    RegionCrestArray bandCrestDb {};

    CurveArray referenceCurve {};
    CurveArray referenceP15Curve {};
    CurveArray referenceP85Curve {};
    juce::String referenceName;
    bool hasReference = false;

    // Spectrogram buffers (supports up to 32768)
    std::vector<float> specRingL;
    std::vector<float> specRingR;
    std::vector<float> specWork;
    std::vector<float> specWinLut;
    int cachedSpecSize = -1;
    SpectrogramWindow cachedSpecWin = SpectrogramWindow::BlackmanHarris;
    double specWinSum = 1.0;
    int specRingWrite = 0;
    int specHopAccum = 0;
    std::vector<CurveArray> specColumns;
    int specWriteCol = 0;
    int specColCount = 0;
    uint64_t specFrameCounter = 0;
    uint64_t specClearGeneration = 0;

    bool hasPushedRtaSamples = false;
    bool hasCachedRtaCfg = false;
    RtaConfig cachedRtaCfg {};

    // SPD & Scope
    SpdArray spdEnergy {};
    SpdArray spdBinsDb {};
    std::array<float, kScopePoints> scopeL {};
    std::array<float, kScopePoints> scopeR {};
    int scopeWriteIdx = 0;
};
} // namespace obelisk::analyzer::dsp
