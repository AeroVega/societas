// Thin atmosphere rim: an additive fresnel glow on a sphere a little larger
// than the globe, brighter on the day side.
shader_type spatial;
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled;

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform vec3 tint : source_color = vec3(0.35, 0.62, 1.0);
uniform float strength = 0.6;

void fragment() {
	float facing = clamp(dot(NORMAL, VIEW), 0.0, 1.0);
	float fres = pow(1.0 - facing, 6.0);
	vec3 nw = normalize((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz);
	float lit = mix(1.0, smoothstep(-0.35, 0.35, dot(nw, sun_dir)), day_night);
	ALBEDO = tint * fres * strength * (0.15 + 0.85 * lit);
}
