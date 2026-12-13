// Low-preset regional terrain patch shader (interior tiles strictly inside region_edge):
// Identical shading to region_plain.gdshader, compiled without `discard`.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define PLAIN_GROUND
#define NO_REGION_CUT
#include "res://assets/shaders/region_body.gdshaderinc"
