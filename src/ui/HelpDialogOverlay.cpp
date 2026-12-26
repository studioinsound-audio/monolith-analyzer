#include "HelpDialogOverlay.h"

namespace obelisk::analyzer::ui
{
HelpDialogOverlay::HelpDialogOverlay()
{
    tooltipsToggle.setClickingTogglesState(true);
    tooltipsToggle.setToggleState(true, juce::dontSendNotification);
    tooltipsToggle.setColour(juce::ToggleButton::textColourId, obelisk::ui::colors::TextPrimary);
    tooltipsToggle.setColour(juce::ToggleButton::tickColourId, obelisk::ui::colors::TechPetrol);
    tooltipsToggle.setColour(juce::ToggleButton::tickDisabledColourId, obelisk::ui::colors::TextSecondary);
    tooltipsToggle.onClick = [this] {
        if (onTooltipsToggled)
            onTooltipsToggled(tooltipsToggle.getToggleState());
    };
    addAndMakeVisible(tooltipsToggle);

    closeBtn.setButtonStyle(obelisk::ui::ObeliskPillButton::ButtonStyle::HeaderAmber);
    closeBtn.setClickingTogglesState(false);
    closeBtn.onClick = [this] {
        if (onClose)
            onClose();
    };
    addAndMakeVisible(closeBtn);

    setLanguage(activeLang);
}

void HelpDialogOverlay::setLanguage(state::Language lang)
{
    activeLang = lang;
    tooltipsToggle.setButtonText(state::getText(state::TextId::HelpShowTooltipsToggle, lang));
    closeBtn.setButtonText(state::getText(state::TextId::HelpCloseButton, lang));
    repaint();
}

void HelpDialogOverlay::setTooltipsEnabled(bool enabled)
{
    tooltipsToggle.setToggleState(enabled, juce::dontSendNotification);
}

void HelpDialogOverlay::resized()
{
    dialogBounds = getLocalBounds().withSizeKeepingCentre(840, 444);
    auto header = dialogBounds.withHeight(36).reduced(14, 6);
    closeBtn.setBounds(header.removeFromRight(76));
    header.removeFromRight(10);
    tooltipsToggle.setBounds(header.removeFromRight(220));
}

void HelpDialogOverlay::paint(juce::Graphics& g)
{
    g.setColour(obelisk::ui::colors::TextPrimary.withAlpha(0.28f));
    g.fillRect(getLocalBounds());

    const auto db = dialogBounds.toFloat();
    obelisk::ui::drawElevatedCard(g, db, 10.0f, obelisk::ui::colors::ChassisBase);

    // Amber Header Bar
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
    g.drawText(state::getText(state::TextId::HelpDialogTitle, activeLang),
               static_cast<int>(db.getX()) + 14, static_cast<int>(db.getY()), 480, 36,
               juce::Justification::centredLeft, false);

    // 8 Categorized Cards (2 columns x 4 rows)
    struct CardIds { state::TextId title; state::TextId body; };
    static constexpr CardIds kCards[8] = {
        { state::TextId::HelpCardAudibleTitle,  state::TextId::HelpCardAudibleBody },
        { state::TextId::HelpCardCurvesTitle,   state::TextId::HelpCardCurvesBody },
        { state::TextId::HelpCardBandsTitle,    state::TextId::HelpCardBandsBody },
        { state::TextId::HelpCardRtaSpecTitle,  state::TextId::HelpCardRtaSpecBody },
        { state::TextId::HelpCardStereoTitle,   state::TextId::HelpCardStereoBody },
        { state::TextId::HelpCardVuPpmTitle,    state::TextId::HelpCardVuPpmBody },
        { state::TextId::HelpCardPeakLufsTitle, state::TextId::HelpCardPeakLufsBody },
        { state::TextId::HelpCardBitTransTitle, state::TextId::HelpCardBitTransBody }
    };

    auto grid = dialogBounds.withTrimmedTop(36).reduced(14, 10).toFloat();
    const float cw = (grid.getWidth() - 10.0f) * 0.5f;
    const float ch = (grid.getHeight() - 24.0f) * 0.25f;

    for (int i = 0; i < 8; ++i)
    {
        const int col = i % 2;
        const int row = i / 2;
        const juce::Rectangle<float> card(grid.getX() + static_cast<float>(col) * (cw + 10.0f),
                                          grid.getY() + static_cast<float>(row) * (ch + 8.0f),
                                          cw, ch);
        obelisk::ui::drawElevatedCard(g, card, 8.0f, obelisk::ui::colors::CardElevated);

        auto inner = card.reduced(10.0f, 6.0f);
        g.setColour(obelisk::ui::colors::TextPrimary);
        g.setFont(obelisk::ui::BrandFonts::instance().displayBold(10.5f));
        g.drawFittedText(state::getText(kCards[i].title, activeLang),
                         inner.removeFromTop(14.0f).toNearestInt(),
                         juce::Justification::centredLeft, 1);

        g.setColour(obelisk::ui::colors::TextSecondary);
        g.setFont(obelisk::ui::BrandFonts::instance().numericMedium(9.2f));
        g.drawFittedText(state::getText(kCards[i].body, activeLang),
                         inner.toNearestInt(), juce::Justification::topLeft, 4);
    }
}
} // namespace obelisk::analyzer::ui
