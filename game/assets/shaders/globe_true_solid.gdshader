// Planetary globe spatial shader without `discard` (True colour only):
// Identical shading to globe_solid.gdshader for overlay == 0, with overlay
// branches stripped at compile time and hardware depth-only passes active.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define NO_REGION_CUT
#define TRUE_COLOUR_ONLY
#include "res://assets/shaders/globe_body.gdshaderinc"
