#include "SpectrumView.h"
#include "state/ParameterIds.h"
#include <algorithm>
#include <cmath>

namespace obelisk::analyzer::ui
{
namespace
{
const juce::Colour kPorcelainFace { 0xffF5F4F0 };
const juce::Colour kPorcelainGrid { 0xffE3E1D9 };
const juce::Colour kPorcelainStrip { 0xffEFECE5 };
const juce::Colour kPorcelainBorder { 0xffD8D6CE };
const juce::Colour kSideTeal { 0xff2A7B88 };
const juce::Colour kIpcRed { 0xffD9383A };

// 6 high-contrast curve colors tailored for #F5F4F0 porcelain (distinct from LIVE Amber, REF Petrol, AVG Terracotta)
juce::Colour getIpcPaletteColour(int idx) noexcept
{
    static const juce::Colour kPalette[dsp::InterInstanceBus::kColorCount] = {
        juce::Colour(0xffD9383A), // Red
        juce::Colour(0xff1E8A56), // Emerald
        juce::Colour(0xff2B6CB0), // Cobalt
        juce::Colour(0xff7C3AED), // Violet
        juce::Colour(0xffC0267E), // Magenta
        juce::Colour(0xff6B7A2C)  // Olive
    };
    const int wrapped = ((idx % dsp::InterInstanceBus::kColorCount) + dsp::InterInstanceBus::kColorCount)
                        % dsp::InterInstanceBus::kColorCount;
    return kPalette[wrapped];
}

juce::String getIpcPaletteName(int idx, state::Language lang)
{
    const bool isPt = (lang == state::Language::PortugueseBR);
    static const char* const kNamesPt[dsp::InterInstanceBus::kColorCount] = {
        "Vermelho", "Esmeralda", "Azul Cobalto", "Violeta", "Magenta", "Oliva"
    };
    static const char* const kNamesEn[dsp::InterInstanceBus::kColorCount] = {
        "Red", "Emerald", "Cobalt", "Violet", "Magenta", "Olive"
    };
    const int wrapped = ((idx % dsp::InterInstanceBus::kColorCount) + dsp::InterInstanceBus::kColorCount)
                        % dsp::InterInstanceBus::kColorCount;
    return juce::String::fromUTF8(isPt ? kNamesPt[wrapped] : kNamesEn[wrapped]);
}

void showIpcColorMenu(juce::Component* target,
                      int currentIdx,
                      state::Language lang,
                      std::function<void(int)> onPick)
{
    juce::PopupMenu menu;
    const int normalized = ((currentIdx % dsp::InterInstanceBus::kColorCount) + dsp::InterInstanceBus::kColorCount)
                           % dsp::InterInstanceBus::kColorCount;
    for (int i = 0; i < dsp::InterInstanceBus::kColorCount; ++i)
    {
        juce::Image swatch(juce::Image::ARGB, 12, 12, true);
        {
            juce::Graphics ig(swatch);
            const auto col = getIpcPaletteColour(i);
            ig.setColour(col);
            ig.fillEllipse(1.0f, 1.0f, 10.0f, 10.0f);
            ig.setColour(obelisk::ui::colors::TextPrimary.withAlpha(0.35f));
            ig.drawEllipse(1.0f, 1.0f, 10.0f, 10.0f, 0.8f);
        }
        menu.addItem(i + 1, getIpcPaletteName(i, lang), true, i == normalized, swatch);
    }

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(target),
                       [cb = std::move(onPick)](int res)
                       {
                           if (res >= 1 && res <= dsp::InterInstanceBus::kColorCount && cb)
                               cb(res - 1);
                       });
}

juce::Colour spectrogramPaletteColour(float normE, int paletteIdx) noexcept
{
    const float e = std::clamp(normE, 0.0f, 1.0f);
    float r = 22.0f, g = 43.0f, b = 64.0f;
    if (paletteIdx == 1) // Thermal
    {
        if (e < 0.25f) { r = 18.0f + e * 140.0f; g = 26.0f + e * 40.0f; b = 62.0f + e * 180.0f; }
        else if (e < 0.60f) { const float k = (e - 0.25f) / 0.35f; r = 53.0f + k * 175.0f; g = 36.0f + k * 45.0f; b = 107.0f - k * 55.0f; }
        else { const float k = (e - 0.60f) / 0.40f; r = 228.0f + k * 27.0f; g = 81.0f + k * 155.0f; b = 52.0f + k * 120.0f; }
    }
    else if (paletteIdx == 2) // Mono Studio
    {
        const float v = 24.0f + e * 228.0f;
        r = v; g = v; b = std::max(20.0f, v - 8.0f);
    }
    else // Monolith Amber
    {
        if (e < 0.28f) { const float k = e / 0.28f; r = 22.0f + k * 100.0f; g = 43.0f + k * 45.0f; b = 64.0f - k * 35.0f; }
        else if (e < 0.72f) { const float k = (e - 0.28f) / 0.44f; r = 122.0f + k * 123.0f; g = 88.0f + k * 92.0f; b = 29.0f - k * 29.0f; }
        else { const float k = (e - 0.72f) / 0.28f; r = 245.0f + k * 10.0f; g = 180.0f + k * 70.0f; b = k * 180.0f; }
    }
    return juce::Colour(static_cast<juce::uint8>(std::clamp(juce::roundToInt(r), 0, 255)),
                        static_cast<juce::uint8>(std::clamp(juce::roundToInt(g), 0, 255)),
                        static_cast<juce::uint8>(std::clamp(juce::roundToInt(b), 0, 255)));
}

juce::String formatHzShort(float hz)
{
    if (hz >= 1000.0f)
    {
        const float khz = hz * 0.001f;
        const bool exactInt = std::abs(khz - std::round(khz)) < 0.05f;
        return (exactInt ? juce::String(juce::roundToInt(khz)) : juce::String(khz, 1)) + "kHz";
    }
    return juce::String(juce::roundToInt(hz)) + "Hz";
}
} // namespace

// ============================================================================
// RegionStrip (7 bands across 20 Hz - 20 kHz with Solo S, Mute M & Crest)
// ============================================================================
void SpectrumView::RegionStrip::paint(juce::Graphics& g)
{
    g.setColour(kPorcelainStrip);
    g.fillRect(getLocalBounds());

    g.setColour(kPorcelainBorder);
    g.drawLine(0.0f, static_cast<float>(getHeight()) - 0.5f,
               static_cast<float>(getWidth()), static_cast<float>(getHeight()) - 0.5f, 1.0f);

    const float z0 = owner.zoomMinX;
    const float z1 = owner.zoomMaxX;
    const float plotW = std::max(10.0f, static_cast<float>(getWidth()) - kPlotPadL - kPlotPadR);
    const bool isPt = (owner.activeLang == state::Language::PortugueseBR);

    const auto& ptrs = owner.processor.getParamPointers();
    const bool showCrest = (ptrs.showBandCrest == nullptr) || (ptrs.showBandCrest->load() >= 0.5f);
    const auto& crestDb = owner.processor.getSpectrumAnalyzer().getBandCrestDb();

    static constexpr const char* kLabelsPt[dsp::kRegionCount] = {
        "SUB", "GRAVE", "M.GRAVE", "MÉDIOS", "M.AGUDO", "AGUDO", "S.AGUDO"
    };
    static constexpr const char* kLabelsEn[dsp::kRegionCount] = {
        "SUB", "BASS", "L-MID", "MID", "H-MID", "HIGH", "S-HIGH"
    };

    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.8f));

    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        const float n0 = std::clamp((dsp::freqToNorm(dsp::kRegionEdgesHz[static_cast<size_t>(i)]) - z0)
                                    / std::max(0.03f, z1 - z0), 0.0f, 1.0f);
        const float n1 = std::clamp((dsp::freqToNorm(dsp::kRegionEdgesHz[static_cast<size_t>(i + 1)]) - z0)
                                    / std::max(0.03f, z1 - z0), 0.0f, 1.0f);
        if (n1 - n0 <= 0.02f)
            continue;

        const float x0 = kPlotPadL + n0 * plotW;
        const float cw = (n1 - n0) * plotW;
        const juce::Rectangle<float> cell(x0, 0.0f, cw, static_cast<float>(getHeight()));

        if (!owner.isBandActive(i))
        {
            g.setColour(obelisk::ui::colors::TextSecondary.withAlpha(0.13f));
            g.fillRect(cell);
        }

        if (i < dsp::kRegionCount - 1)
        {
            g.setColour(kPorcelainBorder);
            g.drawLine(cell.getRight(), 2.0f, cell.getRight(), cell.getBottom() - 2.0f, 1.0f);
        }

        juce::String title = juce::String::fromUTF8(isPt ? kLabelsPt[i] : kLabelsEn[i]);
        if (showCrest && cw >= 62.0f && crestDb[static_cast<size_t>(i)] > 0.5f)
            title += " (" + juce::String(juce::roundToInt(crestDb[static_cast<size_t>(i)])) + ")";

        g.setColour(owner.isBandActive(i) ? obelisk::ui::colors::TextPrimary : obelisk::ui::colors::TextSecondary);
        g.drawFittedText(title, cell.withHeight(12.0f).reduced(2.0f, 0.0f).toNearestInt(),
                         juce::Justification::centred, 1);
    }
}

void SpectrumView::RegionStrip::resized()
{
    const float z0 = owner.zoomMinX;
    const float z1 = owner.zoomMaxX;
    const float plotW = std::max(10.0f, static_cast<float>(getWidth()) - kPlotPadL - kPlotPadR);

    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        const float n0 = std::clamp((dsp::freqToNorm(dsp::kRegionEdgesHz[static_cast<size_t>(i)]) - z0)
                                    / std::max(0.03f, z1 - z0), 0.0f, 1.0f);
        const float n1 = std::clamp((dsp::freqToNorm(dsp::kRegionEdgesHz[static_cast<size_t>(i + 1)]) - z0)
                                    / std::max(0.03f, z1 - z0), 0.0f, 1.0f);

        auto& sBtn = soloBtns[static_cast<size_t>(i)];
        auto& mBtn = muteBtns[static_cast<size_t>(i)];
        if (sBtn == nullptr || mBtn == nullptr)
            continue;

        if (n1 - n0 <= 0.05f)
        {
            sBtn->setVisible(false);
            mBtn->setVisible(false);
            continue;
        }

        sBtn->setVisible(true);
        mBtn->setVisible(true);
        const float cx = kPlotPadL + 0.5f * (n0 + n1) * plotW;
        const int btnW = 16;
        const int btnH = 13;
        const int y = getHeight() - btnH - 2;
        sBtn->setBounds(juce::roundToInt(cx) - btnW - 1, y, btnW, btnH);
        mBtn->setBounds(juce::roundToInt(cx) + 1, y, btnW, btnH);
    }

    clrSmBtn.setBounds(getWidth() - 56, 3, 50, getHeight() - 6);
}

void SpectrumView::RegionStrip::syncButtons()
{
    const auto audition = state::PluginState::readAuditionState(owner.processor.getParamPointers());
    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        const size_t idx = static_cast<size_t>(i);
        if (soloBtns[idx] != nullptr)
        {
            const bool on = audition.solo[idx];
            soloBtns[idx]->setToggleState(on, juce::dontSendNotification);
            soloBtns[idx]->setColour(juce::TextButton::buttonColourId, obelisk::ui::colors::ButtonIdle);
            soloBtns[idx]->setColour(juce::TextButton::buttonOnColourId, obelisk::ui::colors::BrandAmber);
            soloBtns[idx]->setColour(juce::TextButton::textColourOffId, obelisk::ui::colors::TextSecondary);
            soloBtns[idx]->setColour(juce::TextButton::textColourOnId, obelisk::ui::colors::TextPrimary);
        }
        if (muteBtns[idx] != nullptr)
        {
            const bool on = audition.mute[idx];
            muteBtns[idx]->setToggleState(on, juce::dontSendNotification);
            muteBtns[idx]->setColour(juce::TextButton::buttonColourId, obelisk::ui::colors::ButtonIdle);
            muteBtns[idx]->setColour(juce::TextButton::buttonOnColourId, obelisk::ui::colors::FloorTerracotta);
            muteBtns[idx]->setColour(juce::TextButton::textColourOffId, obelisk::ui::colors::TextSecondary);
            muteBtns[idx]->setColour(juce::TextButton::textColourOnId, obelisk::ui::colors::ButtonIdle);
        }
    }
    clrSmBtn.setVisible(audition.isAnyBandFiltered());
    clrSmBtn.setColour(juce::TextButton::buttonColourId, obelisk::ui::colors::FloorTerracotta);
    clrSmBtn.setColour(juce::TextButton::textColourOffId, obelisk::ui::colors::ButtonIdle);
    repaint();
}

// ============================================================================
// ModeEditorPopover (Layer 2 Spectrum Mode Editor with native APVTS Attachments)
// ============================================================================
SpectrumView::ModeEditorPopover::ModeEditorPopover(SpectrumView& o)
    : owner(o)
{
    auto& apvts = owner.processor.getApvts();

    closeBtn.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::HeaderAmber);
    closeBtn.setClickingTogglesState(false);
    closeBtn.onClick = [this] { owner.setModePopoverOpen(false); };
    addAndMakeVisible(closeBtn);

    slopeBox.addItemList({ "0.0 dB/oct", "1.5 dB/oct", "3.0 (Pink)", "4.5 (Mix)", "6.0 dB/oct" }, 1);
    fftBox.addItemList({ "Multi-Rate (Auto)", "2048 Fast", "4096 Balanced", "8192", "16384 Sub", "32768 Ultra" }, 1);
    smoothBox.addItemList({ "Off (Surgical)", "1/24 Oct", "1/12 Oct", "1/6 Oct", "1/3 Oct", "1/2 Oct" }, 1);
    winBox.addItemList({ "Blackman-Harris", "Nuttall (Hi-Res)", "Hann", "Flat Top" }, 1);
    overlapBox.addItemList({ "50%", "75%", "87.5%", "93.75%" }, 1);

    readTypeBox.addItemList({ "RT Avg", "RT Max", "Avg Cumul", "Max Inf", "RT Sigma" }, 1);
    channelBox.addItemList({ "L+R Energy", "L/R Dual", "L Only", "R Only", "Mid / Side" }, 1);
    weightBox.addItemList({ "Flat", "dBA", "dBB", "dBC" }, 1);
    rangeBox.addItemList({ "-90..0 dB", "-60..0 dB", "-120..+6 dB" }, 1);
    releaseBox.addItemList({ "250 ms", "500 ms", "1.0 s" }, 1);

    specPaletteBox.addItemList({ "Monolith Amber", "Thermal", "Mono Studio" }, 1);

    for (auto* cb : { &slopeBox, &fftBox, &smoothBox, &winBox, &overlapBox,
                      &readTypeBox, &channelBox, &weightBox, &rangeBox, &releaseBox, &specPaletteBox })
        addAndMakeVisible(*cb);

    for (auto* btn : { &filledBtn, &crestBtn, &matchRefBtn, &align0Btn, &fullRangeBtn })
    {
        btn->setClickingTogglesState(true);
        btn->setSegmentEdge(obelisk::ui::ObeliskPillButton::SegmentEdge::Standalone);
        addAndMakeVisible(*btn);
    }

    auto setupSlider = [this](juce::Slider& s)
    {
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 18);
        s.setTextValueSuffix(" dB");
        s.setColour(juce::Slider::backgroundColourId, obelisk::ui::colors::ModuleSurface);
        s.setColour(juce::Slider::trackColourId, obelisk::ui::colors::BrandAmber);
        s.setColour(juce::Slider::thumbColourId, obelisk::ui::colors::TextPrimary);
        s.setColour(juce::Slider::textBoxTextColourId, obelisk::ui::colors::TextPrimary);
        s.setColour(juce::Slider::textBoxBackgroundColourId, obelisk::ui::colors::ModuleSurface);
        s.setColour(juce::Slider::textBoxOutlineColourId, obelisk::ui::colors::BorderTrack);
        addAndMakeVisible(s);
    };
    setupSlider(specFloorSlider);
    setupSlider(specCeilSlider);

    trackNameEdit.setColour(juce::TextEditor::backgroundColourId, obelisk::ui::colors::ButtonIdle);
    trackNameEdit.setColour(juce::TextEditor::textColourId, obelisk::ui::colors::TextPrimary);
    trackNameEdit.setColour(juce::TextEditor::outlineColourId, obelisk::ui::colors::BorderTrack);
    trackNameEdit.setText(owner.processor.getTrackDisplayName(), juce::dontSendNotification);
    trackNameEdit.onTextChange = [this] {
        owner.processor.setTrackDisplayName(trackNameEdit.getText());
    };
    addAndMakeVisible(trackNameEdit);

    slopeAtt       = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaSlope, slopeBox);
    fftAtt         = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaFftMode, fftBox);
    smoothAtt      = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaSmoothing, smoothBox);
    winAtt         = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaWindow, winBox);
    overlapAtt     = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaOverlap, overlapBox);
    readTypeAtt    = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaReadType, readTypeBox);
    channelAtt     = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaChannel, channelBox);
    weightAtt      = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaWeighting, weightBox);
    rangeAtt       = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaRange, rangeBox);
    releaseAtt     = std::make_unique<ComboAttachment>(apvts, state::param_ids::rtaRelease, releaseBox);
    specPaletteAtt = std::make_unique<ComboAttachment>(apvts, state::param_ids::sgPalette, specPaletteBox);

    filledAtt    = std::make_unique<ButtonAttachment>(apvts, state::param_ids::rtaFilled, filledBtn);
    crestAtt     = std::make_unique<ButtonAttachment>(apvts, state::param_ids::showBandCrest, crestBtn);
    matchRefAtt  = std::make_unique<ButtonAttachment>(apvts, state::param_ids::refAutoMatch, matchRefBtn);
    align0Att    = std::make_unique<ButtonAttachment>(apvts, state::param_ids::rtaAlign0, align0Btn);
    fullRangeAtt = std::make_unique<ButtonAttachment>(apvts, state::param_ids::spectrumFullRange, fullRangeBtn);

    specFloorAtt = std::make_unique<SliderAttachment>(apvts, state::param_ids::sgFloorDb, specFloorSlider);
    specCeilAtt  = std::make_unique<SliderAttachment>(apvts, state::param_ids::sgCeilDb, specCeilSlider);

    setLanguage(activeLang);
}

void SpectrumView::ModeEditorPopover::setLanguage(state::Language lang)
{
    activeLang = lang;
    const bool isPt = (lang == state::Language::PortugueseBR);

    closeBtn.setButtonText(state::getText(state::TextId::HelpCloseButton, lang));
    filledBtn.setButtonText(isPt ? "Preench." : "Filled");
    crestBtn.setButtonText("Crest");
    matchRefBtn.setButtonText(isPt ? "Ajust. REF" : "Match REF");
    align0Btn.setButtonText(isPt ? "Alinhar 0" : "Align 0dB");
    fullRangeBtn.setButtonText("10-40kHz");

    filledBtn.setTooltip(isPt ? "Preenche a area abaixo da curva do espectro." : "Fills the area beneath the spectrum curve.");
    crestBtn.setTooltip(isPt ? "Mostra o Crest Factor por faixa de frequencia na barra superior." : "Displays per-band Crest Factor in the band strip.");
    matchRefBtn.setTooltip(state::getText(state::TextId::TooltipMatchRef, lang));
    align0Btn.setTooltip(isPt ? "Ajusta a escala de leitura para alinhar tons puros a 0 dB." : "Aligns pure sine calibration readout by +3 dB.");
    fullRangeBtn.setTooltip(isPt ? "Ativa visualizacao estendida de 10 Hz a 40 kHz (padrao: 20 Hz - 20 kHz)."
                                 : "Toggles extended 10 Hz - 40 kHz view (default: 20 Hz - 20 kHz).");

    specFloorSlider.setTooltip(isPt ? "Floor (Min dB) do Espectrograma: define abaixo de quantos dB a imagem fica escura."
                                    : "Spectrogram Floor (Min dB): sets the quiet threshold mapped to background.");
    specCeilSlider.setTooltip(isPt ? "Ceil (Max dB) do Espectrograma: define o nivel maximo de brilho da imagem."
                                   : "Spectrogram Ceiling (Max dB): sets the peak threshold mapped to maximum highlight.");
    trackNameEdit.setTooltip(isPt ? "Nome desta instancia na lista IPC (visivel em outras faixas)."
                                  : "Track name shown in the IPC list of other plugin instances.");
    repaint();
}

void SpectrumView::ModeEditorPopover::syncTrackNameFromProcessor()
{
    if (!trackNameEdit.hasKeyboardFocus(true))
        trackNameEdit.setText(owner.processor.getTrackDisplayName(), juce::dontSendNotification);
}

void SpectrumView::ModeEditorPopover::resized()
{
    auto b = getLocalBounds().reduced(12, 8);
    auto top = b.removeFromTop(22);
    closeBtn.setBounds(top.removeFromRight(68));

    b.removeFromTop(8);
    const int halfW = (b.getWidth() - 10) / 2;
    auto colL = b.removeFromLeft(halfW);
    b.removeFromLeft(10);
    auto colR = b;

    auto place = [](juce::Rectangle<int>& col, juce::Component& c)
    {
        col.removeFromTop(12);
        c.setBounds(col.removeFromTop(20));
        col.removeFromTop(4);
    };

    place(colL, slopeBox);
    place(colL, fftBox);
    place(colL, smoothBox);
    place(colL, winBox);
    place(colL, overlapBox);

    place(colR, readTypeBox);
    place(colR, channelBox);
    place(colR, weightBox);
    place(colR, rangeBox);
    place(colR, releaseBox);

    auto bot = getLocalBounds().reduced(12, 8).withTrimmedTop(214);
    auto pillRow = bot.removeFromTop(21);
    const int pw = (pillRow.getWidth() - 16) / 5;
    filledBtn.setBounds(pillRow.removeFromLeft(pw));
    pillRow.removeFromLeft(4);
    crestBtn.setBounds(pillRow.removeFromLeft(pw));
    pillRow.removeFromLeft(4);
    matchRefBtn.setBounds(pillRow.removeFromLeft(pw));
    pillRow.removeFromLeft(4);
    align0Btn.setBounds(pillRow.removeFromLeft(pw));
    pillRow.removeFromLeft(4);
    fullRangeBtn.setBounds(pillRow);

    bot.removeFromTop(8);
    specCardBounds = bot.toFloat();
    auto card = bot.reduced(8, 6);
    card.removeFromTop(16);

    auto sgRow1 = card.removeFromTop(20);
    specPaletteBox.setBounds(sgRow1.removeFromLeft(142));
    sgRow1.removeFromLeft(66);
    trackNameEdit.setBounds(sgRow1);

    card.removeFromTop(6);
    card.removeFromTop(12); // Floor / Ceil labels row
    auto sgRow2 = card.removeFromTop(20);
    const int sw = (sgRow2.getWidth() - 10) / 2;
    specFloorSlider.setBounds(sgRow2.removeFromLeft(sw));
    sgRow2.removeFromLeft(10);
    specCeilSlider.setBounds(sgRow2);
}

void SpectrumView::ModeEditorPopover::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    obelisk::ui::drawElevatedCard(g, bounds, 9.0f, obelisk::ui::colors::ChassisBase);
    g.setColour(obelisk::ui::colors::BorderTrack);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 9.0f, 1.2f);

    const bool isPt = (activeLang == state::Language::PortugueseBR);

    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(11.0f));
    g.drawText(isPt ? "EDITOR DE MODO DO ESPECTRO" : "SPECTRUM MODE EDITOR",
               12, 8, 250, 22, juce::Justification::centredLeft, false);

    g.setColour(obelisk::ui::colors::BorderTrack);
    g.drawLine(12.0f, 32.0f, static_cast<float>(getWidth() - 12), 32.0f, 1.0f);

    auto drawLbl = [&](const juce::String& txt, juce::Component& c)
    {
        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.6f));
        g.drawText(txt, c.getX(), c.getY() - 12, c.getWidth(), 11, juce::Justification::centredLeft, false);
    };

    drawLbl("SLOPE (dB/OCT)", slopeBox);
    drawLbl("FFT ENGINE", fftBox);
    drawLbl(isPt ? juce::String::fromUTF8("SUAVIZAÇÃO (SMOOTH)") : juce::String("SMOOTHING"), smoothBox);
    drawLbl(isPt ? "JANELA (WINDOW)" : "WINDOW", winBox);
    drawLbl("OVERLAP", overlapBox);
    drawLbl(isPt ? "LEITURA (READ TYPE)" : "READ TYPE", readTypeBox);
    drawLbl(isPt ? "CANAL / M-S" : "CHANNEL / M-S", channelBox);
    drawLbl(isPt ? juce::String::fromUTF8("PONDERAÇÃO") : juce::String("WEIGHTING"), weightBox);
    drawLbl("RANGE (dB)", rangeBox);
    drawLbl("RELEASE", releaseBox);

    // Spectrogram Contrast & IPC subcard
    g.setColour(obelisk::ui::colors::CardElevated);
    g.fillRoundedRectangle(specCardBounds, 6.0f);
    g.setColour(obelisk::ui::colors::BorderTrack);
    g.drawRoundedRectangle(specCardBounds, 6.0f, 1.0f);

    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.8f));
    g.drawText(isPt ? "ESPECTROGRAMA (SPEC): CONTRASTE & NOME IPC" : "SPECTROGRAM (SPEC): CONTRAST & IPC NAME",
               static_cast<int>(specCardBounds.getX()) + 8, static_cast<int>(specCardBounds.getY()) + 4,
               static_cast<int>(specCardBounds.getWidth()) - 16, 12, juce::Justification::centredLeft, false);

    g.setColour(obelisk::ui::colors::TextSecondary);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.4f));
    g.drawText(isPt ? "FAIXA (IPC)" : "IPC TRACK",
               specPaletteBox.getRight() + 8, specPaletteBox.getY(), 58, 20, juce::Justification::centredLeft, false);

    g.drawText(isPt ? juce::String::fromUTF8("FLOOR (MÍNIMO dB DO SPEC)") : juce::String("FLOOR (SPEC MIN dB)"),
               specFloorSlider.getX(), specFloorSlider.getY() - 12, specFloorSlider.getWidth(), 11,
               juce::Justification::centredLeft, false);
    g.drawText(isPt ? "CEIL (TETO dB DO SPEC)" : "CEIL (SPEC MAX dB)",
               specCeilSlider.getX(), specCeilSlider.getY() - 12, specCeilSlider.getWidth(), 11,
               juce::Justification::centredLeft, false);
}

// ============================================================================
// IpcPopover (Multi-Track IPC selector — up to 6 simultaneous subgroups)
// ============================================================================
SpectrumView::IpcPopover::IpcPopover(SpectrumView& o)
    : owner(o)
{
    clearBtn.setClickingTogglesState(false);
    clearBtn.onClick = [this] {
        owner.processor.clearIpcWatchedPeers();
        syncFromProcessor();
        owner.refreshFromProcessor(owner.activeLang);
    };
    addAndMakeVisible(clearBtn);

    closeBtn.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::HeaderAmber);
    closeBtn.setClickingTogglesState(false);
    closeBtn.onClick = [this] { owner.setIpcPopoverOpen(false); };
    addAndMakeVisible(closeBtn);

    selfColorBtn.onClick = [this] {
        juce::Component::SafePointer<IpcPopover> safePop(this);
        showIpcColorMenu(&selfColorBtn, owner.processor.getTrackColorIndex(), activeLang,
                         [safePop](int idx)
                         {
                             if (safePop == nullptr)
                                 return;
                             safePop->owner.processor.setTrackColorIndex(idx);
                             safePop->syncFromProcessor();
                             safePop->owner.plotCanvas.repaint();
                         });
    };
    addAndMakeVisible(selfColorBtn);

    selfNameEdit.setColour(juce::TextEditor::backgroundColourId, obelisk::ui::colors::ButtonIdle);
    selfNameEdit.setColour(juce::TextEditor::textColourId, obelisk::ui::colors::TextPrimary);
    selfNameEdit.setColour(juce::TextEditor::outlineColourId, obelisk::ui::colors::BorderTrack);
    selfNameEdit.onTextChange = [this] {
        owner.processor.setTrackDisplayName(selfNameEdit.getText());
    };
    addAndMakeVisible(selfNameEdit);

    viewport.setScrollBarsShown(true, false);
    viewport.setViewedComponent(&listCanvas, false);
    addAndMakeVisible(viewport);

    setLanguage(activeLang);
    syncFromProcessor();
}

void SpectrumView::IpcPopover::setLanguage(state::Language lang)
{
    activeLang = lang;
    const bool isPt = (lang == state::Language::PortugueseBR);
    clearBtn.setButtonText(isPt ? "LIMPAR" : "CLEAR");
    closeBtn.setButtonText(state::getText(state::TextId::HelpCloseButton, lang));
    selfNameEdit.setTooltip(isPt ? "Nome desta instancia visivel no IPC das outras faixas."
                                 : "Name of this instance visible in other tracks' IPC menu.");
    selfColorBtn.setTooltip(isPt ? "Clique para escolher entre as 6 cores desta faixa."
                                 : "Click to choose from 6 colors for this track.");
    for (auto& r : rows)
    {
        if (r.toggleBtn != nullptr)
            r.toggleBtn->setTooltip(isPt ? "Ativar/desativar esta faixa no espectro"
                                         : "Toggle this track overlay");
        if (r.colorBtn != nullptr)
            r.colorBtn->setTooltip(isPt ? "Clique para escolher entre as 6 cores"
                                        : "Click to choose from 6 colors");
    }
    repaint();
    listCanvas.repaint();
}

void SpectrumView::IpcPopover::resized()
{
    auto b = getLocalBounds().reduced(10, 8);
    auto top = b.removeFromTop(22);
    closeBtn.setBounds(top.removeFromRight(62));
    top.removeFromRight(4);
    clearBtn.setBounds(top.removeFromRight(58));

    b.removeFromTop(8);
    auto selfRow = b.removeFromTop(22);
    selfColorBtn.setBounds(selfRow.removeFromLeft(18).withSizeKeepingCentre(16, 16));
    selfRow.removeFromLeft(70); // room for "Esta faixa:" label
    selfNameEdit.setBounds(selfRow);

    b.removeFromTop(8);
    viewport.setBounds(b);
    listCanvas.setSize(std::max(10, viewport.getWidth() - (viewport.isVerticalScrollBarShown() ? 10 : 0)),
                       std::max(viewport.getHeight(), static_cast<int>(rows.size()) * 28));
    listCanvas.resized();
}

void SpectrumView::IpcPopover::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    obelisk::ui::drawElevatedCard(g, bounds, 9.0f, obelisk::ui::colors::ChassisBase);
    g.setColour(obelisk::ui::colors::BorderTrack);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 9.0f, 1.2f);

    const bool isPt = (activeLang == state::Language::PortugueseBR);
    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(10.5f));
    const juce::String hdr = "IPC (" + juce::String(watchedCount) + "/" + juce::String(MonolithAnalyzerAudioProcessor::kMaxIpcPeers) + ")";
    g.drawText(hdr, 12, 8, 160, 22, juce::Justification::centredLeft, false);

    g.setColour(obelisk::ui::colors::BorderTrack);
    g.drawLine(10.0f, 33.0f, static_cast<float>(getWidth() - 10), 33.0f, 1.0f);

    g.setColour(obelisk::ui::colors::TextSecondary);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.2f));
    g.drawText(isPt ? "Esta faixa:" : "This track:",
               selfColorBtn.getRight() + 6, selfNameEdit.getY(), 62, selfNameEdit.getHeight(),
               juce::Justification::centredLeft, false);

    // Viewport backing
    g.setColour(obelisk::ui::colors::CardElevated);
    g.fillRoundedRectangle(viewport.getBounds().toFloat(), 6.0f);
    g.setColour(obelisk::ui::colors::BorderTrack);
    g.drawRoundedRectangle(viewport.getBounds().toFloat(), 6.0f, 1.0f);
}

void SpectrumView::IpcPopover::ListCanvas::paint(juce::Graphics& g)
{
    const bool isPt = (pop.activeLang == state::Language::PortugueseBR);
    if (pop.rows.empty())
    {
        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().numericMedium(9.2f));
        const juce::String msg = isPt
            ? juce::String::fromUTF8("Insira o MONOLITH ANALYZER em outros subgrupos (Bateria, Baixo, Voz) para sobrepor até 6 curvas ao mesmo tempo — mesmo com as janelas fechadas.")
            : juce::String("Insert MONOLITH ANALYZER on other subgroups (Drums, Bass, Vox) to overlay up to 6 curves simultaneously — even with their windows closed.");
        g.drawFittedText(msg, getLocalBounds().reduced(12, 16), juce::Justification::centred, 5);
        return;
    }

    for (size_t i = 0; i < pop.rows.size(); ++i)
    {
        const auto& row = pop.rows[i];
        const int y = static_cast<int>(i) * 28;
        const juce::Rectangle<float> r(2.0f, static_cast<float>(y + 2), static_cast<float>(getWidth() - 4), 24.0f);
        g.setColour(row.watched ? getIpcPaletteColour(row.colorIndex).withAlpha(0.11f) : obelisk::ui::colors::ButtonIdle);
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(row.watched ? getIpcPaletteColour(row.colorIndex).withAlpha(0.55f) : obelisk::ui::colors::BorderTrack);
        g.drawRoundedRectangle(r, 4.0f, 1.0f);

        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(9.2f));
        g.drawFittedText(row.name, 54, y + 2, getWidth() - 78, 24, juce::Justification::centredLeft, 1);

        // Live signal dot on right edge
        const juce::Rectangle<float> led(static_cast<float>(getWidth() - 18), static_cast<float>(y + 10), 8.0f, 8.0f);
        g.setColour(row.active ? getIpcPaletteColour(row.colorIndex) : obelisk::ui::colors::BorderTrack);
        g.fillEllipse(led);
    }
}

void SpectrumView::IpcPopover::ListCanvas::resized()
{
    for (size_t i = 0; i < pop.rows.size(); ++i)
    {
        const int y = static_cast<int>(i) * 28 + 4;
        if (pop.rows[i].toggleBtn != nullptr)
            pop.rows[i].toggleBtn->setBounds(6, y + 1, 18, 18);
        if (pop.rows[i].colorBtn != nullptr)
            pop.rows[i].colorBtn->setBounds(28, y + 2, 16, 16);
    }
}

void SpectrumView::IpcPopover::rebuildRows(const std::vector<dsp::InterInstanceBus::PeerInfo>& peers,
                                           const std::vector<uint64_t>& watchedIds)
{
    bool sameShape = (peers.size() == rows.size());
    if (sameShape)
    {
        for (size_t i = 0; i < peers.size(); ++i)
        {
            if (peers[i].id != rows[i].peerId)
            {
                sameShape = false;
                break;
            }
        }
    }

    watchedCount = static_cast<int>(watchedIds.size());
    const bool limitReached = (watchedCount >= MonolithAnalyzerAudioProcessor::kMaxIpcPeers);

    if (!sameShape)
    {
        listCanvas.removeAllChildren();
        rows.clear();
        rows.reserve(peers.size());
        for (const auto& peer : peers)
        {
            PeerRow pr;
            pr.peerId = peer.id;
            pr.name = peer.name;
            pr.colorIndex = peer.colorIndex;
            pr.watched = (std::find(watchedIds.begin(), watchedIds.end(), peer.id) != watchedIds.end());
            pr.active = peer.isActive;

            const bool isPt = (activeLang == state::Language::PortugueseBR);
            const uint64_t pid = peer.id;
            pr.toggleBtn = std::make_unique<CheckToggleButton>();
            pr.toggleBtn->setTooltip(isPt ? "Ativar/desativar esta faixa no espectro"
                                          : "Toggle this track overlay");
            pr.toggleBtn->onClick = [this, pid] {
                owner.processor.toggleIpcWatchedPeer(pid);
                syncFromProcessor();
                owner.refreshFromProcessor(owner.activeLang);
            };
            listCanvas.addAndMakeVisible(*pr.toggleBtn);

            pr.colorBtn = std::make_unique<ColorSwatchButton>();
            pr.colorBtn->setTooltip(isPt ? "Clique para escolher entre as 6 cores"
                                         : "Click to choose from 6 colors");
            auto* rawBtn = pr.colorBtn.get();
            pr.colorBtn->onClick = [this, pid, rawBtn] {
                int currentIdx = 0;
                const auto all = owner.processor.listIpcPeers();
                for (const auto& item : all)
                {
                    if (item.id == pid)
                    {
                        currentIdx = item.colorIndex;
                        break;
                    }
                }
                juce::Component::SafePointer<IpcPopover> safePop(this);
                showIpcColorMenu(rawBtn, currentIdx, activeLang,
                                 [safePop, pid](int idx)
                                 {
                                     if (safePop == nullptr)
                                         return;
                                     safePop->owner.processor.setPeerDisplayColor(pid, idx);
                                     safePop->syncFromProcessor();
                                     safePop->owner.plotCanvas.repaint();
                                 });
            };
            listCanvas.addAndMakeVisible(*pr.colorBtn);

            rows.push_back(std::move(pr));
        }
        listCanvas.setSize(std::max(10, viewport.getWidth() - (peers.size() > 8 ? 10 : 0)),
                           std::max(viewport.getHeight(), static_cast<int>(rows.size()) * 28));
        listCanvas.resized();
    }

    for (size_t i = 0; i < peers.size() && i < rows.size(); ++i)
    {
        rows[i].name = peers[i].name;
        rows[i].colorIndex = peers[i].colorIndex;
        rows[i].watched = (std::find(watchedIds.begin(), watchedIds.end(), peers[i].id) != watchedIds.end());
        rows[i].active = peers[i].isActive;

        const juce::Colour col = getIpcPaletteColour(rows[i].colorIndex);
        rows[i].toggleBtn->setChecked(rows[i].watched, col);
        rows[i].toggleBtn->setEnabled(rows[i].watched || !limitReached);
        rows[i].colorBtn->setSwatchColour(col);
    }

    clearBtn.setEnabled(watchedCount > 0);
    listCanvas.repaint();
    repaint();
}

void SpectrumView::IpcPopover::syncFromProcessor()
{
    selfColorBtn.setSwatchColour(getIpcPaletteColour(owner.processor.getTrackColorIndex()));
    if (!selfNameEdit.hasKeyboardFocus(true))
        selfNameEdit.setText(owner.processor.getTrackDisplayName(), juce::dontSendNotification);

    owner.processor.syncPendingIpcReconnects();
    rebuildRows(owner.processor.listIpcPeers(), owner.processor.getIpcWatchedPeers());
}

// ============================================================================
// PlotCanvas Interaction (Crosshair, 2D Zoom, Ctrl+Drag Sweep, Right-Click Copy)
// ============================================================================
void SpectrumView::PlotCanvas::mouseMove(const juce::MouseEvent& e)
{
    const float w = static_cast<float>(getWidth());
    const float h = static_cast<float>(getHeight());
    const float gw = std::max(1.0f, w - kPlotPadL - kPlotPadR);
    const float gh = std::max(1.0f, h - kPlotPadT - kPlotPadB);

    const float nx = std::clamp((e.position.x - kPlotPadL) / gw, 0.0f, 1.0f);
    const float ny = std::clamp((e.position.y - kPlotPadT) / gh, 0.0f, 1.0f);
    owner.cursorNormX = owner.zoomMinX + nx * (owner.zoomMaxX - owner.zoomMinX);
    owner.cursorNormY = ny;
    owner.cursorActive = true;

    const float hz = dsp::normToFreq(owner.cursorNormX);
    const auto [minDb, maxDb] = owner.getVisibleRangeMinMax();
    const float db = maxDb - ny * (maxDb - minDb);

    owner.cursorReadoutText = formatHzShort(hz) + " (" + dsp::freqToMusicalNote(hz) + ") | " + juce::String(db, 1) + " dB";
    owner.repaint();
}

void SpectrumView::PlotCanvas::mouseExit(const juce::MouseEvent&)
{
    owner.cursorActive = false;
    if (owner.processor.isSweepAuditionActive())
    {
        owner.processor.setSweepAudition(false, 1000.0f, owner.sweepQ);
        if (owner.onAuditionChanged)
            owner.onAuditionChanged();
    }
    owner.repaint();
}

void SpectrumView::PlotCanvas::mouseDown(const juce::MouseEvent& e)
{
    if (owner.isModePopoverOpen())
        owner.setModePopoverOpen(false);
    if (owner.isIpcPopoverOpen())
        owner.setIpcPopoverOpen(false);

    if (e.mods.isRightButtonDown())
    {
        const float w = static_cast<float>(getWidth());
        const float gw = std::max(1.0f, w - kPlotPadL - kPlotPadR);
        const float nx = std::clamp((e.position.x - kPlotPadL) / gw, 0.0f, 1.0f);
        const float hz = dsp::normToFreq(owner.zoomMinX + nx * (owner.zoomMaxX - owner.zoomMinX));
        const juce::String clipTxt = formatHzShort(hz) + " (" + dsp::freqToMusicalNote(hz) + ")";
        juce::SystemClipboard::copyTextToClipboard(clipTxt);
        owner.copyToastText = "COPIED: " + clipTxt;
        owner.copyToastUntilMs = juce::Time::currentTimeMillis() + 1800;
        repaint();
        return;
    }

    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const float w = static_cast<float>(getWidth());
        const float gw = std::max(1.0f, w - kPlotPadL - kPlotPadR);
        const float nx = std::clamp((e.position.x - kPlotPadL) / gw, 0.0f, 1.0f);
        const float hz = dsp::normToFreq(owner.zoomMinX + nx * (owner.zoomMaxX - owner.zoomMinX));
        owner.processor.setSweepAudition(true, hz, owner.sweepQ);
        if (owner.onAuditionChanged)
            owner.onAuditionChanged();
        repaint();
        return;
    }

    dragStartX = std::clamp(e.position.x, kPlotPadL, static_cast<float>(getWidth()) - kPlotPadR);
    dragStartY = std::clamp(e.position.y, kPlotPadT, static_cast<float>(getHeight()) - kPlotPadB);
    dragCurrX = dragStartX;
    dragCurrY = dragStartY;
    draggingZoom = true;
}

void SpectrumView::PlotCanvas::mouseDrag(const juce::MouseEvent& e)
{
    const float w = static_cast<float>(getWidth());
    const float h = static_cast<float>(getHeight());
    const float gw = std::max(1.0f, w - kPlotPadL - kPlotPadR);
    const float gh = std::max(1.0f, h - kPlotPadT - kPlotPadB);

    const float nx = std::clamp((e.position.x - kPlotPadL) / gw, 0.0f, 1.0f);
    const float ny = std::clamp((e.position.y - kPlotPadT) / gh, 0.0f, 1.0f);
    owner.cursorNormX = owner.zoomMinX + nx * (owner.zoomMaxX - owner.zoomMinX);
    owner.cursorNormY = ny;
    owner.cursorActive = true;

    if (owner.processor.isSweepAuditionActive())
    {
        const float hz = dsp::normToFreq(owner.cursorNormX);
        owner.processor.setSweepAudition(true, hz, owner.sweepQ);
        if (owner.onAuditionChanged)
            owner.onAuditionChanged();
        repaint();
        return;
    }

    if (!draggingZoom)
        return;
    dragCurrX = std::clamp(e.position.x, kPlotPadL, w - kPlotPadR);
    dragCurrY = std::clamp(e.position.y, kPlotPadT, h - kPlotPadB);
    repaint();
}

void SpectrumView::PlotCanvas::mouseUp(const juce::MouseEvent&)
{
    if (owner.processor.isSweepAuditionActive())
    {
        owner.processor.setSweepAudition(false, 1000.0f, owner.sweepQ);
        if (owner.onAuditionChanged)
            owner.onAuditionChanged();
        repaint();
    }

    if (!draggingZoom)
        return;
    draggingZoom = false;

    const float gw = std::max(1.0f, static_cast<float>(getWidth()) - kPlotPadL - kPlotPadR);
    const float gh = std::max(1.0f, static_cast<float>(getHeight()) - kPlotPadT - kPlotPadB);
    const float dx = std::abs(dragCurrX - dragStartX);
    const float dy = std::abs(dragCurrY - dragStartY);

    if (dx > 18.0f && dy > 18.0f)
    {
        const float loX = std::clamp((std::min(dragStartX, dragCurrX) - kPlotPadL) / gw, 0.0f, 1.0f);
        const float hiX = std::clamp((std::max(dragStartX, dragCurrX) - kPlotPadL) / gw, 0.0f, 1.0f);
        const float spanX = owner.zoomMaxX - owner.zoomMinX;
        owner.zoomMaxX = owner.zoomMinX + hiX * spanX;
        owner.zoomMinX = owner.zoomMinX + loX * spanX;

        const float loY = std::clamp((std::min(dragStartY, dragCurrY) - kPlotPadT) / gh, 0.0f, 1.0f);
        const float hiY = std::clamp((std::max(dragStartY, dragCurrY) - kPlotPadT) / gh, 0.0f, 1.0f);
        const auto [curMinDb, curMaxDb] = owner.getVisibleRangeMinMax();
        const float spanDb = curMaxDb - curMinDb;
        owner.zoomMaxDb = curMaxDb - loY * spanDb;
        owner.zoomMinDb = curMaxDb - hiY * spanDb;
        owner.zoomYActive = (owner.zoomMaxDb - owner.zoomMinDb >= 10.0f);
        if (!owner.zoomYActive)
        {
            const auto [bMin, bMax] = owner.getBaseRangeMinMax();
            owner.zoomMinDb = bMin;
            owner.zoomMaxDb = bMax;
        }
        owner.subFocus = false;
        owner.subFocusBtn.setToggleState(false, juce::dontSendNotification);
        owner.regionStrip.resized();
        owner.regionStrip.repaint();
    }
    repaint();
}

void SpectrumView::PlotCanvas::mouseDoubleClick(const juce::MouseEvent&)
{
    owner.resetZoom();
}

void SpectrumView::PlotCanvas::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (owner.processor.isSweepAuditionActive())
    {
        owner.sweepQ = std::clamp(owner.sweepQ + (wheel.deltaY > 0.0f ? 0.8f : -0.8f), 1.0f, 16.0f);
        owner.processor.setSweepAudition(true, dsp::normToFreq(owner.cursorNormX), owner.sweepQ);
        if (owner.onAuditionChanged)
            owner.onAuditionChanged();
        repaint();
    }
}

// ============================================================================
// SpectrumView
// ============================================================================
SpectrumView::SpectrumView(MonolithAnalyzerAudioProcessor& p)
    : processor(p)
{
    auto setupSeg = [this](obelisk::ui::ObeliskPillButton& b, obelisk::ui::ObeliskPillButton::SegmentEdge edge,
                           std::function<void()> cb)
    {
        b.setClickingTogglesState(false);
        b.setSegmentEdge(edge);
        b.onClick = std::move(cb);
        addAndMakeVisible(b);
    };

    auto setupSolo = [this](obelisk::ui::ObeliskPillButton& b, std::function<void()> cb)
    {
        b.setClickingTogglesState(false);
        b.setSegmentEdge(obelisk::ui::ObeliskPillButton::SegmentEdge::Standalone);
        b.onClick = std::move(cb);
        addAndMakeVisible(b);
    };

    setupSeg(rtaBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Left,
             [this] { setChoiceParam(state::param_ids::spectrumMode, 0); });
    setupSeg(specBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Right,
             [this] { setChoiceParam(state::param_ids::spectrumMode, 1); });

    setupSolo(liveBtn, [this] { toggleBoolParam(state::param_ids::liveCurveOn); });
    setupSolo(msBtn, [this] {
        if (auto* chP = processor.getApvts().getParameter(state::param_ids::rtaChannel))
        {
            const int curr = juce::roundToInt(chP->convertFrom0to1(chP->getValue()));
            const int next = (curr == 4) ? 0 : 4;
            state::setParamNormalizedWithGesture(chP, chP->convertTo0to1(static_cast<float>(next)));
        }
        refreshFromProcessor(activeLang);
    });
    setupSolo(refBtn, [this] {
        if (processor.getSpectrumAnalyzer().hasReferenceCurve())
            toggleBoolParam(state::param_ids::refCurveOn);
    });
    setupSolo(avgMaxBtn, [this] { toggleBoolParam(state::param_ids::avgMaxCurveOn); });

    setupSolo(ipcBtn, [this] { setIpcPopoverOpen(!ipcPopover.isVisible()); });

    setupSolo(loadRefBtn, [this] { triggerLoadReference(); });
    setupSolo(captureBtn, [this] {
        auto& sa = processor.getSpectrumAnalyzer();
        if (sa.isAvgCaptured())
            sa.releaseCapture();
        else
        {
            sa.captureAvgMax();
            state::setParamNormalizedWithGesture(processor.getApvts().getParameter(state::param_ids::avgMaxCurveOn), 1.0f);
        }
        refreshFromProcessor(activeLang);
    });
    setupSolo(subFocusBtn, [this] { setSubFocusEnabled(!subFocus); });
    setupSolo(modeBtn, [this] { setModePopoverOpen(!modePopover.isVisible()); });
    setupSolo(dockToggleBtn, [this] {
        if (onDockToggled)
            onDockToggled();
    });

    // 7-band Solo/Mute buttons inside RegionStrip
    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        const size_t idx = static_cast<size_t>(i);
        regionStrip.soloBtns[idx] = std::make_unique<juce::TextButton>("S");
        regionStrip.soloBtns[idx]->setClickingTogglesState(false);
        regionStrip.soloBtns[idx]->onClick = [this, i] {
            const auto id = state::param_ids::bandSoloId(i);
            if (auto* param = processor.getApvts().getParameter(id))
                state::setParamNormalizedWithGesture(param, (param->getValue() >= 0.5f) ? 0.0f : 1.0f);
            regionStrip.syncButtons();
            if (onAuditionChanged)
                onAuditionChanged();
            repaint();
        };
        regionStrip.addAndMakeVisible(*regionStrip.soloBtns[idx]);

        regionStrip.muteBtns[idx] = std::make_unique<juce::TextButton>("M");
        regionStrip.muteBtns[idx]->setClickingTogglesState(false);
        regionStrip.muteBtns[idx]->onClick = [this, i] {
            const auto id = state::param_ids::bandMuteId(i);
            if (auto* param = processor.getApvts().getParameter(id))
                state::setParamNormalizedWithGesture(param, (param->getValue() >= 0.5f) ? 0.0f : 1.0f);
            regionStrip.syncButtons();
            if (onAuditionChanged)
                onAuditionChanged();
            repaint();
        };
        regionStrip.addAndMakeVisible(*regionStrip.muteBtns[idx]);
    }
    regionStrip.clrSmBtn.setClickingTogglesState(false);
    regionStrip.clrSmBtn.onClick = [this] { clearBandSoloMute(); };
    regionStrip.addChildComponent(regionStrip.clrSmBtn);

    addAndMakeVisible(regionStrip);
    addAndMakeVisible(plotCanvas);
    addChildComponent(modePopover);
    addChildComponent(ipcPopover);

    specRingImg.clear(specRingImg.getBounds(), obelisk::ui::colors::TechPetrol);

    const auto& ptrs = processor.getParamPointers();
    lastFullRangeState = (ptrs.spectrumFullRange != nullptr) && (ptrs.spectrumFullRange->load() >= 0.5f);
    std::tie(zoomMinX, zoomMaxX) = getDefaultZoomRangeX();

    setLanguage(activeLang);
    refreshIpcState();
    refreshFromProcessor(activeLang);
}

std::pair<float, float> SpectrumView::getDefaultZoomRangeX() const noexcept
{
    const auto& ptrs = processor.getParamPointers();
    const bool fullRange = (ptrs.spectrumFullRange != nullptr) && (ptrs.spectrumFullRange->load() >= 0.5f);
    if (fullRange)
        return { 0.0f, 1.0f };
    return { dsp::freqToNorm(dsp::kAudibleMinHz), dsp::freqToNorm(dsp::kAudibleMaxHz) };
}

void SpectrumView::setLanguage(state::Language lang)
{
    activeLang = lang;
    using T = state::TextId;
    rtaBtn.setTooltip(state::getText(T::TooltipRtaMode, lang));
    specBtn.setTooltip(state::getText(T::TooltipSpecMode, lang));
    liveBtn.setTooltip(state::getText(T::TooltipLiveCurve, lang));
    refBtn.setTooltip(state::getText(T::TooltipRefCurve, lang));
    avgMaxBtn.setTooltip(state::getText(T::TooltipAvgMaxCurve, lang));
    loadRefBtn.setTooltip(state::getText(T::TooltipLoadRef, lang));
    captureBtn.setTooltip(state::getText(T::TooltipCaptureAvg, lang));
    ipcBtn.setTooltip((lang == state::Language::PortugueseBR)
                          ? juce::String::fromUTF8("Sobrepõe até 6 subgrupos/faixas ao mesmo tempo (mesmo com janelas fechadas).")
                          : juce::String("Overlays up to 6 simultaneous subgroups/tracks (even with their windows closed)."));
    modeBtn.setTooltip((lang == state::Language::PortugueseBR)
                           ? "Abre configuracoes de Slope, FFT, Suavizacao, Janela, Full Range (10-40k) e contraste do Spec."
                           : "Opens Slope, FFT, Smoothing, Window, Full Range (10-40k), and Spectrogram contrast controls.");
    regionStrip.clrSmBtn.setTooltip(state::getText(T::TooltipClearBands, lang));
    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        const auto tip = state::getText(T::TooltipBandStrip, lang);
        regionStrip.soloBtns[static_cast<size_t>(i)]->setTooltip(tip);
        regionStrip.muteBtns[static_cast<size_t>(i)]->setTooltip(tip);
    }
    modePopover.setLanguage(lang);
    ipcPopover.setLanguage(lang);
    refreshIpcState();
    regionStrip.repaint();
}

void SpectrumView::resized()
{
    auto b = getLocalBounds().reduced(10, 8);
    auto row = b.removeFromTop(22);

    rtaBtn.setBounds(row.removeFromLeft(38));
    specBtn.setBounds(row.removeFromLeft(44));
    row.removeFromLeft(5);

    liveBtn.setBounds(row.removeFromLeft(40));
    row.removeFromLeft(3);
    msBtn.setBounds(row.removeFromLeft(34));
    row.removeFromLeft(3);
    refBtn.setBounds(row.removeFromLeft(34));
    row.removeFromLeft(3);
    avgMaxBtn.setBounds(row.removeFromLeft(60));
    row.removeFromLeft(4);
    ipcBtn.setBounds(row.removeFromLeft(64));

    dockToggleBtn.setBounds(row.removeFromRight(58));
    row.removeFromRight(3);
    modeBtn.setBounds(row.removeFromRight(50));
    row.removeFromRight(3);
    subFocusBtn.setBounds(row.removeFromRight(72));
    row.removeFromRight(3);
    captureBtn.setBounds(row.removeFromRight(58));
    row.removeFromRight(3);
    loadRefBtn.setBounds(row.removeFromRight(64));

    b.removeFromTop(5);
    auto frame = b.reduced(1, 1);
    regionStrip.setBounds(frame.removeFromTop(30));
    plotCanvas.setBounds(frame);

    modePopover.setBounds(getWidth() - 422, 34, 412, 368);
    ipcPopover.setBounds(std::clamp(ipcBtn.getX() - 48, 10, std::max(10, getWidth() - 326)), 34, 316, 308);
}

void SpectrumView::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(2.0f, 1.0f);
    obelisk::ui::drawElevatedCard(g, bounds, 10.0f, obelisk::ui::colors::CardElevated);

    const auto frame = juce::Rectangle<int>(regionStrip.getX(), regionStrip.getY(),
                                            regionStrip.getWidth(),
                                            regionStrip.getHeight() + plotCanvas.getHeight()).toFloat().expanded(1.0f);
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(frame, 6.0f, 1.0f);
}

void SpectrumView::paintPlot(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    const auto& ptrs = processor.getParamPointers();
    const bool isSpec = (ptrs.spectrumMode != nullptr) && (ptrs.spectrumMode->load() >= 0.5f);
    if (isSpec)
        paintSpectrogram(g, bounds);
    else
        paintRta(g, bounds);

    if (fileDragHovering)
    {
        g.setColour(obelisk::ui::colors::BrandAmber.withAlpha(0.16f));
        g.fillRect(bounds);
        g.setColour(obelisk::ui::colors::BrandAmberDark);
        g.drawRect(bounds.reduced(3.0f), 2.0f);
        g.setFont(obelisk::ui::BrandFonts::instance().displayBold(13.0f));
        g.drawText("DROP AUDIO FILE FOR REFERENCE TARGET CURVE", bounds, juce::Justification::centred, false);
    }
}

void SpectrumView::paintRta(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    g.setColour(kPorcelainFace);
    g.fillRect(bounds);

    const float padL = kPlotPadL;
    const float padR = kPlotPadR;
    const float padT = kPlotPadT;
    const float padB = kPlotPadB;
    const float gw = std::max(10.0f, bounds.getWidth() - padL - padR);
    const float gh = std::max(10.0f, bounds.getHeight() - padT - padB);

    const float z0 = zoomMinX;
    const float z1 = zoomMaxX;
    const float zSpan = std::max(0.03f, z1 - z0);

    const auto [minDb, maxDb] = getVisibleRangeMinMax();
    auto dbToY = [&](float db) -> float
    {
        const float norm = std::clamp((db - minDb) / std::max(1.0f, maxDb - minDb), 0.0f, 1.0f);
        return padT + (1.0f - norm) * gh;
    };

    // 1. Subtle <20Hz and >20kHz outer diagnostic shading (only visible in Full Range)
    const float n20 = (dsp::freqToNorm(20.0f) - z0) / zSpan;
    const float n20k = (dsp::freqToNorm(20000.0f) - z0) / zSpan;
    g.setColour(obelisk::ui::colors::TechPetrol.withAlpha(0.06f));
    if (n20 > 0.005f)
        g.fillRect(padL, padT, std::min(1.0f, n20) * gw, gh);
    if (n20k < 0.995f)
    {
        const float xStart = padL + std::max(0.0f, n20k) * gw;
        g.fillRect(xStart, padT, padL + gw - xStart, gh);
    }

    // 2. Strict Nyquist (fs/2) curtain
    const auto& sa = processor.getSpectrumAnalyzer();
    const float nyquistHz = static_cast<float>(sa.getNyquistHz());
    const float nNyq = (dsp::freqToNorm(std::min(dsp::kMaxFreqHz, nyquistHz)) - z0) / zSpan;
    if (nNyq < 0.995f)
    {
        const float xNyq = padL + std::max(0.0f, nNyq) * gw;
        g.setColour(kIpcRed.withAlpha(0.065f));
        g.fillRect(xNyq, padT, padL + gw - xNyq, gh);
    }

    // 3. Dimmed overlay for muted / non-soloed regions
    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        if (isBandActive(i))
            continue;
        const float b0 = std::clamp((dsp::freqToNorm(dsp::kRegionEdgesHz[static_cast<size_t>(i)]) - z0) / zSpan, 0.0f, 1.0f);
        const float b1 = std::clamp((dsp::freqToNorm(dsp::kRegionEdgesHz[static_cast<size_t>(i + 1)]) - z0) / zSpan, 0.0f, 1.0f);
        if (b1 > b0)
        {
            g.setColour(obelisk::ui::colors::TextSecondary.withAlpha(0.13f));
            g.fillRect(padL + b0 * gw, padT, (b1 - b0) * gw, gh);
        }
    }

    // 4. Horizontal dB Gridlines
    const int stepDb = ((maxDb - minDb) <= 65.0f) ? 10 : 15;
    g.setFont(obelisk::ui::BrandFonts::instance().numericMedium(8.5f));
    for (int db = static_cast<int>(std::ceil(minDb / static_cast<float>(stepDb))) * stepDb;
         db <= static_cast<int>(maxDb); db += stepDb)
    {
        const float y = dbToY(static_cast<float>(db));
        g.setColour(kPorcelainGrid);
        g.drawLine(padL, y, bounds.getWidth() - padR, y, 1.0f);
        g.setColour(obelisk::ui::colors::TextSecondary);
        g.drawText(juce::String(db), juce::Rectangle<float>(0.0f, y - 6.0f, padL - 4.0f, 12.0f),
                   juce::Justification::centredRight, false);
    }

    // 5. Frequency Gridlines + Two-Row Axis (ALWAYS showing BOTH Hz + Musical Note)
    static constexpr float kFullTicks[] = {
        10.0f, 20.0f, 40.0f, 60.0f, 125.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 6000.0f, 12000.0f, 20000.0f, 40000.0f
    };
    static constexpr float kSubTicks[] = {
        20.0f, 27.5f, 32.7f, 41.2f, 55.0f, 65.4f, 82.4f, 98.0f, 110.0f, 130.8f, 164.8f, 196.0f
    };
    const float* tickPtr = subFocus ? kSubTicks : kFullTicks;
    const int tickCount = subFocus ? static_cast<int>(std::size(kSubTicks)) : static_cast<int>(std::size(kFullTicks));

    float lastLblX = -100.0f;
    for (int ti = 0; ti < tickCount; ++ti)
    {
        const float f = tickPtr[ti];
        const float n = (dsp::freqToNorm(f) - z0) / zSpan;
        if (n < -0.005f || n > 1.005f)
            continue;
        const float x = padL + n * gw;
        const bool isEdge = (f == 20.0f || f == 20000.0f);

        g.setColour(isEdge ? obelisk::ui::colors::TechPetrol.withAlpha(0.38f) : kPorcelainGrid);
        g.drawLine(x, padT, x, padT + gh, isEdge ? 1.25f : 1.0f);

        const float lx = std::clamp(x, padL + 14.0f, bounds.getWidth() - padR - 14.0f);
        if (lx - lastLblX < 36.0f)
            continue;
        lastLblX = lx;

        g.setColour(isEdge ? obelisk::ui::colors::TextPrimary : obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.2f));
        g.drawText(formatHzShort(f), juce::Rectangle<float>(lx - 18.0f, padT + gh + 2.0f, 36.0f, 12.0f),
                   juce::Justification::centred, false);

        g.setColour(obelisk::ui::colors::TextSecondary.withAlpha(0.85f));
        g.setFont(obelisk::ui::BrandFonts::instance().numericMedium(7.6f));
        g.drawText(dsp::freqToMusicalNote(f), juce::Rectangle<float>(lx - 16.0f, padT + gh + 14.0f, 32.0f, 12.0f),
                   juce::Justification::centred, false);
    }

    // 6. Plot interior curves clipped strictly to plot area
    {
        juce::Graphics::ScopedSaveState clipState(g);
        g.reduceClipRegion(juce::Rectangle<float>(padL, padT, gw, gh).toNearestInt());

        const auto& ptrs = processor.getParamPointers();
        const bool showLive = (ptrs.liveCurveOn == nullptr) || (ptrs.liveCurveOn->load() >= 0.5f);
        const bool showRef = (ptrs.refCurveOn == nullptr) || (ptrs.refCurveOn->load() >= 0.5f);
        const bool showAvg = (ptrs.avgMaxCurveOn == nullptr) || (ptrs.avgMaxCurveOn->load() >= 0.5f);
        const bool autoMatch = (ptrs.refAutoMatch == nullptr) || (ptrs.refAutoMatch->load() >= 0.5f);
        const bool filled = (ptrs.rtaFilled == nullptr) || (ptrs.rtaFilled->load() >= 0.5f);

        const int chIdx = (ptrs.rtaChannel != nullptr) ? static_cast<int>(ptrs.rtaChannel->load()) : 0;
        const bool isDualLR = (chIdx == 1);
        const bool isMidSide = (chIdx == 4);

        const int slopeChoice = (ptrs.rtaSlope != nullptr) ? static_cast<int>(ptrs.rtaSlope->load()) : 3;
        const float slopeDbOct = state::getSlopeDbFromChoice(slopeChoice);
        const int resChoice = (ptrs.rtaResolution != nullptr) ? static_cast<int>(ptrs.rtaResolution->load()) : 1;
        const float activeSlope = (resChoice >= 4) ? 0.0f : slopeDbOct;
        const auto weightCurve = static_cast<dsp::WeightingCurve>(
            std::clamp(ptrs.rtaWeighting != nullptr ? static_cast<int>(ptrs.rtaWeighting->load()) : 0, 0, 3));

        int maxValidIdx = dsp::kSpectrumPoints - 1;
        for (int i = 0; i < dsp::kSpectrumPoints; ++i)
        {
            const float fc = dsp::normToFreq(static_cast<float>(i) / static_cast<float>(dsp::kSpectrumPoints - 1));
            if (fc >= nyquistHz * 0.992f)
            {
                maxValidIdx = std::max(1, i - 1);
                break;
            }
        }

        auto buildSmoothPath = [&](const dsp::SpectrumAnalyzer::CurveArray& arr, float constOffsetDb,
                                   int endIdx, bool applySlopeWeight) -> juce::Path
        {
            juce::Path p;
            float prevX = 0.0f, prevY = 0.0f;
            for (int i = 0; i <= endIdx; ++i)
            {
                const float rawN = static_cast<float>(i) / static_cast<float>(dsp::kSpectrumPoints - 1);
                const float x = padL + ((rawN - z0) / zSpan) * gw;
                float val = arr[static_cast<size_t>(i)] + constOffsetDb;
                if (applySlopeWeight)
                {
                    const float fc = dsp::normToFreq(rawN);
                    val += dsp::slopeOffsetDb(fc, activeSlope) + dsp::weightingOffsetDb(fc, weightCurve);
                }
                const float y = dbToY(val);
                if (i == 0)
                {
                    p.startNewSubPath(x, y);
                }
                else
                {
                    const float mx = 0.5f * (prevX + x);
                    const float my = 0.5f * (prevY + y);
                    p.quadraticTo(prevX, prevY, mx, my);
                }
                prevX = x;
                prevY = y;
            }
            p.lineTo(prevX, prevY);
            return p;
        };

        // 1. REF Curve + Real P15..P85 dynamic range
        if (showRef && sa.hasReferenceCurve())
        {
            const float offsetDb = autoMatch ? sa.computeAutoMatchOffsetDb() : 0.0f;
            const auto& refMean = sa.getReferenceCurve();
            const auto& refP15  = sa.getReferenceP15Curve();
            const auto& refP85  = sa.getReferenceP85Curve();

            juce::Path band;
            for (int i = 0; i < dsp::kSpectrumPoints; ++i)
            {
                const float rawN = static_cast<float>(i) / static_cast<float>(dsp::kSpectrumPoints - 1);
                const float fc = dsp::normToFreq(rawN);
                const float adj = offsetDb + dsp::slopeOffsetDb(fc, activeSlope) + dsp::weightingOffsetDb(fc, weightCurve);
                const float x = padL + ((rawN - z0) / zSpan) * gw;
                const float y = dbToY(refP85[static_cast<size_t>(i)] + adj);
                if (i == 0)
                    band.startNewSubPath(x, y);
                else
                    band.lineTo(x, y);
            }
            for (int i = dsp::kSpectrumPoints - 1; i >= 0; --i)
            {
                const float rawN = static_cast<float>(i) / static_cast<float>(dsp::kSpectrumPoints - 1);
                const float fc = dsp::normToFreq(rawN);
                const float adj = offsetDb + dsp::slopeOffsetDb(fc, activeSlope) + dsp::weightingOffsetDb(fc, weightCurve);
                const float x = padL + ((rawN - z0) / zSpan) * gw;
                const float y = dbToY(refP15[static_cast<size_t>(i)] + adj);
                band.lineTo(x, y);
            }
            band.closeSubPath();
            g.setColour(obelisk::ui::colors::TechPetrol.withAlpha(0.09f));
            g.fillPath(band);

            const juce::Path refPath = buildSmoothPath(refMean, offsetDb, dsp::kSpectrumPoints - 1, true);
            g.setColour(obelisk::ui::colors::TechPetrol);
            g.strokePath(refPath, juce::PathStrokeType(2.0f));
        }

        // 2. Multi-Track IPC Cross-Track Curves (up to 6 simultaneous colors)
        processor.syncPendingIpcReconnects();
        const auto watchedIds = processor.getIpcWatchedPeers();
        const auto allPeers = processor.listIpcPeers();
        struct ActiveIpcLegend { juce::String name; juce::Colour colour; };
        std::vector<ActiveIpcLegend> activeIpcLegends;
        activeIpcLegends.reserve(watchedIds.size());

        const bool drawMaskingFill = (watchedIds.size() == 1);
        const bool drawSoftFill = (watchedIds.size() <= 2);

        for (uint64_t pid : watchedIds)
        {
            dsp::SpectrumAnalyzer::CurveArray ipcRaw {};
            double ipcSr = 48000.0;
            if (!processor.copyIpcPeerCurve(pid, ipcRaw, ipcSr))
                continue;

            int colorIdx = 0;
            juce::String peerName = "IPC";
            for (const auto& info : allPeers)
            {
                if (info.id == pid)
                {
                    colorIdx = info.colorIndex;
                    peerName = info.name;
                    break;
                }
            }

            const juce::Colour peerCol = getIpcPaletteColour(colorIdx);
            activeIpcLegends.push_back({ peerName, peerCol });

            const juce::Path ipcPath = buildSmoothPath(ipcRaw, 0.0f, maxValidIdx, true);
            if (drawSoftFill)
            {
                juce::Path fillP(ipcPath);
                const float endN = static_cast<float>(maxValidIdx) / static_cast<float>(dsp::kSpectrumPoints - 1);
                fillP.lineTo(padL + ((endN - z0) / zSpan) * gw, padT + gh);
                fillP.lineTo(padL + ((0.0f - z0) / zSpan) * gw, padT + gh);
                fillP.closeSubPath();
                g.setColour(peerCol.withAlpha(0.06f));
                g.fillPath(fillP);
            }
            g.setColour(peerCol);
            g.strokePath(ipcPath, juce::PathStrokeType(1.75f));

            // Masking conflict shading only when comparing exactly 1 subgroup
            if (drawMaskingFill)
            {
                const auto& liveL = sa.getLiveCurveL();
                g.setColour(peerCol.withAlpha(0.16f));
                for (int i = 0; i < maxValidIdx; ++i)
                {
                    const float rawN = static_cast<float>(i) / static_cast<float>(dsp::kSpectrumPoints - 1);
                    const float fc = dsp::normToFreq(rawN);
                    const float ipcVal = ipcRaw[static_cast<size_t>(i)]
                                       + dsp::slopeOffsetDb(fc, activeSlope)
                                       + dsp::weightingOffsetDb(fc, weightCurve);
                    const float liveVal = liveL[static_cast<size_t>(i)];
                    if (liveVal > -44.0f && ipcVal > -44.0f && std::abs(liveVal - ipcVal) < 5.5f)
                    {
                        const float nextN = static_cast<float>(i + 1) / static_cast<float>(dsp::kSpectrumPoints - 1);
                        const float x0 = padL + ((rawN - z0) / zSpan) * gw;
                        const float x1 = padL + ((nextN - z0) / zSpan) * gw;
                        const float topY = std::min(dbToY(liveVal), dbToY(ipcVal));
                        g.fillRect(x0, topY, std::max(1.5f, x1 - x0), padT + gh - topY);
                    }
                }
            }
        }

        // 3. LIVE / MID Curve
        if (showLive)
        {
            const juce::Path strokePath = buildSmoothPath(sa.getLiveCurveL(), 0.0f, maxValidIdx, false);
            if (filled)
            {
                juce::Path fillPath(strokePath);
                const float endN = static_cast<float>(maxValidIdx) / static_cast<float>(dsp::kSpectrumPoints - 1);
                fillPath.lineTo(padL + ((endN - z0) / zSpan) * gw, padT + gh);
                fillPath.lineTo(padL + ((0.0f - z0) / zSpan) * gw, padT + gh);
                fillPath.closeSubPath();

                juce::ColourGradient grad(obelisk::ui::colors::BrandAmber.withAlpha(0.35f), 0.0f, padT,
                                          obelisk::ui::colors::BrandAmber.withAlpha(0.04f), 0.0f, padT + gh, false);
                g.setGradientFill(grad);
                g.fillPath(fillPath);
            }

            g.setColour(juce::Colour(0xffD89600));
            g.strokePath(strokePath, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            if (isMidSide || isDualLR)
            {
                const juce::Path secPath = buildSmoothPath(sa.getLiveCurveR(), 0.0f, maxValidIdx, false);
                g.setColour(isMidSide ? kSideTeal : obelisk::ui::colors::BrandAmberDark.withAlpha(0.82f));
                g.strokePath(secPath, juce::PathStrokeType(1.8f));
            }
        }

        // 4. AVG MAX / CAPTURED
        if (showAvg)
        {
            const juce::Path avgPath = buildSmoothPath(sa.getAvgMaxCurve(), 0.0f, maxValidIdx, false);
            g.setColour(obelisk::ui::colors::FloorTerracotta);
            if (sa.isAvgCaptured())
            {
                g.strokePath(avgPath, juce::PathStrokeType(2.1f));
            }
            else
            {
                juce::Path dashed;
                const float dashLens[2] = { 5.0f, 3.0f };
                juce::PathStrokeType(1.65f).createDashedStroke(dashed, avgPath, dashLens, 2);
                g.fillPath(dashed);
            }
        }

        // 5. Crisp Nyquist (fs/2) Marker Line
        if (nNyq >= 0.0f && nNyq <= 0.995f)
        {
            const float xNyq = padL + nNyq * gw;
            g.setColour(kIpcRed);
            g.drawLine(xNyq, padT, xNyq, padT + gh, 1.4f);

            const juce::String nyqTxt = "NYQUIST " + formatHzShort(nyquistHz);
            const bool putLeft = (xNyq > padL + gw - 96.0f);
            g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.8f));
            g.drawText(nyqTxt,
                       juce::Rectangle<float>(putLeft ? (xNyq - 88.0f) : (xNyq + 4.0f), padT + gh - 15.0f, 84.0f, 12.0f),
                       putLeft ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
        }

        // 6. Ctrl+Drag Narrow Band-Pass Sweep Visualization
        if (processor.isSweepAuditionActive())
        {
            const float f0 = processor.getSweepFreqHz();
            const float qVal = processor.getSweepQ();
            const float bwOct = 1.0f / std::max(0.8f, qVal * 0.45f);
            juce::Path bp;
            const int nSteps = 96;
            for (int k = 0; k <= nSteps; ++k)
            {
                const float u = static_cast<float>(k) / static_cast<float>(nSteps);
                const float x = padL + u * gw;
                const float hz = dsp::normToFreq(z0 + u * zSpan);
                const float dist = std::log2(std::max(1.0f, hz) / std::max(1.0f, f0)) / bwOct;
                const float dropPx = std::min(gh - 18.0f, 22.0f * dist * dist);
                const float y = padT + 14.0f + dropPx;
                if (k == 0)
                    bp.startNewSubPath(x, y);
                else
                    bp.lineTo(x, y);
            }
            g.setColour(obelisk::ui::colors::TextPrimary);
            g.strokePath(bp, juce::PathStrokeType(1.7f));
            bp.lineTo(padL + gw, padT + gh);
            bp.lineTo(padL, padT + gh);
            bp.closeSubPath();
            g.setColour(obelisk::ui::colors::BrandAmber.withAlpha(0.14f));
            g.fillPath(bp);
        }

        // 7. Clean inline Legend (Top-Right, zero hex codes!)
        float legY = padT + 5.0f;
        const float legX = padL + gw - 196.0f;
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.2f));
        if (showLive)
        {
            g.setColour(obelisk::ui::colors::BrandAmberDark);
            g.drawText(isMidSide ? "MID / SIDE" : "LIVE",
                       juce::Rectangle<float>(legX, legY, 190.0f, 11.0f), juce::Justification::centredRight, false);
            legY += 11.0f;
        }
        if (showRef && sa.hasReferenceCurve())
        {
            g.setColour(obelisk::ui::colors::TechPetrol);
            g.drawText("REF: " + sa.getReferenceName(),
                       juce::Rectangle<float>(legX - 40.0f, legY, 230.0f, 11.0f), juce::Justification::centredRight, false);
            legY += 11.0f;
        }
        if (showAvg)
        {
            g.setColour(obelisk::ui::colors::FloorTerracotta);
            g.drawText(sa.isAvgCaptured() ? "AVG MAX (CAPTURED)" : "AVG MAX",
                       juce::Rectangle<float>(legX, legY, 190.0f, 11.0f), juce::Justification::centredRight, false);
            legY += 11.0f;
        }
        for (const auto& leg : activeIpcLegends)
        {
            g.setColour(leg.colour);
            g.drawText(leg.name, juce::Rectangle<float>(legX - 20.0f, legY, 210.0f, 11.0f),
                       juce::Justification::centredRight, false);
            legY += 11.0f;
        }

        // 8. Top-Left Dedicated Readout Pill
        const juce::int64 nowMs = juce::Time::currentTimeMillis();
        juce::String pillTxt = (nowMs < copyToastUntilMs) ? copyToastText : cursorReadoutText;
        if (processor.isSweepAuditionActive())
        {
            pillTxt = "BAND-PASS: " + formatHzShort(processor.getSweepFreqHz())
                    + " | Q " + juce::String(processor.getSweepQ(), 1);
        }
        else if (!cursorActive && nowMs >= copyToastUntilMs)
        {
            const float loHz = dsp::normToFreq(z0);
            const float hiHz = dsp::normToFreq(z1);
            pillTxt = formatHzShort(loHz) + " - " + formatHzShort(hiHz)
                    + " | Slope +" + juce::String(activeSlope, 1);
        }

        const juce::Rectangle<float> pillRect(padL + 6.0f, padT + 4.0f, 206.0f, 17.0f);
        g.setColour(obelisk::ui::colors::ButtonIdle.withAlpha(0.92f));
        g.fillRoundedRectangle(pillRect, 4.0f);
        g.setColour(kPorcelainBorder);
        g.drawRoundedRectangle(pillRect, 4.0f, 1.0f);
        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(8.6f));
        g.drawFittedText(pillTxt, pillRect.reduced(5.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1);

        // 9. 2D Zoom Drag Rectangle
        if (plotCanvas.draggingZoom)
        {
            const float bx = std::min(plotCanvas.dragStartX, plotCanvas.dragCurrX);
            const float by = std::min(plotCanvas.dragStartY, plotCanvas.dragCurrY);
            const float bw = std::abs(plotCanvas.dragCurrX - plotCanvas.dragStartX);
            const float bh = std::abs(plotCanvas.dragCurrY - plotCanvas.dragStartY);
            g.setColour(obelisk::ui::colors::BrandAmber.withAlpha(0.16f));
            g.fillRect(bx, by, bw, bh);
            g.setColour(obelisk::ui::colors::BrandAmberDark);
            g.drawRect(bx, by, bw, bh, 1.2f);
        }
    }

    // Hover Crosshair
    if (cursorActive)
    {
        const float cx = padL + ((cursorNormX - z0) / zSpan) * gw;
        const float cy = padT + cursorNormY * gh;
        if (cx >= padL && cx <= padL + gw)
        {
            const float dash[2] = { 3.0f, 3.0f };
            g.setColour(obelisk::ui::colors::TextPrimary.withAlpha(0.45f));
            g.drawDashedLine(juce::Line<float>(cx, padT, cx, padT + gh), dash, 2, 1.0f);
            g.drawDashedLine(juce::Line<float>(padL, cy, padL + gw, cy), dash, 2, 1.0f);

            g.setColour(obelisk::ui::colors::BrandAmber);
            g.fillEllipse(cx - 3.5f, cy - 3.5f, 7.0f, 7.0f);
            g.setColour(obelisk::ui::colors::TextPrimary);
            g.drawEllipse(cx - 3.5f, cy - 3.5f, 7.0f, 7.0f, 1.2f);
        }
    }
}

void SpectrumView::updateSpectrogramRingImage()
{
    const auto& ptrs = processor.getParamPointers();
    const int palIdx = std::clamp(ptrs.sgPalette != nullptr ? static_cast<int>(ptrs.sgPalette->load()) : 0, 0, 2);
    const float floorDb = (ptrs.sgFloorDb != nullptr) ? ptrs.sgFloorDb->load() : -86.0f;
    const float ceilDb = std::max(floorDb + 6.0f, (ptrs.sgCeilDb != nullptr) ? ptrs.sgCeilDb->load() : -6.0f);
    const float invSpan = 1.0f / std::max(6.0f, ceilDb - floorDb);

    auto& sa = processor.getSpectrumAnalyzer();
    const uint64_t frameCount = sa.getSpectrogramFrameCounter();
    const uint64_t clearGen = sa.getSpectrogramClearGeneration();
    const int nCols = sa.getSpectrogramColumnCount();
    const int imgW = specRingImg.getWidth();
    const int imgH = specRingImg.getHeight();

    const bool fullRedraw = (clearGen != lastSpecClearGen)
                         || (palIdx != lastPalette)
                         || (std::abs(floorDb - lastFloorDb) > 0.5f)
                         || (std::abs(ceilDb - lastCeilDb) > 0.5f)
                         || (frameCount < lastSpecFrameRendered)
                         || (frameCount - lastSpecFrameRendered >= static_cast<uint64_t>(imgW));

    if (!fullRedraw && frameCount == lastSpecFrameRendered)
        return;

    const juce::Colour bgCol = (palIdx == 1) ? juce::Colour(18, 26, 62)
                             : (palIdx == 2 ? juce::Colour(24, 24, 20) : obelisk::ui::colors::TechPetrol);

    juce::Image::BitmapData bmp(specRingImg, juce::Image::BitmapData::writeOnly);

    if (fullRedraw)
    {
        specRingImg.clear(specRingImg.getBounds(), bgCol);
        ringWriteColX = 0;
        const int drawCount = std::min(nCols, imgW);
        const int startAge = nCols - drawCount;
        for (int c = 0; c < drawCount; ++c)
        {
            const auto& col = sa.getSpectrogramColumn(startAge + c);
            for (int y = 0; y < imgH; ++y)
            {
                const int binIdx = std::clamp(imgH - 1 - y, 0, dsp::kSpectrumPoints - 1);
                const float e = (col[static_cast<size_t>(binIdx)] - floorDb) * invSpan;
                bmp.setPixelColour(c, y, spectrogramPaletteColour(e, palIdx));
            }
        }
        ringWriteColX = drawCount % imgW;
    }
    else
    {
        const int newCols = static_cast<int>(std::min<uint64_t>(frameCount - lastSpecFrameRendered,
                                                                static_cast<uint64_t>(nCols)));
        const int startAge = nCols - newCols;
        for (int c = 0; c < newCols; ++c)
        {
            const auto& col = sa.getSpectrogramColumn(startAge + c);
            const int x = (ringWriteColX + c) % imgW;
            for (int y = 0; y < imgH; ++y)
            {
                const int binIdx = std::clamp(imgH - 1 - y, 0, dsp::kSpectrumPoints - 1);
                const float e = (col[static_cast<size_t>(binIdx)] - floorDb) * invSpan;
                bmp.setPixelColour(x, y, spectrogramPaletteColour(e, palIdx));
            }
        }
        ringWriteColX = (ringWriteColX + newCols) % imgW;
    }

    lastSpecFrameRendered = frameCount;
    lastSpecClearGen = clearGen;
    lastPalette = palIdx;
    lastFloorDb = floorDb;
    lastCeilDb = ceilDb;
}

void SpectrumView::paintSpectrogram(juce::Graphics& g, juce::Rectangle<float> bounds)
{
    updateSpectrogramRingImage();

    g.setColour(obelisk::ui::colors::TechPetrol);
    g.fillRect(bounds);

    const float padL = kPlotPadL;
    const float padR = kPlotPadR;
    const float padT = kPlotPadT;
    const float padB = kPlotPadB;
    const float gw = std::max(10.0f, bounds.getWidth() - padL - padR);
    const float gh = std::max(10.0f, bounds.getHeight() - padT - padB);

    const float z0 = zoomMinX;
    const float z1 = zoomMaxX;
    const float zSpan = std::max(0.03f, z1 - z0);

    const int imgW = specRingImg.getWidth();
    const int imgH = specRingImg.getHeight();
    const int srcY = std::clamp(juce::roundToInt((1.0f - z1) * static_cast<float>(imgH)), 0, imgH - 2);
    const int srcH = std::clamp(juce::roundToInt(zSpan * static_cast<float>(imgH)), 2, imgH - srcY);

    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(juce::Rectangle<float>(padL, padT, gw, gh).toNearestInt());
        g.setImageResamplingQuality(juce::Graphics::mediumResamplingQuality);

        const int rightSrcW = imgW - ringWriteColX;
        const float rightDstW = gw * (static_cast<float>(rightSrcW) / static_cast<float>(imgW));
        if (rightSrcW > 0)
        {
            g.drawImage(specRingImg,
                        juce::roundToInt(padL), juce::roundToInt(padT),
                        juce::roundToInt(rightDstW), juce::roundToInt(gh),
                        ringWriteColX, srcY, rightSrcW, srcH, false);
        }
        if (ringWriteColX > 0)
        {
            g.drawImage(specRingImg,
                        juce::roundToInt(padL + rightDstW), juce::roundToInt(padT),
                        juce::roundToInt(gw - rightDstW), juce::roundToInt(gh),
                        0, srcY, ringWriteColX, srcH, false);
        }
    }

    static constexpr float kSpecFreqs[] = { 10.0f, 20.0f, 60.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 6000.0f, 12000.0f, 20000.0f, 40000.0f };
    g.setFont(obelisk::ui::BrandFonts::instance().numericMedium(8.2f));
    for (float f : kSpecFreqs)
    {
        const float yn = (dsp::freqToNorm(f) - z0) / zSpan;
        if (yn < -0.01f || yn > 1.01f)
            continue;
        const float y = padT + (1.0f - yn) * gh;
        const bool isEdge = (f == 20.0f || f == 20000.0f);
        g.setColour(isEdge ? obelisk::ui::colors::BrandAmber.withAlpha(0.55f) : juce::Colours::white.withAlpha(0.14f));
        g.drawLine(padL, y, bounds.getWidth() - padR, y, 1.0f);
        g.setColour(obelisk::ui::colors::ButtonIdle.withAlpha(0.88f));
        g.drawText(formatHzShort(f), juce::Rectangle<float>(0.0f, y - 6.0f, padL - 4.0f, 12.0f),
                   juce::Justification::centredRight, false);
    }

    g.setColour(obelisk::ui::colors::ButtonIdle.withAlpha(0.82f));
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.4f));
    const bool isPt = (activeLang == state::Language::PortugueseBR);
    g.drawText(isPt ? "ESPECTROGRAMA (TEMPO ->)" : "SPECTROGRAM (TIME ->)",
               juce::Rectangle<float>(padL, padT + gh + 6.0f, gw, padB - 6.0f),
               juce::Justification::centred, false);
}

void SpectrumView::refreshIpcState()
{
    processor.syncPendingIpcReconnects();
    const int nWatched = static_cast<int>(processor.getIpcWatchedPeers().size());
    ipcBtn.setButtonText(nWatched > 0 ? ("IPC (" + juce::String(nWatched) + ")") : "IPC");
    ipcBtn.setToggleState(nWatched > 0 || ipcPopover.isVisible(), juce::dontSendNotification);
    if (ipcPopover.isVisible())
        ipcPopover.syncFromProcessor();
}

void SpectrumView::refreshFromProcessor(state::Language lang)
{
    if (lang != activeLang)
        setLanguage(lang);

    const auto& ptrs = processor.getParamPointers();
    const auto& sa = processor.getSpectrumAnalyzer();

    const bool fullRangeNow = (ptrs.spectrumFullRange != nullptr) && (ptrs.spectrumFullRange->load() >= 0.5f);
    if (fullRangeNow != lastFullRangeState)
    {
        lastFullRangeState = fullRangeNow;
        if (!subFocus)
        {
            std::tie(zoomMinX, zoomMaxX) = getDefaultZoomRangeX();
            regionStrip.resized();
            regionStrip.repaint();
        }
    }

    const bool isSpec = (ptrs.spectrumMode != nullptr) && (ptrs.spectrumMode->load() >= 0.5f);
    rtaBtn.setToggleState(!isSpec, juce::dontSendNotification);
    specBtn.setToggleState(isSpec, juce::dontSendNotification);

    const bool liveOn = (ptrs.liveCurveOn == nullptr) || (ptrs.liveCurveOn->load() >= 0.5f);
    const bool msOn = (ptrs.rtaChannel != nullptr) && (static_cast<int>(ptrs.rtaChannel->load()) == 4);
    const bool refOn = sa.hasReferenceCurve() && ((ptrs.refCurveOn == nullptr) || (ptrs.refCurveOn->load() >= 0.5f));
    const bool avgOn = (ptrs.avgMaxCurveOn == nullptr) || (ptrs.avgMaxCurveOn->load() >= 0.5f);

    liveBtn.setToggleState(liveOn, juce::dontSendNotification);
    msBtn.setToggleState(msOn, juce::dontSendNotification);
    refBtn.setToggleState(refOn, juce::dontSendNotification);
    refBtn.setAlpha(sa.hasReferenceCurve() ? 1.0f : 0.45f);
    avgMaxBtn.setToggleState(avgOn, juce::dontSendNotification);
    captureBtn.setToggleState(sa.isAvgCaptured(), juce::dontSendNotification);
    subFocusBtn.setToggleState(subFocus, juce::dontSendNotification);
    modeBtn.setToggleState(modePopover.isVisible(), juce::dontSendNotification);

    const bool dockOpen = (ptrs.dockVisible == nullptr) || (ptrs.dockVisible->load() >= 0.5f);
    dockToggleBtn.setButtonText(dockOpen ? "DOCK >" : "< DOCK");

    refreshIpcState();
    regionStrip.syncButtons();
    plotCanvas.repaint();
}

void SpectrumView::syncAfterExternalStateChange()
{
    modePopover.syncTrackNameFromProcessor();
    ipcPopover.syncFromProcessor();
    refreshFromProcessor(activeLang);
}

void SpectrumView::triggerLoadReference()
{
    activeFileChooser = std::make_unique<juce::FileChooser>(
        "Select Reference Audio File",
        juce::File::getSpecialLocation(juce::File::userMusicDirectory),
        "*.wav;*.aiff;*.aif;*.flac;*.mp3;*.ogg");

    const int chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    juce::Component::SafePointer<SpectrumView> safeThis(this);
    activeFileChooser->launchAsync(chooserFlags, [safeThis](const juce::FileChooser& chooser)
    {
        if (safeThis == nullptr)
            return;

        const auto file = chooser.getResult();
        if (file.existsAsFile() && safeThis->processor.loadReferenceAudioFile(file))
        {
            state::setParamNormalizedWithGesture(safeThis->processor.getApvts().getParameter(state::param_ids::refCurveOn), 1.0f);
            safeThis->refreshFromProcessor(safeThis->activeLang);
        }
        safeThis->activeFileChooser.reset();
    });
}

void SpectrumView::setSubFocusEnabled(bool enable)
{
    subFocus = enable;
    if (subFocus)
    {
        zoomMinX = dsp::freqToNorm(20.0f);
        zoomMaxX = dsp::freqToNorm(200.0f);
        setChoiceParam(state::param_ids::rtaFftMode, 5); // 32768 Ultra Sub
    }
    else
    {
        std::tie(zoomMinX, zoomMaxX) = getDefaultZoomRangeX();
        setChoiceParam(state::param_ids::rtaFftMode, 0); // Multi-Rate
    }
    subFocusBtn.setToggleState(subFocus, juce::dontSendNotification);
    regionStrip.resized();
    regionStrip.repaint();
    plotCanvas.repaint();
}

void SpectrumView::resetZoom()
{
    subFocus = false;
    std::tie(zoomMinX, zoomMaxX) = getDefaultZoomRangeX();
    zoomYActive = false;
    const auto [bMin, bMax] = getBaseRangeMinMax();
    zoomMinDb = bMin;
    zoomMaxDb = bMax;
    subFocusBtn.setToggleState(false, juce::dontSendNotification);
    regionStrip.resized();
    regionStrip.repaint();
    plotCanvas.repaint();
}

void SpectrumView::setModePopoverOpen(bool open)
{
    if (open)
    {
        if (ipcPopover.isVisible())
            ipcPopover.setVisible(false);
        modePopover.syncTrackNameFromProcessor();
        modePopover.toFront(true);
    }
    modePopover.setVisible(open);
    modeBtn.setToggleState(open, juce::dontSendNotification);
}

void SpectrumView::setIpcPopoverOpen(bool open)
{
    if (open)
    {
        if (modePopover.isVisible())
            setModePopoverOpen(false);
        ipcPopover.syncFromProcessor();
        ipcPopover.toFront(true);
    }
    ipcPopover.setVisible(open);
    refreshIpcState();
}

bool SpectrumView::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        const auto ext = juce::File(f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".mp3" || ext == ".ogg")
            return true;
    }
    return false;
}

void SpectrumView::fileDragEnter(const juce::StringArray&, int, int)
{
    fileDragHovering = true;
    plotCanvas.repaint();
}

void SpectrumView::fileDragExit(const juce::StringArray&)
{
    fileDragHovering = false;
    plotCanvas.repaint();
}

void SpectrumView::filesDropped(const juce::StringArray& files, int, int)
{
    fileDragHovering = false;
    for (const auto& f : files)
    {
        const juce::File audioFile(f);
        if (audioFile.existsAsFile() && processor.loadReferenceAudioFile(audioFile))
        {
            state::setParamNormalizedWithGesture(processor.getApvts().getParameter(state::param_ids::refCurveOn), 1.0f);
            break;
        }
    }
    refreshFromProcessor(activeLang);
}

void SpectrumView::toggleBoolParam(const char* paramId)
{
    if (auto* p = processor.getApvts().getParameter(paramId))
        state::setParamNormalizedWithGesture(p, p->getValue() >= 0.5f ? 0.0f : 1.0f);
    refreshFromProcessor(activeLang);
}

void SpectrumView::setChoiceParam(const char* paramId, int idx)
{
    if (auto* p = processor.getApvts().getParameter(paramId))
        state::setParamNormalizedWithGesture(p, p->convertTo0to1(static_cast<float>(idx)));
    refreshFromProcessor(activeLang);
}

void SpectrumView::clearBandSoloMute()
{
    for (int i = 0; i < dsp::kRegionCount; ++i)
    {
        state::setParamNormalizedWithGesture(processor.getApvts().getParameter(state::param_ids::bandSoloId(i)), 0.0f);
        state::setParamNormalizedWithGesture(processor.getApvts().getParameter(state::param_ids::bandMuteId(i)), 0.0f);
    }
    regionStrip.syncButtons();
    if (onAuditionChanged)
        onAuditionChanged();
    repaint();
}

bool SpectrumView::isBandActive(int idx) const noexcept
{
    const auto audition = state::PluginState::readAuditionState(processor.getParamPointers());
    return audition.targetGainForBand(idx) > 0.5f;
}

bool SpectrumView::hasAnyBandFilter() const noexcept
{
    return state::PluginState::readAuditionState(processor.getParamPointers()).isAnyBandFiltered();
}

std::pair<float, float> SpectrumView::getBaseRangeMinMax() const noexcept
{
    const auto& ptrs = processor.getParamPointers();
    const int idx = std::clamp(ptrs.rtaRange != nullptr ? static_cast<int>(ptrs.rtaRange->load()) : 0, 0, 2);
    if (idx == 1)
        return { -60.0f, 0.0f };
    if (idx == 2)
        return { -120.0f, 6.0f };
    return { -90.0f, 0.0f };
}

std::pair<float, float> SpectrumView::getVisibleRangeMinMax() const noexcept
{
    if (zoomYActive)
        return { zoomMinDb, zoomMaxDb };
    return getBaseRangeMinMax();
}
} // namespace obelisk::analyzer::ui
