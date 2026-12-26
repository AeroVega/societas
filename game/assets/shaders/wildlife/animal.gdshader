// The ordinary animals (scripts/wildlife/wildlife_view.gd; models by assets/art/src/wildlife.py). A model is
// one mesh; its bones' poses are rows of a picture, so a whole herd is one draw call and each animal keeps
// its own step. Colour is painted square-rooted; alpha 0 is bare skin or scales, 0.5 hair or feather, 1 horn,
// hoof, beak, shell and eye. UV.x is how strongly the species' pattern shows, UV.y how long the hair is.
// The pattern is worked out where a point stands at rest, so it moves with the skin.
//
// INSTANCE_CUSTOM (sim/bindings/sim_wildlife.cpp):
//   x, y  the row of the pose it is in, and of the pose it is leaving, each with the way to the next as a fraction
//   z     how much of the pose it is leaving remains
//   w     its own seed (integer part, 0..255) and how much of it is drawn (fraction); below zero, the other
//         half of the dots, so two levels of detail change over without a jump
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/air.gdshaderinc"

global uniform vec3 u_world_origin;

uniform sampler2D poses : filter_nearest, repeat_disable;
uniform int pattern = 0;       // 0 none, 1 spots, 2 stripes, 3 net, 4 patches, 5 scales, 6 bars
uniform vec3 pat_col = vec3(0.05);
uniform float pat_scale = 1.0;
uniform vec3 water_tint = vec3(0.10, 0.20, 0.21);
uniform float in_water = 0.0;            // 1: seen through the surface

varying vec3 v_rest;
varying vec3 v_nws;
varying vec3 v_up;
varying flat vec2 v_own;       // its seed 0..1, and how much of it is drawn
varying flat vec4 v_coat;      // tint, and which markings
varying vec2 v_hair;           // pattern strength, hair length

const float FRAMES = 24.0;

float h11(float p) { return fract(sin(p * 91.3458) * 47453.5453); }
float h31(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
float noise3(vec3 p) {
	vec3 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(h31(i), h31(i + vec3(1, 0, 0)), f.x), mix(h31(i + vec3(0, 1, 0)), h31(i + vec3(1, 1, 0)), f.x), f.y),
			mix(mix(h31(i + vec3(0, 0, 1)), h31(i + vec3(1, 0, 1)), f.x), mix(h31(i + vec3(0, 1, 1)), h31(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

mat4 bone_at(int b, int row) {
	vec4 r0 = texelFetch(poses, ivec2(b * 3, row), 0);
	vec4 r1 = texelFetch(poses, ivec2(b * 3 + 1, row), 0);
	vec4 r2 = texelFetch(poses, ivec2(b * 3 + 2, row), 0);
	return transpose(mat4(r0, r1, r2, vec4(0.0, 0.0, 0.0, 1.0)));
}

mat4 skin(ivec4 b, vec4 w, float at) {
	float whole = floor(at);
	float clip = floor(whole / FRAMES) * FRAMES;
	int r0 = int(whole);
	int r1 = int(clip + mod(whole - clip + 1.0, FRAMES));
	mat4 m0 = bone_at(b.x, r0) * w.x, m1 = bone_at(b.x, r1) * w.x;
	if (w.y > 0.0) { m0 += bone_at(b.y, r0) * w.y; m1 += bone_at(b.y, r1) * w.y; }
	if (w.z > 0.0) { m0 += bone_at(b.z, r0) * w.z; m1 += bone_at(b.z, r1) * w.z; }
	if (w.w > 0.0) { m0 += bone_at(b.w, r0) * w.w; m1 += bone_at(b.w, r1) * w.w; }
	float f = at - whole;
	return m0 * (1.0 - f) + m1 * f;
}

void vertex() {
	vec4 own = INSTANCE_CUSTOM;
	ivec4 b = ivec4(round(CUSTOM0 * 255.0));
	vec4 w = CUSTOM1 / max(dot(CUSTOM1, vec4(1.0)), 1e-3);
	mat4 m = skin(b, w, own.x);
	if (own.z > 0.004) m = m * (1.0 - own.z) + skin(b, w, own.y) * own.z;
	v_rest = VERTEX;
	VERTEX = (m * vec4(VERTEX, 1.0)).xyz;
	NORMAL = normalize(mat3(m) * NORMAL + vec3(0.0, 1e-6, 0.0));
	float seed = floor(abs(own.w));
	v_own = vec2(seed / 255.0, sign(own.w) * fract(abs(own.w)));
	float a = h11(seed + 1.7), c = h11(seed + 9.1);
	v_coat = vec4(vec3(mix(0.80, 1.20, a)) * mix(vec3(0.95, 0.99, 1.05), vec3(1.05, 1.0, 0.93), c), h11(seed + 23.0));
	v_hair = UV;
	vec3 origin = MODEL_MATRIX[3].xyz;
	v_up = normalize(origin + u_world_origin);
	v_nws = normalize(mat3(MODEL_MATRIX) * NORMAL);
}

// How much of the marking colour a point takes.
float marked(vec3 p, float which) {
	vec3 q = p * pat_scale;
	if (pattern == 1) {                    // spots: a jittered lattice of blots, some of them rings
		vec3 s = q * 9.0 + which * 17.0;
		vec3 c = floor(s);
		float best = 9.0, who = 0.0;
		for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) {
			vec3 o = c + vec3(float(i), float(j), float(k));
			float h = h31(o);
			vec3 at = o + 0.5 + 0.55 * (vec3(h, fract(h * 17.3), fract(h * 71.9)) - 0.5);
			float d = length(s - at);
			if (d < best) { best = d; who = h; }
		}
		float ring = smoothstep(0.10, 0.20, best) + 0.25;
		return smoothstep(0.46, 0.36, best + 0.10 * noise3(s * 2.0)) * mix(1.0, min(ring, 1.0), step(0.45, who));
	}
	if (pattern == 2) {                    // stripes over the hind parts and the legs
		float along = q.z * 7.0 + 2.2 * noise3(q * 2.2 + which) + q.y * 1.2;
		float reach = max(smoothstep(-0.10, 0.45, q.z), smoothstep(0.55, 0.35, q.y));
		return smoothstep(0.62, 0.86, 0.5 + 0.5 * sin(along * 6.2832)) * reach * 0.85;
	}
	if (pattern == 3) {                    // a pale net over dark plates
		vec3 s = q * 5.6 + which * 7.0;
		vec3 c = floor(s);
		float d1 = 9.0, d2 = 9.0;
		for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) {
			vec3 o = c + vec3(float(i), float(j), float(k));
			float h = h31(o);
			float d = length(s - o - 0.5 - 0.8 * (vec3(h, fract(h * 17.3), fract(h * 71.9)) - 0.5));
			if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) { d2 = d; }
		}
		return smoothstep(0.07, 0.17, d2 - d1);
	}
	if (pattern == 4) {                    // a few great patches, each animal its own, and many with none
		float much = mix(0.72, 0.44, which);
		return smoothstep(much, much + 0.045, noise3(q * 3.1 / max(pat_scale, 0.01) * pat_scale + which * 57.0) * 0.8 + 0.2 * noise3(q * 9.0 + which * 31.0));
	}
	if (pattern == 5) {                    // scales in rows
		vec2 s = vec2(q.z, q.y) * 46.0;
		s.x += 0.5 * mod(floor(s.y), 2.0);
		float edge = length(fract(s) - vec2(0.5, 0.1));
		return 0.55 * smoothstep(0.45, 0.85, edge) + 0.4 * smoothstep(0.55, 0.75, noise3(q * 6.0 + which * 9.0));
	}
	if (pattern == 6) {                    // fine bars, as on feathers
		return 0.55 * smoothstep(0.35, 0.75, 0.5 + 0.5 * sin((q.z * 17.0 + 0.9 * noise3(q * 9.0)) * 6.2832)) * smoothstep(0.35, 0.6, noise3(q * 5.0 + 3.0));
	}
	return 0.0;
}

void fragment() {
	// Dots that thin out: far animals, those just come, and one level of detail giving way to the next.
	float shown = abs(v_own.y) * 1.02;
	if (shown < 0.985) {
		float dot_at = fract(52.9829189 * fract(dot(floor(FRAGCOORD.xy), vec2(0.06711056, 0.00583715))));
		if (v_own.y >= 0.0 ? dot_at > shown : dot_at < 1.0 - shown) discard;
	}
	vec3 col = COLOR.rgb * COLOR.rgb;
	float hair = 1.0 - smoothstep(0.0, 0.3, abs(COLOR.a - 0.5));
	float hard = smoothstep(0.75, 1.0, COLOR.a);
	float px = length(fwidth(v_rest)) * pat_scale;
	if (pattern > 0 && v_hair.x > 0.02) {
		float m = marked(v_rest, v_coat.w) * v_hair.x;
		col = mix(col, pat_col * (0.8 + 0.4 * v_coat.w), m * (1.0 - smoothstep(0.10, 0.30, px) * 0.55));
	}
	col *= mix(vec3(1.0), v_coat.rgb, 1.0 - 0.7 * hard);
	// The hair's own streaks, close to.
	float near = 1.0 - smoothstep(0.010, 0.05, px);
	if (near > 0.0) {
		float streak = noise3(v_rest * pat_scale * vec3(70.0, 46.0, 14.0));
		float lock = noise3(v_rest * pat_scale * vec3(17.0, 12.0, 6.0));
		col *= mix(1.0, 0.66 + 0.36 * streak + 0.32 * lock, near * mix(0.35, 0.9, hair) * (0.5 + 0.5 * v_hair.y) * (1.0 - hard));
	}
	col = col / (1.0 + 0.55 * max(max(col.r, col.g), col.b) * max(max(col.r, col.g), col.b));   // white hair and feathers keep their shape in full sun
	vec3 nws = normalize(FRONT_FACING ? v_nws : -v_nws);
	NORMAL = normalize((VIEW_MATRIX * vec4(nws, 0.0)).xyz);
	vec3 sun = normalize(sun_dir);
	float sun_h = dot(v_up, sun);
	float day = mix(1.0, smoothstep(-0.12, 0.16, sun_h), day_night);
	float night = (1.0 - day) * day_night;
	float up_face = dot(nws, v_up);
	vec3 emit = col * mix(vec3(0.34, 0.29, 0.23), vec3(0.50, 0.50, 0.53), 0.5 + 0.5 * up_face) * day;   // the sky above and the ground's light below
	if (night > 0.001) emit += (col * night_level * 0.35 + air_moonlight(col, up_face)) * night;
	float rim = pow(1.0 - clamp(dot(nws, -CAMERA_DIRECTION_WORLD), 0.0, 1.0), 3.0);
	emit += col * vec3(1.0, 0.86, 0.62) * rim * smoothstep(-0.1, 0.5, dot(nws, sun)) * 0.35 * day * hair;
	float up_yet = mix(1.0, smoothstep(-0.05, 0.03, sun_h), day_night * u_air_on);
	ALBEDO = col * step(0.5, day_night) * up_yet;
	if (day_night < 0.5) emit = col;
	ROUGHNESS = mix(mix(0.62, 0.86, hair), 0.35, hard);
	SPECULAR = mix(0.16, 0.4, hard) * up_yet;
	EMISSION = emit * (1.0 - 0.35 * u_air_mood.y * u_air_on * day);
	if (in_water > 0.5) {
		EMISSION = mix(EMISSION + 0.0, water_tint * (0.25 + 0.75 * day) * 0.35, 0.45);
		ALBEDO *= 0.55;
		SPECULAR = 0.0;
		ROUGHNESS = 1.0;
	}
}
