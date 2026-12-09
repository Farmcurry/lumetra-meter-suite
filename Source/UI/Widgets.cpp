#include "Widgets.h"

namespace lumetra::ui
{
juce::Path makeIcon (Icon icon, juce::Rectangle<float> a)
{
    juce::Path p;
    const auto c = a.getCentre();
    const float r = juce::jmin (a.getWidth(), a.getHeight()) * 0.5f;
    const float pi = juce::MathConstants<float>::pi;

    switch (icon)
    {
        case Icon::power:
            p.addCentredArc (c.x, c.y, r * 0.78f, r * 0.78f, 0.0f, pi * 0.22f, pi * 1.78f, true);
            p.startNewSubPath (c.x, c.y - r * 0.95f);
            p.lineTo (c.x, c.y - r * 0.15f);
            break;
        case Icon::play:
            p.addTriangle (c.x - r * 0.5f, c.y - r * 0.75f, c.x - r * 0.5f, c.y + r * 0.75f, c.x + r * 0.8f, c.y);
            break;
        case Icon::pause:
            p.addRectangle (c.x - r * 0.6f, c.y - r * 0.7f, r * 0.42f, r * 1.4f);
            p.addRectangle (c.x + r * 0.18f, c.y - r * 0.7f, r * 0.42f, r * 1.4f);
            break;
        case Icon::reset:
            p.addCentredArc (c.x, c.y, r * 0.75f, r * 0.75f, 0.0f, pi * 0.35f, pi * 1.85f, true);
            p.addTriangle (c.x + r * 0.15f, c.y - r * 1.0f, c.x + r * 0.15f, c.y - r * 0.38f, c.x + r * 0.7f, c.y - r * 0.68f);
            break;
        case Icon::surround:
            p.addEllipse (c.x - r * 0.85f, c.y - r * 0.85f, r * 1.7f, r * 1.7f);
            p.addEllipse (c.x - r * 0.18f, c.y - r * 0.18f, r * 0.36f, r * 0.36f);
            for (int i = 0; i < 5; ++i)
            {
                const float ang = -pi * 0.5f + (float) i * pi * 0.4f;
                p.addEllipse (c.x + std::cos (ang) * r * 0.85f - r * 0.14f, c.y + std::sin (ang) * r * 0.85f - r * 0.14f, r * 0.28f, r * 0.28f);
            }
            break;
        case Icon::undo:
        case Icon::redo:
        {
            const float s = icon == Icon::undo ? 1.0f : -1.0f;
            p.startNewSubPath (c.x + s * r * 0.8f, c.y + r * 0.6f);
            p.cubicTo (c.x + s * r * 0.9f, c.y - r * 0.3f, c.x - s * r * 0.1f, c.y - r * 0.55f, c.x - s * r * 0.6f, c.y - r * 0.2f);
            p.addTriangle (c.x - s * r * 0.95f, c.y - r * 0.05f, c.x - s * r * 0.35f, c.y - r * 0.75f, c.x - s * r * 0.25f, c.y + r * 0.1f);
            break;
        }
        case Icon::settings:
        {
            const int teeth = 8;
            for (int i = 0; i < teeth; ++i)
            {
                const float ang = (float) i * 2.0f * pi / teeth;
                juce::Path t;
                t.addRoundedRectangle (-r * 0.16f, -r * 0.98f, r * 0.32f, r * 0.45f, r * 0.06f);
                t.applyTransform (juce::AffineTransform::rotation (ang).translated (c.x, c.y));
                p.addPath (t);
            }
            p.addEllipse (c.x - r * 0.62f, c.y - r * 0.62f, r * 1.24f, r * 1.24f);
            p.addEllipse (c.x - r * 0.25f, c.y - r * 0.25f, r * 0.5f, r * 0.5f);
            p.setUsingNonZeroWinding (false);
            break;
        }
        case Icon::prev:
            p.addTriangle (c.x + r * 0.45f, c.y - r * 0.7f, c.x + r * 0.45f, c.y + r * 0.7f, c.x - r * 0.6f, c.y);
            break;
        case Icon::next:
            p.addTriangle (c.x - r * 0.45f, c.y - r * 0.7f, c.x - r * 0.45f, c.y + r * 0.7f, c.x + r * 0.6f, c.y);
            break;
        case Icon::chevronDown:
            p.startNewSubPath (c.x - r * 0.6f, c.y - r * 0.25f);
            p.lineTo (c.x, c.y + r * 0.35f);
            p.lineTo (c.x + r * 0.6f, c.y - r * 0.25f);
            break;
        case Icon::chevronRight:
            p.startNewSubPath (c.x - r * 0.25f, c.y - r * 0.6f);
            p.lineTo (c.x + r * 0.35f, c.y);
            p.lineTo (c.x - r * 0.25f, c.y + r * 0.6f);
            break;
        case Icon::stack:
            p.addRoundedRectangle (c.x - r * 0.8f, c.y - r * 0.8f, r * 1.6f, r * 0.7f, r * 0.1f);
            p.addRoundedRectangle (c.x - r * 0.8f, c.y + r * 0.1f, r * 1.6f, r * 0.7f, r * 0.1f);
            break;
        case Icon::sideBySide:
            p.addRoundedRectangle (c.x - r * 0.8f, c.y - r * 0.8f, r * 0.7f, r * 1.6f, r * 0.1f);
            p.addRoundedRectangle (c.x + r * 0.1f, c.y - r * 0.8f, r * 0.7f, r * 1.6f, r * 0.1f);
            break;
        case Icon::close:
            p.startNewSubPath (c.x - r * 0.6f, c.y - r * 0.6f); p.lineTo (c.x + r * 0.6f, c.y + r * 0.6f);
            p.startNewSubPath (c.x + r * 0.6f, c.y - r * 0.6f); p.lineTo (c.x - r * 0.6f, c.y + r * 0.6f);
            break;
        case Icon::copy:
            p.addRoundedRectangle (c.x - r * 0.75f, c.y - r * 0.75f, r * 1.0f, r * 1.0f, r * 0.12f);
            p.addRoundedRectangle (c.x - r * 0.25f, c.y - r * 0.25f, r * 1.0f, r * 1.0f, r * 0.12f);
            break;
    }
    return p;
}

static bool isStrokedIcon (Icon i)
{
    return i == Icon::power || i == Icon::reset || i == Icon::undo || i == Icon::redo || i == Icon::chevronDown
        || i == Icon::chevronRight || i == Icon::stack || i == Icon::sideBySide || i == Icon::close
        || i == Icon::surround || i == Icon::copy;
}

IconButton::IconButton (const juce::String& name, Icon normal, Icon toggled)
    : juce::Button (name), icon (normal), toggledIcon (toggled)
{
    setTooltip (name);
}

void IconButton::paintButton (juce::Graphics& g, bool hi, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    const float corner = r.getHeight() * 0.22f;
    const bool on = getToggleState();

    g.setColour ((down ? colours::slate.darker (0.2f) : hi ? colours::slateLight : colours::slate));
    g.fillRoundedRectangle (r, corner);
    g.setColour (on && isEnabled() ? onColour.withAlpha (0.7f) : colours::panelBorder);
    g.drawRoundedRectangle (r, corner, juce::jmax (1.0f, r.getHeight() * 0.03f));

    const auto which = on ? toggledIcon : icon;
    const auto iconArea = r.withSizeKeepingCentre (r.getHeight() * 0.56f, r.getHeight() * 0.56f);
    auto path = makeIcon (which, iconArea);
    const auto col = ! isEnabled() ? colours::textDim.withAlpha (0.4f) : on ? onColour : colours::text;
    g.setColour (col);

    if (isStrokedIcon (which))
        g.strokePath (path, juce::PathStrokeType (juce::jmax (1.2f, r.getHeight() * 0.075f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    else
        g.fillPath (path);
}

//==============================================================================
ParamCombo::ParamCombo (juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
    {
        addItemList (p->choices, 1);
        setTooltip (p->getName (64));
    }
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id, *this);
}

ParamChip::ParamChip (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& label)
    : juce::TextButton (label)
{
    setClickingTogglesState (true);
    if (auto* p = s.getParameter (id))
        setTooltip (p->getName (64));
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
}

ParamSwitch::ParamSwitch (juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
}

ParamSlider::ParamSlider (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    : juce::Slider (juce::Slider::LinearBar, juce::Slider::TextBoxLeft)
{
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, *this);
}
} // namespace lumetra::ui
