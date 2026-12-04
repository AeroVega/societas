// The atmosphere's rim: an additive glow on a sphere a little larger than
// the globe, brighter on the day side. Its colour and strength follow the
// core's sky reading (globe.gd, set_sky): haze whitens and thickens it, ash
// browns it, thick air reddens it, and ice makes it brighter and whiter.
shader_type spatial;
render_mode unshaded, blend_add, cull_back, depth_draw_never, shadows_disabled;

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform vec3 tint : source_color = vec3(0.35, 0.62, 1.0);
uniform float strength = 0.6;
uniform float thickness = 0.0;  // 0 a thin clear rim, 1 a thick hazy one

void fragment() {
	float facing = clamp(dot(NORMAL, VIEW), 0.0, 1.0);
	vec3 nw = normalize((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz);
	float lit = mix(1.0, smoothstep(-0.35, 0.35, dot(nw, sun_dir)), day_night);
	float f = pow(1.0 - facing, mix(6.0, 2.4, thickness));
	// Fade to nothing at the shell's outer edge, so the rim is a glow, not a glass.
	float outer = smoothstep(0.0, 0.18, facing);
	ALBEDO = tint * f * outer * strength * (0.15 + 0.85 * lit);
}
