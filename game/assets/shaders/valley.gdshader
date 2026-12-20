shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#define NO_REGION_CUT
#define VALLEY
#include "res://assets/shaders/region_body.gdshaderinc"
