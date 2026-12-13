// Close-up regional terrain patch shader (interior tiles strictly inside region_edge):
// Identical shading to region.gdshader, compiled without `discard` so Early-Z and
// hardware depth-only Z-prepass / shadow-cascade passes stay active.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define NO_REGION_CUT
#include "res://assets/shaders/region_body.gdshaderinc"
