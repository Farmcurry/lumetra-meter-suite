#pragma once
/*
    SettingsOverlay.h
    -----------------
    Full-window settings page drawn inside the editor (works in fullscreen /
    kiosk mode and over the OpenGL layer). Controls are generated from the
    parameter list: choice -> combo, bool -> switch, float -> value bar.
*/
#include "ViewContext.h"
#include "Widgets.h"

namespace lumetra::ui
{
class SettingsOverlay : public juce::Component
{
public:
    explicit SettingsOverlay (ViewContext&);

    std::function<void()> onClose;
    std::function<void()> onResetLayout;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    struct Row
    {
        juce::String label;
        std::unique_ptr<juce::Component> control;
    };
    struct Section
    {
        juce::String title;
        std::vector<Row> rows;
        juce::Rectangle<int> bounds;
    };

    ViewContext& ctx;
    std::vector<Section> sections;
    IconButton closeButton { "Close settings", Icon::close };
    juce::TextButton resetLayoutButton { "Reset Layout" }, presetsFolderButton { "Presets Folder" };
    juce::Rectangle<int> card;
};
} // namespace lumetra::ui
