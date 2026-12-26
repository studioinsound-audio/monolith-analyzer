#pragma once

#include "obelisk_ui/ObeliskLookAndFeel.h"
#include "obelisk_ui/ObeliskTheme.h"

namespace obelisk::analyzer::ui
{
/**
 * Plugin-local extension of ObeliskLookAndFeel ensuring every JUCE widget
 * (ComboBox, Linear Slider + TextBox, TextEditor, Label, A/B header buttons)
 * strictly follows the InSound audio Industrial Light palette.
 */
class AnalyzerLookAndFeel : public obelisk::ui::ObeliskLookAndFeel
{
public:
    AnalyzerLookAndFeel()
    {
        using namespace obelisk::ui::colors;

        setColour(juce::Label::textColourId, TextPrimary);
        setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);

        setColour(juce::ComboBox::backgroundColourId, ButtonIdle);
        setColour(juce::ComboBox::textColourId, TextPrimary);
        setColour(juce::ComboBox::outlineColourId, BorderTrack);
        setColour(juce::ComboBox::focusedOutlineColourId, BrandAmberDark);
        setColour(juce::ComboBox::arrowColourId, TextPrimary);
        setColour(juce::ComboBox::buttonColourId, ModuleSurface);

        setColour(juce::Slider::backgroundColourId, ModuleSurface);
        setColour(juce::Slider::trackColourId, BrandAmber);
        setColour(juce::Slider::thumbColourId, TextPrimary);
        setColour(juce::Slider::textBoxTextColourId, TextPrimary);
        setColour(juce::Slider::textBoxBackgroundColourId, ModuleSurface);
        setColour(juce::Slider::textBoxOutlineColourId, BorderTrack);
        setColour(juce::Slider::textBoxHighlightColourId, BrandAmber.withAlpha(0.35f));

        setColour(juce::TextEditor::backgroundColourId, ButtonIdle);
        setColour(juce::TextEditor::textColourId, TextPrimary);
        setColour(juce::TextEditor::outlineColourId, BorderTrack);
        setColour(juce::TextEditor::focusedOutlineColourId, BrandAmberDark);
        setColour(juce::TextEditor::highlightColourId, BrandAmber.withAlpha(0.35f));
        setColour(juce::TextEditor::highlightedTextColourId, TextPrimary);

        setColour(juce::CaretComponent::caretColourId, TextPrimary);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        if (isPreferSystemUiFont())
            return juce::Font(juce::FontOptions(11.5f));
        return obelisk::ui::BrandFonts::instance().numericMedium(11.0f);
    }

    void drawButtonBackground(juce::Graphics& g,
                              juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        if (static_cast<bool>(button.getProperties().getWithDefault("abButton", false)))
        {
            const auto b = button.getLocalBounds().toFloat().reduced(0.25f, 0.8f);
            const bool isOn = button.getToggleState();
            juce::Colour fill = isOn ? obelisk::ui::colors::TechPetrol : juce::Colour(0xffE5A300);
            if (shouldDrawButtonAsDown)
                fill = fill.darker(0.10f);
            else if (shouldDrawButtonAsHighlighted)
                fill = fill.brighter(0.08f);

            juce::Path shape;
            if (auto* pill = dynamic_cast<obelisk::ui::ObeliskPillButton*>(&button))
            {
                const auto edge = pill->getSegmentEdge();
                const bool rl = (edge == obelisk::ui::ObeliskPillButton::SegmentEdge::Standalone
                                 || edge == obelisk::ui::ObeliskPillButton::SegmentEdge::Left);
                const bool rr = (edge == obelisk::ui::ObeliskPillButton::SegmentEdge::Standalone
                                 || edge == obelisk::ui::ObeliskPillButton::SegmentEdge::Right);
                shape.addRoundedRectangle(b.getX(), b.getY(), b.getWidth(), b.getHeight(), 4.5f, 4.5f, rl, rr, rl, rr);
            }
            else
            {
                shape.addRoundedRectangle(b, 4.5f);
            }

            g.setColour(fill);
            g.fillPath(shape);
            g.setColour(isOn ? obelisk::ui::colors::BrandAmberBright : obelisk::ui::colors::BrandAmberDark.withAlpha(0.85f));
            g.strokePath(shape, juce::PathStrokeType(isOn ? 1.3f : 1.0f));
            return;
        }

        ObeliskLookAndFeel::drawButtonBackground(g, button, backgroundColour,
                                                 shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
    }

    void drawButtonText(juce::Graphics& g,
                        juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override
    {
        if (static_cast<bool>(button.getProperties().getWithDefault("abButton", false)))
        {
            const bool isOn = button.getToggleState();
            g.setColour(isOn ? obelisk::ui::colors::BrandAmberBright : obelisk::ui::colors::TextPrimary);
            auto tb = button.getLocalBounds().reduced(3, 1);
            g.setFont(obelisk::ui::BrandFonts::instance().displayBold(10.5f));
            g.drawFittedText(button.getButtonText(), tb, juce::Justification::centred, 1);
            return;
        }

        ObeliskLookAndFeel::drawButtonText(g, button, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
    }
};
} // namespace obelisk::analyzer::ui
