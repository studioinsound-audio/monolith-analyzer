#pragma once

#include "dsp/BandAuditionFilter.h"
#include "dsp/SpectrumAnalyzer.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>

namespace obelisk::analyzer::state
{
enum class PeakScale : int
{
    Neg90To0     = 0,
    Neg50ToPlus5 = 1,
    Neg60To0Zoom = 2,
    Neg50To0     = 3,
    K20          = 4,
    K14          = 5,
    K12          = 6,
    DbfsPlus3    = 7
};

enum class LufsStandard : int
{
    EbuR128 = 0, // -23
    AtscA85 = 1, // -24
    Op59    = 2, // -24
    TrB32   = 3, // -24
    Apple   = 4, // -16
    Stream  = 5, // -14
    Custom  = 6
};

inline float getStandardTargetLufs(LufsStandard std, float customDb) noexcept
{
    switch (std)
    {
        case LufsStandard::EbuR128: return -23.0f;
        case LufsStandard::AtscA85: return -24.0f;
        case LufsStandard::Op59:    return -24.0f;
        case LufsStandard::TrB32:   return -24.0f;
        case LufsStandard::Apple:   return -16.0f;
        case LufsStandard::Stream:  return -14.0f;
        case LufsStandard::Custom:
        default:                    return customDb;
    }
}

inline float getVuRefDbFromChoice(int choiceIdx) noexcept
{
    switch (choiceIdx)
    {
        case 0:  return -20.0f;
        case 1:  return -18.0f;
        case 2:  return -14.0f;
        case 3:  return -12.0f;
        default: return -18.0f;
    }
}

inline float getSlopeDbFromChoice(int choiceIdx) noexcept
{
    switch (choiceIdx)
    {
        case 0:  return 0.0f;
        case 1:  return 1.5f;
        case 2:  return 3.0f;
        case 3:  return 4.5f;
        case 4:  return 6.0f;
        default: return 4.5f;
    }
}

/** Sends a host-safe parameter update wrapped with beginChangeGesture / endChangeGesture. */
inline void setParamNormalizedWithGesture(juce::RangedAudioParameter* p, float normVal)
{
    if (p == nullptr)
        return;
    p->beginChangeGesture();
    p->setValueNotifyingHost(std::clamp(normVal, 0.0f, 1.0f));
    p->endChangeGesture();
}

struct AnalyzerParamPointers
{
    std::atomic<float>* peakScale = nullptr;
    std::atomic<float>* truePeakOn = nullptr;
    std::atomic<float>* sumMode = nullptr;
    std::atomic<float>* lufsStandard = nullptr;
    std::atomic<float>* lufsCustomTarget = nullptr;
    std::atomic<float>* lufsBarMode = nullptr;
    std::atomic<float>* lufsNumMode = nullptr;
    std::atomic<float>* vuRef = nullptr;
    std::atomic<float>* meterIntegration = nullptr;

    std::atomic<float>* spectrumMode = nullptr;
    std::atomic<float>* rtaResolution = nullptr;
    std::atomic<float>* rtaDetector = nullptr;
    std::atomic<float>* rtaWeighting = nullptr;
    std::atomic<float>* rtaChannel = nullptr;
    std::atomic<float>* rtaRange = nullptr;
    std::atomic<float>* rtaRelease = nullptr;

    std::atomic<float>* rtaSlope = nullptr;
    std::atomic<float>* rtaFftMode = nullptr;
    std::atomic<float>* rtaSmoothing = nullptr;
    std::atomic<float>* rtaWindow = nullptr;
    std::atomic<float>* rtaOverlap = nullptr;
    std::atomic<float>* rtaReadType = nullptr;
    std::atomic<float>* rtaFilled = nullptr;
    std::atomic<float>* rtaAlign0 = nullptr;
    std::atomic<float>* showBandCrest = nullptr;
    std::atomic<float>* spectrumFullRange = nullptr;

    std::atomic<float>* sgSize = nullptr;
    std::atomic<float>* sgOverlap = nullptr;
    std::atomic<float>* sgWindow = nullptr;
    std::atomic<float>* sgChannel = nullptr;
    std::atomic<float>* sgHold = nullptr;
    std::atomic<float>* sgPalette = nullptr;
    std::atomic<float>* sgFloorDb = nullptr;
    std::atomic<float>* sgCeilDb = nullptr;

    std::atomic<float>* stereoOverviewMode = nullptr;
    std::atomic<float>* vuOverviewMode = nullptr;
    std::atomic<float>* scopeLines = nullptr;
    std::atomic<float>* scopeNormalize = nullptr;
    std::atomic<float>* scopePersistence = nullptr;
    std::atomic<float>* scopeResolution = nullptr;

    std::atomic<float>* liveCurveOn = nullptr;
    std::atomic<float>* refCurveOn = nullptr;
    std::atomic<float>* avgMaxCurveOn = nullptr;
    std::atomic<float>* refAutoMatch = nullptr;
    std::atomic<float>* freezeDisplay = nullptr;
    std::atomic<float>* dockVisible = nullptr;

    std::array<std::atomic<float>*, dsp::kRegionCount> bandSolo {};
    std::array<std::atomic<float>*, dsp::kRegionCount> bandMute {};
};

struct StateSnapshot
{
    static constexpr int kSchemaVersion = 2;

    int activeTab = 0;
    bool showTooltips = true;
    juce::String trackDisplayName { "Track" };
    int ipcColorIndex = -1;
    juce::StringArray ipcWatchedNames;

    bool hasReference = false;
    juce::String refName;
    dsp::SpectrumAnalyzer::CurveArray refCurve {};
    dsp::SpectrumAnalyzer::CurveArray refP15Curve {};
    dsp::SpectrumAnalyzer::CurveArray refP85Curve {};

    bool hasCapturedAvg = false;
    dsp::SpectrumAnalyzer::CurveArray capturedAvgCurve {};
};

class PluginState
{
public:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static AnalyzerParamPointers bindPointers(juce::AudioProcessorValueTreeState& apvts) noexcept;

    static dsp::AuditionState readAuditionState(const AnalyzerParamPointers& ptrs) noexcept;
    static dsp::RtaConfig readRtaConfig(const AnalyzerParamPointers& ptrs) noexcept;
    static dsp::SpectrogramConfig readSpectrogramConfig(const AnalyzerParamPointers& ptrs) noexcept;

    static void saveToBinary(juce::AudioProcessorValueTreeState& apvts,
                             const StateSnapshot& extra,
                             juce::MemoryBlock& destData);

    static bool loadFromBinary(juce::AudioProcessorValueTreeState& apvts,
                               const void* data, int sizeInBytes,
                               StateSnapshot& outExtra);
};
} // namespace obelisk::analyzer::state
