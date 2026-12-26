#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "state/Localization.h"
#include "state/ParameterIds.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>

#define REQUIRE(cond, msg)                                                  \
    do                                                                      \
    {                                                                       \
        if (!(cond))                                                        \
        {                                                                   \
            std::cerr << "[FAIL] SmokeTest: " << (msg) << "\n";             \
            return 1;                                                       \
        }                                                                   \
    } while (false)

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    obelisk::analyzer::MonolithAnalyzerAudioProcessor processor;
    processor.prepareToPlay(48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> baseEditor(processor.createEditor());
    auto* editor = dynamic_cast<obelisk::analyzer::MonolithAnalyzerAudioProcessorEditor*>(baseEditor.get());
    REQUIRE(editor != nullptr, "Failed to create MonolithAnalyzerAudioProcessorEditor");
    REQUIRE(editor->hasValidBrandLogo(), "Embedded InSound audio SVG logo failed to load");

    editor->setVisible(true);

    // Verify all 3 tabs (SPECTRUM, STEREO, LOUDNESS) and 3 proportional vector sizes
    const int sizes[3][2] = { { 1040, 585 }, { 1560, 878 }, { 780, 439 } };
    for (int tab = 0; tab < 3; ++tab)
    {
        editor->setActiveTab(tab);
        REQUIRE(editor->getActiveTab() == tab, "Active tab switch failed");

        const int w = sizes[tab % 3][0];
        const int h = sizes[tab % 3][1];
        editor->setSize(w, h);

        juce::Image img(juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
        juce::Graphics g(img);
        editor->paintEntireComponent(g, false);

        const auto cTop = img.getPixelAt(w / 2, 10);
        const auto cBody = img.getPixelAt(w / 2, h / 2);
        REQUIRE(cTop.getAlpha() == 255 && cBody.getAlpha() == 255, "Rendered UI contains transparent pixels");
    }

    // Exercise Dock collapse / expand + MODE popover + SUB-FOCUS + Spectrogram paint
    editor->setActiveTab(0);
    editor->setSize(1040, 585);
    editor->getSpectrumView().setModePopoverOpen(true);
    REQUIRE(editor->getSpectrumView().isModePopoverOpen(), "MODE popover failed to open");
    editor->getSpectrumView().setSubFocusEnabled(true);
    REQUIRE(editor->getSpectrumView().isSubFocusEnabled(), "SUB-FOCUS failed to engage");
    if (auto* dockP = processor.getApvts().getParameter(obelisk::analyzer::state::param_ids::dockVisible))
        dockP->setValueNotifyingHost(0.0f);
    if (auto* spP = processor.getApvts().getParameter(obelisk::analyzer::state::param_ids::spectrumMode))
        spP->setValueNotifyingHost(1.0f);
    {
        juce::Image img(juce::Image::ARGB, 1040, 585, true, juce::SoftwareImageType());
        juce::Graphics g(img);
        editor->paintEntireComponent(g, false);
    }
    editor->getSpectrumView().setModePopoverOpen(false);
    editor->getSpectrumView().setSubFocusEnabled(false);

    // Exercise ? HelpDialog and Gear SettingsOverlay
    editor->setHelpOverlayVisible(true);
    REQUIRE(editor->isHelpOverlayVisible(), "Help dialog failed to open");
    {
        juce::Image img(juce::Image::ARGB, 1040, 585, true, juce::SoftwareImageType());
        juce::Graphics g(img);
        editor->paintEntireComponent(g, false);
    }
    editor->setHelpOverlayVisible(false);

    editor->setSettingsOverlayVisible(true);
    REQUIRE(editor->isSettingsOverlayVisible(), "Settings overlay failed to open");
    {
        juce::Image img(juce::Image::ARGB, 1040, 585, true, juce::SoftwareImageType());
        juce::Graphics g(img);
        editor->paintEntireComponent(g, false);
    }
    editor->setSettingsOverlayVisible(false);

    // Cycle all 5 languages
    for (int i = 0; i < obelisk::analyzer::state::kLanguageCount; ++i)
    {
        const auto lang = static_cast<obelisk::analyzer::state::Language>(i);
        editor->applyLanguage(lang, false);
        REQUIRE(editor->getActiveLanguage() == lang, "Language switch failed");
    }

    // Multi-instance simultaneous processors + editors (IPC + concurrent rendering)
    {
        obelisk::analyzer::MonolithAnalyzerAudioProcessor proc2;
        proc2.prepareToPlay(48000.0, 512);
        processor.setTrackDisplayName("Kick");
        proc2.setTrackDisplayName("Bass");

        REQUIRE(processor.listIpcPeers().size() >= 1, "First instance did not discover second instance via IPC");
        REQUIRE(proc2.listIpcPeers().size() >= 1, "Second instance did not discover first instance via IPC");

        std::unique_ptr<juce::AudioProcessorEditor> baseEditor2(proc2.createEditor());
        auto* editor2 = dynamic_cast<obelisk::analyzer::MonolithAnalyzerAudioProcessorEditor*>(baseEditor2.get());
        REQUIRE(editor2 != nullptr, "Failed to create second simultaneous editor");
        editor2->setVisible(true);
        editor2->setSize(1040, 585);

        editor->getSpectrumView().setModePopoverOpen(true);
        juce::Image img1(juce::Image::ARGB, 1040, 585, true, juce::SoftwareImageType());
        juce::Image img2(juce::Image::ARGB, 1040, 585, true, juce::SoftwareImageType());
        {
            juce::Graphics g1(img1);
            editor->paintEntireComponent(g1, false);
            juce::Graphics g2(img2);
            editor2->paintEntireComponent(g2, false);
        }
        editor->getSpectrumView().setModePopoverOpen(false);

        // Open, paint, and close Multi-Track IpcPopover while watching proc2
        processor.toggleIpcWatchedPeer(proc2.getIpcInstanceId());
        editor->getSpectrumView().setIpcPopoverOpen(true);
        REQUIRE(editor->getSpectrumView().isIpcPopoverOpen(), "IpcPopover failed to open");
        {
            juce::Graphics g1(img1);
            editor->paintEntireComponent(g1, false);
        }
        editor->getSpectrumView().setIpcPopoverOpen(false);
        processor.clearIpcWatchedPeers();
    }

    std::cout << "[PASS] MonolithAnalyzerUiSmokeTest passed (3 tabs, Dock/MODE/SubFocus/Spec, 3 sizes, Help/Settings, 5 languages, SVG logo, 2-instance editors).\n";
    return 0;
}
