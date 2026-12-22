// Close-up regional terrain patch shader (interior tiles, True colour only):
// Compiled without `discard` and without data overlay branches for Early-Z,
// hardware depth-only passes, and lower VGPR pressure.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define NO_REGION_CUT
#define TRUE_COLOUR_ONLY
#define NO_ULTRA_CLOSE
#include "res://assets/shaders/region_body.gdshaderinc"
