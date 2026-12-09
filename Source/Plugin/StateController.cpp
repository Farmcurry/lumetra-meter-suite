#include "StateController.h"

namespace lumetra
{
StateController::StateController (juce::AudioProcessorValueTreeState& s, juce::UndoManager& um)
    : apvts (s), undoManager (um)
{
}

juce::ValueTree StateController::getLayout()
{
    return apvts.state.getOrCreateChildWithName (layoutIds::layout, nullptr);
}

juce::ValueTree StateController::createDefaultState() const
{
    juce::ValueTree t (apvts.state.getType());
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            juce::ValueTree param ("PARAM");
            param.setProperty ("id", rp->getParameterID(), nullptr);
            param.setProperty ("value", rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
            t.appendChild (param, nullptr);
        }
    t.appendChild (juce::ValueTree (layoutIds::layout), nullptr);
    return t;
}

void StateController::applyState (const juce::ValueTree& source, const juce::String& name, bool includeWindowSize)
{
    if (! source.isValid())
        return;

    undoManager.beginNewTransaction (name);

    // Parameters: go through the host so automation lanes / UIs stay in sync.
    for (auto* p : apvts.processor.getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p);
        if (rp == nullptr)
            continue;

        const auto node = source.getChildWithProperty ("id", rp->getParameterID());
        if (! node.isValid() || ! node.hasProperty ("value"))
            continue;

        const float target = rp->convertTo0to1 ((float) node.getProperty ("value"));
        if (std::abs (target - rp->getValue()) > 1.0e-6f)
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (target);
            rp->endChangeGesture();
        }
    }

    // Layout (undoable). Keep the current window size unless asked otherwise.
    auto dst = getLayout();
    const auto srcLayout = source.getChildWithName (layoutIds::layout);
    const auto keepW = dst[layoutIds::editorW], keepH = dst[layoutIds::editorH];

    for (auto id : { layoutIds::rows, layoutIds::top, layoutIds::stack, layoutIds::row1, layoutIds::row2, layoutIds::row3, layoutIds::collapsed })
    {
        if (srcLayout.hasProperty (id)) dst.setProperty (id, srcLayout[id], &undoManager);
        else                            dst.removeProperty (id, &undoManager);
    }

    if (includeWindowSize && srcLayout.hasProperty (layoutIds::editorW))
    {
        dst.setProperty (layoutIds::editorW, srcLayout[layoutIds::editorW], &undoManager);
        dst.setProperty (layoutIds::editorH, srcLayout[layoutIds::editorH], &undoManager);
    }
    else if (! keepW.isVoid())
    {
        dst.setProperty (layoutIds::editorW, keepW, nullptr);
        dst.setProperty (layoutIds::editorH, keepH, nullptr);
    }

    if (source.hasProperty (layoutIds::sourceLabel))
        apvts.state.setProperty (layoutIds::sourceLabel, source[layoutIds::sourceLabel], &undoManager);
}

void StateController::selectSlot (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == activeSlot)
        return;

    slots[(size_t) activeSlot] = captureState();
    activeSlot = slot;

    if (slots[(size_t) slot].isValid())
        applyState (slots[(size_t) slot], slot == 0 ? "Switch to A" : "Switch to B");
    else
        slots[(size_t) slot] = captureState(); // first visit: B starts as a copy of A
}

void StateController::copyActiveToOther()
{
    slots[(size_t) (1 - activeSlot)] = captureState();
}

juce::String StateController::getSourceLabel() const
{
    return apvts.state.getProperty (layoutIds::sourceLabel, "Programme").toString();
}

void StateController::setSourceLabel (const juce::String& s)
{
    undoManager.beginNewTransaction ("Source label");
    apvts.state.setProperty (layoutIds::sourceLabel, s, &undoManager);
}
} // namespace lumetra
