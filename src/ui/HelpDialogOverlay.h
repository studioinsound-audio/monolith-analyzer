#pragma once

#include "obelisk_ui/ObeliskLookAndFeel.h"
#include "obelisk_ui/ObeliskTheme.h"
#include "state/Localization.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace obelisk::analyzer::ui
{
/**
 * InSound audio standard "?" Function Guide modal overlay:
 * explains every module & control in plain localized language and lets users
 * toggle hover tooltips on/off.
 */
class HelpDialogOverlay : public juce::Component
{
public:
    HelpDialogOverlay();
    ~HelpDialogOverlay() override = default;

    void resized() override;
    void paint(juce::Graphics& g) override;

    void setLanguage(state::Language lang);
    void setTooltipsEnabled(bool enabled);

    std::function<void()> onClose;
    std::function<void(bool enabled)> onTooltipsToggled;

private:
    state::Language activeLang = state::Language::English;

    juce::ToggleButton tooltipsToggle;
    obelisk::ui::ObeliskPillButton closeBtn { "CLOSE", obelisk::ui::colors::BrandAmberBright };

    juce::Rectangle<int> dialogBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HelpDialogOverlay)
};
} // namespace obelisk::analyzer::ui
