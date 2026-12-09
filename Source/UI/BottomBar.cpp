#include "BottomBar.h"

namespace lumetra::ui
{
BottomBar::BottomBar (ViewContext& c) : ctx (c)
{
    undo.onClick = [this] { ctx.state.undo(); };
    redo.onClick = [this] { ctx.state.redo(); };

    slotA.setClickingTogglesState (false);
    slotB.setClickingTogglesState (false);
    slotA.setTooltip ("Compare: slot A");
    slotB.setTooltip ("Compare: slot B");
    slotA.onClick = [this] { ctx.state.selectSlot (0); };
    slotB.onClick = [this] { ctx.state.selectSlot (1); };
    copyAB.onClick = [this] { ctx.state.copyActiveToOther(); };

    prev.onClick = [this] { ctx.presets.previous(); };
    next.onClick = [this] { ctx.presets.next(); };
    presetName.setTooltip ("Preset browser");
    presetName.onClick = [this] { showPresetMenu(); };
    settings.onClick = [this] { if (onSettings) onSettings(); };

    for (juce::Component* comp : { (juce::Component*) &undo, (juce::Component*) &redo, (juce::Component*) &slotA, (juce::Component*) &slotB,
                                   (juce::Component*) &copyAB, (juce::Component*) &prev, (juce::Component*) &presetName,
                                   (juce::Component*) &next, (juce::Component*) &settings })
        addAndMakeVisible (comp);
}

void BottomBar::tick()
{
    auto& um = ctx.state.getUndoManager();
    undo.setEnabled (um.canUndo());
    redo.setEnabled (um.canRedo());
    slotA.setToggleState (ctx.state.getActiveSlot() == 0, juce::dontSendNotification);
    slotB.setToggleState (ctx.state.getActiveSlot() == 1, juce::dontSendNotification);
    copyAB.setTooltip (ctx.state.getActiveSlot() == 0 ? "Copy A to B" : "Copy B to A");

    auto name = ctx.presets.getCurrentName();
    if (name.isEmpty()) name = "(unsaved)";
    if (presetName.getButtonText() != name)
        presetName.setButtonText (name);
}

void BottomBar::showPresetMenu()
{
    auto& pm = ctx.presets;
    pm.refresh();
    const int current = pm.getCurrentIndex();
    const auto& list = pm.getPresets();

    juce::PopupMenu menu;
    menu.addSectionHeader ("Factory");
    for (int i = 0; i < list.size(); ++i)
        if (list[i].factory) menu.addItem (100 + i, list[i].name, true, i == current);

    bool anyUser = false;
    for (int i = 0; i < list.size(); ++i)
        if (! list[i].factory)
        {
            if (! anyUser) { menu.addSectionHeader ("User"); anyUser = true; }
            menu.addItem (100 + i, list[i].name, true, i == current);
        }

    const bool isUser = current >= 0 && ! list[current].factory;
    menu.addSeparator();
    menu.addItem (1, "Save As...");
    menu.addItem (2, "Save", isUser);
    menu.addItem (3, "Delete", isUser);
    menu.addItem (4, "Show Presets Folder");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetName),
                        [this] (int r)
                        {
                            auto& p = ctx.presets;
                            if (r >= 100)      p.load (r - 100);
                            else if (r == 1)   promptSaveAs();
                            else if (r == 2)   p.overwriteCurrent();
                            else if (r == 3)   p.deleteCurrent();
                            else if (r == 4)   { auto f = PresetManager::getUserFolder(); f.createDirectory(); f.startAsProcess(); }
                        });
}

void BottomBar::promptSaveAs()
{
    auto* w = new juce::AlertWindow ("Save Preset", "Name for the new user preset:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", ctx.presets.getCurrentName().isNotEmpty() ? ctx.presets.getCurrentName() : "My Preset");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result == 1)
            ctx.presets.saveAs (w->getTextEditorContents ("name"));
    }), true);
}

void BottomBar::resized()
{
    const auto& ui = ctx.ui;
    auto r = getLocalBounds().reduced (ui.ipx (10.0f), ui.ipx (7.0f));
    const int h = r.getHeight();

    undo.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (ui.ipx (6.0f));
    redo.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (ui.ipx (24.0f));
    slotA.setBounds (r.removeFromLeft (juce::roundToInt (h * 1.3f)));
    r.removeFromLeft (ui.ipx (4.0f));
    slotB.setBounds (r.removeFromLeft (juce::roundToInt (h * 1.3f)));
    r.removeFromLeft (ui.ipx (6.0f));
    copyAB.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (ui.ipx (24.0f));
    prev.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (ui.ipx (6.0f));
    presetName.setBounds (r.removeFromLeft (ui.ipx (330.0f)));
    r.removeFromLeft (ui.ipx (6.0f));
    next.setBounds (r.removeFromLeft (h));

    versionArea = r.removeFromRight (ui.ipx (90.0f)).toFloat();
    r.removeFromRight (ui.ipx (8.0f));
    settings.setBounds (r.removeFromRight (h));
}

void BottomBar::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (colours::panel, 0, 0, colours::panelHeader, 0, b.getBottom(), false));
    g.fillRect (b);
    g.setColour (colours::panelBorder);
    g.drawHorizontalLine (0, 0, b.getWidth());
    g.setColour (colours::textDim);
    drawFittedText (g, "v" LUMETRA_VERSION_STRING, versionArea, juce::Justification::centredRight, ctx.ui.textPx (14.0f));
}
} // namespace lumetra::ui
