#pragma once

#include "PluginProcessor.h"
#include "obelisk_ui/ObeliskLookAndFeel.h"
#include "obelisk_ui/ObeliskTheme.h"
#include "state/Localization.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>

namespace obelisk::analyzer::ui
{
/**
 * Main Spectrum workspace (~80% screen when dock collapsed):
 * - Single-line toolbar: [RTA|SPEC], color-matched LIVE / M/S / REF / AVG MAX, IPC dropdown,
 *   LOAD REF (+ Drag & Drop Ghost Curve P15-P85), CAPTURE, SUB-FOCUS (20-200 Hz), MODE popover, DOCK toggle
 * - 7-band Solo/Mute audition strip + optional per-band Crest badge
 * - High-density 60 fps spline curves + strict Nyquist (fs/2) cutoff + circular Image Spectrogram
 * - Two-row Hz + Musical Note X-axis, 2D X+Y drag zoom, Ctrl+Drag Band-Pass Sweep Solo (wheel=Q), right-click copy Hz
 */
class SpectrumView : public juce::Component,
                     public juce::FileDragAndDropTarget
{
public:
    explicit SpectrumView(MonolithAnalyzerAudioProcessor& processor);
    ~SpectrumView() override = default;

    void resized() override;
    void paint(juce::Graphics& g) override;

    void refreshFromProcessor(state::Language lang);
    void syncAfterExternalStateChange();
    void setLanguage(state::Language lang);
    void triggerLoadReference();

    void setSubFocusEnabled(bool enable);
    bool isSubFocusEnabled() const noexcept { return subFocus; }
    void resetZoom();
    void clearBandSoloMute();

    void setModePopoverOpen(bool open);
    bool isModePopoverOpen() const noexcept { return modePopover.isVisible(); }

    void setIpcPopoverOpen(bool open);
    bool isIpcPopoverOpen() const noexcept { return ipcPopover.isVisible(); }

    // juce::FileDragAndDropTarget
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    std::function<void()> onAuditionChanged;
    std::function<void()> onDockToggled;

private:
    class RegionStrip : public juce::Component
    {
    public:
        explicit RegionStrip(SpectrumView& o) : owner(o) {}
        void paint(juce::Graphics& g) override;
        void resized() override;
        void syncButtons();

        std::array<std::unique_ptr<juce::TextButton>, dsp::kRegionCount> soloBtns;
        std::array<std::unique_ptr<juce::TextButton>, dsp::kRegionCount> muteBtns;
        juce::TextButton clrSmBtn { "CLR S/M" };

    private:
        SpectrumView& owner;
    };

    class PlotCanvas : public juce::Component
    {
    public:
        explicit PlotCanvas(SpectrumView& o) : owner(o) {}
        void paint(juce::Graphics& g) override { owner.paintPlot(g, getLocalBounds().toFloat()); }
        void mouseMove(const juce::MouseEvent& e) override;
        void mouseExit(const juce::MouseEvent& e) override;
        void mouseDown(const juce::MouseEvent& e) override;
        void mouseDrag(const juce::MouseEvent& e) override;
        void mouseUp(const juce::MouseEvent& e) override;
        void mouseDoubleClick(const juce::MouseEvent& e) override;
        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    private:
        SpectrumView& owner;
        bool draggingZoom = false;
        float dragStartX = 0.0f;
        float dragStartY = 0.0f;
        float dragCurrX = 0.0f;
        float dragCurrY = 0.0f;
        friend class SpectrumView;
    };

    class ModeEditorPopover : public juce::Component
    {
    public:
        explicit ModeEditorPopover(SpectrumView& o);
        void resized() override;
        void paint(juce::Graphics& g) override;
        void setLanguage(state::Language lang);
        void syncTrackNameFromProcessor();

    private:
        using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
        using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
        using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

        SpectrumView& owner;
        state::Language activeLang = state::Language::English;

        obelisk::ui::ObeliskPillButton closeBtn { "CLOSE", obelisk::ui::colors::BrandAmber };

        juce::ComboBox slopeBox;
        juce::ComboBox fftBox;
        juce::ComboBox smoothBox;
        juce::ComboBox winBox;
        juce::ComboBox overlapBox;
        juce::ComboBox readTypeBox;
        juce::ComboBox channelBox;
        juce::ComboBox weightBox;
        juce::ComboBox rangeBox;
        juce::ComboBox releaseBox;

        obelisk::ui::ObeliskPillButton filledBtn    { "Filled", obelisk::ui::colors::BrandAmber };
        obelisk::ui::ObeliskPillButton crestBtn     { "Crest", obelisk::ui::colors::BrandAmber };
        obelisk::ui::ObeliskPillButton matchRefBtn  { "Match REF", obelisk::ui::colors::BrandAmber };
        obelisk::ui::ObeliskPillButton align0Btn    { "Align 0dB", obelisk::ui::colors::BrandAmber };
        obelisk::ui::ObeliskPillButton fullRangeBtn { "10-40kHz", obelisk::ui::colors::BrandAmber };

        juce::ComboBox specPaletteBox;
        juce::Slider specFloorSlider;
        juce::Slider specCeilSlider;
        juce::TextEditor trackNameEdit;

        juce::Rectangle<float> specCardBounds;

        // Attachments declared AFTER widgets for deterministic teardown order
        std::unique_ptr<ComboAttachment> slopeAtt;
        std::unique_ptr<ComboAttachment> fftAtt;
        std::unique_ptr<ComboAttachment> smoothAtt;
        std::unique_ptr<ComboAttachment> winAtt;
        std::unique_ptr<ComboAttachment> overlapAtt;
        std::unique_ptr<ComboAttachment> readTypeAtt;
        std::unique_ptr<ComboAttachment> channelAtt;
        std::unique_ptr<ComboAttachment> weightAtt;
        std::unique_ptr<ComboAttachment> rangeAtt;
        std::unique_ptr<ComboAttachment> releaseAtt;
        std::unique_ptr<ComboAttachment> specPaletteAtt;

        std::unique_ptr<ButtonAttachment> filledAtt;
        std::unique_ptr<ButtonAttachment> crestAtt;
        std::unique_ptr<ButtonAttachment> matchRefAtt;
        std::unique_ptr<ButtonAttachment> align0Att;
        std::unique_ptr<ButtonAttachment> fullRangeAtt;

        std::unique_ptr<SliderAttachment> specFloorAtt;
        std::unique_ptr<SliderAttachment> specCeilAtt;
    };

    class IpcPopover : public juce::Component
    {
    public:
        explicit IpcPopover(SpectrumView& o);
        void resized() override;
        void paint(juce::Graphics& g) override;
        void setLanguage(state::Language lang);
        void syncFromProcessor();

    private:
        class ColorSwatchButton : public juce::Button
        {
        public:
            ColorSwatchButton() : juce::Button("IpcColorSwatch")
            {
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
            }

            void setSwatchColour(juce::Colour c)
            {
                if (swatchColour != c)
                {
                    swatchColour = c;
                    repaint();
                }
            }

            void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
            {
                const auto b = getLocalBounds().toFloat().reduced(1.5f);
                const float d = std::min(b.getWidth(), b.getHeight());
                const auto circle = juce::Rectangle<float>(d, d).withCentre(b.getCentre());

                const float alpha = isEnabled() ? 1.0f : 0.4f;
                const auto fill = shouldDrawButtonAsDown ? swatchColour.darker(0.18f)
                                : (shouldDrawButtonAsHighlighted ? swatchColour.brighter(0.10f) : swatchColour);
                g.setColour(fill.withAlpha(alpha));
                g.fillEllipse(circle);

                g.setColour((shouldDrawButtonAsHighlighted || shouldDrawButtonAsDown
                                ? obelisk::ui::colors::TextPrimary
                                : obelisk::ui::colors::TextPrimary.withAlpha(0.35f)).withAlpha(alpha));
                g.drawEllipse(circle, shouldDrawButtonAsHighlighted ? 1.6f : 1.0f);
            }

        private:
            juce::Colour swatchColour { 0xffD9383A };
        };

        class CheckToggleButton : public juce::Button
        {
        public:
            CheckToggleButton() : juce::Button("IpcCheckToggle")
            {
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
            }

            void setChecked(bool on, juce::Colour col)
            {
                if (checked != on || activeColour != col)
                {
                    checked = on;
                    activeColour = col;
                    repaint();
                }
            }

            void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
            {
                const auto b = getLocalBounds().toFloat().reduced(1.0f);
                const float alpha = isEnabled() ? 1.0f : 0.4f;

                if (checked)
                {
                    const auto fill = shouldDrawButtonAsDown ? activeColour.darker(0.18f)
                                    : (shouldDrawButtonAsHighlighted ? activeColour.brighter(0.08f) : activeColour);
                    g.setColour(fill.withAlpha(alpha));
                    g.fillRoundedRectangle(b, 4.0f);

                    g.setColour(activeColour.darker(0.22f).withAlpha(alpha));
                    g.drawRoundedRectangle(b, 4.0f, 1.0f);

                    juce::Path tick;
                    const float x = b.getX(), y = b.getY(), w = b.getWidth(), h = b.getHeight();
                    tick.startNewSubPath(x + w * 0.23f, y + h * 0.52f);
                    tick.lineTo(x + w * 0.43f, y + h * 0.72f);
                    tick.lineTo(x + w * 0.78f, y + h * 0.28f);
                    g.setColour(obelisk::ui::colors::ButtonIdle.withAlpha(alpha));
                    g.strokePath(tick, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved,
                                                            juce::PathStrokeType::rounded));
                }
                else
                {
                    g.setColour(obelisk::ui::colors::ButtonIdle.withAlpha(alpha));
                    g.fillRoundedRectangle(b, 4.0f);
                    g.setColour((shouldDrawButtonAsHighlighted ? obelisk::ui::colors::TextPrimary
                                                               : obelisk::ui::colors::BorderTrack).withAlpha(alpha));
                    g.drawRoundedRectangle(b, 4.0f, shouldDrawButtonAsHighlighted ? 1.4f : 1.2f);
                }
            }

        private:
            juce::Colour activeColour { 0xffD9383A };
            bool checked = false;
        };

        struct PeerRow
        {
            uint64_t peerId = 0;
            juce::String name;
            int colorIndex = 0;
            bool watched = false;
            bool active = false;
            std::unique_ptr<CheckToggleButton> toggleBtn;
            std::unique_ptr<ColorSwatchButton> colorBtn;
        };

        class ListCanvas : public juce::Component
        {
        public:
            explicit ListCanvas(IpcPopover& p) : pop(p) {}
            void paint(juce::Graphics& g) override;
            void resized() override;
            IpcPopover& pop;
        };

        void rebuildRows(const std::vector<dsp::InterInstanceBus::PeerInfo>& peers,
                         const std::vector<uint64_t>& watchedIds);

        SpectrumView& owner;
        state::Language activeLang = state::Language::English;

        obelisk::ui::ObeliskPillButton clearBtn { "CLEAR", obelisk::ui::colors::FloorTerracotta };
        obelisk::ui::ObeliskPillButton closeBtn { "CLOSE", obelisk::ui::colors::BrandAmber };
        ColorSwatchButton selfColorBtn;
        juce::TextEditor selfNameEdit;

        juce::Viewport viewport;
        ListCanvas listCanvas { *this };
        std::vector<PeerRow> rows;
        int watchedCount = 0;
    };

    void paintPlot(juce::Graphics& g, juce::Rectangle<float> bounds);
    void paintRta(juce::Graphics& g, juce::Rectangle<float> bounds);
    void paintSpectrogram(juce::Graphics& g, juce::Rectangle<float> bounds);
    void updateSpectrogramRingImage();
    void refreshIpcState();

    void toggleBoolParam(const char* paramId);
    void setChoiceParam(const char* paramId, int idx);

    bool isBandActive(int idx) const noexcept;
    bool hasAnyBandFilter() const noexcept;
    std::pair<float, float> getDefaultZoomRangeX() const noexcept;
    std::pair<float, float> getBaseRangeMinMax() const noexcept;
    std::pair<float, float> getVisibleRangeMinMax() const noexcept;

    MonolithAnalyzerAudioProcessor& processor;
    state::Language activeLang = state::Language::English;

    // Layer 1 clean single-line controls
    obelisk::ui::ObeliskPillButton rtaBtn { "RTA", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton specBtn { "SPEC", obelisk::ui::colors::BrandAmber };

    obelisk::ui::ObeliskPillButton liveBtn { "LIVE", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton msBtn { "M/S", juce::Colour(0xff2A7B88) };
    obelisk::ui::ObeliskPillButton refBtn { "REF", obelisk::ui::colors::TechPetrol };
    obelisk::ui::ObeliskPillButton avgMaxBtn { "AVG MAX", obelisk::ui::colors::FloorTerracotta };

    obelisk::ui::ObeliskPillButton ipcBtn { "IPC", obelisk::ui::colors::TechPetrol };

    obelisk::ui::ObeliskPillButton loadRefBtn { "LOAD REF", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton captureBtn { "CAPTURE", obelisk::ui::colors::FloorTerracotta };
    obelisk::ui::ObeliskPillButton subFocusBtn { "SUB-FOCUS", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton modeBtn { "MODE", obelisk::ui::colors::BrandAmber };
    obelisk::ui::ObeliskPillButton dockToggleBtn { "DOCK >", obelisk::ui::colors::BrandAmber };

    RegionStrip regionStrip { *this };
    PlotCanvas plotCanvas { *this };
    ModeEditorPopover modePopover { *this };
    IpcPopover ipcPopover { *this };

    std::unique_ptr<juce::FileChooser> activeFileChooser;

    // Persistent circular Spectrogram image buffer
    juce::Image specRingImg { juce::Image::RGB, dsp::SpectrumAnalyzer::kSpectrogramCols, dsp::kSpectrumPoints, true };
    uint64_t lastSpecFrameRendered = 0;
    uint64_t lastSpecClearGen = 0;
    int ringWriteColX = 0;
    int lastPalette = -1;
    float lastFloorDb = -999.0f;
    float lastCeilDb = -999.0f;

    // 2D Zoom, Full Range & Sub-Focus
    bool lastFullRangeState = false;
    bool subFocus = false;
    float zoomMinX = 0.0f;
    float zoomMaxX = 1.0f;
    bool zoomYActive = false;
    float zoomMinDb = -90.0f;
    float zoomMaxDb = 0.0f;

    // Cursor, Sweep & Drag-Drop state
    bool cursorActive = false;
    float cursorNormX = 0.5f;
    float cursorNormY = 0.5f;
    float sweepQ = 4.0f;
    bool fileDragHovering = false;
    juce::String cursorReadoutText { "20 Hz - 20 kHz" };
    juce::String copyToastText;
    juce::int64 copyToastUntilMs = 0;

    static constexpr float kPlotPadL = 36.0f;
    static constexpr float kPlotPadR = 12.0f;
    static constexpr float kPlotPadT = 8.0f;
    static constexpr float kPlotPadB = 30.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SpectrumView)
};
} // namespace obelisk::analyzer::ui
