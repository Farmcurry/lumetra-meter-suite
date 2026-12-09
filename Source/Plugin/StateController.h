#pragma once
/*
    StateController.h
    -----------------
    Owns everything "state" besides raw parameter storage:

      * Layout ValueTree (child "LAYOUT" of the APVTS state): divider positions,
        collapsed panels and editor size. Because it lives inside the APVTS state
        it is saved with the session and in presets automatically.
      * Undo / redo (juce::UndoManager shared with the APVTS).
      * A/B compare: two in-memory snapshots of the complete state.
      * applyState(): sets parameters *through the host* (gesture + notify) and
        copies layout/properties with the UndoManager, so preset loads and A/B
        switches are undoable too.
*/
#include <juce_audio_processors/juce_audio_processors.h>

namespace lumetra
{
namespace layoutIds
{
    inline const juce::Identifier layout    { "LAYOUT" };
    inline const juce::Identifier rows      { "rows" };       // "0.62,0.38": top area | spectrum row
    inline const juce::Identifier top       { "top" };        // peak/RMS column | right stack
    inline const juce::Identifier stack     { "stack" };      // row1 | row2 (right of the bars)
    inline const juce::Identifier row1      { "row1" };       // history | tiles
    inline const juce::Identifier row2      { "row2" };       // gonio | vu
    inline const juce::Identifier row3      { "row3" };       // rta | spectrogram
    inline const juce::Identifier collapsed { "collapsed" };  // "gonio,vu"
    inline const juce::Identifier editorW   { "editorW" };
    inline const juce::Identifier editorH   { "editorH" };
    inline const juce::Identifier sourceLabel { "sourceLabel" };
    inline const juce::Identifier presetName  { "presetName" };
} // namespace layoutIds

class StateController
{
public:
    StateController (juce::AudioProcessorValueTreeState&, juce::UndoManager&);

    juce::ValueTree getLayout();
    juce::UndoManager& getUndoManager() noexcept { return undoManager; }

    void beginTransaction (const juce::String& name) { undoManager.beginNewTransaction (name); }
    bool undo() { return undoManager.undo(); }
    bool redo() { return undoManager.redo(); }

    /** Applies a full state tree (preset, A/B slot) as one undoable transaction. */
    void applyState (const juce::ValueTree& source, const juce::String& transactionName, bool includeWindowSize = false);
    juce::ValueTree captureState() const { return apvts.copyState(); }

    /** Default value of every parameter, plus an empty layout (factory preset base). */
    juce::ValueTree createDefaultState() const;

    //== A/B ====================================================================
    int getActiveSlot() const noexcept { return activeSlot; }
    void selectSlot (int slot);
    void copyActiveToOther();

    juce::String getSourceLabel() const;
    void setSourceLabel (const juce::String&);

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::UndoManager& undoManager;
    std::array<juce::ValueTree, 2> slots;
    int activeSlot = 0;
};
} // namespace lumetra
