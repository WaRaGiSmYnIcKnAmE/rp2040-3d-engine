#pragma once
#include "Scene.h"
#include "Defines.h"
#include <cstdint>
#include <cstddef>

class Renderer {
public:
    static constexpr int BandHeight = 16;
    static constexpr int BandCount = (SCREEN_HEIGHT + BandHeight - 1) / BandHeight;
    static constexpr size_t BandPixels = SCREEN_WIDTH * BandHeight;
    static constexpr unsigned MaxVertices = 1024;
    static constexpr unsigned MaxTriangles = 1024;
    struct Stats {
        unsigned transformed = 0, submitted = 0, clipped = 0, culled = 0;
        unsigned triangles = 0, dropped = 0, invalid = 0;
    };
    // Setup once per frame. Subsequent band calls are read-only w.r.t. geometry,
    // allowing independent display DMA / rasterization. No heap allocation.
    static Stats prepare(const Camera& camera, const Scene& scene, bool cullBackfaces = true);
    static void renderBand(int band, uint16_t* color, uint16_t* depth, uint16_t background = 0);
    static int bandRows(int band);
};
