#include "PluginEditor.h"
#include "state/ParameterIds.h"
#include "state/PresetManager.h"
#include <algorithm>

namespace obelisk::analyzer
{
namespace
{
constexpr int kVirtualWidth = 1040;
constexpr int kVirtualHeight = 585;
constexpr int kHeaderHeight = 40; // Single-row balanced header (title aligned with buttons)
constexpr int kFooterHeight = 36;
} // namespace

MonolithAnalyzerAudioProcessorEditor::MonolithAnalyzerAudioProcessorEditor(MonolithAnalyzerAudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      apvts(p.getApvts()),
      spectrumView(p),
      stereoView(p, false),
      loudnessView(p, false),
      rightDock(p),
      settingsOverlay(p)
{
    setLookAndFeel(&lookAndFeel);
    brandLogoDrawable = obelisk::ui::createInSoundLogoDrawable();

    addAndMakeVisible(content);

    // Header Segmented Tabs (Left)
    auto setupHeaderTab = [this](obelisk::ui::ObeliskPillButton& b,
                                 obelisk::ui::ObeliskPillButton::SegmentEdge edge,
                                 int tabIdx)
    {
        b.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::HeaderAmber);
        b.setSegmentEdge(edge);
        b.setClickingTogglesState(false);
        b.onClick = [this, tabIdx] { setActiveTab(tabIdx); };
        content.addAndMakeVisible(b);
    };

    setupHeaderTab(tabSpectrumBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Left, 0);
    setupHeaderTab(tabStereoBtn,   obelisk::ui::ObeliskPillButton::SegmentEdge::Middle, 1);
    setupHeaderTab(tabLoudnessBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Right, 2);

    // Right Header Controls: FREEZE + A/B + RESET + ? + Gear
    freezeBtn.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::DarkAutoLearn);
    freezeBtn.setClickingTogglesState(false);
    freezeBtn.onClick = [this] {
        if (auto* param = apvts.getParameter(state::param_ids::freezeDisplay))
            state::setParamNormalizedWithGesture(param, param->getValue() >= 0.5f ? 0.0f : 1.0f);
        syncUiFromProcessorState(true);
    };
    content.addAndMakeVisible(freezeBtn);

    auto setupAb = [this](obelisk::ui::ObeliskPillButton& b, obelisk::ui::ObeliskPillButton::SegmentEdge edge, int slot)
    {
        b.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::HeaderAmber);
        b.getProperties().set("abButton", true);
        b.setSegmentEdge(edge);
        b.setClickingTogglesState(false);
        b.onClick = [this, slot] {
            processor.selectAbSlot(slot);
            setActiveTab(processor.getActiveTab());
            spectrumView.syncAfterExternalStateChange();
            settingsOverlay.refreshFromProcessor(activeLanguage);
            layoutFixedCanvas();
            syncUiFromProcessorState(true);
        };
        content.addAndMakeVisible(b);
    };
    setupAb(abABtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Left, 0);
    setupAb(abBBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Right, 1);

    resetBtn.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::HeaderAmber);
    resetBtn.setClickingTogglesState(false);
    resetBtn.onClick = [this] {
        processor.resetAllMeters();
        spectrumView.clearBandSoloMute();
        spectrumView.resetZoom();
        latestSnapshot = processor.getMeterSnapshot();
        syncUiFromProcessorState(true);
    };
    content.addAndMakeVisible(resetBtn);

    helpBtn.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::HeaderAmber);
    helpBtn.setClickingTogglesState(false);
    helpBtn.onClick = [this] { setHelpOverlayVisible(!helpOverlay.isVisible()); };
    content.addAndMakeVisible(helpBtn);

    settingsBtn.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::HeaderAmber);
    settingsBtn.getProperties().set("icon", "gear");
    settingsBtn.setClickingTogglesState(false);
    settingsBtn.onClick = [this] { setSettingsOverlayVisible(!settingsOverlay.isVisible()); };
    content.addAndMakeVisible(settingsBtn);

    // Main Views & Retractable Right Dock
    content.addAndMakeVisible(spectrumView);
    content.addChildComponent(stereoView);
    content.addChildComponent(loudnessView);
    content.addAndMakeVisible(rightDock);

    spectrumView.onAuditionChanged = [this] { syncUiFromProcessorState(true); };
    spectrumView.onDockToggled = [this] {
        if (auto* param = apvts.getParameter(state::param_ids::dockVisible))
            state::setParamNormalizedWithGesture(param, param->getValue() >= 0.5f ? 0.0f : 1.0f);
        layoutFixedCanvas();
        syncUiFromProcessorState(true);
    };

    // Footer TP/PK + Preset Manager (7 Factory + Unlimited User Presets) + Language
    footTpBtn.setSegmentEdge(obelisk::ui::ObeliskPillButton::SegmentEdge::Left);
    footTpBtn.setClickingTogglesState(false);
    footTpBtn.onClick = [this] {
        state::setParamNormalizedWithGesture(apvts.getParameter(state::param_ids::truePeakOn), 1.0f);
        syncUiFromProcessorState(true);
    };
    content.addAndMakeVisible(footTpBtn);

    footPkBtn.setSegmentEdge(obelisk::ui::ObeliskPillButton::SegmentEdge::Right);
    footPkBtn.setClickingTogglesState(false);
    footPkBtn.onClick = [this] {
        state::setParamNormalizedWithGesture(apvts.getParameter(state::param_ids::truePeakOn), 0.0f);
        syncUiFromProcessorState(true);
    };
    content.addAndMakeVisible(footPkBtn);

    presetBox.onChange = [this] {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id <= state::PresetManager::kFactoryCount)
        {
            const int fIdx = id - 1;
            selectedUserPreset.clear();
            state::PresetManager::applyFactoryPreset(fIdx, apvts);
            if (fIdx == 3) // Sub-Focus preset
                spectrumView.setSubFocusEnabled(true);
            else if (spectrumView.isSubFocusEnabled())
                spectrumView.setSubFocusEnabled(false);
            syncUiFromProcessorState(true);
        }
        else if (id >= 100)
        {
            const int uIdx = id - 100;
            if (uIdx >= 0 && uIdx < userPresetNames.size())
            {
                selectedUserPreset = userPresetNames[uIdx];
                state::PresetManager::loadUserPreset(selectedUserPreset, apvts);
                syncUiFromProcessorState(true);
            }
        }
        presetDeleteBtn.setEnabled(selectedUserPreset.isNotEmpty());
    };
    content.addAndMakeVisible(presetBox);

    presetSaveBtn.setClickingTogglesState(false);
    presetSaveBtn.onClick = [this] { enterPresetSaveMode(true); };
    content.addAndMakeVisible(presetSaveBtn);

    presetDeleteBtn.setClickingTogglesState(false);
    presetDeleteBtn.setEnabled(false);
    presetDeleteBtn.onClick = [this] {
        if (selectedUserPreset.isNotEmpty() && state::PresetManager::deleteUserPreset(selectedUserPreset))
        {
            selectedUserPreset.clear();
            rebuildPresetMenu();
        }
    };
    content.addAndMakeVisible(presetDeleteBtn);

    presetNameInput.setTextToShowWhenEmpty("Preset name...", obelisk::ui::colors::TextSecondary);
    presetNameInput.onReturnKey = [this] { commitUserPresetSave(); };
    presetNameInput.onEscapeKey = [this] { enterPresetSaveMode(false); };
    content.addChildComponent(presetNameInput);

    presetOkBtn.setClickingTogglesState(false);
    presetOkBtn.onClick = [this] { commitUserPresetSave(); };
    content.addChildComponent(presetOkBtn);

    presetCancelBtn.setClickingTogglesState(false);
    presetCancelBtn.onClick = [this] { enterPresetSaveMode(false); };
    content.addChildComponent(presetCancelBtn);

    langBtn.setClickingTogglesState(false);
    langBtn.onClick = [this] {
        const int next = (static_cast<int>(activeLanguage) + 1) % state::kLanguageCount;
        applyLanguage(static_cast<state::Language>(next), true);
    };
    content.addAndMakeVisible(langBtn);

    // Overlays
    helpOverlay.onClose = [this] { setHelpOverlayVisible(false); };
    helpOverlay.onTooltipsToggled = [this](bool enabled) {
        processor.setShowTooltips(enabled);
        applyTooltipPreference();
    };
    content.addChildComponent(helpOverlay);

    settingsOverlay.onClose = [this] { setSettingsOverlayVisible(false); };
    settingsOverlay.onLoadReference = [this] {
        setSettingsOverlayVisible(false);
        spectrumView.triggerLoadReference();
    };
    settingsOverlay.onClearReference = [this] {
        processor.clearReferenceAudioFile();
        syncUiFromProcessorState();
    };
    settingsOverlay.onLanguageSelected = [this](state::Language lang) { applyLanguage(lang, true); };
    settingsOverlay.onCopySystemInfo = [this] {
        juce::SystemClipboard::copyTextToClipboard(state::buildSystemInfoReport(makeSystemInfoContext()));
    };
    settingsOverlay.onReportBug = [this] {
        state::buildBugReportUrl(makeSystemInfoContext()).launchInDefaultBrowser();
    };
    content.addChildComponent(settingsOverlay);

    rebuildPresetMenu();
    applyLanguage(state::loadGlobalLanguagePreference(), false);
    applyTooltipPreference();
    setActiveTab(processor.getActiveTab());

    setResizable(true, true);
    if (auto* editorConstrainer = getConstrainer())
    {
        editorConstrainer->setFixedAspectRatio(static_cast<double>(kVirtualWidth) / static_cast<double>(kVirtualHeight));
        editorConstrainer->setSizeLimits(520, 293, 2080, 1170);
    }
    setSize(kVirtualWidth, kVirtualHeight);
    layoutFixedCanvas();
    syncUiFromProcessorState(true);

    processor.setEditorOpen(true);

    // 30 fps message-thread timer (stable across multiple concurrent DAW plugin windows)
    startTimerHz(30);
}

MonolithAnalyzerAudioProcessorEditor::~MonolithAnalyzerAudioProcessorEditor()
{
    stopTimer();
    processor.setEditorOpen(false);
    tooltipWindow.reset();
    setLookAndFeel(nullptr);
}

void MonolithAnalyzerAudioProcessorEditor::resized()
{
    const float sx = static_cast<float>(getWidth()) / static_cast<float>(kVirtualWidth);
    const float sy = static_cast<float>(getHeight()) / static_cast<float>(kVirtualHeight);
    content.setBounds(0, 0, kVirtualWidth, kVirtualHeight);
    content.setTransform(juce::AffineTransform::scale(sx, sy));
    layoutFixedCanvas();
}

void MonolithAnalyzerAudioProcessorEditor::layoutFixedCanvas()
{
    const auto& ptrs = processor.getParamPointers();
    dockOpen = (ptrs.dockVisible == nullptr) || (ptrs.dockVisible->load() >= 0.5f);

    // Single-Row Header (y=0..40): Left Tabs | Centered Title | Right Controls
    const int hdrY = 9;
    const int hdrH = 22;
    tabSpectrumBtn.setBounds(14, hdrY, 74, hdrH);
    tabStereoBtn.setBounds(88, hdrY, 62, hdrH);
    tabLoudnessBtn.setBounds(150, hdrY, 74, hdrH);

    settingsBtn.setBounds(kVirtualWidth - 14 - 26, hdrY, 26, hdrH);
    helpBtn.setBounds(settingsBtn.getX() - 5 - 24, hdrY, 24, hdrH);
    resetBtn.setBounds(helpBtn.getX() - 5 - 56, hdrY, 56, hdrH);
    abBBtn.setBounds(resetBtn.getX() - 5 - 22, hdrY, 22, hdrH);
    abABtn.setBounds(abBBtn.getX() - 22, hdrY, 22, hdrH);
    freezeBtn.setBounds(abABtn.getX() - 6 - 82, hdrY, 82, hdrH);

    // Main Body (y=48..541 -> height 493px)
    const int bodyX = 12;
    const int bodyY = kHeaderHeight + 8;
    const int bodyH = kVirtualHeight - kHeaderHeight - kFooterHeight - 16; // 493 px
    const int dockW = 252;
    const int stageW = dockOpen ? (kVirtualWidth - 24 - dockW - 10) : (kVirtualWidth - 24);

    spectrumView.setBounds(bodyX, bodyY, stageW, bodyH);
    stereoView.setBounds(bodyX, bodyY, stageW, bodyH);
    loudnessView.setBounds(bodyX, bodyY, stageW, bodyH);

    rightDock.setVisible(dockOpen);
    if (dockOpen)
        rightDock.setBounds(bodyX + stageW + 10, bodyY, dockW, bodyH);

    // Footer (y=549..585)
    const int footY = kVirtualHeight - kFooterHeight;
    footTpBtn.setBounds(14, footY + 8, 28, 20);
    footPkBtn.setBounds(42, footY + 8, 28, 20);

    presetBox.setBounds(78, footY + 8, 178, 20);
    presetSaveBtn.setBounds(260, footY + 8, 22, 20);
    presetDeleteBtn.setBounds(285, footY + 8, 22, 20);

    presetNameInput.setBounds(78, footY + 8, 162, 20);
    presetOkBtn.setBounds(244, footY + 8, 30, 20);
    presetCancelBtn.setBounds(277, footY + 8, 24, 20);

    footerLogoBounds = juce::Rectangle<float>((static_cast<float>(kVirtualWidth) - 110.0f) * 0.5f,
                                              static_cast<float>(footY) + 4.0f,
                                              110.0f, 28.0f);

    langBtn.setBounds(kVirtualWidth - 156, footY + 8, 48, 20);
    liveLedBounds = juce::Rectangle<float>(static_cast<float>(kVirtualWidth - 100), static_cast<float>(footY) + 13.5f, 9.0f, 9.0f);
    frozenLedBounds = juce::Rectangle<float>(static_cast<float>(kVirtualWidth - 56), static_cast<float>(footY) + 13.5f, 9.0f, 9.0f);

    const juce::Rectangle<int> overlayArea(0, kHeaderHeight, kVirtualWidth, kVirtualHeight - kHeaderHeight - kFooterHeight);
    helpOverlay.setBounds(overlayArea);
    settingsOverlay.setBounds(overlayArea);
}

void MonolithAnalyzerAudioProcessorEditor::paintCanvas(juce::Graphics& g)
{
    g.fillAll(obelisk::ui::colors::ChassisBase);

    // 1. Clean Single-Row #F5B400 Solar Amber Header (40 px, title aligned with buttons)
    g.setColour(obelisk::ui::colors::BrandAmber);
    g.fillRect(0, 0, kVirtualWidth, kHeaderHeight);
    g.setColour(obelisk::ui::colors::BrandAmberDark);
    g.fillRect(0.0f, static_cast<float>(kHeaderHeight) - 1.5f, static_cast<float>(kVirtualWidth), 1.5f);

    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(15.5f));
    g.drawText("MONOLITH ANALYZER", 230, 0, freezeBtn.getX() - 234, kHeaderHeight,
               juce::Justification::centred, false);

    // 2. Clean Footer Bar
    const int footY = kVirtualHeight - kFooterHeight;
    g.setColour(obelisk::ui::colors::ChassisBase);
    g.fillRect(0, footY, kVirtualWidth, kFooterHeight);
    g.setColour(obelisk::ui::colors::BorderTrack);
    g.drawLine(0.0f, static_cast<float>(footY), static_cast<float>(kVirtualWidth), static_cast<float>(footY), 1.0f);

    // Temporary amber filter pill (hidden when bit-transparent!)
    if (!presetSaveMode && (auditionActive || processor.isSweepAuditionActive()))
    {
        const juce::String msg = processor.isSweepAuditionActive()
                                     ? ("BAND-PASS " + juce::String(juce::roundToInt(processor.getSweepFreqHz())) + "Hz")
                                     : state::getText(state::TextId::StatusAuditionActive, activeLanguage);
        const juce::Rectangle<float> pill(314.0f, static_cast<float>(footY) + 8.0f, 138.0f, 20.0f);
        g.setColour(obelisk::ui::colors::BrandAmberBright);
        g.fillRoundedRectangle(pill, 4.0f);
        g.setColour(obelisk::ui::colors::BrandAmberDark);
        g.drawRoundedRectangle(pill, 4.0f, 1.0f);
        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.8f));
        g.drawFittedText(msg, pill.reduced(4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1);
    }

    // Mathematically Centered InSound audio Vector Brand Mark
    obelisk::ui::drawInSoundBrandLogo(g, footerLogoBounds, brandLogoDrawable.get());

    // LIVE / FROZEN circular LEDs
    g.setColour(frozen ? obelisk::ui::colors::ButtonIdle : obelisk::ui::colors::BrandAmber);
    g.fillEllipse(liveLedBounds);
    g.setColour(frozen ? obelisk::ui::colors::TextSecondary : obelisk::ui::colors::BrandAmberDark);
    g.drawEllipse(liveLedBounds, 1.0f);

    g.setColour(frozen ? obelisk::ui::colors::BrandAmber : obelisk::ui::colors::ButtonIdle);
    g.fillEllipse(frozenLedBounds);
    g.setColour(frozen ? obelisk::ui::colors::BrandAmberDark : obelisk::ui::colors::TextSecondary);
    g.drawEllipse(frozenLedBounds, 1.0f);

    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.5f));
    g.drawText("LIVE", juce::roundToInt(liveLedBounds.getRight()) + 4, footY, 30, kFooterHeight,
               juce::Justification::centredLeft, false);
    g.drawText("FROZEN", juce::roundToInt(frozenLedBounds.getRight()) + 4, footY, 46, kFooterHeight,
               juce::Justification::centredLeft, false);
}

void MonolithAnalyzerAudioProcessorEditor::rebuildPresetMenu()
{
    presetBox.clear(juce::dontSendNotification);
    const auto factories = state::PresetManager::getFactoryPresetNames();
    for (int i = 0; i < factories.size(); ++i)
        presetBox.addItem(factories[i], i + 1);

    userPresetNames = state::PresetManager::listUserPresets();
    if (!userPresetNames.isEmpty())
    {
        presetBox.addSeparator();
        for (int i = 0; i < userPresetNames.size(); ++i)
            presetBox.addItem("* " + userPresetNames[i], 100 + i);
    }

    int selId = 1;
    if (selectedUserPreset.isNotEmpty())
    {
        const int idx = userPresetNames.indexOf(selectedUserPreset);
        if (idx >= 0)
            selId = 100 + idx;
        else
            selectedUserPreset.clear();
    }
    presetBox.setSelectedId(selId, juce::dontSendNotification);
    presetDeleteBtn.setEnabled(selectedUserPreset.isNotEmpty());
}

void MonolithAnalyzerAudioProcessorEditor::enterPresetSaveMode(bool show)
{
    presetSaveMode = show;
    presetBox.setVisible(!show);
    presetSaveBtn.setVisible(!show);
    presetDeleteBtn.setVisible(!show);

    presetNameInput.setVisible(show);
    presetOkBtn.setVisible(show);
    presetCancelBtn.setVisible(show);
    if (show)
    {
        presetNameInput.clear();
        presetNameInput.grabKeyboardFocus();
    }
    content.repaint();
}

void MonolithAnalyzerAudioProcessorEditor::commitUserPresetSave()
{
    const auto clean = state::PresetManager::sanitizePresetName(presetNameInput.getText());
    if (clean.isNotEmpty() && state::PresetManager::saveUserPreset(clean, apvts))
    {
        selectedUserPreset = clean;
        rebuildPresetMenu();
    }
    enterPresetSaveMode(false);
}

void MonolithAnalyzerAudioProcessorEditor::setActiveTab(int tabIdx)
{
    activeTab = std::clamp(tabIdx, 0, 2);
    processor.setActiveTab(activeTab);

    tabSpectrumBtn.setToggleState(activeTab == 0, juce::dontSendNotification);
    tabStereoBtn.setToggleState(activeTab == 1, juce::dontSendNotification);
    tabLoudnessBtn.setToggleState(activeTab == 2, juce::dontSendNotification);

    spectrumView.setVisible(activeTab == 0);
    stereoView.setVisible(activeTab == 1);
    loudnessView.setVisible(activeTab == 2);

    syncUiFromProcessorState(true);
}

void MonolithAnalyzerAudioProcessorEditor::setHelpOverlayVisible(bool visible)
{
    if (visible)
        settingsOverlay.setVisible(false);

    helpOverlay.setTooltipsEnabled(processor.getShowTooltips());
    helpOverlay.setVisible(visible);
    helpBtn.setToggleState(visible, juce::dontSendNotification);
    settingsBtn.setToggleState(false, juce::dontSendNotification);
}

void MonolithAnalyzerAudioProcessorEditor::setSettingsOverlayVisible(bool visible)
{
    if (visible)
    {
        helpOverlay.setVisible(false);
        settingsOverlay.refreshFromProcessor(activeLanguage);
    }

    settingsOverlay.setVisible(visible);
    settingsBtn.setToggleState(visible, juce::dontSendNotification);
    helpBtn.setToggleState(false, juce::dontSendNotification);
}

void MonolithAnalyzerAudioProcessorEditor::applyLanguage(state::Language lang, bool persistGlobal)
{
    activeLanguage = lang;
    lookAndFeel.setPreferSystemUiFont(state::isCjkLanguage(lang));
    if (persistGlobal)
        state::saveGlobalLanguagePreference(lang);

    langBtn.setButtonText(juce::String(state::languageCode(lang)).toUpperCase());

    using T = state::TextId;
    tabSpectrumBtn.setButtonText(state::getText(T::TabSpectrum, lang));
    tabStereoBtn.setButtonText(state::getText(T::TabStereo, lang));
    tabLoudnessBtn.setButtonText(state::getText(T::TabLoudness, lang));
    resetBtn.setButtonText(state::getText(T::HeaderReset, lang));
    freezeBtn.setButtonText(state::getText(frozen ? T::HeaderFrozen : T::HeaderFreeze, lang));

    freezeBtn.setTooltip(state::getText(T::HeaderFreeze, lang));
    abABtn.setTooltip(lang == state::Language::PortugueseBR
                          ? "Seleciona memoria A de comparacao rapida de ajustes."
                          : "Selects A comparison snapshot slot.");
    abBBtn.setTooltip(lang == state::Language::PortugueseBR
                          ? "Seleciona memoria B de comparacao rapida de ajustes."
                          : "Selects B comparison snapshot slot.");
    resetBtn.setTooltip(state::getText(T::HeaderReset, lang));
    helpBtn.setTooltip(state::getText(T::HelpDialogTitle, lang));
    settingsBtn.setTooltip(state::getText(T::SettingsTitle, lang));
    footTpBtn.setTooltip(state::getText(T::TooltipTruePeak, lang));
    footPkBtn.setTooltip(state::getText(T::TooltipTruePeak, lang));
    langBtn.setTooltip(state::getText(T::TooltipLanguage, lang));

    spectrumView.setLanguage(lang);
    stereoView.setLanguage(lang);
    loudnessView.setLanguage(lang);
    rightDock.setLanguage(lang);
    helpOverlay.setLanguage(lang);
    settingsOverlay.setLanguage(lang);

    content.repaint();
}

void MonolithAnalyzerAudioProcessorEditor::applyTooltipPreference()
{
    if (processor.getShowTooltips())
    {
        if (tooltipWindow == nullptr)
            tooltipWindow = std::make_unique<juce::TooltipWindow>(this, 450);
    }
    else
    {
        tooltipWindow.reset();
    }
    helpOverlay.setTooltipsEnabled(processor.getShowTooltips());
}

void MonolithAnalyzerAudioProcessorEditor::timerCallback()
{
    const auto& ptrs = processor.getParamPointers();
    frozen = (ptrs.freezeDisplay != nullptr) && (ptrs.freezeDisplay->load() >= 0.5f);

    if (!frozen)
    {
        const int persIdx = std::clamp(ptrs.scopePersistence != nullptr ? static_cast<int>(ptrs.scopePersistence->load()) : 1, 0, 2);
        const float persVal = (persIdx == 0) ? 0.45f : (persIdx == 1 ? 0.72f : 0.88f);
        processor.drainAudioForSpectrum(persVal);
        latestSnapshot = processor.getMeterSnapshot();
    }

    const bool wantDock = (ptrs.dockVisible == nullptr) || (ptrs.dockVisible->load() >= 0.5f);
    bool dockChanged = false;
    if (wantDock != dockOpen)
    {
        layoutFixedCanvas();
        dockChanged = true;
    }

    syncUiFromProcessorState(dockChanged);
}

void MonolithAnalyzerAudioProcessorEditor::syncUiFromProcessorState(bool forceCanvasRepaint)
{
    const auto& ptrs = processor.getParamPointers();
    frozen = (ptrs.freezeDisplay != nullptr) && (ptrs.freezeDisplay->load() >= 0.5f);
    const int ab = processor.getActiveAbSlot();
    const bool useTp = (ptrs.truePeakOn == nullptr) || (ptrs.truePeakOn->load() >= 0.5f);
    auditionActive = state::PluginState::readAuditionState(ptrs).isAnyBandFiltered();
    const bool sweepOn = processor.isSweepAuditionActive();
    const int sweepHz = sweepOn ? juce::roundToInt(processor.getSweepFreqHz()) : -1;

    if (frozen != lastPaintedFrozen || forceCanvasRepaint)
    {
        freezeBtn.setToggleState(frozen, juce::dontSendNotification);
        freezeBtn.setButtonText(state::getText(frozen ? state::TextId::HeaderFrozen : state::TextId::HeaderFreeze,
                                               activeLanguage));
    }

    if (ab != lastPaintedAbSlot || forceCanvasRepaint)
    {
        abABtn.setToggleState(ab == 0, juce::dontSendNotification);
        abBBtn.setToggleState(ab == 1, juce::dontSendNotification);
    }

    if (useTp != lastPaintedUseTp || forceCanvasRepaint)
    {
        footTpBtn.setToggleState(useTp, juce::dontSendNotification);
        footPkBtn.setToggleState(!useTp, juce::dontSendNotification);
    }

    if (dockOpen)
        rightDock.refreshFromProcessor(latestSnapshot, activeLanguage);

    if (activeTab == 0)
        spectrumView.refreshFromProcessor(activeLanguage);
    else if (activeTab == 1)
        stereoView.refreshFromProcessor(latestSnapshot, activeLanguage);
    else if (activeTab == 2)
        loudnessView.refreshFromProcessor(latestSnapshot, activeLanguage);

    const bool chromeChanged = forceCanvasRepaint
        || frozen != lastPaintedFrozen
        || auditionActive != lastPaintedAudition
        || sweepOn != lastPaintedSweep
        || sweepHz != lastPaintedSweepHz
        || ab != lastPaintedAbSlot
        || useTp != lastPaintedUseTp
        || presetSaveMode != lastPaintedSaveMode;

    if (chromeChanged)
    {
        lastPaintedFrozen = frozen;
        lastPaintedAudition = auditionActive;
        lastPaintedSweep = sweepOn;
        lastPaintedSweepHz = sweepHz;
        lastPaintedAbSlot = ab;
        lastPaintedUseTp = useTp;
        lastPaintedSaveMode = presetSaveMode;
        content.repaint();
    }
}

state::SystemInfoContext MonolithAnalyzerAudioProcessorEditor::makeSystemInfoContext() const
{
    state::SystemInfoContext ctx;
#ifdef JucePlugin_VersionString
    ctx.version = JucePlugin_VersionString;
#else
    ctx.version = "1.0.0";
#endif
    ctx.formatName = processor.wrapperType == juce::AudioProcessor::wrapperType_Undefined
                         ? "Test/Headless"
                         : juce::AudioProcessor::getWrapperTypeDescription(processor.wrapperType);
    ctx.sampleRate = processor.getPreparedSampleRate();
    ctx.blockSize = processor.getPreparedBlockSize();
    ctx.language = activeLanguage;
    return ctx;
}
} // namespace obelisk::analyzer
