// Non-leafy plant and ground-cover scenery shader (with branch-gap cutout discard):
// Solid structures, rocks, roads and boats use scenery_solid.gdshader / scenery_far.gdshader.
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;

#include "res://assets/shaders/scenery_body.gdshaderinc"
