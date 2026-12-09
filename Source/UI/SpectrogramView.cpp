#include "SpectrogramView.h"
#include "SpectrumView.h"

using namespace juce::gl;

namespace lumetra::ui
{
namespace
{
    const char* vertexShader = R"(
        attribute vec2 position;
        varying vec2 uv;
        void main()
        {
            uv = position * 0.5 + 0.5;
            gl_Position = vec4 (position, 0.0, 1.0);
        })";

    // t.x = time (0 = oldest, 1 = newest), t.y = frequency (0 = 20 Hz).
    const char* fragmentShader = R"(
        uniform sampler2D tex;
        uniform float offset;
        uniform float vertical;
        varying vec2 uv;
        void main()
        {
            vec2 t = vertical > 0.5 ? vec2 (uv.y, uv.x) : uv;
            gl_FragColor = texture2D (tex, vec2 (fract (t.x + offset), t.y));
        })";
} // namespace

SpectrogramView::SpectrogramView (ViewContext& c)
    : MeterView (c), store (new std::atomic<uint8_t>[(size_t) (columns * rows)])
{
    clearStore();
    columnPixels.resize ((size_t) rows * 4);
    fullPixels.resize ((size_t) (columns * rows) * 4);
}

SpectrogramView::~SpectrogramView() = default;

void SpectrogramView::clearStore() noexcept
{
    for (int i = 0; i < columns * rows; ++i)
        store[(size_t) i].store (0, std::memory_order_relaxed);
    writePos.store (0);
    validColumns.store (0);
}

double SpectrogramView::rowToFrequency (float row) const noexcept
{
    // Must match AnalysisEngine::updateSpectrogramMapping().
    const double fMax = juce::jmin (20000.0, ctx.engine.getSampleRate() * 0.5);
    return 20.0 * std::exp (std::log (fMax / 20.0) * (row + 0.5) / rows);
}

void SpectrogramView::tick()
{
    // Publish our position inside the GL host for the render thread.
    if (glHost != nullptr)
    {
        const auto r = glHost->getLocalArea (this, getLocalBounds());
        glX.store (r.getX()); glY.store (r.getY()); glW.store (r.getWidth()); glH.store (r.getHeight());
        hostH.store (glHost->getHeight());
    }
    glVisible.store (isShowing() && getWidth() > 0 && getHeight() > 0);
    repaint();
}

//==============================================================================
void SpectrogramView::glContextCreated (juce::OpenGLContext& context)
{
    program = std::make_unique<juce::OpenGLShaderProgram> (context);
    bool ok = program->addVertexShader (vertexShader) && program->addFragmentShader (fragmentShader) && program->link();
    if (! ok)
    {
        // Core-profile contexts need GLSL 1.50 syntax.
        program = std::make_unique<juce::OpenGLShaderProgram> (context);
        ok = program->addVertexShader (juce::OpenGLHelpers::translateVertexShaderToV3 (vertexShader))
          && program->addFragmentShader (juce::OpenGLHelpers::translateFragmentShaderToV3 (fragmentShader))
          && program->link();
    }
    if (! ok)
    {
        DBG ("Spectrogram shader failed: " << program->getLastError());
        program.reset();
    }

    const GLfloat quad[] = { -1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f };
    glGenBuffers (1, &vbo);
    glBindBuffer (GL_ARRAY_BUFFER, vbo);
    glBufferData (GL_ARRAY_BUFFER, sizeof (quad), quad, GL_STATIC_DRAW);
    glBindBuffer (GL_ARRAY_BUFFER, 0);

    glGenTextures (1, &texture);
    glBindTexture (GL_TEXTURE_2D, texture);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);         // time axis wraps (ring buffer)
    glTexParameteri (GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei (GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D (GL_TEXTURE_2D, 0, GL_RGBA, columns, rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindTexture (GL_TEXTURE_2D, 0);

    // The magnitude store survives context re-creation: re-upload everything.
    needsFullUpload = true;
    lastMap = -1;
    ctx.engine.getSpectrogramFifo().discardAll(); // stale columns from while the editor was closed
}

void SpectrogramView::glContextClosing()
{
    program.reset();
    if (texture != 0) glDeleteTextures (1, &texture);
    if (vbo != 0) glDeleteBuffers (1, &vbo);
    texture = vbo = 0;
}

void SpectrogramView::rebuildLut()
{
    const float lo = lastMin, hi = juce::jmax (lastMin + 1.0f, lastMax);
    for (int q = 0; q < 256; ++q)
    {
        const float db = dsp::spectrogramDequantise ((uint8_t) q);
        const auto rgb = colourMapLookup ((ColourMap) lastMap, (db - lo) / (hi - lo));
        lut[(size_t) q] = { rgb[0], rgb[1], rgb[2], 255 };
    }
}

void SpectrogramView::renderGL (juce::OpenGLContext& context)
{
    if (texture == 0)
        return;

    // 1. Invalidate history when the engine says so (reset, time-scale change).
    const auto gen = ctx.engine.getSpectrogramGeneration();
    if (gen != lastGeneration)
    {
        lastGeneration = gen;
        clearStore();
        needsFullUpload = true;
    }

    // 2. Colour settings changed -> rebuild LUT and recolour the whole texture.
    const int map = ctx.paramInt (ids::sgColormap);
    const float mn = ctx.param (ids::sgMinDb), mx = ctx.param (ids::sgMaxDb);
    if (map != lastMap || ! juce::approximatelyEqual (mn, lastMin) || ! juce::approximatelyEqual (mx, lastMax))
    {
        lastMap = map; lastMin = mn; lastMax = mx;
        rebuildLut();
        needsFullUpload = true;
    }

    glBindTexture (GL_TEXTURE_2D, texture);
    glPixelStorei (GL_UNPACK_ALIGNMENT, 1);

    // 3. New columns: one glTexSubImage2D per column (ring buffer write).
    auto& fifo = ctx.engine.getSpectrogramFifo();
    int pos = writePos.load();
    for (int n = 0; n < columns; ++n)
    {
        const uint8_t* col = fifo.beginRead();
        if (col == nullptr) break;

        for (int r = 0; r < rows; ++r)
        {
            store[(size_t) (pos * rows + r)].store (col[r], std::memory_order_relaxed);
            std::memcpy (columnPixels.data() + r * 4, lut[col[r]].data(), 4);
        }
        fifo.endRead();

        if (! needsFullUpload)
            glTexSubImage2D (GL_TEXTURE_2D, 0, pos, 0, 1, rows, GL_RGBA, GL_UNSIGNED_BYTE, columnPixels.data());

        pos = (pos + 1) % columns;
        validColumns.store (juce::jmin (columns, validColumns.load() + 1));
    }
    writePos.store (pos);

    if (needsFullUpload)
    {
        for (int c = 0; c < columns; ++c)
            for (int r = 0; r < rows; ++r)
                std::memcpy (fullPixels.data() + ((size_t) r * columns + (size_t) c) * 4,
                             lut[store[(size_t) (c * rows + r)].load (std::memory_order_relaxed)].data(), 4);
        glTexSubImage2D (GL_TEXTURE_2D, 0, 0, 0, columns, rows, GL_RGBA, GL_UNSIGNED_BYTE, fullPixels.data());
        needsFullUpload = false;
    }

    // 4. Draw the quad into our rectangle of the framebuffer.
    if (! glVisible.load() || program == nullptr)
    {
        glBindTexture (GL_TEXTURE_2D, 0);
        return;
    }

    const double scale = context.getRenderingScale();
    const int x = juce::roundToInt (glX.load() * scale);
    const int w = juce::roundToInt (glW.load() * scale);
    const int h = juce::roundToInt (glH.load() * scale);
    const int y = juce::roundToInt (hostH.load() * scale) - juce::roundToInt ((glY.load() + glH.load()) * scale); // GL origin is bottom-left

    GLint previousViewport[4];
    glGetIntegerv (GL_VIEWPORT, previousViewport);
    glViewport (x, y, w, h);
    glEnable (GL_SCISSOR_TEST);
    glScissor (x, y, w, h);
    glDisable (GL_BLEND);

    program->use();
    glActiveTexture (GL_TEXTURE0);
    glBindTexture (GL_TEXTURE_2D, texture);
    juce::OpenGLShaderProgram::Uniform (*program, "tex").set ((GLint) 0);
    juce::OpenGLShaderProgram::Uniform (*program, "offset").set ((GLfloat) pos / (GLfloat) columns);
    juce::OpenGLShaderProgram::Uniform (*program, "vertical").set (ctx.paramInt (ids::sgDirection) == 1 ? 1.0f : 0.0f);

    const auto attrib = (GLuint) juce::OpenGLShaderProgram::Attribute (*program, "position").attributeID;
    glBindBuffer (GL_ARRAY_BUFFER, vbo);
    glVertexAttribPointer (attrib, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray (attrib);
    glDrawArrays (GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray (attrib);

    // Restore the state JUCE's 2D renderer expects.
    glBindBuffer (GL_ARRAY_BUFFER, 0);
    glBindTexture (GL_TEXTURE_2D, 0);
    glUseProgram (0);
    glDisable (GL_SCISSOR_TEST);
    glViewport (previousViewport[0], previousViewport[1], previousViewport[2], previousViewport[3]);
}

//==============================================================================
void SpectrogramView::paint (juce::Graphics& g)
{
    // Transparent: the GL layer below shows through. Only overlays are drawn.
    auto r = getLocalBounds().toFloat();
    const bool vertical = ctx.paramInt (ids::sgDirection) == 1;
    const float labelH = ui().textPx (12.5f);
    const double fMax = juce::jmin (20000.0, ctx.engine.getSampleRate() * 0.5);

    auto freqToPos = [&] (double f) { return (float) (std::log (f / 20.0) / std::log (fMax / 20.0)); };

    g.setFont (font (labelH, true));
    float lastPos = -1.0e6f;
    const float axisLength = vertical ? r.getWidth() : r.getHeight();
    const float minSpacing = vertical ? labelH * 3.0f : labelH * 1.5f;
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        if (f >= fMax) continue;
        const float t = freqToPos (f);
        if ((t * axisLength) - lastPos < minSpacing) continue; // avoid overlapping labels
        lastPos = t * axisLength;
        const auto txt = f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f);
        juce::Rectangle<float> box;
        if (! vertical)
        {
            const float y = r.getBottom() - t * r.getHeight();
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawHorizontalLine (juce::roundToInt (y), r.getX() + labelH * 2.6f, r.getRight());
            box = { r.getX() + 2, y - labelH * 0.6f, labelH * 2.4f, labelH * 1.2f };
        }
        else
        {
            const float x = r.getX() + t * r.getWidth();
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom() - labelH * 1.4f);
            box = { x - labelH * 1.2f, r.getBottom() - labelH * 1.3f, labelH * 2.4f, labelH * 1.2f };
        }
        g.setColour (colours::background.withAlpha (0.6f));
        g.fillRoundedRectangle (box, 2.0f);
        g.setColour (colours::text);
        g.drawText (txt, box, juce::Justification::centred);
    }

    // Time span label
    const float history = ctx.param (ids::sgHistory);
    {
        const auto txt = juce::String (history, 1) + " s";
        auto box = juce::Rectangle<float> (labelH * 4.0f, labelH * 1.3f).withPosition (r.getX() + labelH * 3.0f, r.getY() + 4);
        g.setColour (colours::background.withAlpha (0.6f));
        g.fillRoundedRectangle (box, 2.0f);
        g.setColour (colours::textDim);
        g.drawText (juce::String::fromUTF8 ("\xe2\x86\x90 ") + txt, box, juce::Justification::centred);
    }

    // Hover read-out: frequency, level, note, time.
    if (r.contains (hover))
    {
        const float tf = vertical ? (hover.x - r.getX()) / r.getWidth() : (r.getBottom() - hover.y) / r.getHeight();
        const float tt = vertical ? (r.getBottom() - hover.y) / r.getHeight() : (hover.x - r.getX()) / r.getWidth();
        const int row = juce::jlimit (0, rows - 1, (int) (tf * rows));
        const int colsAgo = juce::jlimit (0, columns - 1, (int) ((1.0f - tt) * columns));
        const int col = ((writePos.load() - 1 - colsAgo) % columns + columns) % columns;
        const double f = rowToFrequency ((float) row);
        const bool valid = colsAgo < validColumns.load();
        const float db = valid ? dsp::spectrogramDequantise (store[(size_t) (col * rows + row)].load (std::memory_order_relaxed)) : dsp::kSilenceDb;

        const juce::String text = SpectrumView::formatFrequency (f) + "   " + formatDb (db) + " dB   " + SpectrumView::noteName (f)
                                + "   -" + juce::String (history * colsAgo / columns, 1) + " s";
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        if (vertical) g.drawVerticalLine (juce::roundToInt (hover.x), r.getY(), r.getBottom());
        else          g.drawHorizontalLine (juce::roundToInt (hover.y), r.getX(), r.getRight());

        const float h = ui().textPx (20.0f);
        const float w = juce::GlyphArrangement::getStringWidth (font (h * 0.72f, true), text) + h;
        auto box = juce::Rectangle<float> (w, h).withPosition (hover.x + ui().px (12.0f), hover.y - h - ui().px (6.0f));
        if (box.getRight() > r.getRight()) box.setX (hover.x - w - ui().px (12.0f));
        if (box.getY() < r.getY()) box.setY (hover.y + ui().px (12.0f));
        g.setColour (colours::background.withAlpha (0.85f));
        g.fillRoundedRectangle (box, ui().px (3.0f));
        g.setColour (colours::text);
        g.setFont (font (h * 0.72f, true));
        g.drawText (text, box, juce::Justification::centred);
    }
}

void SpectrogramView::mouseMove (const juce::MouseEvent& e) { hover = e.position; }
void SpectrogramView::mouseExit (const juce::MouseEvent&)   { hover = { -1, -1 }; }
} // namespace lumetra::ui
