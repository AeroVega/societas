// A bell that swims by closing itself (assets/art/src/early_sea.py). Light goes through it: only its edges,
// its ribs and its threads are seen. Alpha is how far down a point hangs: it follows that much later.
shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, shadows_disabled, unshaded;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform vec3 tint : source_color = vec3(1.0);
uniform float glow = 1.0;
instance uniform float phase = 0.0;

varying vec3 v_at;
varying vec3 v_n;

// How far shut, 0 to 1: it closes at once and opens slowly.
float shut(float t) {
	float u = fract(t);
	return u < 0.28 ? smoothstep(0.0, 0.28, u) : 1.0 - smoothstep(0.28, 1.0, u);
}

void vertex() {
	float t = u_planet_time * 0.42 + phase - COLOR.a * 0.55;
	float s = shut(t);
	vec3 p = VERTEX;
	float low = smoothstep(0.40, -0.06, p.y);
	p.xz *= 1.0 - 0.30 * s * low;
	p.y += 0.075 * s * (1.0 - low) - 0.03 * s * low;
	if (p.y < -0.06) p.y *= 1.0 + 0.10 * s;
	float loose = COLOR.a * COLOR.a;
	p.xz += loose * 0.16 * vec2(sin(u_planet_time * 0.7 + phase * 9.0 + p.y * 2.6), cos(u_planet_time * 0.6 + phase * 7.0 + p.y * 2.1));
	VERTEX = p;
	v_at = (MODEL_MATRIX * vec4(p, 1.0)).xyz;
	v_n = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	vec3 col = COLOR.rgb * COLOR.rgb * tint;
	vec3 view_n = normalize((VIEW_MATRIX * vec4(v_n, 0.0)).xyz);
	float edge = pow(1.0 - abs(dot(view_n, VIEW)), 1.6);
	float bright = dot(COLOR.rgb, vec3(0.33));
	float threads = step(0.0001, COLOR.a);
	float lit = 0.55 + 0.45 * smoothstep(-0.3, 0.9, v_n.y);
	float a = mix(0.16 + 0.62 * edge + 0.55 * smoothstep(0.80, 0.98, bright), 0.42 + 0.35 * edge, threads);
	vec4 far = veil(length(VERTEX), v_at, vec3(0.0, 0.0, 1.0));
	ALBEDO = mix(col * lit * (1.1 + 1.1 * edge) * glow, far.rgb, far.a);
	ALPHA = clamp(a, 0.0, 1.0) * (1.0 - 0.75 * far.a);
	FOG = vec4(0.0);
}
