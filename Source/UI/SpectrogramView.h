#pragma once
/*
    SpectrogramView.h
    -----------------
    Scrolling waterfall (time x log-frequency x colour = magnitude) rendered
    with OpenGL so it stays smooth at 4K:

      * The analysis thread produces 512-row log-frequency columns
        (8-bit absolute dB) into a lock-free FIFO.
      * On the GL thread each new column is written into ONE texel column of a
        1024 x 512 RGBA texture with glTexSubImage2D — a ring buffer. Nothing
        is ever scrolled or copied; the fragment shader just offsets the
        texture coordinate by the write position (GL_REPEAT wrap).
      * The raw dB bytes are kept as well, so changing the colour map or dB
        range recolours the whole history instantly, and the hover read-out can
        show the exact level under the mouse.

    The component itself paints only overlays (axes, hover); the panels and
    editor exclude its bounds from their background painting so the GL layer
    underneath shows through.
*/
#include "ViewContext.h"
#include "ColourMaps.h"
#include <juce_opengl/juce_opengl.h>

namespace lumetra::ui
{
class SpectrogramView : public MeterView
{
public:
    explicit SpectrogramView (ViewContext&);
    ~SpectrogramView() override;

    /** Component the OpenGL context is attached to (the editor). */
    void setGLHost (juce::Component* host) noexcept { glHost = host; }

    void tick() override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    //== OpenGL thread ==========================================================
    void glContextCreated (juce::OpenGLContext&);
    void glContextClosing();
    void renderGL (juce::OpenGLContext&);

private:
    static constexpr int columns = dsp::kSpectrogramColumns;
    static constexpr int rows = dsp::kSpectrogramRows;

    void rebuildLut();
    void clearStore() noexcept;
    double rowToFrequency (float row) const noexcept;

    juce::Component* glHost = nullptr;

    // Shared between GL thread (writer) and message thread (hover reader).
    std::unique_ptr<std::atomic<uint8_t>[]> store;   // [column * rows + row]
    std::atomic<int> writePos { 0 };
    std::atomic<int> validColumns { 0 };

    // Geometry for the GL thread, updated on the message thread.
    std::atomic<int> glX { 0 }, glY { 0 }, glW { 0 }, glH { 0 }, hostH { 0 };
    std::atomic<bool> glVisible { false };

    // ---- GL-thread-only state ---------------------------------------------------
    std::unique_ptr<juce::OpenGLShaderProgram> program;
    unsigned int texture = 0, vbo = 0; // GL object names
    uint32_t lastGeneration = 0xffffffff;
    int lastMap = -1;
    float lastMin = 1.0f, lastMax = 0.0f;
    bool needsFullUpload = true;
    std::array<std::array<uint8_t, 4>, 256> lut {};
    std::vector<uint8_t> columnPixels, fullPixels;

    juce::Point<float> hover { -1, -1 };
};
} // namespace lumetra::ui
