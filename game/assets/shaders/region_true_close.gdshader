// Close-up regional terrain patch shader (interior tiles within painted range, >15 km, True colour only):
// Compiled without `discard`, data overlays, far triplanar land shading, or ultra-close detail for
// lower VGPR pressure and higher GPU wave occupancy at regional, homeland, and close-up zooms.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define NO_REGION_CUT
#define TRUE_COLOUR_ONLY
#define CLOSE_PAINTED_ONLY
#define NO_ULTRA_CLOSE
#include "res://assets/shaders/region_body.gdshaderinc"
