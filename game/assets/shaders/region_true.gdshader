// Close-up regional terrain patch shader (True colour only, no data overlays):
// Identical shading to region.gdshader for overlay == 0, with overlay branches
// stripped at compile time to reduce VGPR register pressure and varying count.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define TRUE_COLOUR_ONLY
#include "res://assets/shaders/region_body.gdshaderinc"
