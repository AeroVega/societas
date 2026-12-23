// The pool at the foot of a waterfall: it heaves where the water strikes it, throws foam outward and goes on
// boiling until the river carries it off (scripts/falls_view.gd). The mesh is a disc; VERTEX.xz its place in
// it. Metres as drawn, from the foot, z the way the river goes.
shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, diffuse_lambert_wrap, shadows_disabled;

global uniform float u_planet_time;
uniform sampler2D noise_tex : repeat_enable, filter_linear_mipmap;
uniform vec3 pool_m = vec3(60.0, 60.0, 180.0);   // across, back under the fall, and out down the river
uniform float heave_m = 8.0;
uniform float shown = 1.0;

varying vec2 v_m;
varying float v_out;

// Foam thrown outward: two layers that each swell from the middle, fade, and begin again elsewhere.
float thrown(vec2 m, float size, float every) {
	float sum = 0.0;
	for (int j = 0; j < 2; j++) {
		float beat = u_planet_time / every + 0.5 * float(j);
		float phase = fract(beat);
		vec2 q = m / size * (1.35 - 0.62 * phase) + vec2(0.37, 0.71) * floor(beat) + 0.5 * float(j);
		sum += textureLod(noise_tex, q, 0.0).b * (1.0 - abs(2.0 * phase - 1.0));
	}
	return sum;
}

float height_at(vec2 m, float out_from) {
	float swell = 0.65 * thrown(m, 74.0, 1.7) + 0.35 * thrown(m + 31.0, 27.0, 0.9);
	return heave_m * exp(-3.0 * out_from * out_from) * (smoothstep(0.30, 0.70, swell) * 1.9 - 0.25);
}

void vertex() {
	vec2 p = VERTEX.xz;
	v_out = length(p);
	v_m = vec2(p.x * pool_m.x * (1.0 - 0.25 * max(p.y, 0.0)), p.y * (p.y < 0.0 ? pool_m.y : pool_m.z));
	VERTEX = vec3(v_m.x, 0.9 + height_at(v_m, v_out) * (1.0 - p.x * p.x), v_m.y);
	NORMAL = vec3(0.0, 1.0, 0.0);
}

void fragment() {
	float near = exp(-3.2 * v_out * v_out);
	float big = thrown(v_m, 74.0, 1.7);
	float mid = thrown(v_m + 31.0, 27.0, 0.9);
	float small = thrown(v_m + 7.0, 9.0, 0.55);
	float n = 0.42 * big + 0.36 * mid + 0.22 * small;
	float need = mix(0.56, 0.24, near);
	float foam = smoothstep(need - 0.05, need + 0.12, n);
	float lit = smoothstep(0.34, 0.66, 0.5 * mid + 0.5 * small);
	vec3 milk = mix(vec3(0.028, 0.080, 0.085), vec3(0.090, 0.180, 0.180), near);   // water full of air
	ALBEDO = mix(milk, mix(vec3(0.150, 0.215, 0.235), vec3(0.430, 0.485, 0.525), lit), foam);
	ROUGHNESS = mix(0.35, 0.95, foam);
	SPECULAR = 0.25 * (1.0 - foam);
	vec3 up = normalize((VIEW_MATRIX * MODEL_MATRIX * vec4(0.0, 1.0, 0.0, 0.0)).xyz);
	vec3 across = normalize((VIEW_MATRIX * MODEL_MATRIX * vec4(1.0, 0.0, 0.0, 0.0)).xyz);
	vec3 along = normalize((VIEW_MATRIX * MODEL_MATRIX * vec4(0.0, 0.0, 1.0, 0.0)).xyz);
	NORMAL = normalize(up + across * 2.4 * (mid - 0.5) + along * 2.4 * (small - 0.5));
	float edge = 1.0 - smoothstep(0.55, 1.0, v_out + 0.7 * (n - 0.45));
	ALPHA = clamp(max(foam, 0.75 * near), 0.0, 1.0) * edge * shown;
}
