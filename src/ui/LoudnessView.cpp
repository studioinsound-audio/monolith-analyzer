#include "LoudnessView.h"
#include "state/ParameterIds.h"
#include <algorithm>

namespace obelisk::analyzer::ui
{
namespace
{
const juce::Colour kPorcelainFace { 0xffF5F4F0 };
const juce::Colour kPorcelainGrid { 0xffE3E1D9 };
const juce::Colour kPorcelainBorder { 0xffD8D6CE };
} // namespace

LoudnessView::LoudnessView(MonolithAnalyzerAudioProcessor& p, bool isCompactOverview)
    : processor(p), compact(isCompactOverview)
{
    addAndMakeVisible(vuMeter);

    if (compact)
    {
        ovVuBtn.setClickingTogglesState(false);
        ovVuBtn.setSegmentEdge(obelisk::ui::ObeliskPillButton::SegmentEdge::Left);
        ovVuBtn.onClick = [this] { setChoiceParam(state::param_ids::vuOverviewMode, 0); };
        addAndMakeVisible(ovVuBtn);

        ovPpmBtn.setClickingTogglesState(false);
        ovPpmBtn.setSegmentEdge(obelisk::ui::ObeliskPillButton::SegmentEdge::Right);
        ovPpmBtn.onClick = [this] { setChoiceParam(state::param_ids::vuOverviewMode, 1); };
        addAndMakeVisible(ovPpmBtn);

        ovLufsModeBtn.setClickingTogglesState(false);
        ovLufsModeBtn.onClick = [this] { cycleChoiceParam(state::param_ids::lufsNumMode, 5); };
        addAndMakeVisible(ovLufsModeBtn);

        addChildComponent(ppmMeter);
        refCalBtn.setVisible(false);
    }
    else
    {
        ovVuBtn.setVisible(false);
        ovPpmBtn.setVisible(false);
        ovLufsModeBtn.setVisible(false);
        addAndMakeVisible(ppmMeter);

        refCalBtn.setClickingTogglesState(false);
        refCalBtn.onClick = [this] { cycleChoiceParam(state::param_ids::vuRef, 4); };
        addAndMakeVisible(refCalBtn);

        static constexpr const char* kStdLabels[7] = {
            "EBU -23", "ATSC -24", "OP-59 -24", "TR-B32 -24", "APPLE -16", "STREAM -14", "CUSTOM"
        };
        for (int i = 0; i < 7; ++i)
        {
            auto btn = std::make_unique<obelisk::ui::ObeliskPillButton>(kStdLabels[i], obelisk::ui::colors::BrandAmber);
            btn->setClickingTogglesState(false);
            btn->onClick = [this, i] { setChoiceParam(state::param_ids::lufsStandard, i); };
            addAndMakeVisible(*btn);
            stdBtns[static_cast<size_t>(i)] = std::move(btn);
        }
    }

    setLanguage(activeLang);
}

void LoudnessView::setLanguage(state::Language lang)
{
    activeLang = lang;
    using T = state::TextId;
    ovVuBtn.setTooltip(state::getText(T::TooltipVuMeter, lang));
    ovPpmBtn.setTooltip(state::getText(T::TooltipPpmMeter, lang));
    setTooltip(state::getText(T::TooltipVuMeter, lang));
    ovLufsModeBtn.setTooltip(state::getText(T::TooltipLufsDecoupled, lang));
    refCalBtn.setTooltip(state::getText(T::TooltipVuRef, lang));
    for (auto& b : stdBtns)
    {
        if (b != nullptr)
            b->setTooltip(state::getText(T::TooltipLufsTarget, lang));
    }
}

void LoudnessView::resized()
{
    auto b = getLocalBounds();
    if (compact)
    {
        // Left: 262px VU/PPM card | 10px gap | Right: 222px Loudness & M/S card
        leftCardBounds = b.removeFromLeft(262).toFloat();
        b.removeFromLeft(10);
        rightCardBounds = b.toFloat();

        auto vuInner = leftCardBounds.toNearestInt().reduced(10, 8);
        auto top = vuInner.removeFromTop(19);
        ovPpmBtn.setBounds(top.removeFromRight(36));
        ovVuBtn.setBounds(top.removeFromRight(30));
        vuInner.removeFromTop(5);
        vuMeter.setBounds(vuInner);
        ppmMeter.setBounds(vuInner);

        auto loudInner = rightCardBounds.toNearestInt().reduced(10, 8);
        auto lTop = loudInner.removeFromTop(19);
        ovLufsModeBtn.setBounds(lTop.removeFromRight(46));
    }
    else
    {
        auto topRow = b.removeFromTop(206);
        b.removeFromTop(10);
        bottomCardBounds = b.toFloat();

        const int halfW = (topRow.getWidth() - 10) / 2;
        leftCardBounds = topRow.removeFromLeft(halfW).toFloat();
        topRow.removeFromLeft(10);
        rightCardBounds = topRow.toFloat();

        auto leftInner = leftCardBounds.toNearestInt().reduced(10, 8);
        auto leftHead = leftInner.removeFromTop(20);
        refCalBtn.setBounds(leftHead.removeFromRight(86));
        leftInner.removeFromTop(4);
        vuMeter.setBounds(leftInner);

        auto rightInner = rightCardBounds.toNearestInt().reduced(10, 8);
        rightInner.removeFromTop(24);
        ppmMeter.setBounds(rightInner);

        auto botInner = bottomCardBounds.toNearestInt().reduced(11, 9);
        auto botHead = botInner.removeFromTop(20);
        botHead.removeFromLeft(230);
        const int btnWidths[7] = { 54, 58, 60, 62, 60, 68, 54 };
        for (int i = 6; i >= 0; --i)
        {
            if (stdBtns[static_cast<size_t>(i)] != nullptr)
            {
                stdBtns[static_cast<size_t>(i)]->setBounds(botHead.removeFromRight(btnWidths[i]));
                botHead.removeFromRight(3);
            }
        }

        botInner.removeFromTop(7);
        historyArea = botInner.removeFromLeft(juce::roundToInt(static_cast<float>(botInner.getWidth()) * 0.58f)).toFloat();
        botInner.removeFromLeft(10);
        matrixArea = botInner.toFloat();
    }
}

void LoudnessView::paint(juce::Graphics& g)
{
    const auto& ptrs = processor.getParamPointers();
    const int stdIdx = std::clamp(ptrs.lufsStandard != nullptr ? static_cast<int>(ptrs.lufsStandard->load()) : 5, 0, 6);
    const float customLufs = (ptrs.lufsCustomTarget != nullptr) ? ptrs.lufsCustomTarget->load() : -14.0f;
    const float targetLufs = state::getStandardTargetLufs(static_cast<state::LufsStandard>(stdIdx), customLufs);

    if (compact)
    {
        obelisk::ui::drawElevatedCard(g, leftCardBounds.reduced(2.0f, 1.0f), 10.0f, obelisk::ui::colors::CardElevated);
        obelisk::ui::drawElevatedCard(g, rightCardBounds.reduced(2.0f, 1.0f), 10.0f, obelisk::ui::colors::CardElevated);

        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().displayBold(11.0f));
        g.drawText("VU / PPM", static_cast<int>(leftCardBounds.getX()) + 12,
                   static_cast<int>(leftCardBounds.getY()) + 8, 70, 19, juce::Justification::centredLeft, false);

        const int refIdx = std::clamp(ptrs.vuRef != nullptr ? static_cast<int>(ptrs.vuRef->load()) : 1, 0, 3);
        const float refDb = state::getVuRefDbFromChoice(refIdx);
        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.8f));
        g.drawText("REF " + juce::String(juce::roundToInt(refDb)),
                   ovVuBtn.getX() - 50, ovVuBtn.getY(), 46, 19, juce::Justification::centredRight, false);

        // Right Loudness & M/S card
        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().displayBold(11.0f));
        g.drawText("LOUDNESS", static_cast<int>(rightCardBounds.getX()) + 12,
                   static_cast<int>(rightCardBounds.getY()) + 8, 90, 19, juce::Justification::centredLeft, false);

        auto rInner = rightCardBounds.reduced(10.0f, 8.0f);
        rInner.removeFromTop(24.0f);

        const juce::Rectangle<float> mainWell = rInner.removeFromTop(48.0f);
        g.setColour(kPorcelainFace);
        g.fillRoundedRectangle(mainWell, 5.0f);
        g.setColour(kPorcelainBorder);
        g.drawRoundedRectangle(mainWell, 5.0f, 1.0f);

        const int numMode = std::clamp(ptrs.lufsNumMode != nullptr ? static_cast<int>(ptrs.lufsNumMode->load()) : 2, 0, 4);
        const auto& ln = latestSnapshot.loudness;
        const float lufsVal = (numMode == 0) ? ln.momentaryLufs
                            : (numMode == 1 ? ln.shortTermLufs
                            : (numMode == 2 ? ln.integratedLufs
                            : (numMode == 3 ? ln.maxMomentaryLufs : ln.maxShortTermLufs)));
        static constexpr const char* kModes[] = { "MOMENTARY", "SHORT-TERM", "INTEGRATED", "MAX MOM", "MAX SHORT" };

        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.0f));
        g.drawText(kModes[numMode], mainWell.getX() + 8.0f, mainWell.getY() + 4.0f, 100.0f, 11.0f,
                   juce::Justification::centredLeft, false);
        g.drawText("LUFS", mainWell.getRight() - 56.0f, mainWell.getY() + 5.0f, 48.0f, 11.0f,
                   juce::Justification::centredRight, false);

        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(22.0f));
        g.drawText(juce::String(lufsVal, 1), mainWell.getX() + 8.0f, mainWell.getY() + 16.0f, 96.0f, 26.0f,
                   juce::Justification::centredLeft, false);

        const float delta = lufsVal - targetLufs;
        const juce::String deltaStr = (delta >= 0.0f ? "+" : "") + juce::String(delta, 1)
                                      + " vs " + juce::String(juce::roundToInt(targetLufs));
        g.setColour(obelisk::ui::colors::BrandAmberDark);
        g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(9.5f));
        g.drawText(deltaStr, mainWell.getRight() - 88.0f, mainWell.getY() + 24.0f, 80.0f, 14.0f,
                   juce::Justification::centredRight, false);

        rInner.removeFromTop(6.0f);
        auto miniRow = rInner.removeFromTop(38.0f);
        const float mw = (miniRow.getWidth() - 6.0f) * 0.5f;
        const auto crestWell = miniRow.removeFromLeft(mw);
        miniRow.removeFromLeft(6.0f);
        const auto tpWell = miniRow;

        for (auto& pair : { std::pair<juce::Rectangle<float>, std::pair<const char*, juce::String>>{
                                crestWell, { "CREST / DR", juce::String(latestSnapshot.levels.crestFactorDb, 1) + " dB" } },
                            std::pair<juce::Rectangle<float>, std::pair<const char*, juce::String>>{
                                tpWell, { "TP MAX", juce::String(std::max(latestSnapshot.levels.peakHoldDbL,
                                                                          latestSnapshot.levels.peakHoldDbR), 1) + " dB" } } })
        {
            g.setColour(kPorcelainFace);
            g.fillRoundedRectangle(pair.first, 4.5f);
            g.setColour(kPorcelainBorder);
            g.drawRoundedRectangle(pair.first, 4.5f, 1.0f);
            g.setColour(obelisk::ui::colors::TextSecondary);
            g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.8f));
            g.drawText(pair.second.first, pair.first.getX() + 6.0f, pair.first.getY() + 3.0f,
                       pair.first.getWidth() - 10.0f, 10.0f, juce::Justification::centredLeft, false);
            g.setColour(obelisk::ui::colors::TextPrimary);
            g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(11.5f));
            g.drawText(pair.second.second, pair.first.getX() + 6.0f, pair.first.getY() + 15.0f,
                       pair.first.getWidth() - 10.0f, 18.0f, juce::Justification::centredLeft, false);
        }

        // Mid / Side Energy Bars
        rInner.removeFromTop(6.0f);
        const float midDb = latestSnapshot.levels.midRmsDb;
        const float sideDb = latestSnapshot.levels.sideRmsDb;
        auto drawMsBar = [&](const char* title, float dbVal, juce::Colour fillCol)
        {
            g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(8.0f));
            g.setColour(obelisk::ui::colors::TextSecondary);
            g.drawText(title, rInner.getX(), rInner.getY(), 90.0f, 11.0f, juce::Justification::centredLeft, false);
            g.setColour(obelisk::ui::colors::TextPrimary);
            g.drawText(juce::String(dbVal, 1) + " dB", rInner.getRight() - 64.0f, rInner.getY(), 64.0f, 11.0f,
                       juce::Justification::centredRight, false);
            rInner.removeFromTop(12.0f);
            const auto barR = rInner.removeFromTop(6.0f);
            g.setColour(juce::Colour(0xffE6E4DD));
            g.fillRoundedRectangle(barR, 3.0f);
            const float n = std::clamp((dbVal + 60.0f) / 60.0f, 0.0f, 1.0f);
            g.setColour(fillCol);
            g.fillRoundedRectangle(barR.withWidth(barR.getWidth() * n), 3.0f);
            g.setColour(kPorcelainBorder);
            g.drawRoundedRectangle(barR, 3.0f, 1.0f);
            rInner.removeFromTop(4.0f);
        };
        drawMsBar("MID ENERGY", midDb, obelisk::ui::colors::BrandAmber);
        drawMsBar("SIDE ENERGY", sideDb, obelisk::ui::colors::TechPetrol);
        return;
    }

    // Full Loudness Tab
    obelisk::ui::drawElevatedCard(g, leftCardBounds.reduced(2.0f, 1.0f), 10.0f, obelisk::ui::colors::CardElevated);
    obelisk::ui::drawElevatedCard(g, rightCardBounds.reduced(2.0f, 1.0f), 10.0f, obelisk::ui::colors::CardElevated);
    obelisk::ui::drawElevatedCard(g, bottomCardBounds.reduced(2.0f, 1.0f), 10.0f, obelisk::ui::colors::CardElevated);

    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(11.0f));
    g.setColour(obelisk::ui::colors::TextPrimary);
    g.drawText("VU METER | 300ms AVERAGE", static_cast<int>(leftCardBounds.getX()) + 12,
               static_cast<int>(leftCardBounds.getY()) + 8, 210, 20, juce::Justification::centredLeft, false);
    g.drawText("PPM METER | FAST PEAK", static_cast<int>(rightCardBounds.getX()) + 12,
               static_cast<int>(rightCardBounds.getY()) + 8, 200, 20, juce::Justification::centredLeft, false);

    const int refIdx = std::clamp(ptrs.vuRef != nullptr ? static_cast<int>(ptrs.vuRef->load()) : 1, 0, 3);
    const float refDb = state::getVuRefDbFromChoice(refIdx);
    g.setColour(obelisk::ui::colors::TextSecondary);
    g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(9.2f));
    g.drawText("REF " + juce::String(juce::roundToInt(refDb)) + " dBFS",
               static_cast<int>(rightCardBounds.getRight()) - 106, static_cast<int>(rightCardBounds.getY()) + 8,
               94, 20, juce::Justification::centredRight, false);

    g.setColour(obelisk::ui::colors::TextPrimary);
    g.setFont(obelisk::ui::BrandFonts::instance().displayBold(11.0f));
    g.drawText("ITU-R BS.1770-4 TARGET & HISTORY", static_cast<int>(bottomCardBounds.getX()) + 12,
               static_cast<int>(bottomCardBounds.getY()) + 9, 230, 20, juce::Justification::centredLeft, false);

    paintHistoryGraph(g, historyArea);

    // 8-cell telemetry matrix
    const auto& ln = latestSnapshot.loudness;
    const auto& lv = latestSnapshot.levels;
    struct MatrixItem { const char* lbl; juce::String val; };
    const MatrixItem items[8] = {
        { "INTEGRATED",    juce::String(ln.integratedLufs, 1) },
        { "SHORT-TERM",    juce::String(ln.shortTermLufs, 1) },
        { "MOMENTARY",     juce::String(ln.momentaryLufs, 1) },
        { "MAX MOM",       juce::String(ln.maxMomentaryLufs, 1) },
        { "MAX SHORT",     juce::String(ln.maxShortTermLufs, 1) },
        { "LRA",           juce::String(ln.lraLu, 1) + " LU" },
        { "DYNAMIC RANGE", juce::String(lv.dynamicRangeDb, 1) + " dB" },
        { "CREST FACTOR",  juce::String(lv.crestFactorDb, 1) + " dB" }
    };

    const float cw = (matrixArea.getWidth() - 6.0f) * 0.5f;
    const float ch = (matrixArea.getHeight() - 18.0f) * 0.25f;
    for (int idx = 0; idx < 8; ++idx)
    {
        const int col = idx % 2;
        const int row = idx / 2;
        const juce::Rectangle<float> cell(matrixArea.getX() + static_cast<float>(col) * (cw + 6.0f),
                                          matrixArea.getY() + static_cast<float>(row) * (ch + 6.0f),
                                          cw, ch);
        g.setColour(kPorcelainFace);
        g.fillRoundedRectangle(cell, 5.0f);
        g.setColour(kPorcelainBorder);
        g.drawRoundedRectangle(cell, 5.0f, 1.0f);

        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().labelSemiBold(7.8f));
        g.drawText(items[idx].lbl, cell.getX() + 7.0f, cell.getY() + 3.0f, cell.getWidth() - 10.0f, 11.0f,
                   juce::Justification::centredLeft, false);

        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().numericSemiBold(14.5f));
        g.drawText(items[idx].val, cell.getX() + 7.0f, cell.getY() + 15.0f, cell.getWidth() - 10.0f, cell.getHeight() - 18.0f,
                   juce::Justification::centredLeft, false);
    }
}

void LoudnessView::paintHistoryGraph(juce::Graphics& g, juce::Rectangle<float> bounds) const
{
    g.setColour(kPorcelainFace);
    g.fillRoundedRectangle(bounds, 6.0f);

    const float padL = 28.0f;
    const float padR = 8.0f;
    const float padT = 10.0f;
    const float padB = 12.0f;
    const float gw = std::max(10.0f, bounds.getWidth() - padL - padR);
    const float gh = std::max(10.0f, bounds.getHeight() - padT - padB);

    auto mapY = [&](float lufs) -> float
    {
        const float n = std::clamp((lufs + 36.0f) / 32.0f, 0.0f, 1.0f);
        return bounds.getY() + padT + (1.0f - n) * gh;
    };

    g.setFont(obelisk::ui::BrandFonts::instance().numericMedium(8.5f));
    for (int l : { -6, -14, -16, -23, -30 })
    {
        const float y = mapY(static_cast<float>(l));
        g.setColour(kPorcelainGrid);
        g.drawLine(bounds.getX() + padL, y, bounds.getRight() - padR, y, 1.0f);
        g.setColour(obelisk::ui::colors::TextSecondary);
        g.drawText(juce::String(l), juce::Rectangle<float>(bounds.getX(), y - 5.5f, padL - 4.0f, 11.0f),
                   juce::Justification::centredRight, false);
    }

    const auto& ptrs = processor.getParamPointers();
    const int stdIdx = std::clamp(ptrs.lufsStandard != nullptr ? static_cast<int>(ptrs.lufsStandard->load()) : 5, 0, 6);
    const float customLufs = (ptrs.lufsCustomTarget != nullptr) ? ptrs.lufsCustomTarget->load() : -14.0f;
    const float targetLufs = state::getStandardTargetLufs(static_cast<state::LufsStandard>(stdIdx), customLufs);
    const float yT = mapY(targetLufs);

    const float dashes[2] = { 5.0f, 4.0f };
    g.setColour(obelisk::ui::colors::FloorTerracotta);
    g.drawDashedLine(juce::Line<float>(bounds.getX() + padL, yT, bounds.getRight() - padR, yT), dashes, 2, 1.4f);

    if (historyCount > 1)
    {
        juce::Path trace;
        for (int i = 0; i < historyCount; ++i)
        {
            const float x = bounds.getX() + padL + (static_cast<float>(i) / static_cast<float>(historyCount - 1)) * gw;
            const float y = mapY(historyBuf[static_cast<size_t>(i)]);
            if (i == 0)
                trace.startNewSubPath(x, y);
            else
                trace.lineTo(x, y);
        }
        g.setColour(juce::Colour(0xffE09F00));
        g.strokePath(trace, juce::PathStrokeType(2.2f));
    }

    g.setColour(kPorcelainBorder);
    g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
}

void LoudnessView::refreshFromProcessor(const dsp::MeterSnapshot& snapshot, state::Language lang)
{
    latestSnapshot = snapshot;
    activeLang = lang;
    const auto& ptrs = processor.getParamPointers();

    if (compact)
    {
        const bool isPpm = (ptrs.vuOverviewMode != nullptr) && (ptrs.vuOverviewMode->load() >= 0.5f);
        ovVuBtn.setToggleState(!isPpm, juce::dontSendNotification);
        ovPpmBtn.setToggleState(isPpm, juce::dontSendNotification);
        vuMeter.setVisible(!isPpm);
        ppmMeter.setVisible(isPpm);
        vuMeter.setTargetDb(snapshot.levels.vuDb);
        vuMeter.tickPhysics();
        ppmMeter.setTargetDb(snapshot.levels.ppmDb);
        ppmMeter.tickPhysics();

        const int numMode = std::clamp(ptrs.lufsNumMode != nullptr ? static_cast<int>(ptrs.lufsNumMode->load()) : 2, 0, 4);
        static constexpr const char* kShortTags[] = { "MOM", "SHORT", "INT", "MX M", "MX S" };
        ovLufsModeBtn.setButtonText(kShortTags[numMode]);
        ovLufsModeBtn.setToggleState(true, juce::dontSendNotification);
    }
    else
    {
        vuMeter.setTargetDb(snapshot.levels.vuDb);
        vuMeter.tickPhysics();
        ppmMeter.setTargetDb(snapshot.levels.ppmDb);
        ppmMeter.tickPhysics();

        const int refIdx = std::clamp(ptrs.vuRef != nullptr ? static_cast<int>(ptrs.vuRef->load()) : 1, 0, 3);
        const float refDb = state::getVuRefDbFromChoice(refIdx);
        refCalBtn.setButtonText("REF " + juce::String(juce::roundToInt(refDb)) + " dBFS");
        refCalBtn.setToggleState(true, juce::dontSendNotification);

        const int stdIdx = std::clamp(ptrs.lufsStandard != nullptr ? static_cast<int>(ptrs.lufsStandard->load()) : 5, 0, 6);
        for (int i = 0; i < 7; ++i)
        {
            if (stdBtns[static_cast<size_t>(i)] != nullptr)
                stdBtns[static_cast<size_t>(i)]->setToggleState(i == stdIdx, juce::dontSendNotification);
        }

        historyCount = processor.copyLoudnessHistory(historyBuf.data(), static_cast<int>(historyBuf.size()));
    }

    repaint();
}

void LoudnessView::cycleChoiceParam(const char* paramId, int count)
{
    if (auto* p = processor.getApvts().getParameter(paramId))
    {
        const int curr = juce::roundToInt(p->convertFrom0to1(p->getValue()));
        const int next = (curr + 1) % std::max(1, count);
        state::setParamNormalizedWithGesture(p, p->convertTo0to1(static_cast<float>(next)));
    }
    refreshFromProcessor(latestSnapshot, activeLang);
}

void LoudnessView::setChoiceParam(const char* paramId, int idx)
{
    if (auto* p = processor.getApvts().getParameter(paramId))
        state::setParamNormalizedWithGesture(p, p->convertTo0to1(static_cast<float>(idx)));
    refreshFromProcessor(latestSnapshot, activeLang);
}
} // namespace obelisk::analyzer::ui
