// The disc of gas and dust turning round the star, seen at a slant: a flat slab read at several
// heights along each sight line, so its lanes slide over one another as the camera moves. It adds
// its own light and hides what lies behind its dark lanes.
shader_type spatial;
render_mode unshaded, blend_premul_alpha, cull_disabled, depth_draw_never, shadows_disabled;
#include "res://assets/shaders/opening/primordial.gdshaderinc"
uniform mat3 disc_basis = mat3(1.0);   // the disc's axes: x and z in its plane, y its normal
uniform float turn_time = 0.0;
uniform float amount = 1.0;
uniform int layers = 5;
const float THICK = 1.5;
const float CYCLE = 46.0;              // the lanes wind up for this long, then a fresh copy takes over
varying vec3 v_world;

void vertex() {
	v_world = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

vec2 lanes(vec2 q, float r, float a, float h) {
	float rate = 1.35 / pow(max(r, 3.0), 1.5);
	float fine = 0.0, broad = 0.0;
	for (int i = 0; i < 2; ++i) {
		float f = fract(turn_time / CYCLE + 0.5 * float(i));
		float w = 1.0 - abs(2.0 * f - 1.0);
		float b = a + rate * (f - 0.5) * CYCLE + 2.1 * float(i);
		// Drawn out along the orbit, wound in a slow spiral.
		vec2 uv = vec2((b / TAU) * 2.0 + 0.6 * log(r), log(r) * 1.55 + h * 0.05 + 0.37 * float(i));
		broad += w * texture(cosmic, uv * vec2(0.5, 1.0)).r;
		fine += w * (0.6 * texture(cosmic, uv * vec2(1.0, 2.2) + 0.21).g + 0.4 * texture(cosmic, uv * vec2(1.0, 1.3) + 0.55).r);
	}
	return vec2(broad, fine);
}

void fragment() {
	vec3 eye = CAMERA_POSITION_WORLD;
	vec3 dir = normalize(v_world - eye);
	vec3 e = (eye - star_pos) * disc_basis;
	vec3 d = dir * disc_basis;
	vec3 sum = vec3(0.0);
	float veil = 0.0;
	float slant = d.y;
	slant = abs(slant) < 0.012 ? (slant < 0.0 ? -0.012 : 0.012) : slant;
	for (int i = 0; i < layers; ++i) {
		float k = layers > 1 ? float(i) / float(layers - 1) : 0.5;
		float h = (e.y > 0.0 ? 1.0 - 2.0 * k : 2.0 * k - 1.0) * THICK;
		float t = (h - e.y) / slant;
		if (t <= 0.0) continue;
		vec3 p = e + d * t;
		float r = length(p.xz);
		if (r < 2.2 || r > 74.0) continue;
		float flare = 0.35 + 0.65 * smoothstep(3.0, 30.0, r);
		float layer = exp(-abs(h) / (THICK * flare) * 1.6);
		vec2 l = lanes(p.xz, r, atan(p.z, p.x), h);
		float gaps = 0.35 + 0.65 * smoothstep(0.18, 0.55, texture(cosmic, vec2(0.5, log(r) * 0.9)).r);
		float edge = smoothstep(2.2, 5.0, r) * (1.0 - smoothstep(38.0, 74.0, r)) * smoothstep(3.0, 15.0, t);
		float body = smoothstep(0.30, 0.95, l.x) * gaps;
		float dense = body * (0.35 + 1.0 * smoothstep(0.35, 0.95, l.y));
		// Lit from the star: gold close in, ember and then brown farther out.
		float lit = 1.0 / (1.0 + pow(r / 8.5, 2.1));
		vec3 tone = mix(vec3(0.60, 0.17, 0.040), vec3(1.0, 0.47, 0.13), smoothstep(0.02, 0.55, lit));
		tone = mix(tone, vec3(1.0, 0.74, 0.40), smoothstep(0.55, 1.0, lit));
		float forward = 0.75 + 0.9 * pow(max(dot(dir, normalize(star_pos - eye)), 0.0), 10.0);
		float share = layer * edge * 5.0 / float(layers);
		sum += (1.0 - veil) * tone * (0.020 + 1.75 * lit) * dense * dense * forward * share * 0.62;
		veil += (1.0 - veil) * clamp(share * body * (0.10 + 0.22 * l.y), 0.0, 0.8);
	}
	ALBEDO = sum * amount * star_gain;
	ALPHA = clamp(veil * amount, 0.0, 1.0);
}
