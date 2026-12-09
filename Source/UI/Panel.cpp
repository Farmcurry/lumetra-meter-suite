#include "Panel.h"

namespace lumetra::ui
{
Panel::Panel (const UiContext& u, const juce::String& id, const juce::String& t, juce::Component& c)
    : ui (u), panelId (id), title (t), content (c), collapseButton ("Collapse / expand", Icon::chevronDown, Icon::chevronRight)
{
    collapseButton.setClickingTogglesState (false);
    collapseButton.onClick = [this] { setCollapsed (! collapsed, true); };
    addAndMakeVisible (collapseButton);
    addAndMakeVisible (content);
}

void Panel::addHeaderControl (juce::Component& c, float referenceWidth)
{
    headerItems.push_back ({ &c, referenceWidth });
    addAndMakeVisible (c);
    resized();
}

void Panel::setCollapsed (bool shouldCollapse, bool notify)
{
    if (collapsed == shouldCollapse)
        return;
    collapsed = shouldCollapse;
    collapseButton.setToggleState (collapsed, juce::dontSendNotification);
    content.setVisible (! collapsed);
    resized();
    repaint();
    if (notify && onCollapsedChanged)
        onCollapsedChanged (*this);
}

void Panel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const float corner = ui.px (6.0f);

    // Never paint over an OpenGL-drawn content area.
    if (glHole && ! collapsed && content.isVisible())
        g.excludeClipRegion (content.getBounds());

    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, corner);

    const bool vertical = collapsed && getWidth() < getHeight();
    auto header = vertical ? r : r.withHeight (getHeaderHeight());

    g.setColour (colours::panelHeader);
    g.fillRoundedRectangle (header, corner);
    if (! vertical && ! collapsed)
    {
        g.fillRect (header.withTop (header.getBottom() - corner));
        g.setColour (colours::panelBorder);
        g.drawHorizontalLine (juce::roundToInt (header.getBottom()), header.getX(), header.getRight());
    }

    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, juce::jmax (1.0f, ui.px (1.0f)));

    // Title
    g.setColour (colours::textDim);
    const float textH = ui.textPx (15.0f);
    if (vertical)
    {
        juce::Graphics::ScopedSaveState ss (g);
        const float top = (float) collapseButton.getBottom() + ui.px (8.0f);
        g.addTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::halfPi, r.getCentreX(), top));
        g.setFont (font (textH, true));
        g.drawText (title.toUpperCase(), juce::Rectangle<float> (r.getCentreX(), top - textH * 0.6f, r.getHeight(), textH * 1.2f),
                    juce::Justification::centredLeft, true);
    }
    else
    {
        const float left = (float) collapseButton.getRight() + ui.px (8.0f);
        float right = r.getRight() - ui.px (8.0f);
        for (auto& h : headerItems)
            if (h.comp->isVisible())
                right = juce::jmin (right, (float) h.comp->getX() - ui.px (8.0f));
        g.setFont (font (textH, true));
        g.drawText (title.toUpperCase(), juce::Rectangle<float> (left, header.getY(), juce::jmax (0.0f, right - left), header.getHeight()),
                    juce::Justification::centredLeft, true);
    }
}

void Panel::resized()
{
    const int hh = juce::roundToInt (getHeaderHeight());
    const int pad = ui.ipx (5.0f);
    const bool vertical = collapsed && getWidth() < getHeight();

    collapseButton.setBounds (pad, (hh - ui.ipx (28.0f)) / 2, ui.ipx (28.0f), ui.ipx (28.0f));

    // Header controls, right aligned; hidden when they don't fit or when collapsed.
    int x = getWidth() - pad;
    const int minTitle = collapseButton.getRight() + ui.ipx (110.0f);
    for (auto it = headerItems.rbegin(); it != headerItems.rend(); ++it)
    {
        const int w = ui.ipx (it->width);
        const bool fits = ! collapsed && ! vertical && x - w >= minTitle;
        it->comp->setVisible (fits);
        if (fits)
        {
            it->comp->setBounds (x - w, (hh - ui.ipx (31.0f)) / 2, w, ui.ipx (31.0f));
            x -= w + ui.ipx (6.0f);
        }
    }

    if (! collapsed)
        content.setBounds (getLocalBounds().withTrimmedTop (hh).reduced (pad));
}

void Panel::mouseDown (const juce::MouseEvent& e)
{
    // Double-click on the header toggles collapse as well.
    if (e.getNumberOfClicks() == 2 && e.y < getHeaderHeight())
        setCollapsed (! collapsed, true);
}
} // namespace lumetra::ui
