// The forest's middle distance (grove_view.gd): patches of trees, a card each, from where single trees
// stop being placed to where the painted canopy (canopy.gdshaderinc) is as good.
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque, diffuse_burley, shadows_disabled;

#define GROVE
#include "res://assets/shaders/foliage_body.gdshaderinc"
