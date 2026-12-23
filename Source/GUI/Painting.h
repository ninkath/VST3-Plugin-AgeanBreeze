#pragma once

#include <cstdint>

/*  Procedural "hand-painted" Mediterranean watercolor for the pedal enclosure.
    Fills an RGB buffer (3 bytes per pixel, row-major). Pure C++ with no JUCE, so it can be
    tested on its own. Deterministic: the same size always gives the same painting.

    Layers, back to front:
      - domain-warped noise swirl mapped through deep teal -> ocean -> turquoise -> seafoam
      - a warm sunlit glow behind the title (gold into coral)
      - coral and golden-yellow paint splashes with darker pooled edges, like watercolor drying
      - marbled flow lines following the swirl (the "waves")
      - sun glints on the water, paper grain, and a soft darkening toward the enclosure edges */
namespace Painting
{
    void paintWatercolor (uint8_t* rgb, int width, int height);
}
