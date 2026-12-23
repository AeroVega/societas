// The glow of hot vapour and dust round the forming planet: a card behind it, facing the camera.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;
#include "res://assets/shaders/opening/primordial.gdshaderinc"
uniform float body_radius = 0.0;
uniform float amount = 0.0;
uniform float turn = 0.0;
varying vec2 v_uv;

void vertex() {
	vec4 mid = VIEW_MATRIX * vec4(0.0, 0.0, 0.0, 1.0);
	// The edge of a ball seen from close by stands out wider than its radius.
	float d = max(-mid.z, body_radius * 1.05);
	float rim = body_radius / sqrt(max(1.0 - body_radius * body_radius / (d * d), 0.05));
	v_uv = VERTEX.xy * 8.0;                  // in rims
	mid.xy += VERTEX.xy * 8.0 * rim;
	VERTEX = mid.xyz;
}

void fragment() {
	float r = length(v_uv);
	float a = atan(v_uv.y, v_uv.x);
	float torn = texture(cosmic, vec2(a / TAU * 2.0, r * 0.10 - turn * 0.004)).r;
	float o = max(r - 1.0, 0.0);
	float g = 0.80 * exp(-o * 9.0) + 0.30 * exp(-o * 2.4) * (0.45 + 0.9 * torn) + 0.07 * exp(-o * 0.9);
	g *= smoothstep(4.0, 2.6, r) * smoothstep(0.90, 1.0, r);
	ALBEDO = mix(vec3(1.0, 0.26, 0.05), vec3(1.0, 0.55, 0.22), exp(-o * 6.0)) * g * amount;
}
