// The people of the place the camera is close to (street_life.gd): the solid scenery's shading, with limbs
// that move (street_folk.gdshaderinc).
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;

#define SOLID_MODEL
#define STREET_FOLK
#include "res://assets/shaders/scenery_body.gdshaderinc"
