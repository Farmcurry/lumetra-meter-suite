#pragma once
/*
    Theme.h
    -------
    Colours, resolution-independent sizing and the LookAndFeel.

    Everything is designed at a 1920x1080 reference and multiplied by
    UiContext::scale (window height / 1080, letterboxed to 16:9). All drawing is
    vector based (paths, text, gradients), so it stays sharp at 4K and on
    Retina / HiDPI displays, where JUCE renders at the physical pixel density.

    "TV mode" enlarges the big numeric readouts (and slightly the labels) for
    reading from 2-3 m away.
*/
#include <juce_gui_basics/juce_gui_basics.h>

namespace lumetra::ui
{
namespace colours
{
    // Neutral graphite palette: greys for structure, colour only where it carries meaning
    // (green = normal signal, amber = approaching a limit, red = over).
    inline const juce::Colour background   { 0xff0d0e10 };
    inline const juce::Colour panel        { 0xff16171a };
    inline const juce::Colour panelHeader  { 0xff191a1d };
    inline const juce::Colour panelBorder  { 0xff27292d };
    inline const juce::Colour slate        { 0xff222428 };   // controls
    inline const juce::Colour slateLight   { 0xff303237 };   // hover / raised
    inline const juce::Colour track        { 0xff0a0b0c };   // meter wells
    inline const juce::Colour grid         { 0xff222327 };
    inline const juce::Colour fill         { 0xffc6c9ce };   // neutral light grey fills
    inline const juce::Colour fillDim      { 0xff6b6f75 };
    inline const juce::Colour signal       { 0xff7fc86a };   // normal signal (green)
    inline const juce::Colour signalDim    { 0xff4a7a3f };
    inline const juce::Colour amber        { 0xffe6b44a };
    inline const juce::Colour over         { 0xffe5484d };
    inline const juce::Colour overDark     { 0xff3b1618 };
    inline const juce::Colour text         { 0xffe8e9eb };
    inline const juce::Colour textDim      { 0xff8a8d93 };
    inline const juce::Colour accent       { 0xffdadcdf };   // neutral highlight
} // namespace colours

/** Shared, per-editor sizing information. */
struct UiContext
{
    float scale = 1.0f;     // 1.0 at 1920x1080
    bool tvMode = false;

    float px (float v) const noexcept { return v * scale; }
    int   ipx (float v) const noexcept { return juce::roundToInt (v * scale); }

    /** Label / UI text size. */
    float textPx (float v) const noexcept { return v * scale * (tvMode ? 1.35f : 1.2f); }
    /** Big numeric readouts. */
    float readoutPx (float v) const noexcept { return v * scale * (tvMode ? 1.7f : 1.3f); }
};

juce::Font font (float height, bool bold = false);
juce::Font numericFont (float height);

/** Draws text shrunk to fit (single line) without ever exceeding `maxHeight`. */
void drawFittedText (juce::Graphics&, const juce::String&, juce::Rectangle<float> area,
                     juce::Justification, float maxHeight, bool bold = false, bool numeric = false);

/** Formats a loudness/level value, showing a dash for "no value" (<= -100). */
juce::String formatDb (float value, int decimals = 1, bool showPlus = false);

//==============================================================================
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void setScale (float s) noexcept { scale = s; }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getSliderPopupFont (juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    int getPopupMenuBorderSize() override { return juce::roundToInt (4 * scale); }
    void getIdealPopupMenuItemSize (const juce::String&, bool isSeparator, int standardHeight, int& w, int& h) override;

private:
    float scale = 1.0f;
};
} // namespace lumetra::ui
