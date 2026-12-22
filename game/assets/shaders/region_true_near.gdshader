// Ultra-close regional terrain patch shader (interior tiles within 15 km of camera, True colour only):
// Includes close surface detail, orchard raymarching, crop relief, mud plates, and close river bars,
// while still compiling out `discard`, data overlays, and far triplanar land shading.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define NO_REGION_CUT
#define TRUE_COLOUR_ONLY
#define CLOSE_PAINTED_ONLY
#include "res://assets/shaders/region_body.gdshaderinc"
