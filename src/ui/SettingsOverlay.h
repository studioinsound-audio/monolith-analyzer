#pragma once

#include "PluginProcessor.h"
#include "obelisk_ui/ObeliskLookAndFeel.h"
#include "obelisk_ui/ObeliskTheme.h"
#include "state/Localization.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>

namespace obelisk::analyzer::ui
{
/**
 * Gear Settings modal overlay organizing Peak/LUFS, Spectrum/Reference, Spectrogram,
 * Phase Scope, Language (5 languages), and Report a Bug / Diagnostics.
 */
class SettingsOverlay : public juce::Component
{
public:
    explicit SettingsOverlay(MonolithAnalyzerAudioProcessor& processor);
    ~SettingsOverlay() override = default;

    void resized() override;
    void paint(juce::Graphics& g) override;

    void refreshFromProcessor(state::Language lang);
    void setLanguage(state::Language lang);

    std::function<void()> onClose;
    std::function<void()> onLoadReference;
    std::function<void()> onClearReference;
    std::function<void(state::Language lang)> onLanguageSelected;
    std::function<void()> onReportBug;
    std::function<void()> onCopySystemInfo;

private:
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    MonolithAnalyzerAudioProcessor& processor;
    state::Language activeLang = state::Language::English;

    obelisk::ui::ObeliskPillButton closeBtn { "CLOSE", obelisk::ui::colors::BrandAmberBright };

    // Col 1: Peak & LUFS
    juce::ComboBox peakScaleBox;
    juce::ToggleButton tpToggle { "True Peak (4x)" };
    juce::ComboBox lufsStdBox;
    juce::Slider customLufsSlider;
    juce::ComboBox vuRefBox;

    // Col 2: Spectrum, Reference & Spectrogram
    juce::ComboBox rtaResBox;
    obelisk::ui::ObeliskPillButton loadRefBtn { "Load Audio...", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton clearRefBtn { "Clear", obelisk::ui::colors::BrandAmber };
    juce::ToggleButton autoMatchToggle { "Auto-Match Ref" };
    juce::ToggleButton fullRangeToggle { "Full Range (10 Hz - 40 kHz)" };
    juce::ComboBox sgSizeBox;
    juce::ComboBox sgWinBox;

    // Col 3: Stereo, Language & Support
    juce::ToggleButton normScopeToggle { "Normalize Scope" };
    juce::ComboBox weightBox;
    juce::ComboBox langBox;
    juce::ComboBox meterIntBox;
    juce::TextEditor trackNameEdit;
    obelisk::ui::ObeliskPillButton copyDiagBtn { "Copy System Diagnostics", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton reportBugBtn { "Report a Bug (GitHub)", obelisk::ui::colors::BrandAmber };

    // Official APVTS Attachments (declared AFTER widgets for safe teardown)
    std::unique_ptr<ComboAttachment>  peakScaleAtt;
    std::unique_ptr<ButtonAttachment> tpAtt;
    std::unique_ptr<ComboAttachment>  lufsStdAtt;
    std::unique_ptr<SliderAttachment> customLufsAtt;
    std::unique_ptr<ComboAttachment>  vuRefAtt;
    std::unique_ptr<ComboAttachment>  rtaResAtt;
    std::unique_ptr<ButtonAttachment> autoMatchAtt;
    std::unique_ptr<ButtonAttachment> fullRangeAtt;
    std::unique_ptr<ComboAttachment>  sgSizeAtt;
    std::unique_ptr<ComboAttachment>  sgWinAtt;
    std::unique_ptr<ButtonAttachment> normScopeAtt;
    std::unique_ptr<ComboAttachment>  weightAtt;
    std::unique_ptr<ComboAttachment>  meterIntAtt;

    juce::Rectangle<int> dialogBounds;
    juce::Rectangle<float> col1Bounds;
    juce::Rectangle<float> col2Bounds;
    juce::Rectangle<float> col3Bounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsOverlay)
};
} // namespace obelisk::analyzer::ui
