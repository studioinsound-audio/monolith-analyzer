#pragma once

#include "PluginProcessor.h"
#include "obelisk_ui/ObeliskLookAndFeel.h"
#include "obelisk_ui/ObeliskTheme.h"
#include "state/Localization.h"
#include "ui/AnalyzerLookAndFeel.h"
#include "ui/HelpDialogOverlay.h"
#include "ui/LoudnessView.h"
#include "ui/PeakLufsDock.h"
#include "ui/SettingsOverlay.h"
#include "ui/SpectrumView.h"
#include "ui/StereoView.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

namespace obelisk::analyzer
{
class MonolithAnalyzerAudioProcessorEditor : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit MonolithAnalyzerAudioProcessorEditor(MonolithAnalyzerAudioProcessor& processor);
    ~MonolithAnalyzerAudioProcessorEditor() override;

    void resized() override;

    void setActiveTab(int tabIdx);
    int getActiveTab() const noexcept { return activeTab; }

    void applyLanguage(state::Language lang, bool persistGlobal = false);
    state::Language getActiveLanguage() const noexcept { return activeLanguage; }

    void setHelpOverlayVisible(bool visible);
    bool isHelpOverlayVisible() const noexcept { return helpOverlay.isVisible(); }

    void setSettingsOverlayVisible(bool visible);
    bool isSettingsOverlayVisible() const noexcept { return settingsOverlay.isVisible(); }

    ui::SpectrumView& getSpectrumView() noexcept { return spectrumView; }
    bool isDockVisible() const noexcept { return dockOpen; }

    bool hasValidBrandLogo() const noexcept { return brandLogoDrawable != nullptr; }

private:
    class ContentCanvas : public juce::Component
    {
    public:
        explicit ContentCanvas(MonolithAnalyzerAudioProcessorEditor& o) : owner(o) {}
        void paint(juce::Graphics& g) override { owner.paintCanvas(g); }

    private:
        MonolithAnalyzerAudioProcessorEditor& owner;
    };

    void paintCanvas(juce::Graphics& g);
    void layoutFixedCanvas();
    void timerCallback() override;
    void syncUiFromProcessorState(bool forceCanvasRepaint = false);
    void rebuildPresetMenu();
    void enterPresetSaveMode(bool show);
    void commitUserPresetSave();
    void applyTooltipPreference();
    state::SystemInfoContext makeSystemInfoContext() const;

    MonolithAnalyzerAudioProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;

    ui::AnalyzerLookAndFeel lookAndFeel;
    std::unique_ptr<juce::Drawable> brandLogoDrawable;

    ContentCanvas content { *this };

    // Single-Row Symmetric #F5B400 Header (Left tabs | Centered Title | Right controls)
    obelisk::ui::ObeliskPillButton tabSpectrumBtn { "SPECTRUM", obelisk::ui::colors::BrandAmberBright };
    obelisk::ui::ObeliskPillButton tabStereoBtn   { "STEREO", obelisk::ui::colors::BrandAmberBright };
    obelisk::ui::ObeliskPillButton tabLoudnessBtn { "LOUDNESS", obelisk::ui::colors::BrandAmberBright };

    obelisk::ui::ObeliskPillButton freezeBtn   { "FREEZE", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton abABtn      { "A", obelisk::ui::colors::BrandAmberBright };
    obelisk::ui::ObeliskPillButton abBBtn      { "B", obelisk::ui::colors::BrandAmberBright };
    obelisk::ui::ObeliskPillButton resetBtn    { "RESET", obelisk::ui::colors::BrandAmberBright };
    obelisk::ui::ObeliskPillButton helpBtn     { "?", obelisk::ui::colors::BrandAmberBright };
    obelisk::ui::ObeliskPillButton settingsBtn { "", obelisk::ui::colors::BrandAmberBright };

    // 3 Primary Clean Views + Retractable Right Dock
    ui::SpectrumView spectrumView;
    ui::StereoView stereoView;
    ui::LoudnessView loudnessView;
    ui::PeakLufsDock rightDock;

    // Footer Controls (TP/PK + Factory/User Presets + Save/Delete + Language)
    obelisk::ui::ObeliskPillButton footTpBtn { "TP", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton footPkBtn { "PK", obelisk::ui::colors::BrandAmber };

    juce::ComboBox presetBox;
    juce::StringArray userPresetNames;
    juce::String selectedUserPreset;
    obelisk::ui::ObeliskPillButton presetSaveBtn   { "+", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton presetDeleteBtn { "x", obelisk::ui::colors::FloorTerracotta };
    juce::TextEditor presetNameInput;
    obelisk::ui::ObeliskPillButton presetOkBtn     { "OK", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton presetCancelBtn { "X", obelisk::ui::colors::BrandAmber };
    bool presetSaveMode = false;

    obelisk::ui::ObeliskPillButton langBtn { "EN", obelisk::ui::colors::BrandAmber };

    // Overlays
    ui::HelpDialogOverlay helpOverlay;
    ui::SettingsOverlay settingsOverlay;

    // 30 fps message-thread timer (avoids Direct2D VBlankAttachment contention across multiple DAW windows)
    int activeTab = 0;
    bool dockOpen = true;
    bool frozen = false;
    bool auditionActive = false;
    bool lastPaintedFrozen = false;
    bool lastPaintedAudition = false;
    bool lastPaintedSweep = false;
    int lastPaintedSweepHz = -1;
    int lastPaintedAbSlot = -1;
    bool lastPaintedUseTp = true;
    bool lastPaintedSaveMode = false;
    dsp::MeterSnapshot latestSnapshot {};

    juce::Rectangle<float> footerLogoBounds;
    juce::Rectangle<float> liveLedBounds;
    juce::Rectangle<float> frozenLedBounds;

    state::Language activeLanguage = state::Language::English;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MonolithAnalyzerAudioProcessorEditor)
};
} // namespace obelisk::analyzer
