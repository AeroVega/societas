// Planetary globe spatial shader (True colour only, no data overlays):
// Identical shading to globe.gdshader for overlay == 0, with overlay branches
// and unused varyings stripped at compile time for higher GPU occupancy.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define TRUE_COLOUR_ONLY
#include "res://assets/shaders/globe_body.gdshaderinc"
