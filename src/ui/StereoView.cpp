#include "StereoView.h"
#include "state/ParameterIds.h"
#include <algorithm>
#include <cmath>

namespace obelisk::analyzer::ui
{
namespace
{
const juce::Colour kPorcelainFace { 0xffF5F4F0 };
const juce::Colour kPorcelainBorder { 0xffD8D6CE };
} // namespace

StereoView::StereoView(MonolithAnalyzerAudioProcessor& p, bool isCompactOverview)
    : processor(p), compact(isCompactOverview)
{
    auto setup = [this](obelisk::ui::ObeliskPillButton& b,
                        obelisk::ui::ObeliskPillButton::SegmentEdge edge,
                        std::function<void()> cb)
    {
        b.setClickingTogglesState(false);
        b.setSegmentEdge(edge);
        b.onClick = std::move(cb);
        addAndMakeVisible(b);
    };

    if (compact)
    {
        setup(spdBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Left,
              [this] { setChoiceParam(state::param_ids::stereoOverviewMode, 0); });
        setup(scopeBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Right,
              [this] { setChoiceParam(state::param_ids::stereoOverviewMode, 1); });
        linesBtn.setVisible(false);
        normBtn.setVisible(false);
        persBtn.setVisible(false);
        resBtn.setVisible(false);
    }
    else
    {
        spdBtn.setVisible(false);
        scopeBtn.setVisible(false);
        setup(linesBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Standalone,
              [this] { toggleBoolParam(state::param_ids::scopeLines); });
        setup(normBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Standalone,
              [this] { toggleBoolParam(state::param_ids::scopeNormalize); });
        setup(persBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Standalone,
              [this] { cycleChoiceParam(state::param_ids::scopePersistence, 3); });
        setup(resBtn, obelisk::ui::ObeliskPillButton::SegmentEdge::Standalone,
              [this] { cycleChoiceParam(state::param_ids::scopeResolution, 3); });
    }

    setLanguage(activeLang);
}

void StereoView::setLanguage(state::Language lang)
{
    activeLang = lang;
    using T = state::TextId;
    spdBtn.setTooltip(state::getText(T::TooltipSpdMode, lang));
    scopeBtn.setTooltip(state::getText(T::TooltipScopeMode, lang));
    linesBtn.setTooltip(state::getText(T::TooltipScopeLines, lang));
    normBtn.setTooltip(state::getText(T::TooltipScopeNorm, lang));
    persBtn.setTooltip(state::getText(T::TooltipScopePers, lang));
    resBtn.setTooltip(state::getText(T::TooltipScopeRes, lang));
    setTooltip(state::getText(compact ? T::TooltipSpdMode : T::TooltipCorrelator, lang));
}

void StereoView::resized()
{
    if (compact)
    {
        auto b = getLocalBounds().reduced(10, 8);
        auto top = b.removeFromTop(19);
        top.removeFromLeft(66);
        scopeBtn.setBounds(top.removeFromRight(46));
        spdBtn.setBounds(top.removeFromRight(36));

        b.removeFromTop(5);
        auto corrArea = b.removeFromBottom(20);
        corrBarBounds = corrArea.removeFromBottom(8).toFloat();

        b.removeFromBottom(4);
        spdBounds = b.toFloat();
        scopeBounds = spdBounds;
    }
    else
    {
        auto b = getLocalBounds();
        auto bottomStrip = b.removeFromBottom(100);
        b.removeFromBottom(10);

        const int halfW = (b.getWidth() - 10) / 2;
        auto leftCard = b.removeFromLeft(halfW).reduced(10, 9);
        b.removeFromLeft(10);
        auto rightCard = b.reduced(10, 9);

        leftCard.removeFromTop(24);
        spdBounds = leftCard.toFloat();

        auto rightTop = rightCard.removeFromTop(20);
        resBtn.setBounds(rightTop.removeFromRight(58));
        rightTop.removeFromRight(4);
        persBtn.setBounds(rightTop.removeFromRight(64));
        rightTop.removeFromRight(4);
        normBtn.setBounds(rightTop.removeFromRight(44));
        rightTop.removeFromRight(4);
        linesBtn.setBounds(rightTop.removeFromRight(46));
        rightCard.removeFromTop(4);
        scopeBounds = rightCard.toFloat();

        corrBarBounds = bottomStrip.reduced(14, 12).toFloat();
    }
}

void StereoView::paint(juce::Graphics& g)
{
    if (compact)
    {
        obelisk::ui::drawElevatedCard(g, getLocalBounds().toFloat().reduced(2.0f, 1.0f),
                                      10.0f, obelisk::ui::colors::CardElevated);

        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().displayBold(11.0f));
        g.drawText("STEREO", 12, 8, 66, 19, juce::Justification::centredLeft, false);

        const auto& ptrs = processor.getParamPointers();
        const bool showScope = (ptrs.stereoOverviewMode != nullptr) && (ptrs.stereoOverviewMode->load() >= 0.5f);
        if (showScope)
            paintScope(g, scopeBounds);
        else
            paintSpd(g, spdBounds);

        // Correlation label & bar
        const float corr = latestSnapshot.levels.correlation;
        const juce::String corrStr = juce::String("CORR ") + (corr >= 0.0f ? "+" : "") + juce::String(corr, 2);
        const float labelY = corrBarBounds.getY() - 12.0f;
        g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(9.0f));
        g.setColour(obelisk::ui::colors::TextSecondary);
        g.drawText("-1", juce::Rectangle<float>(corrBarBounds.getX(), labelY, 20.0f, 11.0f), juce::Justification::centredLeft, false);
        g.drawText("+1", juce::Rectangle<float>(corrBarBounds.getRight() - 20.0f, labelY, 20.0f, 11.0f), juce::Justification::centredRight, false);
        g.setColour(corr < 0.0f ? obelisk::ui::colors::ClipRed : obelisk::ui::colors::TextPrimary);
        g.drawText(corrStr, juce::Rectangle<float>(corrBarBounds.getX() + 20.0f, labelY, corrBarBounds.getWidth() - 40.0f, 11.0f),
                   juce::Justification::centred, false);

        paintCorrelationBar(g, corrBarBounds, corr);
        return;
    }

    // Full Stereo Tab: 2 upper cards + bottom correlation & Mid/Side card
    auto b = getLocalBounds();
    auto bottomStrip = b.removeFromBottom(100);
    b.removeFromBottom(10);
    const int halfW = (b.getWidth() - 10) / 2;
    auto leftCard = b.removeFromLeft(halfW);
    b.removeFromLeft(10);
    auto rightCard = b;

    obelisk::ui::drawElevatedCard(g, leftCard.toFloat().reduced(2.0f, 1.0f), 10.0f, obelisk::ui::colors::CardElevated);
    obelisk::ui::drawElevatedCard(g, rightCard.toFloat().reduced(2.0f, 1.0f), 10.0f, obelisk::ui::colors::CardElevated);
    obelisk::ui::drawElevatedCard(g, bottomStrip.toFloat().reduced(2.0f, 1.0f), 10.0f, obelisk::ui::colors::CardElevated);

    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(11.0f));
    g.setColour(obelisk::ui::colors::TextPrimary);
    g.drawText("STEREO POSITION (SPD)", leftCard.getX() + 12, leftCard.getY() + 9, 180, 18,
               juce::Justification::centredLeft, false);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(9.0f));
    g.setColour(obelisk::ui::colors::FloorTerracotta);
    g.drawText(">60 DEG ANTI-PHASE", leftCard.getRight() - 140, leftCard.getY() + 9, 128, 18,
               juce::Justification::centredRight, false);

    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(11.0f));
    g.setColour(obelisk::ui::colors::TextPrimary);
    g.drawText("PHASE SCOPE", rightCard.getX() + 12, rightCard.getY() + 9, 110, 18,
               juce::Justification::centredLeft, false);

    paintSpd(g, spdBounds);
    paintScope(g, scopeBounds);

    // Bottom Strip: Multiband Correlation + 3s L/R Balance | Mid/Side | Width %
    auto strip = bottomStrip.reduced(14, 10).toFloat();
    auto corrPanel = strip.removeFromLeft(strip.getWidth() * 0.50f);
    strip.removeFromLeft(14.0f);
    g.setColour(kPorcelainBorder);
    g.drawLine(corrPanel.getRight() + 7.0f, strip.getY() + 4.0f,
               corrPanel.getRight() + 7.0f, strip.getBottom() - 4.0f, 1.0f);

    auto widthWell = strip.removeFromRight(88.0f).reduced(0.0f, 6.0f);
    strip.removeFromRight(12.0f);
    auto msPanel = strip;

    const float corr = latestSnapshot.levels.correlation;
    const float balDb = latestSnapshot.levels.lrBalanceDb;
    const juce::String balSide = std::abs(balDb) < 0.1f ? " C" : (balDb > 0.0f ? " R" : " L");
    const juce::String balStr = "BAL 3s: " + juce::String(std::abs(balDb), 1) + " dB" + balSide;

    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(10.0f));
    g.setColour(obelisk::ui::colors::TextPrimary);
    g.drawText("MULTIBAND CORRELATOR", juce::Rectangle<float>(corrPanel.getX(), corrPanel.getY(), 168.0f, 15.0f), juce::Justification::centredLeft, false);

    const juce::String corrDesc = (corr >= 0.0f ? "+" : "") + juce::String(corr, 2)
                                  + (corr < 0.0f ? " | ANTI-PHASE" : " | MONO OK");
    g.setColour(corr < 0.0f ? obelisk::ui::colors::ClipRed : obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(9.2f));
    g.drawText(corrDesc, juce::Rectangle<float>(corrPanel.getX() + 150.0f, corrPanel.getY(), corrPanel.getWidth() - 150.0f, 15.0f),
               juce::Justification::centredRight, false);

    const float bw = (corrPanel.getWidth() - 12.0f) / 3.0f;
    struct BandCorr { const char* title; float val; };
    const BandCorr mb[3] = {
        { "LOW (<250Hz)", latestSnapshot.levels.corrLow },
        { "MID (250-4k)", latestSnapshot.levels.corrMid },
        { "HIGH (>4kHz)", latestSnapshot.levels.corrHigh }
    };
    for (int i = 0; i < 3; ++i)
    {
        const juce::Rectangle<float> box(corrPanel.getX() + static_cast<float>(i) * (bw + 6.0f),
                                         corrPanel.getY() + 20.0f, bw, 40.0f);
        g.setColour(kPorcelainFace);
        g.fillRoundedRectangle(box, 5.0f);
        g.setColour(kPorcelainBorder);
        g.drawRoundedRectangle(box, 5.0f, 1.0f);

        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.8f));
        g.setColour(obelisk::ui::colors::TextSecondary);
        g.drawText(mb[i].title, juce::Rectangle<float>(box.getX() + 6.0f, box.getY() + 4.0f, box.getWidth() - 48.0f, 11.0f),
                   juce::Justification::centredLeft, false);

        g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(8.8f));
        g.setColour(mb[i].val < 0.0f ? obelisk::ui::colors::ClipRed : obelisk::ui::colors::TextPrimary);
        g.drawText((mb[i].val >= 0.0f ? "+" : "") + juce::String(mb[i].val, 2),
                   juce::Rectangle<float>(box.getRight() - 44.0f, box.getY() + 4.0f, 38.0f, 11.0f), juce::Justification::centredRight, false);

        const auto barBg = juce::Rectangle<float>(box.getX() + 6.0f, box.getY() + 22.0f, box.getWidth() - 12.0f, 8.0f);
        g.setColour(juce::Colour(0xffE6E4DD));
        g.fillRoundedRectangle(barBg, 4.0f);
        const float norm = std::clamp((mb[i].val + 1.0f) * 0.5f, 0.0f, 1.0f);
        g.setColour(mb[i].val < 0.0f ? obelisk::ui::colors::ClipRed
                                     : (i == 2 ? juce::Colour(0xff2A7B88) : obelisk::ui::colors::BrandAmber));
        g.fillRoundedRectangle(barBg.withWidth(barBg.getWidth() * norm), 4.0f);
        g.setColour(kPorcelainBorder);
        g.drawRoundedRectangle(barBg, 4.0f, 1.0f);
    }

    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.2f));
    g.setColour(obelisk::ui::colors::TextSecondary);
    g.drawText("-1.0", juce::Rectangle<float>(corrPanel.getX(), corrPanel.getBottom() - 13.0f, 40.0f, 12.0f), juce::Justification::centredLeft, false);
    g.setColour(obelisk::ui::colors::TextPrimary);
    g.drawText(balStr, juce::Rectangle<float>(corrPanel.getX() + 50.0f, corrPanel.getBottom() - 13.0f, corrPanel.getWidth() - 100.0f, 12.0f),
               juce::Justification::centred, false);
    g.setColour(obelisk::ui::colors::TextSecondary);
    g.drawText("+1.0", juce::Rectangle<float>(corrPanel.getRight() - 40.0f, corrPanel.getBottom() - 13.0f, 40.0f, 12.0f), juce::Justification::centredRight, false);

    // Mid / Side horizontal bars
    const float midDb = latestSnapshot.levels.midRmsDb;
    const float sideDb = latestSnapshot.levels.sideRmsDb;
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(9.0f));
    g.setColour(obelisk::ui::colors::TextPrimary);
    g.drawText("MID (M)", juce::Rectangle<float>(msPanel.getX(), msPanel.getY() + 4.0f, 70.0f, 13.0f), juce::Justification::centredLeft, false);
    g.drawText(juce::String(midDb, 1) + " dB", juce::Rectangle<float>(msPanel.getRight() - 70.0f, msPanel.getY() + 4.0f, 70.0f, 13.0f), juce::Justification::centredRight, false);

    const juce::Rectangle<float> midBarBg(msPanel.getX(), msPanel.getY() + 19.0f, msPanel.getWidth(), 8.0f);
    g.setColour(juce::Colour(0xffE6E4DD));
    g.fillRoundedRectangle(midBarBg, 4.0f);
    const float midNorm = std::clamp((midDb + 60.0f) / 60.0f, 0.0f, 1.0f);
    g.setColour(obelisk::ui::colors::BrandAmber);
    g.fillRoundedRectangle(midBarBg.withWidth(midBarBg.getWidth() * midNorm), 4.0f);
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(midBarBg, 4.0f, 1.0f);

    g.setColour(obelisk::ui::colors::TextPrimary);
    g.drawText("SIDE (S)", juce::Rectangle<float>(msPanel.getX(), msPanel.getY() + 36.0f, 70.0f, 13.0f), juce::Justification::centredLeft, false);
    g.drawText(juce::String(sideDb, 1) + " dB", juce::Rectangle<float>(msPanel.getRight() - 70.0f, msPanel.getY() + 36.0f, 70.0f, 13.0f), juce::Justification::centredRight, false);

    const juce::Rectangle<float> sideBarBg(msPanel.getX(), msPanel.getY() + 51.0f, msPanel.getWidth(), 8.0f);
    g.setColour(juce::Colour(0xffE6E4DD));
    g.fillRoundedRectangle(sideBarBg, 4.0f);
    const float sideNorm = std::clamp((sideDb + 60.0f) / 60.0f, 0.0f, 1.0f);
    g.setColour(obelisk::ui::colors::TechPetrol);
    g.fillRoundedRectangle(sideBarBg.withWidth(sideBarBg.getWidth() * sideNorm), 4.0f);
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(sideBarBg, 4.0f, 1.0f);

    // Width % well
    g.setColour(kPorcelainFace);
    g.fillRoundedRectangle(widthWell, 5.0f);
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(widthWell, 5.0f, 1.0f);
    g.setColour(obelisk::ui::colors::TextSecondary);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.5f));
    g.drawText("WIDTH", juce::Rectangle<float>(widthWell.getX(), widthWell.getY() + 8.0f, widthWell.getWidth(), 12.0f), juce::Justification::centred, false);
    const int widthPct = juce::roundToInt(std::clamp((1.0f - std::max(-1.0f, corr)) * 50.0f, 0.0f, 100.0f));
    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(19.0f));
    g.drawText(juce::String(widthPct) + "%", juce::Rectangle<float>(widthWell.getX(), widthWell.getY() + 24.0f, widthWell.getWidth(), 26.0f), juce::Justification::centred, false);
}

void StereoView::paintSpd(juce::Graphics& g, juce::Rectangle<float> bounds) const
{
    juce::Path clip;
    clip.addRoundedRectangle(bounds, 6.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(clip);
        g.setColour(kPorcelainFace);
        g.fillRect(bounds);

        const float cx = bounds.getCentreX();
        const float cy = bounds.getBottom() - 14.0f;
        const float radius = std::min(bounds.getWidth() * 0.44f, bounds.getHeight() - 26.0f);

        // Anti-phase alert zones beyond +/- 60 deg
        for (float sign : { -1.0f, 1.0f })
        {
            juce::Path sector;
            sector.startNewSubPath(cx, cy);
            const float a1 = sign * (juce::MathConstants<float>::pi / 3.0f);
            const float a2 = sign * juce::MathConstants<float>::halfPi;
            sector.addCentredArc(cx, cy, radius, radius, 0.0f, std::min(a1, a2), std::max(a1, a2), false);
            sector.closeSubPath();
            g.setColour(obelisk::ui::colors::ClipRed.withAlpha(0.13f));
            g.fillPath(sector);
        }

        // Concentric 20 dB rings
        g.setColour(kPorcelainBorder);
        for (float k : { 0.33f, 0.66f, 1.0f })
        {
            juce::Path ring;
            ring.addCentredArc(cx, cy, radius * k, radius * k, 0.0f,
                               -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
            g.strokePath(ring, juce::PathStrokeType(1.0f));
        }

        // C, L (-45 deg), R (+45 deg) axes
        for (float deg : { -45.0f, 0.0f, 45.0f })
        {
            const float rad = deg * juce::MathConstants<float>::pi / 180.0f;
            g.setColour(deg == 0.0f ? obelisk::ui::colors::TextPrimary.withAlpha(0.32f)
                                    : obelisk::ui::colors::BrandAmberDark.withAlpha(0.45f));
            g.drawLine(cx, cy, cx + std::sin(rad) * radius, cy - std::cos(rad) * radius, 1.0f);
        }

        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.5f));
        g.drawText("C", juce::Rectangle<float>(cx - 8.0f, cy - radius - 12.0f, 16.0f, 11.0f), juce::Justification::centred, false);
        g.drawText("L", juce::Rectangle<float>(cx - radius * 0.82f - 8.0f, cy - radius * 0.72f - 6.0f, 16.0f, 11.0f), juce::Justification::centred, false);
        g.drawText("R", juce::Rectangle<float>(cx + radius * 0.82f - 8.0f, cy - radius * 0.72f - 6.0f, 16.0f, 11.0f), juce::Justification::centred, false);

        // Polar energy fan from SpectrumAnalyzer
        const auto& spdDb = processor.getSpectrumAnalyzer().getSpdPolarDb();
        juce::Path fan;
        fan.startNewSubPath(cx, cy);
        for (int i = 0; i < dsp::SpectrumAnalyzer::kSpdBins; ++i)
        {
            const float angleNorm = (static_cast<float>(i) / static_cast<float>(dsp::SpectrumAnalyzer::kSpdBins - 1)) * 2.0f - 1.0f;
            const float rad = angleNorm * juce::MathConstants<float>::halfPi;
            const float mag = std::clamp((spdDb[static_cast<size_t>(i)] + 60.0f) / 60.0f, 0.03f, 0.96f);
            fan.lineTo(cx + std::sin(rad) * radius * mag, cy - std::cos(rad) * radius * mag);
        }
        fan.closeSubPath();

        const bool antiPhase = (latestSnapshot.levels.correlation < 0.0f);
        g.setColour((antiPhase ? obelisk::ui::colors::FloorTerracotta : obelisk::ui::colors::BrandAmber).withAlpha(0.42f));
        g.fillPath(fan);
        g.setColour(antiPhase ? obelisk::ui::colors::FloorTerracotta : obelisk::ui::colors::BrandAmberDark);
        g.strokePath(fan, juce::PathStrokeType(1.5f));
    }
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
}

void StereoView::paintScope(juce::Graphics& g, juce::Rectangle<float> bounds) const
{
    juce::Path clip;
    clip.addRoundedRectangle(bounds, 6.0f);
    {
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(clip);
        g.setColour(kPorcelainFace);
        g.fillRect(bounds);

        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.41f;

        g.setColour(kPorcelainBorder);
        g.drawLine(cx - radius, cy, cx + radius, cy, 1.0f);
        g.drawLine(cx, cy - radius, cx, cy + radius, 1.0f);
        g.drawLine(cx - radius * 0.707f, cy - radius * 0.707f, cx + radius * 0.707f, cy + radius * 0.707f, 1.0f);
        g.drawLine(cx + radius * 0.707f, cy - radius * 0.707f, cx - radius * 0.707f, cy + radius * 0.707f, 1.0f);
        g.drawEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.0f);

        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.2f));
        g.drawText("M (+)", juce::Rectangle<float>(cx - 18.0f, cy - radius - 12.0f, 36.0f, 11.0f), juce::Justification::centred, false);
        g.drawText("L", juce::Rectangle<float>(cx - radius * 0.85f - 8.0f, cy - radius * 0.75f - 6.0f, 14.0f, 11.0f), juce::Justification::centred, false);
        g.drawText("R", juce::Rectangle<float>(cx + radius * 0.85f - 6.0f, cy - radius * 0.75f - 6.0f, 14.0f, 11.0f), juce::Justification::centred, false);

        const auto& ptrs = processor.getParamPointers();
        const bool lines = (ptrs.scopeLines == nullptr) || (ptrs.scopeLines->load() >= 0.5f);
        const bool normalize = (ptrs.scopeNormalize == nullptr) || (ptrs.scopeNormalize->load() >= 0.5f);
        const int resChoice = std::clamp(ptrs.scopeResolution != nullptr ? static_cast<int>(ptrs.scopeResolution->load()) : 1, 0, 2);
        const int step = (resChoice == 0) ? 4 : (resChoice == 1 ? 2 : 1);

        const auto& sa = processor.getSpectrumAnalyzer();
        const int nPts = sa.getScopePointCount();

        float maxAmp = 0.001f;
        if (normalize)
        {
            for (int i = 0; i < nPts; i += step)
            {
                maxAmp = std::max(maxAmp, std::abs(sa.getScopeL(i)));
                maxAmp = std::max(maxAmp, std::abs(sa.getScopeR(i)));
            }
        }
        const float normGain = normalize ? std::clamp(0.85f / maxAmp, 1.0f, 32.0f) : 1.0f;

        const bool antiPhase = (latestSnapshot.levels.correlation < 0.0f);
        g.setColour(antiPhase ? obelisk::ui::colors::FloorTerracotta : obelisk::ui::colors::TechPetrol);

        if (lines)
        {
            juce::Path trace;
            bool started = false;
            for (int i = 0; i < nPts; i += step)
            {
                const float l = sa.getScopeL(i) * normGain;
                const float r = sa.getScopeR(i) * normGain;
                const float x = cx + std::clamp((l - r) * 0.7071f, -1.0f, 1.0f) * radius;
                const float y = cy - std::clamp((l + r) * 0.7071f, -1.0f, 1.0f) * radius;
                if (!started)
                {
                    trace.startNewSubPath(x, y);
                    started = true;
                }
                else
                {
                    trace.lineTo(x, y);
                }
            }
            g.strokePath(trace, juce::PathStrokeType(1.4f));
        }
        else
        {
            for (int i = 0; i < nPts; i += step)
            {
                const float l = sa.getScopeL(i) * normGain;
                const float r = sa.getScopeR(i) * normGain;
                const float x = cx + std::clamp((l - r) * 0.7071f, -1.0f, 1.0f) * radius;
                const float y = cy - std::clamp((l + r) * 0.7071f, -1.0f, 1.0f) * radius;
                g.fillRect(x - 1.1f, y - 1.1f, 2.2f, 2.2f);
            }
        }
    }
    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
}

void StereoView::paintCorrelationBar(juce::Graphics& g, juce::Rectangle<float> barArea, float corr) const
{
    g.setColour(juce::Colour(0xffE6E4DD));
    g.fillRoundedRectangle(barArea, barArea.getHeight() * 0.5f);

    // Subtle negative warning tint on left half
    g.setColour(obelisk::ui::colors::ClipRed.withAlpha(0.10f));
    g.fillRect(barArea.getX(), barArea.getY(), barArea.getWidth() * 0.5f, barArea.getHeight());

    const float halfW = barArea.getWidth() * 0.5f;
    const float midX = barArea.getCentreX();
    const float c = std::clamp(corr, -1.0f, 1.0f);

    if (c >= 0.0f)
    {
        g.setColour(obelisk::ui::colors::BrandAmber);
        g.fillRoundedRectangle(midX, barArea.getY() + 1.0f, c * halfW, barArea.getHeight() - 2.0f, 2.5f);
    }
    else
    {
        const float cw = -c * halfW;
        g.setColour(obelisk::ui::colors::ClipRed);
        g.fillRoundedRectangle(midX - cw, barArea.getY() + 1.0f, cw, barArea.getHeight() - 2.0f, 2.5f);
    }

    g.setColour(obelisk::ui::colors::TextPrimary);
    g.drawLine(midX, barArea.getY(), midX, barArea.getBottom(), 1.3f);

    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(barArea, barArea.getHeight() * 0.5f, 1.0f);
}

void StereoView::refreshFromProcessor(const dsp::MeterSnapshot& snapshot, state::Language lang)
{
    latestSnapshot = snapshot;
    activeLang = lang;
    const auto& ptrs = processor.getParamPointers();

    if (compact)
    {
        const bool showScope = (ptrs.stereoOverviewMode != nullptr) && (ptrs.stereoOverviewMode->load() >= 0.5f);
        spdBtn.setToggleState(!showScope, juce::dontSendNotification);
        scopeBtn.setToggleState(showScope, juce::dontSendNotification);
    }
    else
    {
        const bool lines = (ptrs.scopeLines == nullptr) || (ptrs.scopeLines->load() >= 0.5f);
        const bool norm = (ptrs.scopeNormalize == nullptr) || (ptrs.scopeNormalize->load() >= 0.5f);
        const int pers = std::clamp(ptrs.scopePersistence != nullptr ? static_cast<int>(ptrs.scopePersistence->load()) : 1, 0, 2);
        const int res = std::clamp(ptrs.scopeResolution != nullptr ? static_cast<int>(ptrs.scopeResolution->load()) : 1, 0, 2);

        linesBtn.setButtonText(lines ? "LINES" : "DOTS");
        linesBtn.setToggleState(lines, juce::dontSendNotification);
        normBtn.setToggleState(norm, juce::dontSendNotification);

        static constexpr const char* kPers[] = { "PERS: LOW", "PERS: MED", "PERS: HIGH" };
        static constexpr const char* kRes[] = { "RES: LOW", "RES: MED", "RES: HIGH" };
        persBtn.setButtonText(kPers[pers]);
        resBtn.setButtonText(kRes[res]);
    }
    repaint();
}

void StereoView::toggleBoolParam(const char* paramId)
{
    if (auto* p = processor.getApvts().getParameter(paramId))
        state::setParamNormalizedWithGesture(p, p->getValue() >= 0.5f ? 0.0f : 1.0f);
    refreshFromProcessor(latestSnapshot, activeLang);
}

void StereoView::cycleChoiceParam(const char* paramId, int count)
{
    if (auto* p = processor.getApvts().getParameter(paramId))
    {
        const int curr = juce::roundToInt(p->convertFrom0to1(p->getValue()));
        const int next = (curr + 1) % std::max(1, count);
        state::setParamNormalizedWithGesture(p, p->convertTo0to1(static_cast<float>(next)));
    }
    refreshFromProcessor(latestSnapshot, activeLang);
}

void StereoView::setChoiceParam(const char* paramId, int idx)
{
    if (auto* p = processor.getApvts().getParameter(paramId))
        state::setParamNormalizedWithGesture(p, p->convertTo0to1(static_cast<float>(idx)));
    refreshFromProcessor(latestSnapshot, activeLang);
}
} // namespace obelisk::analyzer::ui
