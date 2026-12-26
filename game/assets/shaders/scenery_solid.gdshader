// Solid scenery and settlement models (buildings, roads, stones, boats, town actors):
// Identical shading to scenery.gdshader, compiled without `discard` so Vulkan Early-Z,
// Hi-Z, and hardware depth-only prepass / directional shadow passes stay active.
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;

#define SOLID_MODEL
#include "res://assets/shaders/scenery_body.gdshaderinc"
