// Planetary globe spatial shader (Godot 4.7 Forward+):
//   - World-space triplanar FastNoiseLite terrain + smooth biome/slope blending
//   - Bathymetric Beer-Lambert ocean, animated dual-layer ripples, Fresnel sky
//     reflections, and organic shoreline foam
//   - Physically plausible DirectionalLight3D with soft PCF shadows & GGX glint
//   - Seamless fallback to crisp map-lit data overlays (overlay != 0)
shader_type spatial;
render_mode cull_back, depth_draw_opaque;

#include "res://assets/shaders/globe_body.gdshaderinc"
