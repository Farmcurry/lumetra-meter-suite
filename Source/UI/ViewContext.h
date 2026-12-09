#pragma once
/*
    ViewContext.h
    -------------
    Everything a meter view needs, bundled so components don't reach into the
    processor directly. Views read analysis results only from the engine's
    snapshots (fetched once per frame by the editor).
*/
#include "Theme.h"
#include "Plugin/PluginProcessor.h"

namespace lumetra::ui
{
struct ViewContext
{
    UiContext& ui;
    LumetraProcessor& processor;
    juce::AudioProcessorValueTreeState& apvts;
    dsp::AnalysisEngine& engine;
    StateController& state;
    PresetManager& presets;

    float param (const char* id) const       { return apvts.getRawParameterValue (id)->load(); }
    int   paramInt (const char* id) const    { return juce::roundToInt (param (id)); }
    bool  paramBool (const char* id) const   { return param (id) >= 0.5f; }
    float target() const                     { return targetLufs (apvts); }

    /** Message-thread helper to change a parameter as a host-visible gesture. */
    void setParam (const char* id, float plainValue) const
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
            p->endChangeGesture();
        }
    }
};

/** Base for every animated view: tick() is called once per rendered frame. */
class MeterView : public juce::Component
{
public:
    explicit MeterView (ViewContext& c) : ctx (c) { setOpaque (false); }
    virtual void tick() { repaint(); }

protected:
    const UiContext& ui() const noexcept { return ctx.ui; }
    ViewContext& ctx;
};
} // namespace lumetra::ui
