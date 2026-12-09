#pragma once
/*
    PluginEditor.h
    --------------
    The editor:
      * attaches a juce::OpenGLContext (all JUCE painting is GPU-composited;
        the spectrogram renders its texture directly in renderOpenGL());
      * paces frames from the display's vblank, limited to 30 or 60 fps;
      * scales everything from a 1920x1080 reference, letterboxing to 16:9
        when the aspect lock is on (so a 16:10 or ultrawide screen still works);
      * default 1920x1080, resizable from 960x540 up to 3840x2160;
      * TV mode, settings overlay, undo transactions per mouse gesture.
*/
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_opengl/juce_opengl.h>
#include "PluginProcessor.h"
#include "UI/Theme.h"
#include "UI/ViewContext.h"
#include "UI/TopBar.h"
#include "UI/BottomBar.h"
#include "UI/MainLayout.h"
#include "UI/SettingsOverlay.h"

namespace lumetra
{
class LumetraEditor : public juce::AudioProcessorEditor,
                      private juce::OpenGLRenderer,
                      private juce::ValueTree::Listener
{
public:
    explicit LumetraEditor (LumetraProcessor&);
    ~LumetraEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void showSettings (bool shouldShow);

    static constexpr int defaultWidth = 1920, defaultHeight = 1080;
    static constexpr int minWidth = 960, minHeight = 540;
    static constexpr int maxWidth = 3840, maxHeight = 2160;

private:
    // OpenGLRenderer (GL thread)
    void newOpenGLContextCreated() override;
    void renderOpenGL() override;
    void openGLContextClosing() override;

    // ValueTree::Listener (undo / preset / state restore -> refresh layout)
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected (juce::ValueTree&) override;

    void onFrame (double timestampSec);
    void applyDisplaySettings (bool force);

    LumetraProcessor& processor;
    ui::UiContext uiContext;
    ui::LookAndFeel lookAndFeel;
    ui::ViewContext viewContext;

    ui::TopBar topBar;
    ui::MainLayout mainLayout;
    ui::BottomBar bottomBar;
    std::unique_ptr<ui::SettingsOverlay> settings;

    juce::Rectangle<int> contentArea;
    bool lastTvMode = false, lastAspectLock = true;
    std::atomic<bool> layoutReloadPending { false };
    double lastFrameTime = 0.0;

    juce::TooltipWindow tooltips { this, 600 };
    juce::OpenGLContext glContext;
    std::unique_ptr<juce::VBlankAttachment> vblank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LumetraEditor)
};
} // namespace lumetra
