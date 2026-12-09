#include "Theme.h"

namespace lumetra::ui
{
juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (juce::jmax (1.0f, height)).withStyle (bold ? "Bold" : "Regular"));
}

juce::Font numericFont (float height)
{
    // Bold sans with tabular digits on all major platforms' default UI fonts.
    return font (height, true);
}

void drawFittedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                     juce::Justification just, float maxHeight, bool bold, bool numeric)
{
    float h = juce::jmin (maxHeight, area.getHeight());
    auto f = numeric ? numericFont (h) : font (h, bold);
    const float w = juce::GlyphArrangement::getStringWidth (f, text);
    if (w > area.getWidth() && w > 0.0f)
    {
        h *= area.getWidth() / w;
        f = numeric ? numericFont (h) : font (h, bold);
    }
    g.setFont (f);
    g.drawText (text, area, just, false);
}

juce::String formatDb (float value, int decimals, bool showPlus)
{
    if (value <= -100.0f || std::isnan (value))
        return juce::String::fromUTF8 ("\xe2\x80\x93.\xe2\x80\x93"); // "–.–"
    auto s = juce::String (value, decimals);
    if (showPlus && value > 0.0f)
        s = "+" + s;
    if (s == "-0.0") s = "0.0";
    return s;
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::TextButton::buttonColourId, slate);
    setColour (juce::TextButton::buttonOnColourId, fill);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, background);
    setColour (juce::ComboBox::backgroundColourId, slate);
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, panelBorder);
    setColour (juce::ComboBox::arrowColourId, fill);
    setColour (juce::PopupMenu::backgroundColourId, panelHeader);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, slateLight);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, fill);
    setColour (juce::Label::textColourId, text);
    setColour (juce::Label::textWhenEditingColourId, text);
    setColour (juce::Label::backgroundWhenEditingColourId, track);
    setColour (juce::Label::outlineWhenEditingColourId, accent);
    setColour (juce::TextEditor::backgroundColourId, track);
    setColour (juce::TextEditor::textColourId, text);
    setColour (juce::TextEditor::outlineColourId, panelBorder);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::Slider::backgroundColourId, track);
    setColour (juce::Slider::trackColourId, fillDim);
    setColour (juce::Slider::thumbColourId, fill);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::AlertWindow::backgroundColourId, panel);
    setColour (juce::AlertWindow::textColourId, text);
    setColour (juce::AlertWindow::outlineColourId, panelBorder);
    setColour (juce::ToggleButton::textColourId, text);
    setColour (juce::ToggleButton::tickColourId, signal);
    setColour (juce::ScrollBar::thumbColourId, slateLight);
    setColour (juce::CaretComponent::caretColourId, accent);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h)  { return font (h * 0.5f, true); }
juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox& b)            { return font (b.getHeight() * 0.54f); }
juce::Font LookAndFeel::getPopupMenuFont()                             { return font (20.0f * juce::jmax (0.6f, scale)); }
juce::Font LookAndFeel::getLabelFont (juce::Label& l)                  { return font (juce::jmax (8.0f, l.getHeight() * 0.62f)); }
juce::Font LookAndFeel::getAlertWindowMessageFont()                    { return font (16.0f * juce::jmax (0.7f, scale)); }
juce::Font LookAndFeel::getAlertWindowTitleFont()                      { return font (19.0f * juce::jmax (0.7f, scale), true); }
juce::Font LookAndFeel::getSliderPopupFont (juce::Slider&)             { return font (15.0f * juce::jmax (0.7f, scale)); }

juce::Label* LookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return l;
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const float corner = juce::jmin (r.getHeight() * 0.25f, 6.0f * scale);
    const bool on = b.getToggleState();

    auto fill = on ? b.findColour (juce::TextButton::buttonOnColourId) : colours::slate;
    if (hi)   fill = fill.brighter (0.12f);
    if (down) fill = fill.darker (0.15f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, corner);
    g.setColour (on ? b.findColour (juce::TextButton::buttonOnColourId) : colours::panelBorder);
    g.drawRoundedRectangle (r, corner, juce::jmax (1.0f, scale));
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? colours::background : colours::text);
    drawFittedText (g, b.getButtonText(), b.getLocalBounds().toFloat().reduced (b.getHeight() * 0.25f, 0),
                    juce::Justification::centred, b.getHeight() * 0.48f, true);
}

void LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hi, bool)
{
    // A pill switch on the right, label on the left.
    auto r = b.getLocalBounds().toFloat();
    const float h = juce::jmin (r.getHeight() * 0.62f, 26.0f * juce::jmax (0.5f, scale));
    auto sw = r.removeFromRight (h * 1.9f).withSizeKeepingCentre (h * 1.8f, h);
    const bool on = b.getToggleState();

    g.setColour ((on ? colours::signalDim : colours::track).brighter (hi ? 0.15f : 0.0f));
    g.fillRoundedRectangle (sw, h * 0.5f);
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (sw, h * 0.5f, 1.0f);
    auto knob = juce::Rectangle<float> (h - 4, h - 4).withCentre ({ on ? sw.getRight() - h * 0.5f : sw.getX() + h * 0.5f, sw.getCentreY() });
    g.setColour (on ? colours::signal : colours::textDim);
    g.fillEllipse (knob);

    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (colours::text);
        drawFittedText (g, b.getButtonText(), r.reduced (2, 0), juce::Justification::centredLeft, r.getHeight() * 0.5f);
    }
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    const float corner = juce::jmin (h * 0.25f, 6.0f * scale);
    g.setColour (box.isMouseOver (true) ? colours::slateLight : colours::slate);
    g.fillRoundedRectangle (r, corner);
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (r, corner, 1.0f);

    // Chevron
    const float a = h * 0.18f;
    const float cx = (float) w - h * 0.45f, cy = h * 0.5f;
    juce::Path p;
    p.startNewSubPath (cx - a, cy - a * 0.5f);
    p.lineTo (cx, cy + a * 0.5f);
    p.lineTo (cx + a, cy - a * 0.5f);
    g.setColour (colours::fill);
    g.strokePath (p, juce::PathStrokeType (juce::jmax (1.2f, h * 0.07f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (juce::roundToInt (box.getHeight() * 0.25f), 0, box.getWidth() - juce::roundToInt (box.getHeight() * 0.95f), box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setMinimumHorizontalScale (0.7f);
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style != juce::Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float corner = juce::jmin (h * 0.25f, 6.0f * scale);
    g.setColour (colours::track);
    g.fillRoundedRectangle (r, corner);
    g.setColour (colours::slateLight.withAlpha (s.isMouseOverOrDragging() ? 1.0f : 0.8f));
    g.fillRoundedRectangle (r.withRight (pos), corner);
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

void LookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (colours::panelHeader);
    g.setColour (colours::panelBorder);
    g.drawRect (0, 0, w, h, 1);
}

void LookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool sep, int, int& w, int& h)
{
    LookAndFeel_V4::getIdealPopupMenuItemSize (text, sep, juce::roundToInt (34 * juce::jmax (0.6f, scale)), w, h);
}
} // namespace lumetra::ui
