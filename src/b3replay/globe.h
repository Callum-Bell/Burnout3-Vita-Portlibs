// fe2 (docs/native-renderer.md): the World Tour globe, CB3Globe2dObject::_Render 0x3B2EE0, rebuilt from a GLOBE event
// (menu1's capture, hud_capture.cpp observe_globe).
#ifndef B3REPLAY_GLOBE_H
#define B3REPLAY_GLOBE_H

#include <cstddef>
#include <cstdint>
#include <vector>

#include "hud.h"

namespace b3replay {

struct GlobeVertex {
    float pos[3];                // B3Im3d's input position (world = viewport 0's camera space for the globe)
    float uv[2];
    std::uint8_t rgba[4];        // the bytes the GS gets (B3Im3d doubles untextured colours, capped 255 / 128)
};

struct GlobeBatch {
    enum Kind : std::uint8_t { kLines, kStrip } kind = kStrip;
    int texture = -1;            // HudGlobe::texture index (0 surface, 1-3 highlight regions 0 / 1 / 2 [order of the
                                 // event: D_01EA460C, ..4618, ..4614], 4 halo), -1 untextured
    bool zwrite = true;          // B3Im3d::SetZWrite (the camera record's ZBUF ZMSK)
    bool cull = false;           // B3Im3d::SetBackfaceCull (_gbBFC: CLIP bit in the packet's GIF tag word) [G effect]
    bool antialias = false;      // B3Im3d::SetLineAntialiasing: PRIM AA1
    std::vector<GlobeVertex> v;  // lines: pairs; strip: strip order
};

// CB3Globe2dObject::Prepare 0x3B55A0's static tables (gmpStaticGlobeData, built once): 33 latitude rows x 65 longitude
// columns; `sphere` = field_0 (unit sphere), `plane` = field_10C20 (the flat map).
struct GlobeGrids {
    float sphere[33 * 65][3];
    float plane[33 * 65][3];
};
const GlobeGrids& globe_grids();

// The B3Im3d batches _Render sends for `g`, in order. `table` (B3NATIVE_GLOBE_TABLE=1 through View::globe_items)
std::vector<GlobeBatch> globe_batches(const HudGlobe& g, bool table = false);

// B3NATIVE_GLOBE_FUSE=1 through View::globe_items: the batches of globe_batches(g, true), in the same order with the
// same vertex bytes, handed to a sink one batch at a time from a small scratch array (no GlobeBatch vectors).
class GlobeSink {
public:
    virtual void batch(GlobeBatch::Kind kind, int texture, bool zwrite, GlobeVertex* v, const int* grid, std::size_t n) = 0;

protected:
    ~GlobeSink() = default;
};
void globe_walk(const HudGlobe& g, GlobeSink& sink);

}  // namespace b3replay

#endif
