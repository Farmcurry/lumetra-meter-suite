#pragma once
/*
    Panel.h
    -------
    A titled, collapsible container for one meter view.

      header:  [>] TITLE ........................ [header controls]
      body:    content component

    When collapsed only the header remains; in a narrow slot the title is drawn
    vertically. If the content is drawn by OpenGL underneath the component layer
    (the spectrogram), setContentIsGLHole(true) keeps the panel from painting
    over it.
*/
#include "Widgets.h"

namespace lumetra::ui
{
class Panel : public juce::Component
{
public:
    Panel (const UiContext&, const juce::String& id, const juce::String& title, juce::Component& content);

    const juce::String& getId() const noexcept { return panelId; }

    /** Adds a control to the header; width is in reference (1080p) pixels. */
    void addHeaderControl (juce::Component& c, float referenceWidth);

    bool isCollapsed() const noexcept { return collapsed; }
    void setCollapsed (bool shouldCollapse, bool notify);
    std::function<void (Panel&)> onCollapsedChanged;

    void setContentIsGLHole (bool b) noexcept { glHole = b; }
    bool isContentGLHole() const noexcept { return glHole; }

    float getHeaderHeight() const noexcept { return ui.px (42.0f); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    const UiContext& ui;
    juce::String panelId, title;
    juce::Component& content;
    IconButton collapseButton;
    struct HeaderItem { juce::Component* comp; float width; };
    std::vector<HeaderItem> headerItems;
    bool collapsed = false, glHole = false;
};
} // namespace lumetra::ui
