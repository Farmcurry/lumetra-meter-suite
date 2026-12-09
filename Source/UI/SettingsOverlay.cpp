#include "SettingsOverlay.h"

namespace lumetra::ui
{
SettingsOverlay::SettingsOverlay (ViewContext& c) : ctx (c)
{
    setWantsKeyboardFocus (true);

    const std::vector<std::pair<const char*, std::vector<const char*>>> layout =
    {
        { "Loudness",    { ids::target, ids::customTarget, ids::tolerance, ids::gatingMode, ids::tpLimit } },
        { "History",     { ids::histSpan, ids::histScale, ids::dawSync, ids::autoScroll } },
        { "Peak / RMS",  { ids::meterScale, ids::tpMode, ids::peakHold, ids::rmsWindow } },
        { "VU",          { ids::vuLineUp, ids::vuReference } },
        { "Goniometer",  { ids::gonioAutoGain, ids::gonioDecay, ids::stHistSpan, ids::stBalRange } },
        { "RTA",         { ids::rtaMin, ids::rtaMax, ids::rtaHold, ids::rtaAvg } },
        { "FFT",         { ids::fftShow, ids::fftSize, ids::fftWindow, ids::fftSlope, ids::fftPeak, ids::fftChannel } },
        { "Spectrogram", { ids::sgDirection, ids::sgHistory, ids::sgMinDb, ids::sgMaxDb, ids::sgColormap, ids::stacked } },
        { "Display",     { ids::fps, ids::tvMode, ids::aspectLock, ids::power } },
    };

    for (auto& [title, idList] : layout)
    {
        Section s;
        s.title = title;
        for (auto* id : idList)
        {
            auto* p = ctx.apvts.getParameter (id);
            if (p == nullptr) continue;
            Row row;
            row.label = p->getName (64);
            if (dynamic_cast<juce::AudioParameterChoice*> (p) != nullptr)      row.control = std::make_unique<ParamCombo> (ctx.apvts, id);
            else if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)   row.control = std::make_unique<ParamSwitch> (ctx.apvts, id);
            else                                                              row.control = std::make_unique<ParamSlider> (ctx.apvts, id);
            addAndMakeVisible (*row.control);
            s.rows.push_back (std::move (row));
        }
        sections.push_back (std::move (s));
    }

    closeButton.onClick = [this] { if (onClose) onClose(); };
    resetLayoutButton.onClick = [this] { if (onResetLayout) onResetLayout(); };
    presetsFolderButton.onClick = [] { auto f = PresetManager::getUserFolder(); f.createDirectory(); f.startAsProcess(); };
    addAndMakeVisible (closeButton);
    addAndMakeVisible (resetLayoutButton);
    addAndMakeVisible (presetsFolderButton);
}

void SettingsOverlay::resized()
{
    const auto& ui = ctx.ui;
    card = getLocalBounds().reduced (juce::jmax (ui.ipx (40.0f), getWidth() / 14), juce::jmax (ui.ipx (30.0f), getHeight() / 14));

    auto header = card.withHeight (ui.ipx (56.0f)).reduced (ui.ipx (14.0f), ui.ipx (10.0f));
    closeButton.setBounds (header.removeFromRight (header.getHeight()));
    header.removeFromRight (ui.ipx (12.0f));
    presetsFolderButton.setBounds (header.removeFromRight (ui.ipx (160.0f)));
    header.removeFromRight (ui.ipx (8.0f));
    resetLayoutButton.setBounds (header.removeFromRight (ui.ipx (150.0f)));

    // Three columns of section boxes, filled top to bottom.
    auto body = card.withTrimmedTop (ui.ipx (56.0f)).reduced (ui.ipx (14.0f));
    const int numCols = 3, gap = ui.ipx (14.0f);
    const int colW = (body.getWidth() - gap * (numCols - 1)) / numCols;
    const int rowH = juce::roundToInt (ui.textPx (34.0f)), titleH = juce::roundToInt (ui.textPx (30.0f));
    std::array<int, numCols> colY {};
    colY.fill (body.getY());

    for (auto& s : sections)
    {
        // pick the shortest column
        int col = 0;
        for (int i = 1; i < numCols; ++i) if (colY[(size_t) i] < colY[(size_t) col]) col = i;

        const int h = titleH + (int) s.rows.size() * rowH + ui.ipx (12.0f);
        s.bounds = { body.getX() + col * (colW + gap), colY[(size_t) col], colW, h };
        colY[(size_t) col] += h + gap;

        auto rowsArea = s.bounds.withTrimmedTop (titleH).reduced (ui.ipx (10.0f), 0);
        for (auto& row : s.rows)
        {
            auto line = rowsArea.removeFromTop (rowH).reduced (0, ui.ipx (4.0f));
            row.control->setBounds (line.removeFromRight (juce::roundToInt (line.getWidth() * 0.5f)));
        }
    }
}

void SettingsOverlay::paint (juce::Graphics& g)
{
    const auto& ui = ctx.ui;
    g.fillAll (colours::background.withAlpha (0.78f));

    g.setColour (colours::panel);
    g.fillRoundedRectangle (card.toFloat(), ui.px (10.0f));
    g.setColour (colours::panelBorder);
    g.drawRoundedRectangle (card.toFloat(), ui.px (10.0f), ui.px (1.5f));

    g.setColour (colours::text);
    g.setFont (font (ui.textPx (24.0f), true));
    g.drawText ("Settings", card.withHeight (ui.ipx (56.0f)).reduced (ui.ipx (20.0f), 0), juce::Justification::centredLeft);

    const int rowH = juce::roundToInt (ui.textPx (34.0f)), titleH = juce::roundToInt (ui.textPx (30.0f));
    for (auto& s : sections)
    {
        g.setColour (colours::slate.withAlpha (0.4f));
        g.fillRoundedRectangle (s.bounds.toFloat(), ui.px (6.0f));
        g.setColour (colours::fill);
        g.setFont (font (ui.textPx (15.0f), true));
        g.drawText (s.title.toUpperCase(), s.bounds.withHeight (titleH).reduced (ui.ipx (10.0f), 0), juce::Justification::centredLeft);

        auto rowsArea = s.bounds.withTrimmedTop (titleH).reduced (ui.ipx (10.0f), 0);
        g.setFont (font (ui.textPx (15.0f)));
        g.setColour (colours::text);
        for (auto& row : s.rows)
        {
            auto line = rowsArea.removeFromTop (rowH);
            g.drawText (row.label, line.withWidth (line.getWidth() / 2 - ui.ipx (8.0f)), juce::Justification::centredLeft, true);
        }
    }
}

void SettingsOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (! card.contains (e.getPosition()) && onClose)
        onClose();
}

bool SettingsOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey && onClose) { onClose(); return true; }
    return false;
}
} // namespace lumetra::ui
