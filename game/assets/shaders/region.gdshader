// Close-up regional terrain patch shader (Godot 4.7 Forward+):
//   - Seamless triplanar terrain micro-detail & bathymetric ocean matching globe.gdshader
//   - Clean anti-aliased hex contour lines computed directly from CUSTOM1.xyz barycentrics,
//     hugging the exact terrain surface and normal at regional zoom
//   - Grazing DirectionalLight3D soft PCF shadows + subtle aerial perspective haze
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#include "res://assets/shaders/region_body.gdshaderinc"
