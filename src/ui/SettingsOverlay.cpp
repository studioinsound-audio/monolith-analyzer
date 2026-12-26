#include "SettingsOverlay.h"
#include "state/ParameterIds.h"

namespace obelisk::analyzer::ui
{
SettingsOverlay::SettingsOverlay(MonolithAnalyzerAudioProcessor& p)
    : processor(p)
{
    auto& apvts = processor.getApvts();

    closeBtn.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::HeaderAmber);
    closeBtn.setClickingTogglesState(false);
    closeBtn.onClick = [this] {
        if (onClose)
            onClose();
    };
    addAndMakeVisible(closeBtn);

    // Col 1
    peakScaleBox.addItemList({ "-90..0 dB", "-50..+5 dB", "-60..0Z dB", "-50..0 dB",
                               "K-20 (600ms)", "K-14 (600ms)", "K-12 (600ms)", "dBFS+3" }, 1);
    addAndMakeVisible(peakScaleBox);

    addAndMakeVisible(tpToggle);

    lufsStdBox.addItemList({ "EBU R128 (-23)", "ATSC A/85 (-24)", "OP-59 (-24)", "TR-B32 (-24)",
                             "Apple (-16)", "Streaming (-14)", "Custom" }, 1);
    addAndMakeVisible(lufsStdBox);

    customLufsSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    customLufsSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 52, 18);
    customLufsSlider.setTextValueSuffix(" LU");
    customLufsSlider.setColour(juce::Slider::backgroundColourId, obelisk::ui::colors::ModuleSurface);
    customLufsSlider.setColour(juce::Slider::trackColourId, obelisk::ui::colors::BrandAmber);
    customLufsSlider.setColour(juce::Slider::thumbColourId, obelisk::ui::colors::TextPrimary);
    customLufsSlider.setColour(juce::Slider::textBoxTextColourId, obelisk::ui::colors::TextPrimary);
    customLufsSlider.setColour(juce::Slider::textBoxBackgroundColourId, obelisk::ui::colors::ModuleSurface);
    customLufsSlider.setColour(juce::Slider::textBoxOutlineColourId, obelisk::ui::colors::BorderTrack);
    addAndMakeVisible(customLufsSlider);

    vuRefBox.addItemList({ "-20 dBFS", "-18 dBFS", "-14 dBFS", "-12 dBFS" }, 1);
    addAndMakeVisible(vuRefBox);

    meterIntBox.addItemList({ "IEC (300 ms)", "K-System (600 ms)", "Fast (150 ms)" }, 1);
    addAndMakeVisible(meterIntBox);

    trackNameEdit.setColour(juce::TextEditor::backgroundColourId, obelisk::ui::colors::ButtonIdle);
    trackNameEdit.setColour(juce::TextEditor::textColourId, obelisk::ui::colors::TextPrimary);
    trackNameEdit.setColour(juce::TextEditor::outlineColourId, obelisk::ui::colors::BorderTrack);
    trackNameEdit.setText(processor.getTrackDisplayName(), juce::dontSendNotification);
    trackNameEdit.onTextChange = [this] {
        processor.setTrackDisplayName(trackNameEdit.getText());
    };
    addAndMakeVisible(trackNameEdit);

    // Col 2
    rtaResBox.addItemList({ "FFT 1 Oct", "FFT 1/3 Oct", "FFT 1/6 Oct", "FFT 1/9 Oct",
                            "Ear 40Hz", "Ear 20Hz", "Ear 10Hz" }, 1);
    addAndMakeVisible(rtaResBox);

    loadRefBtn.setClickingTogglesState(false);
    loadRefBtn.onClick = [this] {
        if (onLoadReference)
            onLoadReference();
    };
    addAndMakeVisible(loadRefBtn);

    clearRefBtn.setClickingTogglesState(false);
    clearRefBtn.onClick = [this] {
        if (onClearReference)
            onClearReference();
    };
    addAndMakeVisible(clearRefBtn);

    addAndMakeVisible(autoMatchToggle);
    addAndMakeVisible(fullRangeToggle);

    sgSizeBox.addItemList({ "2048", "4096", "8192", "16384", "32768" }, 1);
    addAndMakeVisible(sgSizeBox);

    sgWinBox.addItemList({ "Hann", "Hamming", "Blackman-Harris", "Flat Top", "Rectangular (None)" }, 1);
    addAndMakeVisible(sgWinBox);

    // Col 3
    addAndMakeVisible(normScopeToggle);

    weightBox.addItemList({ "Unweighted (Flat)", "dBA", "dBB", "dBC" }, 1);
    addAndMakeVisible(weightBox);

    for (int i = 0; i < state::kLanguageCount; ++i)
        langBox.addItem(state::languageNativeName(static_cast<state::Language>(i)), i + 1);
    langBox.onChange = [this] {
        const int idx = langBox.getSelectedId() - 1;
        if (idx >= 0 && idx < state::kLanguageCount && onLanguageSelected)
            onLanguageSelected(static_cast<state::Language>(idx));
    };
    addAndMakeVisible(langBox);

    copyDiagBtn.setClickingTogglesState(false);
    copyDiagBtn.onClick = [this] {
        if (onCopySystemInfo)
            onCopySystemInfo();
    };
    addAndMakeVisible(copyDiagBtn);

    reportBugBtn.setClickingTogglesState(false);
    reportBugBtn.onClick = [this] {
        if (onReportBug)
            onReportBug();
    };
    addAndMakeVisible(reportBugBtn);

    for (auto* tb : { &tpToggle, &autoMatchToggle, &fullRangeToggle, &normScopeToggle })
    {
        tb->setColour(juce::ToggleButton::textColourId, obelisk::ui::colors::TextPrimary);
        tb->setColour(juce::ToggleButton::tickColourId, obelisk::ui::colors::TechPetrol);
        tb->setColour(juce::ToggleButton::tickDisabledColourId, obelisk::ui::colors::TextSecondary);
    }

    // Bind APVTS Attachments cleanly
    peakScaleAtt  = std::make_unique<ComboAttachment>(apvts, state::param_ids::peakScale, peakScaleBox);
    tpAtt         = std::make_unique<ButtonAttachment>(apvts, state::param_ids::truePeakOn, tpToggle);
    lufsStdAtt    = std::make_unique<ComboAttachment>(apvts, state::param_ids::lufsStandard, lufsStdBox);
    customLufsAtt = std::make_unique<SliderAttachment>(apvts, state::param_ids::lufsCustomTarget, customLufsSlider);
    vuRefAtt      = std::make_unique<ComboAttachment>(apvts, state::param_ids::vuRef, vuRefBox);

    rtaResAtt     = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaResolution, rtaResBox);
    autoMatchAtt  = std::make_unique<ButtonAttachment>(apvts, state::param_ids::refAutoMatch, autoMatchToggle);
    fullRangeAtt  = std::make_unique<ButtonAttachment>(apvts, state::param_ids::spectrumFullRange, fullRangeToggle);
    sgSizeAtt     = std::make_unique<ComboAttachment>(apvts, state::param_ids::sgSize, sgSizeBox);
    sgWinAtt      = std::make_unique<ComboAttachment>(apvts, state::param_ids::sgWindow, sgWinBox);

    normScopeAtt  = std::make_unique<ButtonAttachment>(apvts, state::param_ids::scopeNormalize, normScopeToggle);
    weightAtt     = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaWeighting, weightBox);
    meterIntAtt   = std::make_unique<ComboAttachment>(apvts, state::param_ids::meterIntegration, meterIntBox);

    setLanguage(activeLang);
    refreshFromProcessor(activeLang);
}

void SettingsOverlay::setLanguage(state::Language lang)
{
    activeLang = lang;
    const bool isPt = (lang == state::Language::PortugueseBR);

    closeBtn.setButtonText(state::getText(state::TextId::SettingsClose, lang));
    copyDiagBtn.setButtonText(state::getText(state::TextId::MenuCopySystemInfo, lang));
    reportBugBtn.setButtonText(state::getText(state::TextId::MenuReportBug, lang));
    langBox.setSelectedId(static_cast<int>(lang) + 1, juce::dontSendNotification);

    loadRefBtn.setButtonText(isPt ? "Carregar..." : "Load Audio...");
    clearRefBtn.setButtonText(isPt ? "Limpar" : "Clear");
    autoMatchToggle.setButtonText(isPt ? juce::String::fromUTF8("Auto-Alinhar Referência") : juce::String("Auto-Match Reference"));
    fullRangeToggle.setButtonText(isPt ? "Faixa Estendida (10 Hz - 40 kHz)" : "Full Range (10 Hz - 40 kHz)");
    normScopeToggle.setButtonText(isPt ? juce::String::fromUTF8("Normalizar Goniômetro") : juce::String("Normalize Phase Scope"));

    sgWinBox.changeItemText(5, isPt ? "Retangular (Sem janela)" : "Rectangular (None)");

    customLufsSlider.setTooltip(isPt ? "Alvo personalizado em LUFS usado quando Target = Custom."
                                     : "Custom LUFS loudness target used when LUFS Target = Custom.");
    sgWinBox.setTooltip(state::getText(state::TextId::TooltipSgWindow, lang));
    trackNameEdit.setTooltip(isPt ? "Nome desta instancia do plugin. Abra o plugin em outras faixas da DAW e selecione pelo menu IPC para comparar espectros lado a lado."
                                  : "Name of this plugin instance. Insert on another DAW track and pick it from the Spectrum IPC selector to compare tracks.");
    fullRangeToggle.setTooltip(isPt ? "Expande a vista do Spectrum de 20 Hz - 20 kHz para 10 Hz - 40 kHz."
                                    : "Expands the Spectrum axis from 20 Hz - 20 kHz to 10 Hz - 40 kHz.");
    repaint();
}

void SettingsOverlay::resized()
{
    dialogBounds = getLocalBounds().withSizeKeepingCentre(796, 366);
    auto header = dialogBounds.withHeight(36).reduced(14, 6);
    closeBtn.setBounds(header.removeFromRight(76));

    auto body = dialogBounds.withTrimmedTop(36).reduced(14, 12);
    const int cw = (body.getWidth() - 20) / 3;
    auto c1 = body.removeFromLeft(cw);
    body.removeFromLeft(10);
    auto c2 = body.removeFromLeft(cw);
    body.removeFromLeft(10);
    auto c3 = body;

    col1Bounds = c1.toFloat();
    col2Bounds = c2.toFloat();
    col3Bounds = c3.toFloat();

    auto placeRow = [](juce::Rectangle<int>& area, juce::Component& comp, int labelW = 94)
    {
        auto r = area.removeFromTop(24);
        r.removeFromLeft(labelW);
        comp.setBounds(r);
        area.removeFromTop(8);
    };

    auto i1 = c1.reduced(10, 10);
    i1.removeFromTop(22);
    placeRow(i1, peakScaleBox, 94);
    tpToggle.setBounds(i1.removeFromTop(22));
    i1.removeFromTop(8);
    placeRow(i1, lufsStdBox, 94);
    placeRow(i1, customLufsSlider, 74);
    placeRow(i1, vuRefBox, 94);

    auto i2 = c2.reduced(10, 10);
    i2.removeFromTop(22);
    placeRow(i2, rtaResBox, 82);
    auto refRow = i2.removeFromTop(22);
    refRow.removeFromLeft(82);
    clearRefBtn.setBounds(refRow.removeFromRight(56));
    refRow.removeFromRight(4);
    loadRefBtn.setBounds(refRow);
    i2.removeFromTop(8);
    autoMatchToggle.setBounds(i2.removeFromTop(22));
    i2.removeFromTop(6);
    fullRangeToggle.setBounds(i2.removeFromTop(22));
    i2.removeFromTop(8);
    placeRow(i2, sgSizeBox, 92);
    placeRow(i2, sgWinBox, 92);

    auto i3 = c3.reduced(10, 10);
    i3.removeFromTop(22);
    normScopeToggle.setBounds(i3.removeFromTop(22));
    i3.removeFromTop(8);
    placeRow(i3, weightBox, 82);
    placeRow(i3, langBox, 82);
    placeRow(i3, meterIntBox, 82);
    placeRow(i3, trackNameEdit, 82);
    reportBugBtn.setBounds(i3.removeFromBottom(24));
    i3.removeFromBottom(6);
    copyDiagBtn.setBounds(i3.removeFromBottom(24));
}

void SettingsOverlay::paint(juce::Graphics& g)
{
    g.setColour(obelisk::ui::colors::TextPrimary.withAlpha(0.28f));
    g.fillRect(getLocalBounds());

    const auto db = dialogBounds.toFloat();
    obelisk::ui::drawElevatedCard(g, db, 10.0f, obelisk::ui::colors::ChassisBase);

    {
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip;
        clip.addRoundedRectangle(db.getX(), db.getY(), db.getWidth(), 36.0f, 10.0f, 10.0f, true, true, false, false);
        g.reduceClipRegion(clip);
        g.setColour(obelisk::ui::colors::BrandAmber);
        g.fillRect(db.getX(), db.getY(), db.getWidth(), 36.0f);
    }
    g.setColour(obelisk::ui::colors::BrandAmberDark);
    g.drawLine(db.getX(), db.getY() + 36.0f, db.getRight(), db.getY() + 36.0f, 1.5f);

    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(12.0f));
    g.drawText(state::getText(state::TextId::SettingsTitle, activeLang),
               static_cast<int>(db.getX()) + 14, static_cast<int>(db.getY()), 420, 36,
               juce::Justification::centredLeft, false);

    obelisk::ui::drawElevatedCard(g, col1Bounds, 8.0f, obelisk::ui::colors::CardElevated);
    obelisk::ui::drawElevatedCard(g, col2Bounds, 8.0f, obelisk::ui::colors::CardElevated);
    obelisk::ui::drawElevatedCard(g, col3Bounds, 8.0f, obelisk::ui::colors::CardElevated);

    const bool isPt = (activeLang == state::Language::PortugueseBR);

    auto drawHeading = [&](juce::Rectangle<float> col, const juce::String& title)
    {
        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().displayBold(10.5f));
        g.drawText(title, col.getX() + 10.0f, col.getY() + 8.0f, col.getWidth() - 20.0f, 16.0f,
                   juce::Justification::centredLeft, false);
    };

    drawHeading(col1Bounds, "PEAK & LUFS");
    drawHeading(col2Bounds, isPt ? juce::String::fromUTF8("ESPECTRO & REFERÊNCIA") : juce::String("SPECTRUM & REFERENCE"));
    drawHeading(col3Bounds, isPt ? juce::String::fromUTF8("ESTÉREO & SISTEMA") : juce::String("STEREO & SYSTEM"));

    auto drawLbl = [&](juce::Component& target, const char* txt, float w = 88.0f)
    {
        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(9.0f));
        g.drawText(juce::String::fromUTF8(txt),
                   juce::Rectangle<float>(static_cast<float>(target.getX()) - w - 4.0f,
                                          static_cast<float>(target.getY()),
                                          w, static_cast<float>(target.getHeight())),
                   juce::Justification::centredLeft, false);
    };

    drawLbl(peakScaleBox, isPt ? "Escala Peak" : "Peak Scale", 88.0f);
    drawLbl(lufsStdBox, isPt ? "Alvo LUFS" : "LUFS Target", 88.0f);
    drawLbl(customLufsSlider, isPt ? "Personaliz." : "Custom", 70.0f);
    drawLbl(vuRefBox, "VU / PPM Ref", 88.0f);

    drawLbl(rtaResBox, "RTA Mode", 76.0f);
    drawLbl(loadRefBtn, isPt ? "Referência" : "Reference", 76.0f);
    drawLbl(sgSizeBox, "Spec Size", 86.0f);
    drawLbl(sgWinBox, "Spec Window", 86.0f);

    drawLbl(weightBox, isPt ? "Ponderação" : "Weighting", 76.0f);
    drawLbl(langBox, isPt ? "Idioma" : "Language", 76.0f);
    drawLbl(meterIntBox, "Meter RMS", 76.0f);
    drawLbl(trackNameEdit, isPt ? "Faixa (IPC)" : "IPC Track", 76.0f);
}

void SettingsOverlay::refreshFromProcessor(state::Language lang)
{
    if (lang != activeLang)
        setLanguage(lang);

    if (!trackNameEdit.hasKeyboardFocus(true))
        trackNameEdit.setText(processor.getTrackDisplayName(), juce::dontSendNotification);
}
} // namespace obelisk::analyzer::ui
