#include "SplitContainer.h"

namespace lumetra::ui
{
class SplitContainer::Divider : public juce::Component
{
public:
    Divider (SplitContainer& o, int i) : owner (o), index (i) { setRepaintsOnMouseActivity (true); }

    void paint (juce::Graphics& g) override
    {
        if (! isEnabled())
            return;
        const bool hot = isMouseOverOrDragging();
        auto r = getLocalBounds().toFloat();
        const bool horiz = owner.orientation == Orientation::horizontal;
        g.setColour (hot ? colours::accent.withAlpha (0.7f) : colours::panelBorder.withAlpha (0.0f));
        g.fillRect (horiz ? r.withSizeKeepingCentre (juce::jmax (1.0f, r.getWidth() * 0.3f), r.getHeight())
                          : r.withSizeKeepingCentre (r.getWidth(), juce::jmax (1.0f, r.getHeight() * 0.3f)));

        // grip dots
        g.setColour (hot ? colours::fill : colours::slateLight);
        const float d = juce::jmin (r.getWidth(), r.getHeight()) * 0.45f;
        for (int k = -1; k <= 1; ++k)
        {
            const auto c = r.getCentre() + (horiz ? juce::Point<float> (0, k * d * 2.2f) : juce::Point<float> (k * d * 2.2f, 0));
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c));
        }
    }

    void mouseDown (const juce::MouseEvent&) override { owner.dragStart = owner.getProportions(); }
    void mouseDrag (const juce::MouseEvent& e) override { owner.dragDivider (index, axisDelta (e), false); }
    void mouseUp (const juce::MouseEvent& e) override   { owner.dragDivider (index, axisDelta (e), true); }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        auto p = owner.getProportions();
        const double avg = 0.5 * (p[(size_t) index] + p[(size_t) index + 1]);
        p[(size_t) index] = p[(size_t) index + 1] = avg;
        owner.setProportions (p);
        if (owner.onProportionsChanged) owner.onProportionsChanged();
    }

private:
    float axisDelta (const juce::MouseEvent& e) const
    {
        return (float) (owner.orientation == Orientation::horizontal ? e.getDistanceFromDragStartX() : e.getDistanceFromDragStartY());
    }

    SplitContainer& owner;
    int index;
};

//==============================================================================
SplitContainer::SplitContainer (const UiContext& u, Orientation o) : ui (u), orientation (o) {}
SplitContainer::~SplitContainer() = default;

void SplitContainer::setOrientation (Orientation o)
{
    if (o == orientation) return;
    orientation = o;
    for (auto* d : dividers)
        d->setMouseCursor (o == Orientation::horizontal ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor);
    resized();
}

void SplitContainer::setItems (std::vector<Item> newItems)
{
    items = std::move (newItems);
    dividers.clear();
    for (auto& it : items)
        addAndMakeVisible (it.component);
    for (size_t i = 0; i + 1 < items.size(); ++i)
    {
        auto* d = dividers.add (new Divider (*this, (int) i));
        d->setMouseCursor (orientation == Orientation::horizontal ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor);
        addAndMakeVisible (d);
    }
    resized();
}

std::vector<double> SplitContainer::getProportions() const
{
    std::vector<double> p;
    for (auto& it : items) p.push_back (it.proportion);
    return p;
}

void SplitContainer::setProportions (const std::vector<double>& p)
{
    for (size_t i = 0; i < items.size() && i < p.size(); ++i)
        items[i].proportion = juce::jmax (0.02, p[i]);
    resized();
}

juce::String SplitContainer::proportionsToString (const std::vector<double>& p)
{
    juce::StringArray s;
    for (auto v : p) s.add (juce::String (v, 4));
    return s.joinIntoString (",");
}

std::vector<double> SplitContainer::proportionsFromString (const juce::String& text, size_t expected, const std::vector<double>& fallback)
{
    juce::StringArray s;
    s.addTokens (text, ",", {});
    if ((size_t) s.size() != expected)
        return fallback;
    std::vector<double> p;
    for (auto& t : s)
    {
        const double v = t.getDoubleValue();
        if (! (v > 0.0 && v < 100.0)) return fallback;
        p.push_back (v);
    }
    return p;
}

void SplitContainer::resized()
{
    const bool horiz = orientation == Orientation::horizontal;
    const float length = (float) (horiz ? getWidth() : getHeight());
    const float cross = (float) (horiz ? getHeight() : getWidth());
    const float divider = ui.px (8.0f);
    const size_t n = items.size();
    if (n == 0) return;

    const float available = juce::jmax (0.0f, length - divider * (float) (n - 1));
    bool anyExpanded = false;
    float fixed = 0.0f;
    double sumP = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        if (collapsedAt (i)) fixed += ui.px (items[i].collapsedSize ? items[i].collapsedSize() : 34.0f);
        else { anyExpanded = true; sumP += items[i].proportion; }
    }

    flexPixels = juce::jmax (1.0f, available - fixed);
    float pos = 0.0f;

    for (size_t i = 0; i < n; ++i)
    {
        float size;
        if (! anyExpanded)        size = available / (float) n;
        else if (collapsedAt (i)) size = ui.px (items[i].collapsedSize ? items[i].collapsedSize() : 34.0f);
        else                      size = flexPixels * (float) (items[i].proportion / sumP);

        const auto r = horiz ? juce::Rectangle<float> (pos, 0, size, cross) : juce::Rectangle<float> (0, pos, cross, size);
        items[i].component->setBounds (r.toNearestInt());
        pos += size;

        if (i + 1 < n)
        {
            auto* d = dividers[(int) i];
            d->setBounds ((horiz ? juce::Rectangle<float> (pos, 0, divider, cross) : juce::Rectangle<float> (0, pos, cross, divider)).toNearestInt());
            d->setEnabled (! collapsedAt (i) && ! collapsedAt (i + 1));
            pos += divider;
        }
    }
}

void SplitContainer::dragDivider (int index, float deltaPx, bool finished)
{
    if (dragStart.size() != items.size())
        return;
    const size_t a = (size_t) index, b = a + 1;
    if (collapsedAt (a) || collapsedAt (b))
        return;

    double sumP = 0.0;
    for (size_t i = 0; i < items.size(); ++i)
        if (! collapsedAt (i)) sumP += dragStart[i];

    const double pairTotal = dragStart[a] + dragStart[b];
    const double minA = ui.px (items[a].minSize) / flexPixels * sumP;
    const double minB = ui.px (items[b].minSize) / flexPixels * sumP;
    double newA = dragStart[a] + deltaPx / flexPixels * sumP;
    newA = juce::jlimit (juce::jmin (minA, pairTotal * 0.5), juce::jmax (pairTotal - minB, pairTotal * 0.5), newA);

    items[a].proportion = newA;
    items[b].proportion = pairTotal - newA;
    resized();

    if (finished && onProportionsChanged)
        onProportionsChanged();
}
} // namespace lumetra::ui
