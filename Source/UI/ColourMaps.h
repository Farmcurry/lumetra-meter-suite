#pragma once
/*
    ColourMaps.h
    ------------
    Perceptual colour maps for the spectrogram. Magma / Inferno / Viridis use
    published 6th-order polynomial fits of the matplotlib maps (max error ~1 %),
    so no lookup tables have to be shipped.
*/
#include <array>
#include <cstdint>

namespace lumetra::ui
{
enum class ColourMap { magma = 0, inferno, viridis, grayscale };

/** Returns 8-bit RGB for t in [0, 1]. */
std::array<uint8_t, 3> colourMapLookup (ColourMap, float t) noexcept;
} // namespace lumetra::ui
