#pragma once
/*
    SplitContainer.h
    ----------------
    Lays out child components in a row or column with draggable dividers.
    Proportions are stored as doubles (persisted by MainLayout as "0.3,0.7").
    Collapsed items take a fixed strip; the rest share the remaining space by
    proportion. If every item is collapsed they share the space equally.
    Double-click a divider to equalise its two neighbours.
*/
#include "Theme.h"
#include <functional>

namespace lumetra::ui
{
class SplitContainer : public juce::Component
{
public:
    enum class Orientation { horizontal, vertical }; // horizontal = items left to right

    struct Item
    {
        juce::Component* component = nullptr;
        double proportion = 1.0;
        std::function<bool()> isCollapsed;      // optional
        std::function<float()> collapsedSize;   // reference px, optional
        float minSize = 120.0f;                 // reference px
    };

    SplitContainer (const UiContext&, Orientation);
    ~SplitContainer() override;

    void setOrientation (Orientation);
    Orientation getOrientation() const noexcept { return orientation; }

    void setItems (std::vector<Item>);
    std::vector<double> getProportions() const;
    void setProportions (const std::vector<double>&);
    static juce::String proportionsToString (const std::vector<double>&);
    static std::vector<double> proportionsFromString (const juce::String&, size_t expected, const std::vector<double>& fallback);

    /** Called when the user finished dragging a divider. */
    std::function<void()> onProportionsChanged;

    void resized() override;

private:
    class Divider;
    void dragDivider (int index, float deltaPx, bool finished);
    bool collapsedAt (size_t i) const { return items[i].isCollapsed && items[i].isCollapsed(); }

    const UiContext& ui;
    Orientation orientation;
    std::vector<Item> items;
    juce::OwnedArray<Divider> dividers;
    std::vector<double> dragStart;
    float flexPixels = 1.0f;
};
} // namespace lumetra::ui
