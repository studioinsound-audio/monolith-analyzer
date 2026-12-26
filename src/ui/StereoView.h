#pragma once

#include "PluginProcessor.h"
#include "obelisk_ui/ObeliskLookAndFeel.h"
#include "obelisk_ui/ObeliskTheme.h"
#include "state/Localization.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace obelisk::analyzer::ui
{
/**
 * Stereo & Phase diagnostics view:
 * - Compact Overview mode: toggles SPD (polar) vs Phase Scope (Goniometer) + Correlation bar.
 * - Full Stereo Tab mode: dual side-by-side Polar SPD and Phase Scope + full Correlator, Mid/Side, and Width %.
 */
class StereoView : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    StereoView(MonolithAnalyzerAudioProcessor& processor, bool isCompactOverview);
    ~StereoView() override = default;

    void resized() override;
    void paint(juce::Graphics& g) override;

    void refreshFromProcessor(const dsp::MeterSnapshot& snapshot, state::Language lang);
    void setLanguage(state::Language lang);

private:
    void paintSpd(juce::Graphics& g, juce::Rectangle<float> bounds) const;
    void paintScope(juce::Graphics& g, juce::Rectangle<float> bounds) const;
    void paintCorrelationBar(juce::Graphics& g, juce::Rectangle<float> barArea, float corr) const;

    void toggleBoolParam(const char* paramId);
    void cycleChoiceParam(const char* paramId, int count);
    void setChoiceParam(const char* paramId, int idx);

    MonolithAnalyzerAudioProcessor& processor;
    bool compact = false;
    state::Language activeLang = state::Language::English;
    dsp::MeterSnapshot latestSnapshot {};

    // Overview switcher
    obelisk::ui::ObeliskPillButton spdBtn { "SPD", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton scopeBtn { "SCOPE", obelisk::ui::colors::BrandAmber };

    // Full view controls
    obelisk::ui::ObeliskPillButton linesBtn { "LINES", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton normBtn { "NORM", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton persBtn { "PERS: MED", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton resBtn { "RES: MED", obelisk::ui::colors::BrandAmber };

    juce::Rectangle<float> spdBounds;
    juce::Rectangle<float> scopeBounds;
    juce::Rectangle<float> corrBarBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StereoView)
};
} // namespace obelisk::analyzer::ui
