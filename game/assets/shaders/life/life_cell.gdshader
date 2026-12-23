// A living cell, light coming through it: a bright skin, cloudy within, the thread of its heredity a paler
// knot. The two halves of a dividing one draw apart by `split` along x.
shader_type spatial;
render_mode unshaded, blend_mix, cull_back, depth_draw_opaque;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform vec3 skin : source_color = vec3(0.55, 0.92, 0.72);
uniform vec3 within : source_color = vec3(0.05, 0.32, 0.22);
uniform vec3 knot : source_color = vec3(0.90, 1.0, 0.70);
instance uniform float split = 0.0;
instance uniform float own = 0.0;
instance uniform float shown = 1.0;

varying vec3 v_own;
varying float v_half;    // how far out in its own half; under 0 it is still inside the other

void vertex() {
	v_own = VERTEX;
	v_half = abs(VERTEX.x) + min(split, 0.0);
	VERTEX.x += sign(VERTEX.x) * split * (split < 0.0 ? 1.0 : smoothstep(0.0, 0.12, abs(VERTEX.x)));
	VERTEX += NORMAL * 0.012 * sin(u_planet_time * 1.4 + VERTEX.y * 5.0 + own * 30.0);
}

void fragment() {
	if (v_half < 0.0) discard;
	float face = clamp(dot(NORMAL, VIEW), 0.0, 1.0);
	float edge = pow(1.0 - face, 2.4);
	vec2 q = v_own.xy * 0.42 + v_own.z * 0.31 + own * 7.0;
	vec3 cloud = texture(cosmic, q + vec2(u_planet_time * 0.004, 0.0)).rgb;
	vec3 fine = texture(cosmic, q * 3.1 - NORMAL.xy * 0.08).rgb;
	float grain = smoothstep(0.62, 0.92, fine.b);
	float core = smoothstep(0.55, 1.0, face) * smoothstep(0.35, 0.8, cloud.r);
	vec3 col = within * mix(0.6, 1.8, cloud.g) + skin * edge * 1.35 + skin * grain * 0.35 * face + knot * core * 0.42;
	col += knot * pow(face, 40.0) * 0.25;
	float away = length(VERTEX);
	float clear = exp(-max(away - 3.0, 0.0) * 0.13);
	ALBEDO = mix(water * 1.1, col, clear);
	ALPHA = clamp(0.42 + 0.58 * edge + 0.3 * core + 0.2 * grain, 0.0, 1.0) * shown * mix(0.35, 1.0, clear);
}
