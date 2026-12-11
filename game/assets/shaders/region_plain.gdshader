// The regional terrain patch on the Low graphics preset: the ground as it was
// shaded before A Richer Landscape (no ground kinds, no grass, snow or river
// detail), compiled without those paths so they cost nothing. RegionView
// picks this or region.gdshader by GraphicsQuality's preset.
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define PLAIN_GROUND
#include "res://assets/shaders/region_body.gdshaderinc"
