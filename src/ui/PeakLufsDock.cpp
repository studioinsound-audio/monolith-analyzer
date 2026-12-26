#include "PeakLufsDock.h"
#include "state/ParameterIds.h"
#include <algorithm>

namespace obelisk::analyzer::ui
{
namespace
{
const juce::Colour kPorcelainFace { 0xffF5F4F0 };
const juce::Colour kPorcelainTrack { 0xffE6E4DD };
const juce::Colour kPorcelainGrid { 0xffDEDBD2 };
const juce::Colour kPorcelainBorder { 0xffD8D6CE };
const juce::Colour kLufsSlateBlue { 0xff5C7894 };

struct DockStrings
{
    juce::String headerTitle;
    juce::String targetWord;
    juce::String sumWord;
    juce::String holdL;
    juce::String holdR;
    juce::String holdSum;
    juce::String lufsShortCol;
    juce::String modeBtn;
    const char* lufsModes[5];
    juce::String corrTitle;
    juce::String bands[3];
};

DockStrings getDockStrings(state::Language lang)
{
    DockStrings d;
    switch (lang)
    {
        case state::Language::PortugueseBR:
            d.headerTitle = "PICO / TP / LUFS";
            d.targetWord  = "ALVO";
            d.sumWord     = "SOMA";
            d.holdL       = "PICO L";
            d.holdR       = "PICO R";
            d.holdSum     = "SOMA";
            d.lufsShortCol = "LUFS 3s";
            d.modeBtn     = "MODO";
            d.lufsModes[0] = "MOMENTANEO";
            d.lufsModes[1] = "CURTO (3s)";
            d.lufsModes[2] = "INTEGRADO";
            d.lufsModes[3] = "MAX MOM.";
            d.lufsModes[4] = "MAX 3s";
            d.corrTitle   = juce::String::fromUTF8("CORRELAÇÃO POR BANDA");
            d.bands[0]    = "GRAVE";
            d.bands[1]    = juce::String::fromUTF8("MÉDIO");
            d.bands[2]    = "AGUDO";
            return d;

        case state::Language::Spanish:
            d.headerTitle = "PICO / TP / LUFS";
            d.targetWord  = "META";
            d.sumWord     = "SUMA";
            d.holdL       = "MAX L";
            d.holdR       = "MAX R";
            d.holdSum     = "SUMA";
            d.lufsShortCol = "LUFS 3s";
            d.modeBtn     = "MODO";
            d.lufsModes[0] = "MOMENTANEO";
            d.lufsModes[1] = "CORTO (3s)";
            d.lufsModes[2] = "INTEGRADO";
            d.lufsModes[3] = "MAX MOM.";
            d.lufsModes[4] = "MAX 3s";
            d.corrTitle   = juce::String::fromUTF8("CORRELACIÓN BANDA");
            d.bands[0]    = "GRAVE";
            d.bands[1]    = "MEDIO";
            d.bands[2]    = "AGUDO";
            return d;

        case state::Language::ChineseSimplified:
            d.headerTitle = "PEAK / TP / LUFS";
            d.targetWord  = juce::String::fromUTF8("目标");
            d.sumWord     = "SUM";
            d.holdL       = "MAX L";
            d.holdR       = "MAX R";
            d.holdSum     = "SUM";
            d.lufsShortCol = "3s";
            d.modeBtn     = juce::String::fromUTF8("模式");
            d.lufsModes[0] = "MOMENTARY";
            d.lufsModes[1] = "SHORT 3s";
            d.lufsModes[2] = "INTEGRATED";
            d.lufsModes[3] = "MAX MOM";
            d.lufsModes[4] = "MAX SHORT";
            d.corrTitle   = juce::String::fromUTF8("分频相位相关性");
            d.bands[0]    = juce::String::fromUTF8("低频");
            d.bands[1]    = juce::String::fromUTF8("中频");
            d.bands[2]    = juce::String::fromUTF8("高频");
            return d;

        case state::Language::Japanese:
            d.headerTitle = "PEAK / TP / LUFS";
            d.targetWord  = juce::String::fromUTF8("目標");
            d.sumWord     = "SUM";
            d.holdL       = "MAX L";
            d.holdR       = "MAX R";
            d.holdSum     = "SUM";
            d.lufsShortCol = "3s";
            d.modeBtn     = "MODE";
            d.lufsModes[0] = "MOMENTARY";
            d.lufsModes[1] = "SHORT 3s";
            d.lufsModes[2] = "INTEGRATED";
            d.lufsModes[3] = "MAX MOM";
            d.lufsModes[4] = "MAX SHORT";
            d.corrTitle   = juce::String::fromUTF8("帯域別位相相関");
            d.bands[0]    = "LOW";
            d.bands[1]    = "MID";
            d.bands[2]    = "HIGH";
            return d;

        case state::Language::English:
        default:
            d.headerTitle = "PEAK / TP / LUFS";
            d.targetWord  = "TARGET";
            d.sumWord     = "SUM";
            d.holdL       = "MAX L";
            d.holdR       = "MAX R";
            d.holdSum     = "SUM";
            d.lufsShortCol = "LUFS 3s";
            d.modeBtn     = "MODE";
            d.lufsModes[0] = "MOMENTARY";
            d.lufsModes[1] = "SHORT (3s)";
            d.lufsModes[2] = "INTEGRATED";
            d.lufsModes[3] = "MAX MOM";
            d.lufsModes[4] = "MAX SHORT";
            d.corrTitle   = "MULTIBAND CORR";
            d.bands[0]    = "LOW";
            d.bands[1]    = "MID";
            d.bands[2]    = "HIGH";
            return d;
    }
}
} // namespace

PeakLufsDock::PeakLufsDock(MonolithAnalyzerAudioProcessor& p)
    : processor(p)
{
    scaleBox.addItemList({ "-90..0 dB", "-50..+5 dB", "-60..0Z", "-50..0 dB", "K-20", "K-14", "K-12", "dBFS+3" }, 1);
    addAndMakeVisible(scaleBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        processor.getApvts(), state::param_ids::peakScale, scaleBox);

    auto setupPill = [this](obelisk::ui::ObeliskPillButton& b, std::function<void()> cb)
    {
        b.setClickingTogglesState(false);
        b.setSegmentEdge(obelisk::ui::ObeliskPillButton::SegmentEdge::Standalone);
        b.onClick = std::move(cb);
        addAndMakeVisible(b);
    };

    setupPill(overLBtn, [this] { processor.resetOver(0); });
    setupPill(overRBtn, [this] { processor.resetOver(1); });
    setupPill(lufsNumBtn, [this] { cycleChoiceParam(state::param_ids::lufsNumMode, 5); });

    for (auto* hb : { &holdLBtn, &holdRBtn, &holdSumBtn })
    {
        hb->setClickingTogglesState(false);
        hb->setColour(juce::TextButton::buttonColourId, kPorcelainFace);
        hb->setColour(juce::TextButton::textColourOffId, obelisk::ui::colors::TextPrimary);
        addAndMakeVisible(*hb);
    }
    holdLBtn.onClick = [this] { processor.resetPeakHold(0); };
    holdRBtn.onClick = [this] { processor.resetPeakHold(1); };
    holdSumBtn.onClick = [this] { processor.resetPeakHold(2); };

    setLanguage(activeLang);
}

void PeakLufsDock::setLanguage(state::Language lang)
{
    activeLang = lang;
    using T = state::TextId;
    scaleBox.setTooltip(state::getText(T::TooltipPeakScale, lang));
    overLBtn.setTooltip(state::getText(T::TooltipOverLed, lang));
    overRBtn.setTooltip(state::getText(T::TooltipOverLed, lang));
    holdLBtn.setTooltip(state::getText(T::TooltipPeakHoldReset, lang));
    holdRBtn.setTooltip(state::getText(T::TooltipPeakHoldReset, lang));
    holdSumBtn.setTooltip(state::getText(T::TooltipPeakHoldReset, lang));
    lufsNumBtn.setTooltip(state::getText(T::TooltipLufsDecoupled, lang));
    lufsNumBtn.setButtonText(getDockStrings(lang).modeBtn);
    repaint();
}

void PeakLufsDock::resized()
{
    auto b = getLocalBounds();
    cardBounds = b.toFloat();
    auto inner = b.reduced(10, 8);

    auto topRow = inner.removeFromTop(20);
    scaleBox.setBounds(topRow.removeFromRight(94));

    inner.removeFromTop(4);
    legendArea = inner.removeFromTop(14).toFloat();
    inner.removeFromTop(4);

    // Bottom cards: Multiband Correlation (52px) & Decoupled LUFS Card (50px)
    corrCardBounds = inner.removeFromBottom(52).toFloat();
    inner.removeFromBottom(6);
    lufsCardBounds = inner.removeFromBottom(50).toFloat();
    lufsNumBtn.setBounds(juce::Rectangle<int>(static_cast<int>(lufsCardBounds.getRight()) - 48,
                                              static_cast<int>(lufsCardBounds.getY()) + 4, 42, 16));
    inner.removeFromBottom(6);

    meterWellBounds = inner.toFloat();
    auto well = inner.reduced(6, 6);

    auto hdrRow = well.removeFromTop(16);
    hdrRow.removeFromLeft(26);
    const int colW = (hdrRow.getWidth() - 12) / 4;
    overLBtn.setBounds(hdrRow.removeFromLeft(colW));
    hdrRow.removeFromLeft(4);
    overRBtn.setBounds(hdrRow.removeFromLeft(colW));
    hdrRow.removeFromLeft(4);
    sumHeaderBounds = hdrRow.removeFromLeft(colW).toFloat();
    hdrRow.removeFromLeft(4);
    lufsHeaderBounds = hdrRow.toFloat();

    auto holdValRow = well.removeFromBottom(18);
    holdValRow.removeFromLeft(26);
    holdLBtn.setBounds(holdValRow.removeFromLeft(colW));
    holdValRow.removeFromLeft(4);
    holdRBtn.setBounds(holdValRow.removeFromLeft(colW));
    holdValRow.removeFromLeft(4);
    holdSumBtn.setBounds(holdValRow.removeFromLeft(colW));
    holdValRow.removeFromLeft(4);
    lufsShortReadoutBounds = holdValRow.toFloat();

    well.removeFromBottom(12);
    well.removeFromTop(4);
    well.removeFromBottom(2);
    barPlotArea = well.toFloat();
}

float PeakLufsDock::mapPeakScaleNorm(float db, state::PeakScale scale) const noexcept
{
    switch (scale)
    {
        case state::PeakScale::Neg90To0:
            return std::clamp((db + 90.0f) / 90.0f, 0.0f, 1.0f);
        case state::PeakScale::Neg50ToPlus5:
            return std::clamp((db + 50.0f) / 55.0f, 0.0f, 1.0f);
        case state::PeakScale::Neg50To0:
            return std::clamp((db + 50.0f) / 50.0f, 0.0f, 1.0f);
        case state::PeakScale::K20:
            return std::clamp((db + 20.0f + 40.0f) / 60.0f, 0.0f, 1.0f);
        case state::PeakScale::K14:
            return std::clamp((db + 14.0f + 46.0f) / 60.0f, 0.0f, 1.0f);
        case state::PeakScale::K12:
            return std::clamp((db + 12.0f + 48.0f) / 60.0f, 0.0f, 1.0f);
        case state::PeakScale::DbfsPlus3:
            return std::clamp((db + 3.0f + 57.0f) / 60.0f, 0.0f, 1.0f);
        case state::PeakScale::Neg60To0Zoom:
        default:
            if (db >= -8.0f)
                return 0.5f + 0.5f * std::clamp((db + 8.0f) / 8.0f, 0.0f, 1.0f);
            return 0.5f * std::clamp((db + 60.0f) / 52.0f, 0.0f, 1.0f);
    }
}

juce::String PeakLufsDock::formatDbReadout(float db)
{
    if (db <= -119.0f)
        return "-inf";
    return juce::String(db, 1);
}

void PeakLufsDock::paint(juce::Graphics& g)
{
    obelisk::ui::drawElevatedCard(g, cardBounds.reduced(2.0f, 1.0f), 10.0f, obelisk::ui::colors::CardElevated);

    const auto ds = getDockStrings(activeLang);
    const auto& ptrs = processor.getParamPointers();
    const bool useTp = (ptrs.truePeakOn == nullptr) || (ptrs.truePeakOn->load() >= 0.5f);
    const int scaleIdx = std::clamp(ptrs.peakScale != nullptr ? static_cast<int>(ptrs.peakScale->load()) : 2, 0, 7);
    const auto scale = static_cast<state::PeakScale>(scaleIdx);
    const bool sumPeak = (ptrs.sumMode != nullptr) && (ptrs.sumMode->load() >= 0.5f);

    // Header
    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(10.5f));
    g.drawText(ds.headerTitle, static_cast<int>(cardBounds.getX()) + 12, static_cast<int>(cardBounds.getY()) + 8,
               132, 20, juce::Justification::centredLeft, false);

    // Explicit localized micro-legend
    {
        auto la = legendArea;
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.6f));

        auto drawItem = [&](float x, juce::Colour fill, juce::Colour stroke, const juce::String& lbl, bool dashed = false)
        {
            if (dashed)
            {
                const float dash[2] = { 2.5f, 2.0f };
                g.setColour(stroke);
                g.drawDashedLine(juce::Line<float>(x, la.getCentreY(), x + 11.0f, la.getCentreY()), dash, 2, 1.5f);
            }
            else
            {
                g.setColour(fill);
                g.fillRoundedRectangle(x, la.getCentreY() - 4.0f, 8.0f, 8.0f, 2.0f);
                g.setColour(stroke);
                g.drawRoundedRectangle(x, la.getCentreY() - 4.0f, 8.0f, 8.0f, 2.0f, 1.0f);
            }
            g.setColour(obelisk::ui::colors::TextSecondary);
            g.drawText(lbl, juce::Rectangle<float>(x + 12.0f, la.getY(), 58.0f, la.getHeight()),
                       juce::Justification::centredLeft, false);
        };

        drawItem(la.getX() + 2.0f, obelisk::ui::colors::BrandAmber, obelisk::ui::colors::BrandAmberDark, "RMS");
        drawItem(la.getX() + 56.0f, obelisk::ui::colors::BrandAmber.withAlpha(0.35f),
                 obelisk::ui::colors::BrandAmberDark.withAlpha(0.75f), useTp ? "TRUE PK" : "PEAK");
        drawItem(la.getX() + 142.0f, kLufsSlateBlue, obelisk::ui::colors::TextPrimary, ds.targetWord, true);
    }

    // Meter Well Frame
    g.setColour(kPorcelainFace);
    g.fillRoundedRectangle(meterWellBounds, 6.0f);
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(meterWellBounds, 6.0f, 1.0f);

    // Column titles aligned with bars
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.4f));
    g.setColour(obelisk::ui::colors::TextSecondary);
    g.drawText("dB", juce::Rectangle<float>(meterWellBounds.getX() + 4.0f, sumHeaderBounds.getY(), 24.0f, sumHeaderBounds.getHeight()),
               juce::Justification::centredRight, false);
    g.drawText(ds.sumWord, sumHeaderBounds, juce::Justification::centred, false);
    g.setColour(kLufsSlateBlue.darker(0.15f));
    g.drawText("LUFS", lufsHeaderBounds, juce::Justification::centred, false);

    // Numeric dB Scale Ruler on Left + Horizontal Gridlines
    const float topY = barPlotArea.getY() + 2.0f;
    const float botY = barPlotArea.getBottom() - 2.0f;
    const float barH = std::max(10.0f, botY - topY);
    const float rulerRight = barPlotArea.getX() + 24.0f;

    auto drawTicks = [&](std::initializer_list<int> vals, float bias = 0.0f)
    {
        g.setFont(obelisk::ui::BrandFonts::instance().numericMedium(7.8f));
        for (int tk : vals)
        {
            const float norm = mapPeakScaleNorm(static_cast<float>(tk) - bias, scale);
            const float y = topY + (1.0f - norm) * barH;
            const bool isZero = (tk == 0);
            g.setColour(isZero ? obelisk::ui::colors::ClipRed.withAlpha(0.45f) : kPorcelainGrid);
            g.drawLine(rulerRight, y, barPlotArea.getRight(), y, isZero ? 1.2f : 1.0f);
            g.setColour(isZero ? obelisk::ui::colors::ClipRed : obelisk::ui::colors::TextSecondary);
            const juce::String lbl = (tk > 0) ? ("+" + juce::String(tk)) : juce::String(tk);
            g.drawText(lbl, juce::Rectangle<float>(barPlotArea.getX() - 2.0f, y - 5.0f, 24.0f, 10.0f),
                       juce::Justification::centredRight, false);
        }
    };

    if (scale == state::PeakScale::Neg90To0)
        drawTicks({ 0, -6, -12, -18, -24, -36, -48, -60, -75 });
    else if (scale == state::PeakScale::Neg50ToPlus5)
        drawTicks({ 5, 0, -6, -12, -18, -24, -36, -48 });
    else if (scale == state::PeakScale::Neg60To0Zoom)
        drawTicks({ 0, -2, -4, -6, -8, -18, -30, -48 });
    else if (scale == state::PeakScale::Neg50To0)
        drawTicks({ 0, -6, -12, -18, -24, -36, -48 });
    else if (scale == state::PeakScale::K20)
        drawTicks({ 20, 6, 0, -6, -12, -24, -40 }, 20.0f);
    else if (scale == state::PeakScale::K14)
        drawTicks({ 14, 6, 0, -6, -12, -24, -40 }, 14.0f);
    else if (scale == state::PeakScale::K12)
        drawTicks({ 12, 6, 0, -6, -12, -24, -40 }, 12.0f);
    else
        drawTicks({ 3, 0, -6, -12, -18, -24, -36, -48 }, 3.0f);

    // 4 Vertical Meter Bars (L, R, SUM, LUFS Short-Term)
    const auto& lv = latestSnapshot.levels;
    const auto& ln = latestSnapshot.loudness;

    const int stdIdx = std::clamp(ptrs.lufsStandard != nullptr ? static_cast<int>(ptrs.lufsStandard->load()) : 5, 0, 6);
    const float customLufs = (ptrs.lufsCustomTarget != nullptr) ? ptrs.lufsCustomTarget->load() : -14.0f;
    const float targetLufs = state::getStandardTargetLufs(static_cast<state::LufsStandard>(stdIdx), customLufs);

    const float rmsBias = (scale == state::PeakScale::DbfsPlus3) ? 3.0f : 0.0f;
    struct ColData { float peak; float rms; bool isLufs; float x; float w; };
    const ColData cols[4] = {
        { useTp ? lv.truePeakDbL : lv.samplePeakDbL, lv.rmsDbL + rmsBias, false,
          static_cast<float>(holdLBtn.getX()), static_cast<float>(holdLBtn.getWidth()) },
        { useTp ? lv.truePeakDbR : lv.samplePeakDbR, lv.rmsDbR + rmsBias, false,
          static_cast<float>(holdRBtn.getX()), static_cast<float>(holdRBtn.getWidth()) },
        { sumPeak ? (useTp ? lv.truePeakDbSum : lv.samplePeakDbSum) : (lv.rmsDbSum + rmsBias),
          lv.rmsDbSum + rmsBias, false,
          static_cast<float>(holdSumBtn.getX()), static_cast<float>(holdSumBtn.getWidth()) },
        { ln.shortTermLufs, ln.shortTermLufs, true,
          lufsShortReadoutBounds.getX(), lufsShortReadoutBounds.getWidth() }
    };

    for (const auto& c : cols)
    {
        const juce::Rectangle<float> tr(c.x, topY, c.w, barH);
        g.setColour(kPorcelainTrack.withAlpha(0.65f));
        g.fillRoundedRectangle(tr, 3.0f);
        g.setColour(kPorcelainBorder);
        g.drawRoundedRectangle(tr, 3.0f, 1.0f);

        if (c.isLufs)
        {
            const float normL = std::clamp((c.rms + 60.0f) / 60.0f, 0.0f, 1.0f);
            const float yVal = topY + (1.0f - normL) * barH;
            if (botY > yVal + 1.0f)
            {
                const juce::Colour barCol = (c.rms > targetLufs + 1.5f)
                                                ? obelisk::ui::colors::FloorTerracotta
                                                : kLufsSlateBlue;
                g.setColour(barCol.withAlpha(0.26f));
                g.fillRect(c.x + 2.0f, yVal, c.w - 4.0f, botY - yVal - 1.0f);
                g.setColour(barCol);
                g.fillRect(c.x + 5.0f, yVal, c.w - 10.0f, botY - yVal - 1.0f);
            }

            const float targNorm = std::clamp((targetLufs + 60.0f) / 60.0f, 0.0f, 1.0f);
            const float yTarg = topY + (1.0f - targNorm) * barH;
            const float dash[2] = { 3.0f, 2.0f };
            g.setColour(obelisk::ui::colors::TextPrimary);
            g.drawDashedLine(juce::Line<float>(c.x - 1.0f, yTarg, c.x + c.w + 1.0f, yTarg), dash, 2, 1.4f);
        }
        else
        {
            const float pY = topY + (1.0f - mapPeakScaleNorm(c.peak, scale)) * barH;
            const float rY = topY + (1.0f - mapPeakScaleNorm(c.rms, scale)) * barH;
            const juce::Colour baseCol = (c.peak > 0.0f) ? obelisk::ui::colors::ClipRed : obelisk::ui::colors::BrandAmber;

            if (botY > pY + 1.0f)
            {
                g.setColour(baseCol.withAlpha(0.34f));
                g.fillRect(c.x + 2.0f, pY, c.w - 4.0f, botY - pY - 1.0f);
            }
            if (botY > rY + 1.0f)
            {
                g.setColour(baseCol);
                g.fillRect(c.x + 6.0f, rY, c.w - 12.0f, botY - rY - 1.0f);
            }
        }
    }

    // Localized column labels above bottom readout boxes
    g.setColour(obelisk::ui::colors::TextSecondary);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(6.8f));
    const float lblY = static_cast<float>(holdLBtn.getY()) - 11.0f;
    g.drawFittedText(ds.holdL, holdLBtn.getX() - 2, static_cast<int>(lblY), holdLBtn.getWidth() + 4, 10, juce::Justification::centred, 1);
    g.drawFittedText(ds.holdR, holdRBtn.getX() - 2, static_cast<int>(lblY), holdRBtn.getWidth() + 4, 10, juce::Justification::centred, 1);
    g.drawFittedText(ds.holdSum, holdSumBtn.getX() - 2, static_cast<int>(lblY), holdSumBtn.getWidth() + 4, 10, juce::Justification::centred, 1);
    g.drawFittedText(ds.lufsShortCol, static_cast<int>(lufsShortReadoutBounds.getX()) - 2, static_cast<int>(lblY),
                     static_cast<int>(lufsShortReadoutBounds.getWidth()) + 4, 10, juce::Justification::centred, 1);

    // 4th Readout Well (LUFS Short-Term live)
    g.setColour(kPorcelainFace);
    g.fillRoundedRectangle(lufsShortReadoutBounds, 4.0f);
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(lufsShortReadoutBounds, 4.0f, 1.0f);
    g.setColour(kLufsSlateBlue.darker(0.15f));
    g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(8.8f));
    g.drawText(ln.shortTermLufs <= -69.0f ? "-inf" : juce::String(ln.shortTermLufs, 1),
               lufsShortReadoutBounds, juce::Justification::centred, false);

    // Decoupled LUFS Numeric Card (clean non-overlapping alignment)
    g.setColour(kPorcelainFace);
    g.fillRoundedRectangle(lufsCardBounds, 5.0f);
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(lufsCardBounds, 5.0f, 1.0f);

    const int numMode = std::clamp(ptrs.lufsNumMode != nullptr ? static_cast<int>(ptrs.lufsNumMode->load()) : 1, 0, 4);
    const float numVal = (numMode == 0) ? ln.momentaryLufs
                       : (numMode == 1 ? ln.shortTermLufs
                       : (numMode == 2 ? ln.integratedLufs
                       : (numMode == 3 ? ln.maxMomentaryLufs : ln.maxShortTermLufs)));

    g.setColour(obelisk::ui::colors::TextSecondary);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.4f));
    g.drawFittedText(juce::String("LUFS ") + ds.lufsModes[numMode],
                     static_cast<int>(lufsCardBounds.getX()) + 8, static_cast<int>(lufsCardBounds.getY()) + 4,
                     static_cast<int>(lufsCardBounds.getWidth()) - 60, 12,
                     juce::Justification::centredLeft, 1);

    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(17.5f));
    g.drawFittedText(numVal <= -69.0f ? "-inf" : juce::String(numVal, 1),
                     static_cast<int>(lufsCardBounds.getX()) + 8, static_cast<int>(lufsCardBounds.getY()) + 19,
                     74, 24, juce::Justification::centredLeft, 1);

    g.setColour(obelisk::ui::colors::TextSecondary);
    g.setFont(obelisk::ui::BrandFonts::instance().numericMedium(8.0f));
    const int rightInfoX = juce::roundToInt(lufsCardBounds.getX()) + 84;
    const int rightInfoW = juce::roundToInt(lufsCardBounds.getWidth()) - 92;
    g.drawFittedText(ds.targetWord + ": " + juce::String(juce::roundToInt(targetLufs)) + " LUFS",
                     rightInfoX, juce::roundToInt(lufsCardBounds.getY()) + 22, rightInfoW, 11,
                     juce::Justification::centredRight, 1);

    const juce::String intStr = (ln.integratedLufs <= -69.0f) ? "-inf" : juce::String(ln.integratedLufs, 1);
    g.drawFittedText("INT " + intStr + " | DR " + juce::String(lv.crestFactorDb, 1),
                     rightInfoX, juce::roundToInt(lufsCardBounds.getY()) + 34, rightInfoW, 11,
                     juce::Justification::centredRight, 1);

    // Compact Multiband Correlation Card
    g.setColour(kPorcelainFace);
    g.fillRoundedRectangle(corrCardBounds, 5.0f);
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(corrCardBounds, 5.0f, 1.0f);

    g.setColour(obelisk::ui::colors::TextSecondary);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.4f));
    g.drawFittedText(ds.corrTitle,
                     juce::roundToInt(corrCardBounds.getX()) + 8, juce::roundToInt(corrCardBounds.getY()) + 4,
                     juce::roundToInt(corrCardBounds.getWidth()) - 62, 11,
                     juce::Justification::centredLeft, 1);

    g.setColour(lv.correlation < 0.0f ? obelisk::ui::colors::ClipRed : obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(8.8f));
    g.drawText((lv.correlation >= 0.0f ? "+" : "") + juce::String(lv.correlation, 2),
               juce::Rectangle<float>(corrCardBounds.getRight() - 54.0f, corrCardBounds.getY() + 4.0f, 46.0f, 11.0f),
               juce::Justification::centredRight, false);

    auto bandRow = corrCardBounds.reduced(6.0f, 4.0f).withTrimmedTop(15.0f);
    const float bw = (bandRow.getWidth() - 8.0f) / 3.0f;
    const float vals[3] = { lv.corrLow, lv.corrMid, lv.corrHigh };
    for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<float> cell(bandRow.getX() + static_cast<float>(i) * (bw + 4.0f),
                                          bandRow.getY(), bw, bandRow.getHeight());
        g.setColour(juce::Colour(0xffEFECE5));
        g.fillRoundedRectangle(cell, 4.0f);
        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.0f));
        g.drawFittedText(ds.bands[i], juce::roundToInt(cell.getX()) + 2, juce::roundToInt(cell.getY()) + 2,
                         juce::roundToInt(cell.getWidth()) - 4, 10, juce::Justification::centred, 1);
        g.setColour(vals[i] < 0.0f ? obelisk::ui::colors::ClipRed : obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(8.8f));
        g.drawText((vals[i] >= 0.0f ? "+" : "") + juce::String(vals[i], 2),
                   juce::Rectangle<float>(cell.getX() + 3.0f, cell.getY() + 12.0f, cell.getWidth() - 6.0f, 12.0f),
                   juce::Justification::centred, false);
    }
}

void PeakLufsDock::refreshFromProcessor(const dsp::MeterSnapshot& snapshot, state::Language lang)
{
    if (lang != activeLang)
        setLanguage(lang);

    latestSnapshot = snapshot;

    overLBtn.setToggleState(snapshot.levels.overL, juce::dontSendNotification);
    overRBtn.setToggleState(snapshot.levels.overR, juce::dontSendNotification);
    overLBtn.setButtonText(snapshot.levels.overL ? "OV L" : "L");
    overRBtn.setButtonText(snapshot.levels.overR ? "OV R" : "R");

    holdLBtn.setButtonText(formatDbReadout(snapshot.levels.peakHoldDbL));
    holdRBtn.setButtonText(formatDbReadout(snapshot.levels.peakHoldDbR));
    holdSumBtn.setButtonText(formatDbReadout(snapshot.levels.peakHoldDbSum));

    repaint();
}

void PeakLufsDock::cycleChoiceParam(const char* paramId, int count)
{
    if (auto* p = processor.getApvts().getParameter(paramId))
    {
        const int curr = juce::roundToInt(p->convertFrom0to1(p->getValue()));
        const int next = (curr + 1) % std::max(1, count);
        state::setParamNormalizedWithGesture(p, p->convertTo0to1(static_cast<float>(next)));
    }
    refreshFromProcessor(latestSnapshot, activeLang);
}
} // namespace obelisk::analyzer::ui
