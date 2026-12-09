#pragma once
/*
    Widgets.h
    ---------
    Small reusable controls: vector icon buttons and parameter-bound combo /
    toggle / slider controls (APVTS attachments).
*/
#include "Theme.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace lumetra::ui
{
enum class Icon
{
    power, play, pause, reset, surround, undo, redo, settings, prev, next,
    chevronDown, chevronRight, stack, sideBySide, close, copy
};

/** Builds a resolution-independent icon path that fits `area`. */
juce::Path makeIcon (Icon, juce::Rectangle<float> area);

class IconButton : public juce::Button
{
public:
    IconButton (const juce::String& name, Icon normal, Icon toggled);
    explicit IconButton (const juce::String& name, Icon i) : IconButton (name, i, i) {}

    void setIcons (Icon normal, Icon toggled) { icon = normal; toggledIcon = toggled; repaint(); }
    /** Colour of the icon when toggled on. */
    void setOnColour (juce::Colour c) { onColour = c; repaint(); }

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Icon icon, toggledIcon;
    juce::Colour onColour = colours::signal;
};

//==============================================================================
class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (juce::AudioProcessorValueTreeState&, const juce::String& paramID);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

/** Toggle "chip" (text button that latches). */
class ParamChip : public juce::TextButton
{
public:
    ParamChip (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& label);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

/** Switch with label (settings page). */
class ParamSwitch : public juce::ToggleButton
{
public:
    ParamSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramID);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

/** Horizontal value bar (settings page). */
class ParamSlider : public juce::Slider
{
public:
    ParamSlider (juce::AudioProcessorValueTreeState&, const juce::String& paramID);

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};
} // namespace lumetra::ui
