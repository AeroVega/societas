// The growths of the legendary biomes (assets/art/src/wonders.py): glass trees, what falls from them, and
// salt. The body glasswood.gdshader (one an instance) and glasswood_grove.gdshader (GROVE: a patch of the wood
// an instance) share. Drawn opaque, so nothing has to be sorted and the haze and the storms lie over it: what
// makes it glass is what it shows, the sky it gives back and the light that comes through it.
//
// COLOR: r what it is made of (0 stem, 0.5 twig, 1 pane), g how open it is to the sky, b how far the wind
// moves it, a the face's own number.

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/scenery_common.gdshaderinc"
#include "res://assets/shaders/air.gdshaderinc"

global uniform float u_planet_time;
global uniform vec3 u_world_origin;

uniform bool salt = false;
uniform float shadow_max_dist = 100.0;
instance uniform float lod_near = 0.0;
instance uniform float lod_far = 100.0;
instance uniform bool foliage_range = false;
instance uniform bool true_range = false;
instance uniform float grow = 1.0;
instance uniform vec2 foliage_blend = vec2(0.0);
instance uniform float fade_out = 0.0;
instance uniform vec2 thin_range = vec2(0.0);

varying vec4 v_look;      // open to the sky, the tree's number, how high on it (metres), snow
varying flat vec2 v_made; // what it is made of, the face's number
varying vec3 v_up;
varying vec3 v_n;

// The gusts that cross the land, as the leafy woods take them (foliage_body.gdshaderinc); glass is stiffer, and rings.
vec2 lean(vec3 origin, float high, float sway, float seed, float own) {
	float t = u_planet_time;
	float gust = 0.55 + 0.45 * sin(t * 0.37 + dot(origin, vec3(9.0e4, 7.0e4, 8.0e4)));
	float ph = seed * 6.283;
	return sway * gust * (vec2(sin(t * 0.9 + ph), cos(t * 0.71 + ph * 1.3)) * (0.03 + 0.006 * high)
		+ 0.035 * vec2(sin(t * 5.1 + own * 37.0), cos(t * 5.9 + own * 53.0)));
}

#ifdef GROVE
uniform float tree_unit = 1.57e-7;     // a metre of a tree, in planet radii

// A grove as grove_view.gd lays them (see foliage_body.gdshaderinc): CUSTOM0 is the stem's place, its number and its bit.
void vertex() {
	vec4 ic = INSTANCE_CUSTOM;
	int cell = int(round(ic.x));
	int packed = int(round(ic.y));
	float seed = fract(ic.z + CUSTOM0.z);
	vec2 at = CUSTOM0.xy;
	int turn = int(ic.z * 8.0) & 7;
	if ((turn & 1) != 0) at.x = 1.0 - at.x;
	if ((turn & 2) != 0) at.y = 1.0 - at.y;
	if ((turn & 4) != 0) at = at.yx;
	at += (vec2(hash11(seed * 13.0 + 1.7), hash11(seed * 19.0 + 4.1)) - 0.5) * 0.17;
	vec3 root = (MODEL_MATRIX * vec4(at.x, 0.0, at.y, 1.0)).xyz;
	vec3 eye = MAIN_CAM_INV_VIEW_MATRIX[3].xyz;
	v_up = normalize(root + u_world_origin);
	float cam_d = distance(eye, root);
	float near_d = lod_near + foliage_blend.x * (2.0 * hash11(seed + 0.37) - 1.0);
	float scale = smoothstep(near_d, near_d + 2.0 * foliage_blend.x, cam_d);
	float share = hash11(seed * 7.31 + 0.19);
	scale *= 1.0 - smoothstep(lod_far - fade_out * (0.35 + share), lod_far - fade_out * share * 0.65, cam_d);
	if (((packed >> (4 + int(CUSTOM0.w))) & 1) == 0) scale = 0.0;
	if (scale > 0.0 && cell >= 0 && society_on > 0.0 && tree_cleared(v_up, cell, seed)) scale = 0.0;
	v_made = COLOR.ra;
	v_look = vec4(COLOR.g, seed, VERTEX.y, cell >= 0 ? season_ice(fetch_a(cell).a, fetch_d(cell).a, v_up) : 0.0);
	v_n = v_up;
	if (scale <= 0.0) {
		VERTEX = vec3(0.0);
	} else {
		vec3 east = normalize(cross(v_up, abs(v_up.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
		vec3 north = cross(east, v_up);
		float yaw = seed * 6.283;
		vec3 a = east * cos(yaw) + north * sin(yaw), b = cross(a, v_up);
		float size = tree_unit * scale * (0.82 + 0.40 * hash11(seed * 77.0));
		v_n = normalize(a * NORMAL.x + v_up * NORMAL.y + b * NORMAL.z);
		VERTEX = root + (a * VERTEX.x + v_up * VERTEX.y + b * VERTEX.z) * size;
	}
	MODELVIEW_MATRIX = VIEW_MATRIX;
}
#else
void vertex() {
	vec4 ic = INSTANCE_CUSTOM;
	int cell = int(round(ic.x));
	int flags = int(floor(ic.w));
	float seed = ic.z;
	vec3 origin = (MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	MODELVIEW_MATRIX[3] = VIEW_MATRIX * vec4(origin, 1.0);
	v_up = normalize(origin + u_world_origin);
	float cam_d = distance(MAIN_CAM_INV_VIEW_MATRIX[3].xyz + u_world_origin, (foliage_range && !true_range) ? v_up : origin + u_world_origin);
	vec2 jitter = foliage_blend * (2.0 * hash11(seed + 0.37) - 1.0);
	float near_d = lod_near + jitter.x;
	float far_d = lod_far + jitter.y;
	float scale = (cam_d >= near_d && cam_d < far_d) ? 1.0 : 0.0;
	bool is_shadow = distance(INV_VIEW_MATRIX[3].xyz, MAIN_CAM_INV_VIEW_MATRIX[3].xyz) > 0.0005;
	if (is_shadow && cam_d > shadow_max_dist) scale = 0.0;
	if (scale > 0.0 && fade_out > 0.0) scale *= 1.0 - smoothstep(max(near_d, far_d - fade_out), far_d, cam_d);
	if (scale > 0.0 && thin_range.y > 0.0) {
		float thin = smoothstep(thin_range.x, thin_range.y, cam_d);
		if (fract(seed * 7.31 + 0.19) > mix(1.0, 0.5, thin)) scale = 0.0;
	}
	if (scale > 0.0 && (flags & CLEARABLE) != 0 && cell >= 0 && society_on > 0.0 && tree_cleared(v_up, cell, seed)) scale = 0.0;
	float eff_grow = grow > 1.01 ? mix(1.0, grow, smoothstep(near_d, near_d + max(far_d - near_d, 1e-6) * 0.28, cam_d)) : grow;
	v_made = COLOR.ra;
	v_look = vec4(COLOR.g, seed, VERTEX.y, 0.0);
	v_n = v_up;
	if (scale <= 0.0) {
		VERTEX = vec3(0.0);
	} else {
		if (cell >= 0 && !is_shadow) v_look.w = season_ice(fetch_a(cell).a, fetch_d(cell).a, v_up);
		if ((flags & SWAY) != 0) VERTEX.xz += lean(origin, max(VERTEX.y, 0.0), COLOR.b, seed, COLOR.a);
		VERTEX *= scale * eff_grow;
		v_n = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
	}
}
#endif

void fragment() {
	vec3 nws = normalize(v_n) * (FRONT_FACING ? 1.0 : -1.0);
	vec3 view = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
	vec3 sun = normalize(sun_dir);
	float sun_h = dot(v_up, sun);
	float day = mix(1.0, smoothstep(-0.12, 0.16, sun_h), day_night);
	float night = (1.0 - day) * day_night;
	float up_yet = mix(1.0, smoothstep(-0.05, 0.03, sun_h), day_night);
	float storm = u_air_mood.y * u_air_on;
	float open = v_look.x;
	float own = v_made.y;
	float seed = v_look.y;
	float facing = abs(dot(nws, view));
	float rim = pow(1.0 - facing, 4.0);
	vec3 col;
	if (salt) {
		// Halite: white where it is dry, a little of the brine's rose and of the dust low down.
		col = mix(vec3(0.46, 0.41, 0.38), vec3(0.66, 0.655, 0.64), smoothstep(0.0, 0.9, v_look.z + 0.5 * own));
		col = mix(col, vec3(0.58, 0.40, 0.36), 0.35 * smoothstep(0.6, 0.0, v_look.z) * step(0.4, seed));
		col *= 0.86 + 0.22 * own;
		ALBEDO = col * up_yet;
		BACKLIGHT = col * 0.22 * up_yet;
		EMISSION = col * open * vec3(0.60, 0.72, 0.92) * 0.42 * day + air_moonlight(col, dot(nws, v_up)) * 1.6 * open * night;
		ROUGHNESS = 0.42;
		SPECULAR = 0.35;
	} else {
		bool pane = v_made.x > 0.75;
		// The glass: clear and faintly green by its iron; one tree in some stands smoky, another honeyed.
		float habit = hash11(seed * 41.0 + 3.7);
		vec3 tint = mix(vec3(0.46, 0.70, 0.62), vec3(0.62, 0.78, 0.76), own);
		tint = mix(tint, habit < 0.18 ? vec3(0.78, 0.62, 0.40) : (habit > 0.86 ? vec3(0.60, 0.56, 0.74) : tint), 0.55);
		// Thin films turn colours with the angle they are seen at.
		vec3 film = 0.5 + 0.5 * cos(6.2832 * (vec3(0.0, 0.33, 0.67) + 1.35 * facing + 0.55 * own));
		tint = mix(tint, film, pane ? 0.20 : 0.05);
		vec3 stem = mix(vec3(0.150, 0.118, 0.090), vec3(0.330, 0.390, 0.350), smoothstep(0.5, 9.0, v_look.z));
		stem *= 0.80 + 0.4 * own;
		vec3 d = reflect(-view, nws);
		d = normalize(d + v_up * max(0.06 - dot(d, v_up), 0.0));   // (below, it would show the ground: dimmer, and near the horizon's colour)
		vec3 given = air_reflected(air_dir(d), air_dir(sun), vec3(0.0, 0.0, 0.0), 1.0);
		vec3 past = air_sky(air_dir(normalize(-view + v_up * max(0.10 + dot(view, v_up), 0.0))), air_dir(sun), vec3(1.0));   // the sky behind it, through it
		// (looked down on, it is the forest floor that comes through, not the sky)
		past = mix(past, vec3(0.105, 0.150, 0.128) * day, 0.85 * smoothstep(-0.05, 0.55, dot(view, v_up)));
		given /= 1.0 + 0.8 * dot(given, vec3(0.3, 0.59, 0.11));
		past /= 1.0 + 0.8 * dot(past, vec3(0.3, 0.59, 0.11));
		float lit = 0.35 + 0.65 * open;
		if (pane) {
			ALBEDO = tint * tint * 0.30 * lit * up_yet;
			BACKLIGHT = tint * vec3(0.95, 1.0, 0.92) * 0.55 * lit * up_yet * (1.0 - 0.75 * storm);
			EMISSION = (tint * past * 1.05 + given * (0.10 + 0.85 * rim)) * lit + air_moonlight(tint * 0.5, 0.7) * 1.5 * night * lit;
			ROUGHNESS = 0.16;
			SPECULAR = 0.62;
		} else {
			ALBEDO = stem * lit * up_yet;
			BACKLIGHT = stem * 0.35 * up_yet;
			EMISSION = stem * lit * vec3(0.62, 0.74, 0.84) * 0.45 * day + given * (0.05 + 0.5 * rim) * lit + air_moonlight(stem, 0.5) * 1.5 * night * lit;
			ROUGHNESS = 0.24;
			SPECULAR = 0.5;
		}
		if (v_look.w > 0.15) {
			float held = smoothstep(0.15, 0.6, v_look.w) * smoothstep(0.35, 0.8, dot(nws, v_up)) * 0.7;
			ALBEDO = mix(ALBEDO, vec3(0.42, 0.50, 0.62) * up_yet, held);
			EMISSION *= 1.0 - 0.7 * held;
			ROUGHNESS = mix(ROUGHNESS, 0.8, held);
		}
	}
	EMISSION *= 1.0 - 0.38 * storm;
	if (day_night < 0.5) {
		EMISSION = (salt ? col : vec3(0.30, 0.40, 0.37)) * (0.5 + 0.5 * open);
		ALBEDO = vec3(0.0);
		BACKLIGHT = vec3(0.0);
	}
	NORMAL = normalize((VIEW_MATRIX * vec4(nws, 0.0)).xyz);
}
