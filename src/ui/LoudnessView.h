#pragma once

#include "PluginProcessor.h"
#include "obelisk_ui/AnalogVuMeter.h"
#include "obelisk_ui/ObeliskLookAndFeel.h"
#include "obelisk_ui/ObeliskTheme.h"
#include "state/Localization.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace obelisk::analyzer::ui
{
/**
 * Loudness, VU & PPM view:
 * - Compact Overview mode: VU/PPM switchable AnalogVuMeter card + Loudness & Mid/Side card.
 * - Full Loudness Tab mode: Dual large AnalogVuMeter ("VU" + "PPM") + ITU-R BS.1770-4
 *   Target Presets (EBU -23, ATSC -24, OP-59 -24, TR-B32 -24, Apple -16, Stream -14, Custom),
 *   scrolling LUFS History Graph, and 8-cell dynamics matrix.
 */
class LoudnessView : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    LoudnessView(MonolithAnalyzerAudioProcessor& processor, bool isCompactOverview);
    ~LoudnessView() override = default;

    void resized() override;
    void paint(juce::Graphics& g) override;

    void refreshFromProcessor(const dsp::MeterSnapshot& snapshot, state::Language lang);
    void setLanguage(state::Language lang);

private:
    void paintHistoryGraph(juce::Graphics& g, juce::Rectangle<float> bounds) const;
    void cycleChoiceParam(const char* paramId, int count);
    void setChoiceParam(const char* paramId, int idx);

    MonolithAnalyzerAudioProcessor& processor;
    bool compact = false;
    state::Language activeLang = state::Language::English;
    dsp::MeterSnapshot latestSnapshot {};
    std::array<float, dsp::LoudnessMeter::kHistoryCapacity> historyBuf {};
    int historyCount = 0;

    // Shared / Compact VU/PPM controls
    obelisk::ui::AnalogVuMeter vuMeter { "VU" };
    obelisk::ui::AnalogVuMeter ppmMeter { "PPM" };

    obelisk::ui::ObeliskPillButton ovVuBtn { "VU", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton ovPpmBtn { "PPM", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton ovLufsModeBtn { "INT", obelisk::ui::colors::BrandAmber };

    obelisk::ui::ObeliskPillButton refCalBtn { "REF -18 dBFS", obelisk::ui::colors::BrandAmber };
    std::array<std::unique_ptr<obelisk::ui::ObeliskPillButton>, 7> stdBtns;

    juce::Rectangle<float> leftCardBounds;
    juce::Rectangle<float> rightCardBounds;
    juce::Rectangle<float> bottomCardBounds;
    juce::Rectangle<float> historyArea;
    juce::Rectangle<float> matrixArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LoudnessView)
};
} // namespace obelisk::analyzer::ui
