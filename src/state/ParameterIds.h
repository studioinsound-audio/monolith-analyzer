#pragma once

#include <juce_core/juce_core.h>

namespace obelisk::analyzer::state::param_ids
{
inline constexpr const char* peakScale         = "peakScale";
inline constexpr const char* truePeakOn        = "truePeakOn";
inline constexpr const char* sumMode           = "sumMode";
inline constexpr const char* lufsStandard      = "lufsStandard";
inline constexpr const char* lufsCustomTarget  = "lufsCustomTarget";
inline constexpr const char* lufsBarMode       = "lufsBarMode";
inline constexpr const char* lufsNumMode       = "lufsNumMode";
inline constexpr const char* vuRef             = "vuRef";
inline constexpr const char* meterIntegration  = "meterIntegration"; // 0=300ms IEC, 1=600ms K-Sys, 2=150ms Fast

inline constexpr const char* spectrumMode      = "spectrumMode"; // 0=RTA, 1=Spectrogram
inline constexpr const char* rtaResolution     = "rtaResolution";
inline constexpr const char* rtaDetector       = "rtaDetector";
inline constexpr const char* rtaWeighting      = "rtaWeighting";
inline constexpr const char* rtaChannel        = "rtaChannel"; // 0=L+R, 1=L/R Dual, 2=L, 3=R, 4=Mid/Side
inline constexpr const char* rtaRange          = "rtaRange";
inline constexpr const char* rtaRelease        = "rtaRelease";

// Spectrum Mode Editor parameters
inline constexpr const char* rtaSlope          = "rtaSlope";     // 0=0.0, 1=1.5, 2=3.0, 3=4.5, 4=6.0 dB/oct
inline constexpr const char* rtaFftMode        = "rtaFftMode";   // 0=MultiRate, 1=2048..5=32768
inline constexpr const char* rtaSmoothing      = "rtaSmoothing"; // 0=Off, 1=1/24..5=1/2
inline constexpr const char* rtaWindow         = "rtaWindow";    // 0=BlackmanHarris, 1=Nuttall, 2=Hann, 3=FlatTop
inline constexpr const char* rtaOverlap        = "rtaOverlap";   // 0=50%, 1=75%, 2=87.5%, 3=93.75%
inline constexpr const char* rtaReadType       = "rtaReadType";  // 0=RT Avg, 1=RT Max, 2=Avg Cumul, 3=Max Inf, 4=RT Sigma
inline constexpr const char* rtaFilled         = "rtaFilled";
inline constexpr const char* rtaAlign0         = "rtaAlign0";
inline constexpr const char* showBandCrest     = "showBandCrest";
inline constexpr const char* spectrumFullRange = "spectrumFullRange"; // false=20Hz-20kHz, true=10Hz-40kHz

inline constexpr const char* sgSize            = "sgSize";
inline constexpr const char* sgOverlap         = "sgOverlap";
inline constexpr const char* sgWindow          = "sgWindow";
inline constexpr const char* sgChannel         = "sgChannel";
inline constexpr const char* sgHold            = "sgHold";
inline constexpr const char* sgPalette         = "sgPalette"; // 0=Monolith Amber, 1=Thermal, 2=Mono Studio
inline constexpr const char* sgFloorDb         = "sgFloorDb"; // -110..-50
inline constexpr const char* sgCeilDb          = "sgCeilDb";  // -24..0

inline constexpr const char* stereoOverviewMode = "stereoOverviewMode";
inline constexpr const char* vuOverviewMode     = "vuOverviewMode";
inline constexpr const char* scopeLines         = "scopeLines";
inline constexpr const char* scopeNormalize     = "scopeNormalize";
inline constexpr const char* scopePersistence   = "scopePersistence";
inline constexpr const char* scopeResolution    = "scopeResolution";

inline constexpr const char* liveCurveOn       = "liveCurveOn";
inline constexpr const char* refCurveOn        = "refCurveOn";
inline constexpr const char* avgMaxCurveOn     = "avgMaxCurveOn";
inline constexpr const char* refAutoMatch      = "refAutoMatch";
inline constexpr const char* freezeDisplay     = "freezeDisplay";
inline constexpr const char* dockVisible       = "dockVisible";

inline constexpr const char* bandSoloPrefix    = "bandSolo";
inline constexpr const char* bandMutePrefix    = "bandMute";

inline juce::String bandSoloId(int idx) { return juce::String(bandSoloPrefix) + juce::String(idx); }
inline juce::String bandMuteId(int idx) { return juce::String(bandMutePrefix) + juce::String(idx); }
} // namespace obelisk::analyzer::state::param_ids
