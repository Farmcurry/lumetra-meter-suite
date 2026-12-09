#pragma once
/*
    PresetManager.h
    ---------------
    Factory presets (defined in code) + user presets (XML files in the user's
    application-data folder). A preset is a full state tree: all parameters and
    the layout. Loading goes through StateController::applyState(), so it is a
    single undoable step.

      macOS:   ~/Library/Application Support/Lumetra/Meter Suite/Presets
      Windows: %APPDATA%\Lumetra\Meter Suite\Presets
*/
#include "StateController.h"

namespace lumetra
{
class PresetManager
{
public:
    struct Preset
    {
        juce::String name;
        bool factory = true;
        juce::File file;
    };

    PresetManager (juce::AudioProcessorValueTreeState&, StateController&);

    void refresh();
    const juce::Array<Preset>& getPresets() const noexcept { return presets; }

    int getCurrentIndex() const;
    juce::String getCurrentName() const;

    void load (int index);
    void next()     { step (+1); }
    void previous() { step (-1); }

    bool saveAs (const juce::String& name);
    bool overwriteCurrent();
    bool deleteCurrent();

    static juce::File getUserFolder();
    static constexpr const char* extension = ".lmpreset";

private:
    void step (int delta);
    juce::ValueTree buildFactoryPreset (int index) const;

    juce::AudioProcessorValueTreeState& apvts;
    StateController& state;
    juce::Array<Preset> presets;
};
} // namespace lumetra
