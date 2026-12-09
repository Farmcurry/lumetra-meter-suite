/*
    StandaloneApp.cpp
    -----------------
    Custom standalone application (JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1).

    Compared with JUCE's default standalone wrapper it adds:
      * View > "Fullscreen on Display" listing every connected monitor, so the
        meter can open borderless + fullscreen on a TV used as a third screen;
      * the chosen display is remembered and restored at the next launch
        (matched by its desktop area, falling back to its index);
      * F11 toggles fullscreen, Esc leaves it;
      * the plugin output is muted by default (the input is a measurement source,
        e.g. a loopback device); File > "Monitor Input" enables pass-through.

    This file is compiled into the shared plugin code but only referenced by
    the Standalone target's entry point.
*/
#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#if JucePlugin_Build_Standalone

namespace lumetra
{
class StandaloneWindow : public juce::DocumentWindow,
                         public juce::MenuBarModel
{
public:
    enum MenuIds
    {
        audioSettings = 1, monitorInput, quit,
        exitFullscreen = 50, window720, window1080, window4k,
        displayBase = 100
    };

    StandaloneWindow (juce::StandalonePluginHolder& h, juce::PropertiesFile& p)
        : DocumentWindow ("Lumetra Meter Suite", ui::colours::background, DocumentWindow::allButtons),
          holder (h), props (p)
    {
        setUsingNativeTitleBar (true);
        setResizable (true, false);
        setResizeLimits (LumetraEditor::minWidth, LumetraEditor::minHeight, 7680, 4320);

        if (auto* editor = holder.processor->createEditorIfNeeded())
        {
            editor->setResizable (true, false); // the window frame resizes; no inner corner
            setContentOwned (editor, true);
        }

        if (auto* proc = dynamic_cast<LumetraProcessor*> (holder.processor.get()))
            proc->standaloneMonitoring.store (props.getBoolValue ("monitorInput", false));

       #if JUCE_MAC
        juce::MenuBarModel::setMacMainMenu (this);
       #else
        setMenuBar (this);
       #endif

        const auto saved = juce::Rectangle<int>::fromString (props.getValue ("windowBounds"));
        if (! saved.isEmpty() && juce::Desktop::getInstance().getDisplays().getDisplayForRect (saved) != nullptr)
            setBounds (saved);
        else
            centreWithSize (juce::jmin (1600, getWidth()), juce::jmin (900, getHeight()));

        setVisible (true);
        setWantsKeyboardFocus (true);

        // Restore fullscreen on the remembered display.
        if (props.getBoolValue ("fullscreen", false))
        {
            juce::Component::SafePointer<StandaloneWindow> sp (this);
            juce::MessageManager::callAsync ([sp]
            {
                if (sp != nullptr)
                    sp->enterFullscreen (sp->findRememberedDisplay());
            });
        }
    }

    ~StandaloneWindow() override
    {
        if (isFullscreen)
            juce::Desktop::getInstance().setKioskModeComponent (nullptr);
       #if JUCE_MAC
        juce::MenuBarModel::setMacMainMenu (nullptr);
       #else
        setMenuBar (nullptr);
       #endif
        props.setValue ("windowBounds", (isFullscreen ? windowedBounds : getBounds()).toString());
        clearContentComponent();
    }

    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k.getKeyCode() == juce::KeyPress::F11Key)
        {
            if (isFullscreen) leaveFullscreen();
            else enterFullscreen (findRememberedDisplay());
            return true;
        }
        if (k == juce::KeyPress::escapeKey && isFullscreen)
        {
            leaveFullscreen();
            return true;
        }
        return DocumentWindow::keyPressed (k);
    }

    //== MenuBarModel ===========================================================
    juce::StringArray getMenuBarNames() override { return { "File", "View" }; }

    juce::PopupMenu getMenuForIndex (int index, const juce::String&) override
    {
        juce::PopupMenu m;
        if (index == 0)
        {
            m.addItem (audioSettings, "Audio Settings...");
            auto* proc = dynamic_cast<LumetraProcessor*> (holder.processor.get());
            m.addItem (monitorInput, "Monitor Input (pass audio to output)", true, proc != nullptr && proc->standaloneMonitoring.load());
           #if ! JUCE_MAC
            m.addSeparator();
            m.addItem (quit, "Quit");
           #endif
        }
        else
        {
            juce::PopupMenu displaysMenu;
            const auto& displays = juce::Desktop::getInstance().getDisplays().displays;
            for (int i = 0; i < displays.size(); ++i)
            {
                const auto& d = displays.getReference (i);
                juce::String name = "Display " + juce::String (i + 1) + "  -  "
                                  + juce::String (d.totalArea.getWidth()) + " x " + juce::String (d.totalArea.getHeight());
                if (! juce::approximatelyEqual (d.scale, 1.0)) name << " @" << juce::String (d.scale, 2) << "x";
                if (d.isMain) name << "  (main)";
                displaysMenu.addItem (displayBase + i, name, true, isFullscreen && i == currentDisplay);
            }
            m.addSubMenu ("Fullscreen on Display", displaysMenu);
            m.addItem (exitFullscreen, "Exit Fullscreen\tEsc", isFullscreen);
            m.addSeparator();
            m.addItem (window720, "Window 1280 x 720", ! isFullscreen);
            m.addItem (window1080, "Window 1920 x 1080", ! isFullscreen);
            m.addItem (window4k, "Window 3840 x 2160", ! isFullscreen);
        }
        return m;
    }

    void menuItemSelected (int id, int) override
    {
        if (id == audioSettings) holder.showAudioSettingsDialog();
        else if (id == monitorInput)
        {
            if (auto* proc = dynamic_cast<LumetraProcessor*> (holder.processor.get()))
            {
                const bool on = ! proc->standaloneMonitoring.load();
                proc->standaloneMonitoring.store (on);
                props.setValue ("monitorInput", on);
            }
        }
        else if (id == quit) juce::JUCEApplication::getInstance()->systemRequestedQuit();
        else if (id == exitFullscreen) leaveFullscreen();
        else if (id == window720)  centreWithSize (1280, 720 + getTitleBarHeight());
        else if (id == window1080) centreWithSize (1920, 1080 + getTitleBarHeight());
        else if (id == window4k)   centreWithSize (3840, 2160 + getTitleBarHeight());
        else if (id >= displayBase) enterFullscreen (id - displayBase);
    }

    //== Fullscreen =============================================================
    int findRememberedDisplay() const
    {
        const auto& displays = juce::Desktop::getInstance().getDisplays().displays;
        const auto area = juce::Rectangle<int>::fromString (props.getValue ("fullscreenDisplayArea"));
        for (int i = 0; i < displays.size(); ++i)
            if (displays.getReference (i).totalArea == area)
                return i;
        const int index = props.getIntValue ("fullscreenDisplayIndex", -1);
        if (juce::isPositiveAndBelow (index, displays.size()))
            return index;
        // Default: the display the window is on.
        for (int i = 0; i < displays.size(); ++i)
            if (displays.getReference (i).totalArea.contains (getBounds().getCentre()))
                return i;
        return 0;
    }

    void enterFullscreen (int displayIndex)
    {
        const auto& displays = juce::Desktop::getInstance().getDisplays().displays;
        if (! juce::isPositiveAndBelow (displayIndex, displays.size()))
            return;
        const auto display = displays[displayIndex];

        if (isFullscreen)
            juce::Desktop::getInstance().setKioskModeComponent (nullptr);
        else
            windowedBounds = getBounds();

        isFullscreen = true;
        currentDisplay = displayIndex;

       #if ! JUCE_MAC
        setMenuBar (nullptr);
       #endif
        setUsingNativeTitleBar (false);
        setTitleBarHeight (0);
        setResizable (false, false);

        // Move onto the target display first: kiosk mode fills the display the window is on.
        setBounds (display.userArea.withSizeKeepingCentre (juce::jmin (800, display.userArea.getWidth()),
                                                           juce::jmin (450, display.userArea.getHeight())));
        juce::Desktop::getInstance().setKioskModeComponent (this, false);
        setBounds (display.totalArea);
        toFront (true);

        props.setValue ("fullscreen", true);
        props.setValue ("fullscreenDisplayIndex", displayIndex);
        props.setValue ("fullscreenDisplayArea", display.totalArea.toString());
        props.saveIfNeeded();
    }

    void leaveFullscreen()
    {
        if (! isFullscreen)
            return;
        juce::Desktop::getInstance().setKioskModeComponent (nullptr);
        isFullscreen = false;

        setUsingNativeTitleBar (true);
        setResizable (true, false);
       #if ! JUCE_MAC
        setMenuBar (this);
       #endif
        setBounds (windowedBounds);

        props.setValue ("fullscreen", false); // the chosen display itself stays remembered
        props.saveIfNeeded();
    }

private:
    juce::StandalonePluginHolder& holder;
    juce::PropertiesFile& props;
    juce::Rectangle<int> windowedBounds { 100, 100, 1600, 900 };
    bool isFullscreen = false;
    int currentDisplay = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StandaloneWindow)
};

//==============================================================================
class StandaloneApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override          { return true; }

    void initialise (const juce::String&) override
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "Lumetra Meter Suite";
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX
        options.folderName = ".config/Lumetra";
       #else
        options.folderName = "Lumetra";
       #endif
        appProperties.setStorageParameters (options);

        holder = std::make_unique<juce::StandalonePluginHolder> (appProperties.getUserSettings(), false);
        // The holder normally feeds silence when "mute input" is on; a meter needs the input.
        // Feedback is prevented by muting the *output* inside the processor instead.
        holder->getMuteInputValue().setValue (false);

        window = std::make_unique<StandaloneWindow> (*holder, *appProperties.getUserSettings());
    }

    void shutdown() override
    {
        if (holder != nullptr)
            holder->savePluginState();
        window.reset();
        holder.reset();
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (holder != nullptr)
            holder->savePluginState();
        quit();
    }

private:
    juce::ApplicationProperties appProperties;
    std::unique_ptr<juce::StandalonePluginHolder> holder;
    std::unique_ptr<StandaloneWindow> window;
};
} // namespace lumetra

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication() { return new lumetra::StandaloneApp(); }

#endif
