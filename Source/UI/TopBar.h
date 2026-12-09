#pragma once
/*
    TopBar.h
    --------
    [power] [slot 03] [source label] [play/pause] [reset] [360]  MONITOR [STEREO][MONO][L][R]
    status ...   [TV]  LUMETRA
*/
#include "ViewContext.h"
#include "Widgets.h"

namespace lumetra::ui
{
class TopBar : public juce::Component
{
public:
    explicit TopBar (ViewContext&);
    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showSurroundInfo();
    void selectMonitor (int mode);

    ViewContext& ctx;
    IconButton power { "Metering on / off", Icon::power };
    IconButton playPause { "Pause / resume measurement", Icon::pause, Icon::play };
    IconButton reset { "Reset measurement", Icon::reset };
    IconButton surround { "360 / surround view (coming soon)", Icon::surround };
    ParamChip tvChip;
    juce::Label sourceLabel;
    std::array<juce::TextButton, 4> monitorButtons;
    juce::Rectangle<float> monitorLabelArea;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAttachment;

    juce::Rectangle<float> slotArea, statusArea, logoArea;
    juce::String statusText, formatText;
    juce::Colour statusColour;
};
} // namespace lumetra::ui
