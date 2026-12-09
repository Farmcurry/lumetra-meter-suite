#include "LoudnessTilesView.h"

namespace lumetra::ui
{
static juce::String formatTime (double seconds)
{
    const int s = (int) seconds;
    return juce::String::formatted ("%02d:%02d:%02d", s / 3600, (s / 60) % 60, s % 60);
}

void LoudnessTilesView::paint (juce::Graphics& g)
{
    const auto& m = ctx.engine.getMeters();
    const float target = ctx.target();
    const float tol = ctx.param (ids::tolerance);
    const float tpLimit = ctx.param (ids::tpLimit);
    const bool relative = ctx.paramInt (ids::histScale) == choice::relative;
    const bool dialogue = ctx.paramInt (ids::gatingMode) == choice::dialogue;
    const juce::String lu = relative ? "LU" : "LUFS";

    auto loud = [&] (const juce::String& label, float v, bool primary = false)
    {
        Tile t;
        t.label = label;
        t.primary = primary;
        const bool valid = v > -100.0f;
        t.value = formatDb (valid && relative ? v - target : v, 1, relative);
        t.unit = lu;
        t.over = valid && v > target + tol;
        t.onTarget = valid && std::abs (v - target) <= tol;
        return t;
    };

    Tile tiles[9];
    tiles[0] = loud ("Momentary", m.momentary);
    tiles[1] = loud ("Short-Term", m.shortTerm);
    tiles[2] = loud (dialogue ? "Integrated (Dlg)" : "Integrated", m.integrated, true);
    tiles[2].footer = formatTime (m.integrationSeconds) + "   " + juce::String::fromUTF8 ("\xe2\x80\xa2") + "   Target " + juce::String (target, 1) + " LUFS";
    tiles[3] = loud ("Momentary Max", m.momentaryMax);
    tiles[4] = loud ("Short-Term Max", m.shortTermMax);

    tiles[5].label = "True Peak Max";
    tiles[5].value = formatDb (m.truePeakMax, 1, true);
    tiles[5].unit = "dBTP";
    tiles[5].over = m.truePeakMax > tpLimit && m.truePeakMax > -100.0f;
    tiles[5].footer = "Limit " + juce::String (tpLimit, 1) + " dBTP";

    tiles[6] = { "Loudness Range", m.integrationSeconds > 3.0 ? juce::String (m.lra, 1) : formatDb (-200.0f), "LU", {}, false, false, false };
    tiles[7] = { "PLR", formatDb (m.plr), "LU", {}, false, false, false };
    tiles[8] = { "PSR", formatDb (m.psr), "LU", {}, false, false, false };

    auto area = getLocalBounds().toFloat();
    const float gap = ui().px (6.0f);
    const float tw = (area.getWidth() - 2 * gap) / 3.0f;
    const float th = (area.getHeight() - 2 * gap) / 3.0f;

    for (int i = 0; i < 9; ++i)
    {
        const int row = i / 3, col = i % 3;
        drawTile (g, { area.getX() + col * (tw + gap), area.getY() + row * (th + gap), tw, th }, tiles[i]);
    }

    if (! m.active)
    {
        g.setColour (colours::background.withAlpha (0.6f));
        g.fillRect (area);
    }
}

void LoudnessTilesView::drawTile (juce::Graphics& g, juce::Rectangle<float> r, const Tile& t)
{
    const float corner = ui().px (5.0f);
    g.setColour (t.over ? colours::overDark : colours::slate.withAlpha (0.55f));
    g.fillRoundedRectangle (r, corner);
    g.setColour (t.over ? colours::over : t.primary ? colours::accent.withAlpha (0.8f) : colours::panelBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), corner, t.primary || t.over ? ui().px (2.0f) : 1.0f);

    auto inner = r.reduced (r.getHeight() * 0.07f, r.getHeight() * 0.05f);
    const bool tv = ui().tvMode;

    // Label (top-left)
    const float labelH = juce::jmin (ui().textPx (14.0f), inner.getHeight() * (tv ? 0.15f : 0.2f));
    g.setColour (t.over ? colours::over.brighter (0.4f) : colours::textDim);
    drawFittedText (g, t.label.toUpperCase(), inner.removeFromTop (labelH * 1.2f), juce::Justification::centredLeft, labelH, true);

    // Footer: small, bottom-left; the value only gives up half of its height.
    if (t.footer.isNotEmpty())
    {
        const float footerH = labelH * 1.15f;
        g.setColour (colours::textDim);
        drawFittedText (g, t.footer, inner.withTop (inner.getBottom() - footerH).withWidth (inner.getWidth() * 0.62f),
                        juce::Justification::centredLeft, labelH * 0.85f);
        inner.removeFromBottom (footerH * 0.5f);
    }

    // Value + unit. TV mode gives the number almost the whole tile.
    auto unitArea = inner.removeFromRight (inner.getWidth() * (tv ? 0.2f : 0.24f));
    const float valueH = juce::jmin (inner.getHeight() * (tv ? 0.98f : 0.82f), ui().readoutPx (56.0f));
    g.setColour (t.over ? juce::Colours::white : t.onTarget ? colours::signal : colours::text);
    drawFittedText (g, t.value, inner, juce::Justification::centredRight, valueH, true, true);

    g.setColour (colours::fillDim);
    drawFittedText (g, t.unit, unitArea.withTrimmedLeft (ui().px (4.0f)).withTrimmedTop (unitArea.getHeight() * 0.35f),
                    juce::Justification::centredLeft, juce::jmin (ui().textPx (16.0f), unitArea.getHeight() * 0.35f), true);
}
} // namespace lumetra::ui
