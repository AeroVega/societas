// A living cell, light coming through it: a bright skin, cloudy within, the thread of its heredity a paler
// knot. The two halves of a dividing one (Cell_Ball) draw apart by `split` along x: under 0 they are one in
// the other, up to 0.13 their waist closes, and beyond that they are two.
shader_type spatial;
render_mode unshaded, blend_mix, cull_back, depth_draw_opaque;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform vec3 skin : source_color = vec3(0.55, 0.92, 0.72);
uniform vec3 within : source_color = vec3(0.05, 0.32, 0.22);
uniform vec3 knot : source_color = vec3(0.90, 1.0, 0.70);
instance uniform float split = 0.0;
instance uniform float own = 0.0;
instance uniform float shown = 1.0;
instance uniform float writhe = 0.0;   // how far a long one bends as it swims, over its own length
instance uniform vec4 hue = vec4(0.0); // another tint for its skin, and how much of it

const vec2 HALF = vec2(0.46, 0.50);    // how long and how thick a half is, and how far out its middle lies
const float MIDDLE = 0.33;             // (assets/art/src/early_life.py microbes)

varying vec3 v_own;
varying float v_half;    // how far out in its own half; under 0 it is still inside the other

void vertex() {
	v_own = VERTEX;
	v_half = abs(VERTEX.x) + min(split, 0.0);
	float side = VERTEX.x < 0.0 ? -1.0 : 1.0;
	if (split > 0.0 && abs(VERTEX.x) < MIDDLE) {
		// Each half is a ball cut off where it meets the other. What there is of it is drawn on round it,
		// until the cut has closed.
		vec2 out_of = vec2(MIDDLE - abs(VERTEX.x), length(VERTEX.yz)) / HALF;
		float was = acos(MIDDLE / HALF.x) + 0.24 * smoothstep(0.03, 0.18, split);   // and what still ties them thins out
		float is = acos(min((MIDDLE + split) / HALF.x, 1.0));
		float a = max(is + (atan(out_of.y, out_of.x) - was) * (1.5708 - is) / (1.5708 - was), 0.0);
		vec2 round_it = vec2(-cos(a), sin(a));
		vec2 across = VERTEX.yz / max(length(VERTEX.yz), 1e-4);
		float far = smoothstep(0.0, 0.06, split);
		VERTEX = mix(VERTEX, vec3(side * (MIDDLE + round_it.x * HALF.x), across * round_it.y * HALF.y), far);
		NORMAL = normalize(mix(NORMAL, vec3(side * round_it.x, across * round_it.y), far));
	}
	VERTEX.x += side * split;
	if (writhe > 0.0) {
		float along = VERTEX.z * 1.35 - u_planet_time * 2.2 + own * 20.0;
		VERTEX.x += writhe * sin(along);
		VERTEX.y += writhe * 0.6 * cos(along * 0.8 + 1.0);
	}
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
	vec3 skin_here = mix(skin, hue.rgb, hue.a);
	vec3 col = within * mix(0.6, 1.8, cloud.g) + skin_here * edge * 1.35 + skin_here * grain * 0.35 * face + knot * core * 0.42;
	col += knot * pow(face, 40.0) * 0.25;
	float away = length(VERTEX);
	float clear = exp(-max(away - 3.0, 0.0) * 0.13);
	ALBEDO = mix(water * 1.1, col, clear);
	ALPHA = clamp(0.42 + 0.58 * edge + 0.3 * core + 0.2 * grain, 0.0, 1.0) * shown * mix(0.35, 1.0, clear);
}
