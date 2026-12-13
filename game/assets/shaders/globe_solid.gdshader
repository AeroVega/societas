// Planetary globe spatial shader without `discard` (Part 1, Planet View, and
// globe tiles outside region_cut): identical visuals, hardware depth-only passes.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define NO_REGION_CUT
#include "res://assets/shaders/globe_body.gdshaderinc"
