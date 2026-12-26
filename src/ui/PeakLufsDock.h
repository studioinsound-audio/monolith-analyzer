#pragma once

#include "PluginProcessor.h"
#include "obelisk_ui/ObeliskLookAndFeel.h"
#include "obelisk_ui/ObeliskTheme.h"
#include "state/Localization.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

namespace obelisk::analyzer::ui
{
/**
 * Retractable 252px right metering dock:
 * - Explicit micro-legend (RMS solid, PEAK/TP soft, Target dashed line)
 * - Left numeric dB ruler (0 dB highlight) across L, R, SUM (L+R-6), and Slate-Blue LUFS Short-Term bar
 * - Clickable OVER (>3 consecutive 0 dBFS) LEDs and Peak Hold resets with localized column labels
 * - Decoupled LUFS card + compact Multiband Correlation (LOW / MID / HIGH)
 */
class PeakLufsDock : public juce::Component
{
public:
    explicit PeakLufsDock(MonolithAnalyzerAudioProcessor& processor);
    ~PeakLufsDock() override = default;

    void resized() override;
    void paint(juce::Graphics& g) override;

    void refreshFromProcessor(const dsp::MeterSnapshot& snapshot, state::Language lang);
    void setLanguage(state::Language lang);

private:
    float mapPeakScaleNorm(float db, state::PeakScale scale) const noexcept;
    void cycleChoiceParam(const char* paramId, int count);
    static juce::String formatDbReadout(float db);

    MonolithAnalyzerAudioProcessor& processor;
    state::Language activeLang = state::Language::English;
    dsp::MeterSnapshot latestSnapshot {};

    juce::ComboBox scaleBox;
    obelisk::ui::ObeliskPillButton overLBtn { "L", obelisk::ui::colors::ClipRed };
    obelisk::ui::ObeliskPillButton overRBtn { "R", obelisk::ui::colors::ClipRed };

    juce::TextButton holdLBtn { "-inf" };
    juce::TextButton holdRBtn { "-inf" };
    juce::TextButton holdSumBtn { "-inf" };
    obelisk::ui::ObeliskPillButton lufsNumBtn { "MODE", obelisk::ui::colors::BrandAmber };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> scaleAtt;

    juce::Rectangle<float> cardBounds;
    juce::Rectangle<float> legendArea;
    juce::Rectangle<float> meterWellBounds;
    juce::Rectangle<float> barPlotArea;
    juce::Rectangle<float> sumHeaderBounds;
    juce::Rectangle<float> lufsHeaderBounds;
    juce::Rectangle<float> lufsShortReadoutBounds;
    juce::Rectangle<float> lufsCardBounds;
    juce::Rectangle<float> corrCardBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PeakLufsDock)
};
} // namespace obelisk::analyzer::ui
