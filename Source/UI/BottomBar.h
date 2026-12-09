#pragma once
/*
    BottomBar.h
    -----------
    [undo] [redo] | [A] [B] [A->B] | [<] [preset name] [>] ......... [settings]  v1.0.0
*/
#include "ViewContext.h"
#include "Widgets.h"

namespace lumetra::ui
{
class BottomBar : public juce::Component
{
public:
    explicit BottomBar (ViewContext&);
    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void()> onSettings;

private:
    void showPresetMenu();
    void promptSaveAs();

    ViewContext& ctx;
    IconButton undo { "Undo", Icon::undo }, redo { "Redo", Icon::redo };
    juce::TextButton slotA { "A" }, slotB { "B" };
    IconButton copyAB { "Copy current to the other slot", Icon::copy };
    IconButton prev { "Previous preset", Icon::prev }, next { "Next preset", Icon::next };
    juce::TextButton presetName;
    IconButton settings { "Settings", Icon::settings };
    juce::Rectangle<float> versionArea;
};
} // namespace lumetra::ui
