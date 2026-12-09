#include "PluginEditor.h"

namespace lumetra
{
LumetraEditor::LumetraEditor (LumetraProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      viewContext { uiContext, p, p.getAPVTS(), p.getEngine(), p.getStateController(), p.getPresetManager() },
      topBar (viewContext),
      mainLayout (viewContext),
      bottomBar (viewContext)
{
    setLookAndFeel (&lookAndFeel);
    setOpaque (false); // the GL layer (spectrogram) shows through a hole
    addAndMakeVisible (topBar);
    addAndMakeVisible (mainLayout);
    addAndMakeVisible (bottomBar);
    mainLayout.getSpectrogram().setGLHost (this);
    bottomBar.onSettings = [this] { showSettings (settings == nullptr); };

    // Every mouse gesture anywhere in the UI becomes one undo step.
    addMouseListener (this, true);
    processor.getAPVTS().state.addListener (this);

    // ---- size ------------------------------------------------------------------
    setResizable (true, true);
    setResizeLimits (minWidth, minHeight, maxWidth, maxHeight);
    applyDisplaySettings (true);

    auto layout = processor.getStateController().getLayout();
    int w = defaultWidth, h = defaultHeight;

    if (layout.hasProperty (layoutIds::editorW))
    {
        w = (int) layout[layoutIds::editorW];
        h = (int) layout[layoutIds::editorH];
    }
    else if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        // First open: 1920x1080 unless the screen is smaller. Hosts such as Pro Tools add
        // their own window header, so leave some room and keep 16:9.
        const auto area = display->userArea;
        w = juce::jmin (defaultWidth, (int) (area.getWidth() * 0.92f), (int) (area.getHeight() * 0.85f) * 16 / 9);
        h = w * 9 / 16;
    }
    setSize (juce::jlimit (minWidth, maxWidth, w), juce::jlimit (minHeight, maxHeight, h));

    // ---- OpenGL ------------------------------------------------------------------
    glContext.setRenderer (this);
    glContext.setComponentPaintingEnabled (true);
    glContext.setContinuousRepainting (false); // we trigger frames from the vblank callback
    glContext.setSwapInterval (1);
    glContext.attachTo (*this);

    vblank = std::make_unique<juce::VBlankAttachment> (this, [this] (double t) { onFrame (t); });
}

LumetraEditor::~LumetraEditor()
{
    vblank.reset();
    glContext.detach(); // stop the GL thread before any component goes away
    processor.getAPVTS().state.removeListener (this);
    removeMouseListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void LumetraEditor::applyDisplaySettings (bool force)
{
    auto& s = processor.getAPVTS();
    const bool tv = s.getRawParameterValue (ids::tvMode)->load() >= 0.5f;
    const bool lock = s.getRawParameterValue (ids::aspectLock)->load() >= 0.5f;

    if (force || lock != lastAspectLock)
    {
        lastAspectLock = lock;
        if (auto* c = getConstrainer())
            c->setFixedAspectRatio (lock ? 16.0 / 9.0 : 0.0);
        if (! force) resized();
    }
    if (force || tv != lastTvMode)
    {
        lastTvMode = tv;
        uiContext.tvMode = tv;
        if (! force) resized();
    }
}

void LumetraEditor::onFrame (double timestampSec)
{
    // Frame pacing: vblank arrives at the display rate (60/120/144 Hz); render at 30 or 60.
    const double fps = processor.getAPVTS().getRawParameterValue (ids::fps)->load() < 0.5f ? 30.0 : 60.0;
    if (timestampSec - lastFrameTime < 1.0 / fps - 0.004)
        return;
    lastFrameTime = timestampSec;

    applyDisplaySettings (false);
    if (layoutReloadPending.exchange (false))
    {
        mainLayout.reloadFromState();
    }

    auto& engine = processor.getEngine();
    engine.fetchMeters();
    engine.fetchSpectrum();

    topBar.tick();
    mainLayout.tick();
    bottomBar.tick();
    glContext.triggerRepaint();
}

//==============================================================================
void LumetraEditor::paint (juce::Graphics& g)
{
    // Don't cover the spectrogram's GL area.
    auto& sg = mainLayout.getSpectrogram();
    if (sg.isShowing())
        g.excludeClipRegion (getLocalArea (&sg, sg.getLocalBounds()));
    g.fillAll (ui::colours::background);
}

void LumetraEditor::resized()
{
    auto r = getLocalBounds();

    // Letterbox to 16:9 when locked (also for fullscreen on non-16:9 screens).
    if (lastAspectLock)
    {
        const int h = juce::jmin (r.getHeight(), r.getWidth() * 9 / 16);
        const int w = juce::jmin (r.getWidth(), h * 16 / 9);
        r = r.withSizeKeepingCentre (w, h);
    }
    contentArea = r;

    uiContext.scale = juce::jmin (r.getWidth() / (float) defaultWidth, r.getHeight() / (float) defaultHeight);
    lookAndFeel.setScale (uiContext.scale);

    topBar.setBounds (r.removeFromTop (uiContext.ipx (64.0f)));
    bottomBar.setBounds (r.removeFromBottom (uiContext.ipx (54.0f)));
    mainLayout.setBounds (r.reduced (uiContext.ipx (6.0f)));
    mainLayout.refreshScale();
    topBar.resized();
    bottomBar.resized();

    if (settings != nullptr)
        settings->setBounds (getLocalBounds());

    // Remember the window size (not undoable).
    auto layout = processor.getStateController().getLayout();
    layout.setProperty (layoutIds::editorW, getWidth(), nullptr);
    layout.setProperty (layoutIds::editorH, getHeight(), nullptr);
}

void LumetraEditor::showSettings (bool shouldShow)
{
    if (shouldShow && settings == nullptr)
    {
        settings = std::make_unique<ui::SettingsOverlay> (viewContext);
        // Close asynchronously (the overlay is deleted by showSettings). The safe pointer is
        // created out here: MSVC mis-handles `this` inside a nested lambda's init-capture.
        juce::Component::SafePointer<LumetraEditor> safeThis (this);
        settings->onClose = [safeThis]
        {
            juce::MessageManager::callAsync ([safeThis]
            {
                if (safeThis != nullptr)
                    safeThis->showSettings (false);
            });
        };
        settings->onResetLayout = [this] { mainLayout.resetLayout(); };
        addAndMakeVisible (*settings);
        settings->setBounds (getLocalBounds());
        settings->grabKeyboardFocus();
    }
    else if (! shouldShow)
    {
        settings.reset();
    }
}

void LumetraEditor::mouseDown (const juce::MouseEvent&)
{
    processor.getStateController().beginTransaction ("Edit");
}

bool LumetraEditor::keyPressed (const juce::KeyPress& k)
{
    auto& sc = processor.getStateController();
    const auto mods = k.getModifiers();
    if (k.getKeyCode() == 'Z' && mods.isCommandDown()) { mods.isShiftDown() ? sc.redo() : sc.undo(); return true; }
    if (k.getKeyCode() == 'Y' && mods.isCommandDown()) { sc.redo(); return true; }
    if (k == juce::KeyPress::escapeKey && settings != nullptr) { showSettings (false); return true; }
    return false;
}

//==============================================================================
void LumetraEditor::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    if (tree.hasType (layoutIds::layout) && id != layoutIds::editorW && id != layoutIds::editorH)
        layoutReloadPending = true; // applied on the next frame (message thread)
}

void LumetraEditor::valueTreeRedirected (juce::ValueTree&)
{
    layoutReloadPending = true;
}

//==============================================================================
void LumetraEditor::newOpenGLContextCreated()
{
    mainLayout.getSpectrogram().glContextCreated (glContext);
}

void LumetraEditor::renderOpenGL()
{
    juce::OpenGLHelpers::clear (ui::colours::background);
    mainLayout.getSpectrogram().renderGL (glContext);
}

void LumetraEditor::openGLContextClosing()
{
    mainLayout.getSpectrogram().glContextClosing();
}
} // namespace lumetra
