// The glass wood's middle distance: a hundred metres of it an instance (grove_view.gd).
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque, diffuse_burley, shadows_disabled;

#define GROVE
#include "res://assets/shaders/glasswood_body.gdshaderinc"
