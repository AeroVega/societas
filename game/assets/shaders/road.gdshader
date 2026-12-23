// Close-to-mid-range road and street ribbon shader for PlacesView (_near_roads):
// Draws continuous, terrain-conforming dirt tracks, village footpaths, and cobbled streets
// with noise-feathered edges, procedural wheel ruts / flagstones, and smooth handoff to
// _far_roads (far_road.gdshader) at 195-290 km.
shader_type spatial;
render_mode cull_disabled, depth_draw_never, blend_mix;

#include "res://assets/shaders/air.gdshaderinc"

global uniform float u_zoom_blend;
global uniform vec3 u_world_origin;

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float night_level = 0.03;
uniform float planet_km = 6371.0;
uniform vec2 road_handoff_km = vec2(195.0, 290.0);

varying vec3 v_world_pos;
varying vec3 v_up;
varying vec2 v_uv;
varying vec4 v_data; // r: paved (0..1; 0.5: ground worn bare round a door or in a yard; 0.85: a place's square, its UV in metres from the middle and g 1 where it is paved), g: end_fade (0..1), b: half_width_m / 32, a: opacity

float hash21(vec2 p) {
	p = fract(p * vec2(123.34, 456.21));
	p += dot(p, p + 45.32);
	return fract(p.x * p.y);
}

float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	float a = hash21(i);
	float b = hash21(i + vec2(1.0, 0.0));
	float c = hash21(i + vec2(0.0, 1.0));
	float d = hash21(i + vec2(1.0, 1.0));
	return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float fbm(vec2 p) {
	return 0.65 * vnoise(p) + 0.35 * vnoise(p * 2.13 + vec2(7.3, 11.9));
}

void vertex() {
	vec4 wp = MODEL_MATRIX * vec4(VERTEX, 1.0);
	v_world_pos = wp.xyz;
	v_up = normalize(v_world_pos + u_world_origin);
	v_uv = UV;
	v_data = COLOR;
	// Pull slightly along the view ray toward the camera to prevent terrain z-fighting
	// across all zoom levels without shifting screen-space projection.
	vec3 to_cam = CAMERA_POSITION_WORLD - wp.xyz;
	float cam_d = length(to_cam);
	float m_per = max(planet_km, 1.0) * 1000.0;
	float pull = clamp(cam_d * 0.0022, 0.18 / m_per, 220.0 / m_per);
	VERTEX += transpose(mat3(MODEL_MATRIX)) * ((to_cam / max(cam_d, 1e-9)) * pull);
}

void fragment() {
	float cam_d_km = distance(CAMERA_POSITION_WORLD, v_world_pos) * planet_km;
	float handoff = 1.0 - smoothstep(road_handoff_km.x, road_handoff_km.y, cam_d_km);
	if (handoff <= 0.005) discard;

	float paved = v_data.r;
	float end_fade = v_data.g;
	float half_w = max(0.4, v_data.b * 32.0);
	float base_alpha = v_data.a;

	// World-metre coordinates along (y) and across (x) the road.
	bool square = paved > 0.75 && paved < 0.95;
	vec2 mpos = square ? v_uv : vec2(v_uv.x * half_w, v_uv.y);
	float n_broad = fbm(mpos * 0.45 + vec2(3.1, 1.7));
	float n_fine = vnoise(mpos * 2.6 + vec2(9.4, 4.2));
	float ax = abs(v_uv.x);

	// Soft, organic, noise-broken edge so tracks and verges blend into terrain.
	float edge_jitter = (n_broad - 0.5) * 0.28 + (n_fine - 0.5) * 0.10;
	float track_alpha = 1.0 - smoothstep(0.32, 0.98, ax + edge_jitter);
	// Let a hint of underlying grass peek through the grassy crown between wheel ruts.
	float ruts = exp(-pow((ax - 0.36) / 0.16, 2.0));
	track_alpha *= mix(0.62, 0.96, ruts);

	// Dirt track palette: warm compacted earth with darker wheel ruts.
	vec3 earth = mix(vec3(0.255, 0.172, 0.102), vec3(0.185, 0.122, 0.070), n_broad);
	earth = mix(earth, vec3(0.19, 0.12, 0.06), ruts * 0.45);
	earth += (n_fine - 0.5) * 0.035;

	// Paved road / cobbled street: staggered stone courses with a soft earthy verge.
	// Field stones as they came to hand: no two of a shape, set close with earth between.
	vec2 stone_uv = mpos * vec2(1.20, 1.45);
	float first = 9.0;
	float second = 9.0;
	float jitter_s = 0.0;
	for (int i = 0; i < 9; i++) {
		vec2 c = floor(stone_uv) + vec2(float(i % 3), float(i / 3)) - 1.0;
		float h = hash21(c + 0.5);
		float far = length(stone_uv - c - 0.5 - 0.74 * (vec2(h, fract(h * 57.3)) - 0.5));
		if (far < first) {
			second = first;
			first = far;
			jitter_s = fract(h * 91.7);
		} else if (far < second) {
			second = far;
		}
	}
	float px_m = max(length(dFdx(mpos)), length(dFdy(mpos)));
	float stone_mask = mix(0.80, smoothstep(0.04, 0.20, second - first), 1.0 - smoothstep(0.30, 0.80, px_m));
	vec3 stone_col = mix(vec3(0.205, 0.172, 0.135), vec3(0.455, 0.400, 0.325), jitter_s);
	stone_col *= 1.12 - 0.40 * first;
	stone_col *= 0.92 + 0.16 * n_fine;
	// Subtle cart wear along the cobbles.
	stone_col = mix(stone_col, stone_col * 0.80, ruts * 0.35);
	vec3 mortar_col = vec3(0.078, 0.060, 0.037);
	vec3 cobbled = mix(mortar_col, stone_col, stone_mask);
	// Soft stone-to-earth verge at the outer 22% of paved width.
	float verge = smoothstep(0.68, 0.92, ax + edge_jitter * 0.5);
	cobbled = mix(cobbled, earth, verge * 0.85);
	float paved_alpha = 1.0 - smoothstep(0.62, 1.02, ax + edge_jitter * 0.65);

	vec3 col = mix(earth, cobbled, paved);
	float shape_alpha = mix(track_alpha, paved_alpha, paved);
	if (paved > 0.25 && paved < 0.75) {
		// Trodden earth: no ruts, thinning out unevenly into the grass on every side.
		vec2 w = v_world_pos.xz * planet_km * 1000.0 + v_world_pos.yy * planet_km * 700.0;
		float patches = fbm(vec2(v_uv.x * 2.6, v_uv.y * 0.42) + v_uv.y * 0.07);
		float grit = vnoise(vec2(v_uv.x * 9.0, v_uv.y * 1.6));
		col = mix(vec3(0.235, 0.166, 0.104), vec3(0.176, 0.121, 0.074), patches) * (0.93 + 0.14 * grit);
		float rim = max(ax, abs(end_fade * 2.0 - 1.0));
		shape_alpha = 1.0 - smoothstep(0.30, 0.98, length(vec2(ax, abs(end_fade * 2.0 - 1.0))) + (patches - 0.5) * 0.62);
		end_fade = 1.0;
	} else if (square) {
		// The square: beaten earth, or laid stone, out to a ragged edge.
		float patches = fbm(mpos * 0.16);
		float inside = half_w - length(mpos) + (n_broad - 0.5) * 2.4 + (patches - 0.5) * 9.0;
		vec3 beaten = mix(vec3(0.235, 0.166, 0.104), vec3(0.176, 0.121, 0.074), patches) * (0.93 + 0.14 * n_fine);
		vec3 laid = mix(mortar_col, stone_col * mix(0.78, 1.04, patches), stone_mask);
		col = mix(beaten, laid, end_fade * smoothstep(1.2, 3.4, inside));
		shape_alpha = smoothstep(0.0, mix(6.0, 2.2, end_fade), inside);
		end_fade = 1.0;
	}
	float alpha = shape_alpha * end_fade * handoff * base_alpha;
	if (alpha <= 0.01) discard;

	float sun_h = dot(v_up, normalize(sun_dir));
	float day = mix(1.0, smoothstep(-0.12, 0.16, sun_h), day_night);
	float night = (1.0 - day) * day_night;

	ALBEDO = col * step(0.5, day_night);
	EMISSION = col * (day_night < 0.5 ? vec3(1.0) : (vec3(0.20, 0.22, 0.26) * day + night_level * 0.35 * night));
	EMISSION += air_moonlight(col, 1.0) * night;
	ROUGHNESS = mix(0.95, 0.88, paved * stone_mask);
	SPECULAR = mix(0.04, 0.10, paved * stone_mask);
	METALLIC = 0.0;
	ALPHA = alpha;
}
