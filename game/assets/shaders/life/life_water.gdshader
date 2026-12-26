// Water seen from above in a close view (scripts/life/life_scene.gd): a sea that runs up its beach and
// back, a river going by, a hole that dries. The ground under it is read from a picture of its height, so
// that the water thins to nothing where it ends and breaks into foam where it is thin.
shader_type spatial;
render_mode blend_mix, depth_draw_always, cull_disabled, specular_schlick_ggx;
#include "res://assets/shaders/life/life_light.gdshaderinc"
#include "res://assets/shaders/life/life_wash.gdshaderinc"

uniform vec3 shallow : source_color = vec3(0.20, 0.42, 0.40);
uniform vec3 deep_water : source_color = vec3(0.03, 0.13, 0.17);
uniform float clear_m = 0.6;            // how deep one sees into it
uniform float wave_m = 0.25;            // how long its ripples are
uniform float chop = 1.0;               // how steep
uniform vec2 flows = vec2(0.0);         // which way and how fast (metres a second)
uniform float foam = 1.0;
uniform float bank = 0.0;               // how high what stands round it reaches, as it is mirrored: a slope
uniform vec3 bank_colour : source_color = vec3(0.09, 0.12, 0.05);
uniform vec3 foam_colour : source_color = vec3(0.90, 0.95, 0.96);

varying vec3 v_at;

// The walls between bubbles run together: how near one is, 0 to 1.
float lace_at(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	float a = 9.0, b = 9.0;
	for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) {
		vec2 c = vec2(float(x), float(y));
		vec2 h = fract(sin(vec2(dot(i + c, vec2(127.1, 311.7)), dot(i + c, vec2(269.5, 183.3)))) * 43758.5453);
		float d = length(c + 0.5 + 0.42 * sin(6.2832 * h + u_planet_time * 0.5) - f);
		if (d < a) { b = a; a = d; } else if (d < b) b = d;
	}
	return 1.0 - smoothstep(0.0, 0.42, b - a);
}

void vertex() {
	vec3 at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	at.y = water_at(at.xz);
	v_at = at;
	VERTEX = (inverse(MODEL_MATRIX) * vec4(at, 1.0)).xyz;
}

void fragment() {
	vec2 p = v_at.xz - flows * u_planet_time;
	float t = u_planet_time;
	float away = length(VERTEX);
	float depth = v_at.y - ground_at(v_at.xz);
	if (depth < 0.0) discard;
	float still = smoothstep(0.0, clear_m * 0.35, depth);
	vec2 q = p / wave_m;
	vec3 a = texture(cosmic, q * 0.052 + vec2(t * 0.021, t * 0.013)).rgb;
	vec3 b = texture(cosmic, q * 0.131 - vec2(t * 0.017, -t * 0.026)).rgb;
	vec3 c = texture(cosmic, q * 0.0113 + vec2(-t * 0.004, t * 0.006)).rgb;
	vec2 slope = (a.rg - 0.5) * 0.55 + (b.gb - 0.5) * 0.40 + (c.rb - 0.5) * 0.7;
	slope *= chop * mix(0.35, 1.0, still) * mix(1.0, 0.35, smoothstep(12.0 * wave_m, 160.0 * wave_m, away));
	float crest = 0.0;
	if (swell > 0.0) {
		vec2 e = vec2(0.03, 0.0);
		crest = crest_at(v_at.xz);
		slope += vec2(crest_at(v_at.xz + e.xy) - crest, crest_at(v_at.xz + e.yx) - crest) * swell / 0.03;
	}
	vec3 n = normalize(vec3(-slope.x, 1.0, -slope.y));
	vec3 ray = (INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz;
	float grazing = 1.0 - clamp(dot(-normalize(ray), n), 0.0, 1.0);
	float mirror = 0.02 + 0.98 * pow(grazing, 5.0);
	float seen = 1.0 - exp(-depth / clear_m * 2.2);
	vec3 col = mix(shallow, deep_water, smoothstep(0.1, 1.6, depth / clear_m));
	// Foam: a line where the water ends, lace behind it, and what the breaking crest leaves.
	float out_to = dot(v_at.xz, wash_from) - wash_edge;
	vec2 torn = (a.rg - 0.5) * 0.30 + (c.rg - 0.5) * 0.8;
	float near = 1.0 - smoothstep(2.0, 9.0, away);
	float lace = mix(0.55, max(lace_at(p * 4.6 + torn * 2.0), 0.75 * lace_at(p * 12.0 + torn * 4.0)), near);
	float thick = 0.95 * exp(-depth / (0.004 + 0.018 * wash_high));
	thick += 0.62 * wash_rush(v_at.xz) * smoothstep(0.12 + 1.3 * wash_high, 0.0, depth) * smoothstep(0.35, 0.65, a.b * 0.5 + c.g * 0.6);
	thick += step(0.0001, swell) * (1.1 * crest * (1.0 - smoothstep(0.15, 0.95, out_to / swell_m)) + 0.30 * (1.0 - smoothstep(0.0, 1.3, out_to / swell_m)) * smoothstep(0.40, 0.70, c.r + 0.3 * b.g));
	float white = smoothstep(1.0 - thick, 1.35 - thick, lace) * clamp(thick * 2.0, 0.0, 1.0) * clamp(foam, 0.0, 1.0);
	col = mix(col, foam_colour, white);
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = col;
	ROUGHNESS = mix(0.045, 0.7, white);
	SPECULAR = 0.5;
	if (bank > 0.0) {
		vec3 up = reflect(normalize(ray), n);
		float side = atan(up.x, -up.z);
		float top = bank * (0.55 + 0.9 * texture(cosmic, vec2(side * 0.33, 0.21)).r + 0.25 * texture(cosmic, vec2(side * 2.1, 0.63)).g);
		float shows = (1.0 - smoothstep(top * 0.90, top * 1.10, up.y / max(length(up.xz), 1e-4))) * (1.0 - white);
		SPECULAR = 0.5 * (1.0 - shows);
		EMISSION = bank_colour * mirror * shows * (0.6 + 0.8 * texture(cosmic, vec2(side * 3.0, up.y * 2.0)).b);
	}
	ALPHA = clamp(max(max(seen, mirror), white) + 0.06, 0.0, 1.0) * smoothstep(0.0, 0.002, depth);
	FOG = veil(away, v_at, ray);
}
