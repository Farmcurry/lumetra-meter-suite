#include "VuMeterView.h"

namespace lumetra::ui
{
static constexpr float kSweepDegrees = 41.0f; // each side of vertical

float VuMeterView::vuToPosition (float vu) const noexcept
{
    // linear in voltage, +3 VU = 1.0
    return juce::jlimit (-0.03f, 1.06f, std::pow (10.0f, (vu - 3.0f) / 20.0f));
}

void VuMeterView::tick()
{
    const auto& m = ctx.engine.getMeters();
    const auto count = m.clipCount[(size_t) channelIndex];
    if (count != lastClipCount)
    {
        lastClipCount = count;
        clipUntilMs = juce::Time::getMillisecondCounterHiRes() + 1500.0;
    }
    repaint();
}

void VuMeterView::paint (juce::Graphics& g)
{
    /*  Vintage "in the glass" look:
          recessed dark bezel -> warm, backlit cream face with a soft vignette ->
          serif scale with a red zone and a small percentage sub-scale ->
          needle with a cast shadow -> dark pivot cover -> curved glass reflection.  */
    const auto& ui = ctx.ui;
    const auto& m = ctx.engine.getMeters();
    const float ref = ctx.param (ids::vuReference);
    const float lineUp = ctx.param (ids::vuLineUp);

    auto bounds = getLocalBounds().toFloat();
    const float readoutH = ui.readoutPx (30.0f);
    auto readout = bounds.removeFromBottom (readoutH * 1.3f);

    auto bezel = bounds.withSizeKeepingCentre (juce::jmin (bounds.getWidth(), bounds.getHeight() * 1.6f),
                                               juce::jmin (bounds.getHeight(), bounds.getWidth() / 1.6f));
    const float H = bezel.getHeight();
    const float corner = H * 0.05f;

    // ---- bezel (dark metal frame, recessed) --------------------------------------
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3d40), bezel.getX(), bezel.getY(),
                                             juce::Colour (0xff141517), bezel.getX(), bezel.getBottom(), false));
    g.fillRoundedRectangle (bezel, corner);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (bezel.reduced (1.0f), corner, 1.0f);

    auto glass = bezel.reduced (H * 0.055f);
    const float gc = corner * 0.6f;
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (glass.expanded (H * 0.008f), gc);

    // Shared geometry
    const juce::Point<float> pivot { glass.getCentreX(), glass.getBottom() + glass.getHeight() * 0.42f };
    const float radius = glass.getHeight() * 1.27f;
    const float sweep = juce::degreesToRadians (kSweepDegrees);
    auto angleFor = [&] (float pos) { return -sweep + 2.0f * sweep * pos; };
    auto pointAt = [&] (float angle, float rr) { return pivot + juce::Point<float> (std::sin (angle) * rr, -std::cos (angle) * rr); };
    const float vu = dsp::gainToDb (m.vuLevel[(size_t) channelIndex]) - ref;

    const auto ink = juce::Colour (0xff1e1812);
    const auto red = juce::Colour (0xffb3261e);
    const float gh = glass.getHeight();
    auto serif = [] (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
    };

    {
        juce::Graphics::ScopedSaveState clipToGlass (g);
        juce::Path glassPath;
        glassPath.addRoundedRectangle (glass, gc);
        g.reduceClipRegion (glassPath);

        // ---- warm backlit face + vignette ----------------------------------------
        juce::ColourGradient face (juce::Colour (0xfff7ecca), glass.getCentreX(), glass.getY() + gh * 0.55f,
                                   juce::Colour (0xffd9bd82), glass.getX(), glass.getY(), true);
        g.setGradientFill (face);
        g.fillRect (glass);
        juce::ColourGradient vignette (juce::Colours::transparentBlack, glass.getCentreX(), glass.getCentreY(),
                                       juce::Colour (0x55402a08), glass.getX(), glass.getY(), true);
        g.setGradientFill (vignette);
        g.fillRect (glass);

        // ---- scales ------------------------------------------------------------------
        const float arcR = radius * 0.80f; // = 1.02 x glass height: scale sits in the upper part of the face
        const float lw = juce::jmax (1.0f, gh * 0.010f);
        {
            juce::Path arc;
            arc.addCentredArc (pivot.x, pivot.y, arcR, arcR, 0.0f, angleFor (vuToPosition (-20.0f)), angleFor (vuToPosition (0.0f)), true);
            g.setColour (ink);
            g.strokePath (arc, juce::PathStrokeType (lw));

            juce::Path redArc;
            redArc.addCentredArc (pivot.x, pivot.y, arcR + gh * 0.022f, arcR + gh * 0.022f, 0.0f, angleFor (vuToPosition (0.0f)), angleFor (1.0f), true);
            g.setColour (red);
            g.strokePath (redArc, juce::PathStrokeType (gh * 0.045f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
            juce::Path redLine;
            redLine.addCentredArc (pivot.x, pivot.y, arcR, arcR, 0.0f, angleFor (vuToPosition (0.0f)), angleFor (1.0f), true);
            g.strokePath (redLine, juce::PathStrokeType (lw));
        }

        const int marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
        const float numH = gh * 0.105f;
        g.setFont (serif (numH));
        for (int mark : marks)
        {
            const float a = angleFor (vuToPosition ((float) mark));
            const bool major = mark == -20 || mark == -10 || mark == -7 || mark == -5 || mark == -3 || mark == 0 || mark == 3;
            g.setColour (mark > 0 ? red : ink);
            g.drawLine ({ pointAt (a, arcR), pointAt (a, arcR + gh * (major ? 0.085f : 0.055f)) }, juce::jmax (1.0f, gh * (major ? 0.013f : 0.009f)));
            g.drawText ((mark > 0 ? "+" : "") + juce::String (std::abs (mark)),
                        juce::Rectangle<float> (numH * 2.4f, numH * 1.2f).withCentre (pointAt (a, arcR + gh * 0.155f)), juce::Justification::centred);
        }
        for (int minor = -19; minor < -10; ++minor)
        {
            const float a = angleFor (vuToPosition ((float) minor));
            g.setColour (ink.withAlpha (0.7f));
            g.drawLine ({ pointAt (a, arcR), pointAt (a, arcR + gh * 0.03f) }, 1.0f);
        }

        // Percentage sub-scale (0..100 % of 0 VU), small, under the main arc
        {
            const float pr = arcR - gh * 0.07f;
            const float zeroPos = vuToPosition (0.0f);
            juce::Path pArc;
            pArc.addCentredArc (pivot.x, pivot.y, pr, pr, 0.0f, angleFor (0.0f), angleFor (zeroPos), true);
            g.setColour (ink.withAlpha (0.75f));
            g.strokePath (pArc, juce::PathStrokeType (juce::jmax (0.8f, lw * 0.6f)));
            g.setFont (serif (gh * 0.058f));
            for (int pct = 0; pct <= 100; pct += 20)
            {
                const float a = angleFor (zeroPos * (float) pct / 100.0f);
                g.drawLine ({ pointAt (a, pr), pointAt (a, pr - gh * 0.025f) }, juce::jmax (0.8f, lw * 0.6f));
                if (pct % 50 == 0)
                    g.drawText (juce::String (pct), juce::Rectangle<float> (gh * 0.16f, gh * 0.07f).withCentre (pointAt (a, pr - gh * 0.065f)),
                                juce::Justification::centred);
            }
        }

        // Legends
        g.setColour (ink);
        g.setFont (serif (gh * 0.17f, true));
        g.drawText ("VU", juce::Rectangle<float> (glass.getX(), glass.getY() + gh * 0.52f, glass.getWidth(), gh * 0.2f), juce::Justification::centred);
        auto legend = glass.reduced (gh * 0.07f, gh * 0.06f);
        g.setFont (serif (gh * 0.075f));
        g.drawText (channelIndex == 0 ? "LEFT" : "RIGHT", legend.removeFromTop (gh * 0.09f), juce::Justification::topLeft);
        g.setFont (serif (gh * 0.05f));
        g.setColour (ink.withAlpha (0.75f));
        g.drawText ("0 VU = " + juce::String (lineUp, 1) + " dBu", legend.removeFromTop (gh * 0.065f), juce::Justification::topLeft);
        g.drawText (juce::String (ref, 1) + " dBFS", legend.removeFromTop (gh * 0.065f), juce::Justification::topLeft);

        // Clip lamp: a small red jewel
        {
            const bool lit = juce::Time::getMillisecondCounterHiRes() < clipUntilMs;
            const float s = gh * 0.085f;
            auto lamp = juce::Rectangle<float> (s, s).withPosition (glass.getRight() - s * 1.9f, glass.getY() + s * 0.7f);
            g.setColour (juce::Colour (0xff2a0c0a));
            g.fillEllipse (lamp.expanded (s * 0.18f));
            juce::ColourGradient jewel (lit ? juce::Colour (0xffff8a70) : juce::Colour (0xff8a2a22), lamp.getX() + s * 0.35f, lamp.getY() + s * 0.3f,
                                        lit ? juce::Colour (0xffd01810) : juce::Colour (0xff3e0e0b), lamp.getRight(), lamp.getBottom(), true);
            g.setGradientFill (jewel);
            g.fillEllipse (lamp);
            if (lit)
            {
                g.setColour (juce::Colour (0x40ff3020));
                g.fillEllipse (lamp.expanded (s * 0.7f));
            }
            g.setColour (ink);
            g.setFont (serif (s * 0.85f));
            g.drawText ("PEAK", lamp.withX (lamp.getX() - s * 2.9f).withWidth (s * 2.6f), juce::Justification::centredRight);
        }

        // ---- needle with cast shadow ------------------------------------------------
        const float a = angleFor (m.active ? vuToPosition (vu) : -0.03f);
        const auto tip = pointAt (a, radius * 0.95f);
        const auto base = pointAt (a, radius * 0.18f);
        auto needlePath = [&] (juce::Point<float> offset)
        {
            // tapered: wider at the base, fine at the tip
            const juce::Point<float> dir ((tip - base) / tip.getDistanceFrom (base));
            const juce::Point<float> perp (-dir.y, dir.x);
            const float wBase = gh * 0.012f, wTip = gh * 0.003f;
            juce::Path p;
            p.startNewSubPath (base + perp * wBase + offset);
            p.lineTo (tip + perp * wTip + offset);
            p.lineTo (tip - perp * wTip + offset);
            p.lineTo (base - perp * wBase + offset);
            p.closeSubPath();
            return p;
        };
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.fillPath (needlePath ({ gh * 0.035f, gh * 0.025f }));
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.fillPath (needlePath ({ gh * 0.025f, gh * 0.018f }));
        g.setColour (juce::Colour (0xff141210));
        g.fillPath (needlePath ({}));

        // ---- pivot cover (dark dome at the bottom of the window) ------------------
        const float coverR = gh * 0.62f; // dome shows ~20 % of the face height
        juce::ColourGradient dome (juce::Colour (0xff3a332a), pivot.x, pivot.y - coverR,
                                   juce::Colour (0xff0e0c0a), pivot.x, pivot.y, false);
        g.setGradientFill (dome);
        g.fillEllipse (juce::Rectangle<float> (coverR * 2.0f, coverR * 2.0f).withCentre (pivot));
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawEllipse (juce::Rectangle<float> (coverR * 2.0f, coverR * 2.0f).withCentre (pivot), 1.0f);

        // ---- glass: inner shadow at the top, curved reflection --------------------
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.38f), 0, glass.getY(),
                                                 juce::Colours::transparentBlack, 0, glass.getY() + gh * 0.16f, false));
        g.fillRect (glass.withHeight (gh * 0.16f));
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.25f), glass.getX(), 0,
                                                 juce::Colours::transparentBlack, glass.getX() + gh * 0.1f, 0, false));
        g.fillRect (glass.withWidth (gh * 0.1f));

        juce::Path reflection;
        reflection.startNewSubPath (glass.getX(), glass.getY());
        reflection.lineTo (glass.getX() + glass.getWidth() * 0.62f, glass.getY());
        reflection.quadraticTo (glass.getX() + glass.getWidth() * 0.35f, glass.getY() + gh * 0.28f,
                                glass.getX(), glass.getY() + gh * 0.55f);
        reflection.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.20f), glass.getX(), glass.getY(),
                                                 juce::Colours::white.withAlpha (0.0f), glass.getX() + glass.getWidth() * 0.35f, glass.getY() + gh * 0.35f, false));
        g.fillPath (reflection);
    }

    // ---- read-outs under the meter ------------------------------------------------
    const float vuMax = dsp::gainToDb (m.vuMax[(size_t) channelIndex]) - ref;
    auto row = readout.reduced (0, readout.getHeight() * 0.08f);
    auto left = row.removeFromLeft (row.getWidth() * 0.55f);
    auto fmt = [] (float v) { return v < -40.0f ? juce::String::fromUTF8 ("\xe2\x80\x93.\xe2\x80\x93") : (v > 0 ? "+" : "") + juce::String (v, 1); };

    g.setColour (vu > 0.0f ? colours::over : colours::text);
    drawFittedText (g, fmt (vu), left.removeFromLeft (left.getWidth() * 0.7f), juce::Justification::centredRight, readoutH, true, true);
    g.setColour (colours::textDim);
    drawFittedText (g, "VU", left.withTrimmedLeft (ui.px (5.0f)), juce::Justification::centredLeft, readoutH * 0.45f, true);

    g.setColour (colours::textDim);
    drawFittedText (g, "MAX", row.removeFromLeft (row.getWidth() * 0.3f), juce::Justification::centredRight, readoutH * 0.42f, true);
    g.setColour (vuMax > 0.0f ? colours::over : colours::fill);
    drawFittedText (g, fmt (vuMax), row.withTrimmedLeft (ui.px (6.0f)), juce::Justification::centredLeft, readoutH * 0.8f, true, true);
}
} // namespace lumetra::ui
