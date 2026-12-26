#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

namespace obelisk::analyzer::state
{
enum class Language
{
    English = 0,
    PortugueseBR = 1,
    Spanish = 2,
    ChineseSimplified = 3,
    Japanese = 4
};

inline constexpr int kLanguageCount = 5;

enum class TextId
{
    TabOverview = 0,
    TabSpectrum,
    TabStereo,
    TabLoudness,
    HeaderFreeze,
    HeaderFrozen,
    HeaderReset,
    HeaderHelp,
    HeaderSettings,

    // Spectrum controls & tooltips
    TooltipLiveCurve,
    TooltipRefCurve,
    TooltipAvgMaxCurve,
    TooltipLoadRef,
    TooltipClearRef,
    TooltipCaptureAvg,
    TooltipMatchRef,
    TooltipClearAvg,
    TooltipClearBands,
    TooltipBandStrip,
    TooltipRtaMode,
    TooltipSpecMode,
    TooltipRtaEngine,
    TooltipRtaDetector,
    TooltipWeighting,
    TooltipRtaChannel,
    TooltipRtaRange,
    TooltipRtaRelease,
    TooltipResetZoom,
    TooltipSgSize,
    TooltipSgOverlap,
    TooltipSgWindow,
    TooltipSgChannel,
    TooltipSgHold,
    TooltipSgReset,

    // Stereo / VU / Loudness / Dock tooltips
    TooltipSpdMode,
    TooltipScopeMode,
    TooltipScopeLines,
    TooltipScopeNorm,
    TooltipScopePers,
    TooltipScopeRes,
    TooltipCorrelator,
    TooltipMidSide,
    TooltipStereoWidth,
    TooltipVuMeter,
    TooltipPpmMeter,
    TooltipVuRef,
    TooltipLufsDecoupled,
    TooltipLufsTarget,
    TooltipLufsHistory,
    TooltipCrestDr,
    TooltipTruePeak,
    TooltipPeakScale,
    TooltipSumMeter,
    TooltipOverLed,
    TooltipPeakHoldReset,
    TooltipBitTransparent,
    TooltipLanguage,

    // Help dialog
    HelpDialogTitle,
    HelpShowTooltipsToggle,
    HelpCloseButton,
    HelpCardAudibleTitle,
    HelpCardAudibleBody,
    HelpCardCurvesTitle,
    HelpCardCurvesBody,
    HelpCardBandsTitle,
    HelpCardBandsBody,
    HelpCardRtaSpecTitle,
    HelpCardRtaSpecBody,
    HelpCardStereoTitle,
    HelpCardStereoBody,
    HelpCardVuPpmTitle,
    HelpCardVuPpmBody,
    HelpCardPeakLufsTitle,
    HelpCardPeakLufsBody,
    HelpCardBitTransTitle,
    HelpCardBitTransBody,

    // Settings / Menu labels
    SettingsTitle,
    SettingsClose,
    MenuShowTooltips,
    MenuLanguage,
    MenuReportBug,
    MenuCopySystemInfo,
    StatusBitTransparent,
    StatusAuditionActive,

    Count
};

inline constexpr const char* kSupportUrl =
    "https://github.com/studioinsound-audio/monolith-analyzer";
inline constexpr const char* kBugReportBaseUrl =
    "https://github.com/studioinsound-audio/monolith-analyzer/issues/new";

struct SystemInfoContext
{
    juce::String version;
    juce::String formatName;
    double sampleRate = 0.0;
    int blockSize = 0;
    Language language = Language::English;
};

const char* languageCode(Language lang) noexcept;
juce::String languageNativeName(Language lang);
Language parseLanguageCode(const juce::String& code) noexcept;
bool isCjkLanguage(Language lang) noexcept;

juce::String getText(TextId id, Language lang);

juce::File getGlobalSettingsFile();
Language loadGlobalLanguagePreference() noexcept;
void saveGlobalLanguagePreference(Language lang) noexcept;
Language loadLanguagePreferenceFromFile(const juce::File& file) noexcept;
bool saveLanguagePreferenceToFile(const juce::File& file, Language lang) noexcept;

juce::String buildSystemInfoReport(const SystemInfoContext& ctx);
juce::URL buildBugReportUrl(const SystemInfoContext& ctx);
} // namespace obelisk::analyzer::state
