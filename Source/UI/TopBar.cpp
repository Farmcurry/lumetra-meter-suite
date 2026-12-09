#include "TopBar.h"

namespace lumetra::ui
{
TopBar::TopBar (ViewContext& c)
    : ctx (c), tvChip (c.apvts, ids::tvMode, "TV")
{
    power.setClickingTogglesState (true);
    power.setOnColour (colours::signal);
    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (c.apvts, ids::power, power);

    playPause.setClickingTogglesState (false);
    playPause.setOnColour (colours::amber);
    playPause.onClick = [this]
    {
        ctx.engine.setPaused (! ctx.engine.isPaused());
        playPause.setToggleState (ctx.engine.isPaused(), juce::dontSendNotification);
    };

    reset.onClick = [this] { ctx.engine.requestReset(); };
    surround.onClick = [this] { showSurroundInfo(); };
    tvChip.setTooltip ("Large text / TV mode");

    // Monitor section (listening only - see LumetraProcessor::applyMonitor)
    const char* monitorNames[] = { "STEREO", "MONO", "L", "R" };
    const char* monitorTips[] =
    {
        "Normal stereo listening",
        "Hear L+R summed to mono (mono-compatibility check). Meters still measure the stereo signal.",
        "Hear only the LEFT channel, on both speakers",
        "Hear only the RIGHT channel, on both speakers",
    };
    for (int i = 0; i < 4; ++i)
    {
        auto& b = monitorButtons[(size_t) i];
        b.setButtonText (monitorNames[i]);
        b.setTooltip (juce::String (monitorTips[i]) + "\n(Never applied to offline renders; sessions always open in Stereo.)");
        b.setClickingTogglesState (false);
        b.setColour (juce::TextButton::buttonOnColourId, i == 0 ? colours::fill : colours::amber);
        b.onClick = [this, i] { selectMonitor (i); };
        addAndMakeVisible (b);
    }

    sourceLabel.setEditable (false, true, false);
    sourceLabel.setTooltip ("Source label (double-click to edit)");
    sourceLabel.setColour (juce::Label::textColourId, colours::text);
    sourceLabel.setColour (juce::Label::backgroundColourId, colours::track);
    sourceLabel.setColour (juce::Label::outlineColourId, colours::panelBorder);
    sourceLabel.onTextChange = [this] { ctx.state.setSourceLabel (sourceLabel.getText()); };

    for (juce::Component* comp : { (juce::Component*) &power, (juce::Component*) &playPause, (juce::Component*) &reset,
                                   (juce::Component*) &surround, (juce::Component*) &tvChip, (juce::Component*) &sourceLabel })
        addAndMakeVisible (comp);
}

void TopBar::showSurroundInfo()
{
    juce::PopupMenu m;
    m.addSectionHeader ("360 / Surround");
    m.addItem (1, "Input: " + ctx.engine.getLayoutDescription() + " (" + juce::String (ctx.engine.getNumChannels()) + " ch)", false);
    m.addItem (2, "Per-channel bars and BS.1770 channel weighting are active.", false);
    m.addItem (3, "Spatial / 360 view: coming in a future version.", false);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (surround));
}

void TopBar::selectMonitor (int mode)
{
    ctx.processor.setMonitorMode ((LumetraProcessor::MonitorMode) mode);
    tick();
}

void TopBar::tick()
{
    const int monitor = (int) ctx.processor.getMonitorMode();
    for (int i = 0; i < 4; ++i)
        monitorButtons[(size_t) i].setToggleState (i == monitor, juce::dontSendNotification);

    const auto& m = ctx.engine.getMeters();
    playPause.setToggleState (ctx.engine.isPaused(), juce::dontSendNotification);

    if (! sourceLabel.isBeingEdited())
        sourceLabel.setText (ctx.state.getSourceLabel(), juce::dontSendNotification);

    const int s = (int) m.integrationSeconds;
    const auto time = juce::String::formatted ("%02d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
    if (! ctx.engine.isRunning())                                { statusText = "AUDIO NOT RUNNING";          statusColour = colours::textDim; }
    else if (! m.active)                                         { statusText = "METERING OFF";               statusColour = colours::textDim; }
    else if (! m.receivingAudio && ! m.paused)                   { statusText = "NO AUDIO INPUT  " + time;    statusColour = colours::amber; }
    else if (m.paused)                                           { statusText = "PAUSED  " + time;            statusColour = colours::amber; }
    else if (ctx.paramBool (ids::dawSync) && ! m.hostPlaying)    { statusText = "WAITING FOR TRANSPORT  " + time; statusColour = colours::amber; }
    else                                                         { statusText = juce::String::fromUTF8 ("\xe2\x97\x8f MEASURING  ") + time; statusColour = colours::signal; }

    formatText = juce::String (m.sampleRate / 1000.0, 1) + " kHz  " + juce::String::fromUTF8 ("\xc2\xb7") + "  "
               + ctx.engine.getLayoutDescription();
    if (m.droppedFrames > 0)
        formatText << "  " << juce::String::fromUTF8 ("\xc2\xb7") << "  FIFO overflow";
    repaint();
}

void TopBar::resized()
{
    const auto& ui = ctx.ui;
    auto r = getLocalBounds().reduced (ui.ipx (10.0f), ui.ipx (8.0f));
    const int h = r.getHeight();

    power.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (ui.ipx (10.0f));
    slotArea = r.removeFromLeft (juce::roundToInt (h * 1.5f)).toFloat();
    r.removeFromLeft (ui.ipx (10.0f));
    sourceLabel.setBounds (r.removeFromLeft (ui.ipx (260.0f)));
    sourceLabel.setFont (font (h * 0.5f, true));
    r.removeFromLeft (ui.ipx (14.0f));
    playPause.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (ui.ipx (6.0f));
    reset.setBounds (r.removeFromLeft (h));
    r.removeFromLeft (ui.ipx (6.0f));
    surround.setBounds (r.removeFromLeft (h));

    r.removeFromLeft (ui.ipx (22.0f));
    monitorLabelArea = r.removeFromLeft (ui.ipx (82.0f)).toFloat();
    const float monitorWidths[] = { 96.0f, 80.0f, 50.0f, 50.0f };
    for (int i = 0; i < 4; ++i)
    {
        monitorButtons[(size_t) i].setBounds (r.removeFromLeft (ui.ipx (monitorWidths[i])));
        r.removeFromLeft (ui.ipx (4.0f));
    }

    logoArea = r.removeFromRight (ui.ipx (250.0f)).toFloat();
    tvChip.setBounds (r.removeFromRight (ui.ipx (54.0f)).reduced (0, ui.ipx (2.0f)));
    r.removeFromRight (ui.ipx (16.0f));
    statusArea = r.toFloat().withTrimmedLeft (ui.px (20.0f));
}

void TopBar::paint (juce::Graphics& g)
{
    const auto& ui = ctx.ui;
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (colours::panelHeader, 0, 0, colours::panel, 0, b.getBottom(), false));
    g.fillRect (b);
    g.setColour (colours::panelBorder);
    g.drawHorizontalLine (getHeight() - 1, 0, b.getWidth());

    // Preset slot number
    const int idx = ctx.presets.getCurrentIndex();
    g.setColour (colours::track);
    g.fillRoundedRectangle (slotArea, ui.px (4.0f));
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (slotArea, ui.px (4.0f), 1.0f);
    g.setColour (colours::signal);
    drawFittedText (g, idx >= 0 ? juce::String (idx + 1).paddedLeft ('0', 2) : "--", slotArea.reduced (ui.px (4.0f), 0),
                    juce::Justification::centred, slotArea.getHeight() * 0.62f, true, true);

    // Monitor section label
    const bool monitoring = ctx.processor.getMonitorMode() != LumetraProcessor::MonitorMode::stereo;
    g.setColour (monitoring ? colours::amber : colours::textDim);
    drawFittedText (g, "MONITOR", monitorLabelArea.withTrimmedRight (ui.px (8.0f)), juce::Justification::centredRight, ui.textPx (14.0f), true);

    // Status + format
    auto st = statusArea;
    g.setColour (statusColour);
    drawFittedText (g, statusText, st.removeFromTop (st.getHeight() * 0.58f), juce::Justification::bottomLeft, ui.textPx (19.0f), true);
    g.setColour (colours::textDim);
    drawFittedText (g, formatText, st, juce::Justification::topLeft, ui.textPx (14.0f));

    // Wordmark: a small vector "beam" mark + spaced letters.
    auto logo = logoArea;
    auto mark = logo.removeFromLeft (logo.getHeight()).reduced (logo.getHeight() * 0.12f);
    {
        juce::Path p;
        const auto c = mark.getCentre();
        const float rr = mark.getWidth() * 0.5f;
        for (int i = 0; i < 3; ++i)
            p.addCentredArc (c.x - rr * 0.35f, c.y, rr * (0.45f + 0.28f * i), rr * (0.45f + 0.28f * i), 0.0f,
                             juce::MathConstants<float>::pi * 0.3f, juce::MathConstants<float>::pi * 0.7f, true);
        g.setColour (colours::fill);
        g.strokePath (p, juce::PathStrokeType (juce::jmax (1.2f, rr * 0.12f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colours::signal);
        g.fillEllipse (juce::Rectangle<float> (rr * 0.42f, rr * 0.42f).withCentre ({ c.x - rr * 0.35f, c.y }));
    }
    const float letterH = logo.getHeight() * 0.42f;
    auto f = font (letterH, true);
    float x = logo.getX() + ui.px (6.0f);
    g.setColour (colours::text);
    g.setFont (f);
    for (auto ch : juce::String ("LUMETRA"))
    {
        const juce::String s = juce::String::charToString (ch);
        g.drawSingleLineText (s, juce::roundToInt (x), juce::roundToInt (logo.getCentreY() + letterH * 0.18f));
        x += juce::GlyphArrangement::getStringWidth (f, s) + letterH * 0.28f;
    }
    g.setColour (colours::textDim);
    g.setFont (font (letterH * 0.42f, true));
    g.drawText ("METER SUITE", juce::Rectangle<float> (logo.getX() + ui.px (6.0f), logo.getCentreY() + letterH * 0.3f, logo.getWidth(), letterH * 0.6f),
                juce::Justification::centredLeft);
}
} // namespace lumetra::ui
