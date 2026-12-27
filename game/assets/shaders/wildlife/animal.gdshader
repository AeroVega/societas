// The ordinary animals (scripts/wildlife/wildlife_view.gd; models by assets/art/src/wildlife.py). A model is
// one mesh; its bones' poses are rows of a picture, so a whole herd is one draw call and each animal keeps
// its own step. Colour is painted square-rooted; alpha 0 is bare skin or scales, 0.5 hair or feather, 0.8 horn,
// hoof, beak and shell, 1 wet: eyes and noses. UV.x is how strongly the species' pattern shows, UV.y how long the
// hair is. CUSTOM2 is the way the hair lies, and how much of the open sky the point sees. UV2 counts rows of
// scales or feathers along and round the body; where those lie, UV.y is how plainly they show.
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
uniform int pattern = 0;       // 0 none, 1 spots, 2 stripes, 3 net, 4 patches, 5 scales, 6 bars, 7 rosettes
uniform vec3 pat_col = vec3(0.05);
uniform float pat_scale = 1.0;
uniform int cover = 0;         // what it wears: 0 fur, 1 feathers, 2 scales, 3 a thick bare hide
uniform vec3 water_tint = vec3(0.10, 0.20, 0.21);
uniform float in_water = 0.0;            // 1: seen through the surface

varying vec3 v_rest;
varying vec3 v_nws;
varying vec3 v_up;
varying flat vec2 v_own;       // its seed 0..1, and how much of it is drawn
varying flat vec4 v_coat;      // tint, and which markings
varying vec2 v_hair;           // pattern strength, hair length
varying vec4 v_lie;            // which way the hair lies at rest, and how open the sky is
varying flat float v_unit;     // how long a metre of it is where it stands
varying vec2 v_wrap;           // rows of scales or feathers, along and round

const float FRAMES = 24.0;

float h11(float p) { return fract(sin(p * 91.3458) * 47453.5453); }
// For whole numbers only. (Not a sine: cells must agree on the corners they share, and a sine of a great number is
// rounded one way in one of them and another in the next, which showed as rows of bright dots in the fur.)
float h31(vec3 p) {
	uvec3 q = uvec3(ivec3(p)) * uvec3(1597334673u, 3812015801u, 2798796415u);
	return float((q.x ^ q.y ^ q.z) * 1597334673u) * (1.0 / 4294967295.0);
}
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
	v_lie = vec4(CUSTOM2.xyz * 2.0 - 1.0, CUSTOM2.a);
	v_wrap = UV2;
	v_unit = length(MODEL_MATRIX[0].xyz);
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
	if (pattern == 7) {                    // rosettes: broken rings about a darker middle, small and whole on the legs
		float leg = smoothstep(0.62, 0.42, q.y);
		vec3 s = q * mix(10.5, 17.0, leg) + which * 17.0 + 0.35 * noise3(q * 21.0);
		vec3 c = floor(s);
		float best = 9.0, who = 0.0;
		vec3 off = vec3(0.0);
		for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) {
			vec3 o = c + vec3(float(i), float(j), float(k));
			float h = h31(o);
			vec3 at = o + 0.5 + 0.5 * (vec3(h, fract(h * 17.3), fract(h * 71.9)) - 0.5);
			float d = length(s - at);
			if (d < best) { best = d; who = h; off = s - at; }
		}
		best += 0.13 * (noise3(s * 3.1) - 0.5);
		float broken = smoothstep(0.24, 0.42, noise3(off * 4.5 + who * 40.0));
		float ring = smoothstep(0.24, 0.30, best) * smoothstep(0.47, 0.41, best) * broken;
		float middle = 0.30 * smoothstep(0.34, 0.26, best);
		return mix(max(ring, middle), smoothstep(0.36, 0.30, best), leg);
	}
	return 0.0;
}

// How softly one row comes down to the next: over more of the row the smaller it is on the screen, since the bump
// is read from neighbouring pixels and a step narrower than those comes out as dots.
float step_down(float least) { return clamp(4.0 * fwidth(v_wrap.y), least, 0.5); }

// Rows of rounded feathers or scales, each lying over the next: how far a point is from where the one before it
// ends (x) and to where its own ends (y), both along the row, and its place across its own (z). Worked out from
// the two ends themselves, so that it never jumps, even where one row's count gives way to the next.
vec3 laid(vec2 s, float bend) {
	float row = floor(s.y);
	float here = fract(s.x + 0.5 * mod(row, 2.0)) - 0.5;
	float next = fract(s.x + 0.5 * mod(row + 1.0, 2.0)) - 0.5;
	float ends = row + 1.0 - bend * here * here;
	if (s.y > ends) return vec3(s.y - ends, row + 2.0 - bend * next * next - s.y, next);
	return vec3(s.y - (row - bend * next * next), ends - s.y, here);
}

// Fine relief, close to: how proud the coat stands at a point, 0 to 1. Hair is noise smeared along the way it
// lies; feathers and scales are rows that overlap toward the tail; a thick hide is cracked and folded.
float relief(vec3 p, vec3 lie, float hair, float long_hair, out float shade) {
	shade = 1.0;
	if (cover == 1 && v_wrap.x != 0.0) {
		vec3 at = laid(v_wrap, 1.6);
		float row = min(at.x, 1.0) * smoothstep(0.0, step_down(0.16), at.y);         // (it comes down to the next one, or the bump there is a cliff)
		shade = mix(1.0, 0.86 + 0.20 * row, long_hair);
		float barb = noise3(vec3(at.z * 13.0 + abs(at.z) * 6.0, v_wrap.y * 3.0, 1.0));
		return row * (0.75 + 0.35 * barb) * long_hair;
	}
	if (cover == 2 && v_wrap.x != 0.0) {
		vec3 at = laid(v_wrap, 1.9);
		float proud = smoothstep(0.0, 0.40, at.x) * smoothstep(0.0, step_down(0.14), at.y);
		shade = mix(1.0, mix(0.74, 1.06, proud), long_hair);
		return proud * long_hair;
	}
	if (cover == 3) {                      // plates of skin between creases, and long folds across them
		vec3 s = p * 58.0;
		vec3 c = floor(s);
		float d1 = 9.0, d2 = 9.0;
		for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) {
			vec3 o = c + vec3(float(i), float(j), float(k));
			float h = h31(o);
			float d = length(s - o - 0.5 - 0.9 * (vec3(h, fract(h * 17.3), fract(h * 71.9)) - 0.5));
			if (d < d1) { d2 = d1; d1 = d; } else if (d < d2) { d2 = d; }
		}
		float wide = max(0.30, 3.0 * length(fwidth(s)));      // (never narrower than a few pixels, and shallower as it widens)
		float crack = mix(1.0, smoothstep(0.0, wide, d2 - d1), min(0.30 / wide, 1.0));
		float fold = noise3(vec3(p.x * 5.0, p.y * 19.0, p.z * 7.0) + 0.8 * noise3(p * 9.0));
		shade = mix(0.84, 1.03, crack) * mix(0.80, 1.09, fold);
		return 0.20 * crack + 0.75 * fold;
	}
	// (turned off the axes of the noise's own grid, which would show as rows of dots)
	const mat3 aslant = mat3(vec3(0.7071, 0.4082, 0.5774), vec3(-0.7071, 0.4082, 0.5774), vec3(0.0, -0.8165, 0.5774));
	p = aslant * p;
	lie = aslant * lie;
	const float fine = 76.0;          // (one size for all: a size that changed over the skin would squeeze the noise into lines there)
	float h = 0.0;
	for (int i = -2; i <= 2; i++) h += noise3((p + lie * float(i) * 0.0083) * fine);
	h = smoothstep(0.30, 0.70, h * 0.2);
	float tuft = 0.0;
	for (int i = -1; i <= 1; i++) tuft += noise3((p + lie * float(i) * 0.030) * 21.0 + 7.0);
	tuft = smoothstep(0.25, 0.75, tuft / 3.0);
	shade = mix(1.0, (0.72 + 0.40 * h) * (0.80 + 0.36 * tuft), hair);
	return hair * (0.6 * h + 0.9 * tuft * (0.35 + 0.65 * long_hair));
}

void fragment() {
	// Dots that thin out: far animals, those just come, and one level of detail giving way to the next.
	float shown = abs(v_own.y) * 1.02;
	if (shown < 0.985) {
		float dot_at = fract(52.9829189 * fract(dot(floor(FRAGCOORD.xy), vec2(0.06711056, 0.00583715))));
		if (v_own.y >= 0.0 ? dot_at > shown : dot_at < 1.0 - shown) discard;
	}
	vec3 col = COLOR.rgb * COLOR.rgb;
	float hair = 1.0 - smoothstep(0.0, 0.25, abs(COLOR.a - 0.5));
	float wet = smoothstep(0.90, 0.97, COLOR.a);
	float hard = smoothstep(0.66, 0.78, COLOR.a) * (1.0 - wet);
	float px = length(fwidth(v_rest)) * pat_scale;
	if (pattern > 0 && v_hair.x > 0.02) {
		float m = marked(v_rest, v_coat.w) * v_hair.x;
		col = mix(col, pat_col * (0.8 + 0.4 * v_coat.w), m * (1.0 - smoothstep(0.10, 0.30, px) * 0.55));
	}
	col *= mix(vec3(1.0), v_coat.rgb, 1.0 - 0.7 * max(hard, wet));
	vec3 nws = normalize(FRONT_FACING ? v_nws : -v_nws);
	// The coat's own grain, close to: it shades the colour and leans the light.
	float near = 1.0 - smoothstep(0.005, 0.022, px);
	float soft = 1.0 - max(hard, wet);
	if (near > 0.0 && soft > 0.0) {
		float shade;
		float h = relief(v_rest * pat_scale, v_lie.xyz, hair, v_hair.y, shade);
		col *= mix(1.0, shade, near * soft);
		vec3 dpx = dFdx(VERTEX) / v_unit, dpy = dFdy(VERTEX) / v_unit;          // (the bump follows from how the height changes over the screen)
		vec3 nvs = normalize((VIEW_MATRIX * vec4(nws, 0.0)).xyz);
		vec3 r1 = cross(dpy, nvs), r2 = cross(nvs, dpx);
		float det = dot(dpx, r1);
		float high = h * near * soft * (cover == 3 ? 0.0050 : cover == 0 ? 0.0032 + 0.0030 * v_hair.y : 0.0026) / pat_scale;
		vec3 lean = sign(det) * (dFdx(high) * r1 + dFdy(high) * r2);
		nvs = normalize(nvs - clamp(lean / max(abs(det), 1e-12), vec3(-0.7), vec3(0.7)));
		nws = normalize((INV_VIEW_MATRIX * vec4(nvs, 0.0)).xyz);
	}
	float most = max(max(col.r, col.g), col.b);
	col = col / (1.0 + 0.55 * most * most);   // white hair and feathers keep their shape in full sun
	NORMAL = normalize((VIEW_MATRIX * vec4(nws, 0.0)).xyz);
	vec3 sun = normalize(sun_dir);
	float sun_h = dot(v_up, sun);
	float day = mix(1.0, smoothstep(-0.12, 0.16, sun_h), day_night);
	float night = (1.0 - day) * day_night;
	float up_face = dot(nws, v_up);
	float open = v_lie.w;                      // between the legs and under the belly little of the sky is seen
	float shut = open * open;
	vec3 emit = col * mix(vec3(0.22, 0.185, 0.14), vec3(0.42, 0.43, 0.47), 0.5 + 0.5 * up_face) * day * shut;   // the sky above and the ground's light below
	if (night > 0.001) emit += (col * night_level * 0.35 + air_moonlight(col, up_face)) * night * mix(0.45, 1.0, open);
	// A soft rim: the sky catches the ends of the hair all round, and the sun those between it and the eye.
	vec3 seen_from = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
	float edge = 1.0 - clamp(dot(nws, seen_from), 0.0, 1.0);
	float rim = edge * edge * edge * (0.35 + 0.65 * hair) * (1.0 - wet) * open;
	emit += mix(col, vec3(most), 0.35) * rim * day * (vec3(0.42, 0.48, 0.58) * (0.35 + 0.65 * smoothstep(-0.4, 0.7, up_face)) + vec3(1.0, 0.84, 0.60) * 0.55 * smoothstep(-0.1, 0.5, dot(nws, sun)));
	if (wet > 0.5 && px < 0.02) {                  // a wet eye gives back the bright of the sky
		vec3 back = reflect(-seen_from, nws);
		emit += vec3(0.80, 0.88, 1.0) * (0.60 * smoothstep(0.90, 0.95, dot(back, normalize(0.8 * v_up + 0.5 * sun + 0.45 * seen_from))) + 0.05 * smoothstep(0.0, 0.8, dot(back, v_up))) * day * smoothstep(0.45, 0.75, open) * smoothstep(0.85, 1.0, wet);
	}
	float up_yet = mix(1.0, smoothstep(-0.05, 0.03, sun_h), day_night * u_air_on);
	ALBEDO = col * step(0.5, day_night) * up_yet;
	AO = mix(0.35, 1.0, open);
	AO_LIGHT_AFFECT = 0.45;
	if (day_night < 0.5) emit = col;
	ROUGHNESS = mix(mix(mix(cover == 2 ? 0.42 : 0.68, 0.86, hair), 0.38, hard), 0.12, wet);
	SPECULAR = mix(mix(mix(cover == 2 ? 0.42 : 0.24, 0.16, hair), 0.42, hard), 0.60, wet) * up_yet * mix(0.3, 1.0, open) * mix(1.0, smoothstep(-0.5, 0.3, up_face), wet);
	EMISSION = emit * (1.0 - 0.35 * u_air_mood.y * u_air_on * day);
	if (in_water > 0.5) {
		EMISSION = mix(EMISSION + 0.0, water_tint * (0.25 + 0.75 * day) * 0.35, 0.45);
		ALBEDO *= 0.55;
		SPECULAR = 0.0;
		ROUGHNESS = 1.0;
	}
}
