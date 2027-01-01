// The body foliage.gdshader (a plant an instance) and grove.gdshader (GROVE: a patch of forest an instance)
// share, so a tree keeps its colours as one takes over from the other.

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/scenery_common.gdshaderinc"
#include "res://assets/shaders/air.gdshaderinc"

global uniform float u_planet_time;
global uniform vec3 u_world_origin;

uniform sampler2D palette : source_color, filter_nearest, repeat_disable;
uniform sampler2D leaves : filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D far_trees : filter_linear_mipmap, repeat_disable;
uniform sampler2D far_normal : filter_linear_mipmap, repeat_disable;
uniform sampler2D far_high : filter_linear_mipmap, repeat_disable;
uniform sampler2D far_high_normal : filter_linear_mipmap, repeat_disable;
uniform bool palm = false;            // palms keep to green
uniform bool cover = false;           // ground cover (grass, reeds, bushes, flowers), not trees
uniform float society_season = 1.0;
uniform float shadow_max_dist = 100.0;
instance uniform float lod_near = 0.0;
instance uniform float lod_far = 100.0;
instance uniform bool foliage_range = false;
instance uniform bool true_range = false;
instance uniform float grow = 1.0;
instance uniform vec2 foliage_blend = vec2(0.0);
instance uniform float fade_out = 0.0;
instance uniform vec2 thin_range = vec2(0.0);

varying vec3 v_look;          // shade, how high on the plant, seed
varying flat vec4 v_kind;     // palette slot, palette row, what the face shows (vertex alpha), snow
varying flat int v_flags;
varying vec3 v_up;
varying vec3 v_n;
varying vec3 v_at;            // the model's own metres, for bark
varying flat vec3 v_bill_side;
varying flat vec3 v_bill_up;
varying flat int v_high;

const float HIGH_PITCH = 0.802851456;   // 46 deg (HIGH_PITCH_DEG in foliage.py)

// Orients a single-quad tree impostor toward `to_eye` and tilts to HIGH_PITCH (46 deg)
// when viewed from above. Switches side/high texture per tree (by `seed`) over 35..46 deg so
// the fragment shader always samples one pair (2 taps, never 4) with zero pop across a forest.
vec3 place_impostor(vec3 root, vec3 up, vec3 to_eye, vec3 v_pos, vec3 v_nrm, vec2 scale_xy, float sway_x, float seed,
		out vec3 bill_side, out vec3 bill_up, out int use_high) {
	float sx = v_nrm.x >= 0.0 ? 1.0 : -1.0;
	float sy = v_nrm.y >= 0.0 ? 1.0 : -1.0;
	float abs_x = abs(v_pos.x);
	float half_w = abs_x * scale_xy.x;
	float t = clamp(v_nrm.z, 0.05, 0.95);
	float hy_base = abs_x * t / (1.0 - t);
	float yc = (v_pos.y - sy * hy_base) * scale_xy.y;
	float hy = hy_base * scale_xy.y;
	vec3 raw_side = cross(up, to_eye);
	float sl = length(raw_side);
	bill_side = sl > 1e-4 ? raw_side / sl
		: normalize(cross(up, abs(up.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
	vec3 toward = cross(bill_side, up);
	float view_sin = clamp(dot(to_eye, up), 0.0, 1.0);
	float switch_sin = mix(0.58, 0.72, hash11(seed * 23.0 + 0.17));
	use_high = view_sin >= switch_sin ? 1 : 0;
	float pitch = use_high != 0 ? HIGH_PITCH : 0.0;
	float cp = cos(pitch);
	float sp = sin(pitch);
	bill_up = up * cp - toward * sp;
	float hy_now = hy * cp + half_w * sp;
	return root + up * yc + bill_side * (sx * half_w + (sy > 0.0 ? sway_x : 0.0)) + bill_up * (sy * hy_now);
}

#ifdef GROVE
uniform float tree_unit = 1.57e-7;     // a metre of a tree, in planet radii

// A grove (grove_view.gd) is a hundred metres of forest in one instance: each of its trees is one card
// that turns to the player about its own stem. The instance's x and z axes run along the ground, a
// sample of the land apart, so the stems stand on the slope while the trees stay upright.
// CUSTOM0 is the stem's place on those axes, the tree's own number and its size; VERTEX is metres from the stem.
void vertex() {
	vec4 ic = INSTANCE_CUSTOM;
	int cell = int(round(ic.x));
	v_flags = int(floor(ic.w));
	int packed = int(round(ic.y));         // the palette row, and a bit for each tree that stands
	float seed = fract(ic.z + CUSTOM0.z);
	// No two groves alike: each is turned or mirrored whole (GroveView.turned), and each stem moved a little.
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
	// Every other tree goes first, and the last sink into the painted wood.
	float share = hash11(seed * 7.31 + 0.19);
	scale *= 1.0 - smoothstep(lod_far - fade_out * (0.35 + share), lod_far - fade_out * share * 0.65, cam_d);
	if (((packed >> (4 + int(CUSTOM0.w))) & 1) == 0) scale = 0.0;
	if (scale > 0.0 && cell >= 0 && society_on > 0.0 && tree_cleared(v_up, cell, seed)) scale = 0.0;
	if (scale > 0.0 && life_grow > 0.0 && cell >= 0) scale *= growing(stand_grown(fetch_f(cell).x, v_up, 0.10 + 0.25 * hash11(seed * 53.0), 0.45)).y;
	if (COLOR.b < 0.5) v_flags &= ~DECIDUOUS;   // the conifers of a mixed wood
	v_kind = vec4(floor(COLOR.r * 15.0 + 0.5), float(packed & 15), COLOR.a, 0.0);
	v_look = vec3(COLOR.g, VERTEX.y, seed);
	v_at = VERTEX;
	v_n = v_up;
	v_bill_side = vec3(1.0, 0.0, 0.0);
	v_bill_up = v_up;
	v_high = 0;
	if (scale <= 0.0) {
		VERTEX = vec3(0.0);
	} else {
		if (cell >= 0) v_kind.w = season_ice(fetch_a(cell).a, fetch_d(cell).a, v_up);
		vec3 to_eye = normalize(eye - root);
		float size = tree_unit * scale * (0.82 + 0.40 * hash11(seed * 77.0));
		VERTEX = place_impostor(root, v_up, to_eye, VERTEX, NORMAL, vec2(size), 0.0, seed, v_bill_side, v_bill_up, v_high);
		v_n = v_up;
	}
	MODELVIEW_MATRIX = VIEW_MATRIX;
}
#else
void vertex() {
	vec4 ic = INSTANCE_CUSTOM;
	int cell = int(round(ic.x));
	v_flags = int(floor(ic.w));
	float seed = ((v_flags & (FOOD | STYLED)) != 0) ? fract(ic.z) : ic.z;
	vec3 origin = (MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	MODELVIEW_MATRIX[3] = VIEW_MATRIX * vec4(origin, 1.0);
	v_up = normalize(origin + u_world_origin);
	float cam_d = distance(MAIN_CAM_INV_VIEW_MATRIX[3].xyz + u_world_origin, (foliage_range && !true_range) ? v_up : origin + u_world_origin);
	vec2 jitter = foliage_blend * (2.0 * hash11(seed + 0.37) - 1.0);
	float near_d = lod_near + jitter.x;
	float far_d = lod_far + jitter.y;
	float scale = (cam_d >= near_d && cam_d < far_d) ? 1.0 : 0.0;
	if (scale > 0.0 && !cover && in_visit_path(v_up, MAIN_CAM_INV_VIEW_MATRIX[3].xyz + u_world_origin)) scale = 0.0;
	bool is_shadow = distance(INV_VIEW_MATRIX[3].xyz, MAIN_CAM_INV_VIEW_MATRIX[3].xyz) > 0.0005;
	if (is_shadow && cam_d > shadow_max_dist) scale = 0.0;
	if (scale > 0.0 && fade_out > 0.0) scale *= 1.0 - smoothstep(max(near_d, far_d - fade_out), far_d, cam_d);
	if (scale > 0.0 && thin_range.y > 0.0) {
		float thin = smoothstep(thin_range.x, thin_range.y, cam_d);
		if (fract(seed * 7.31 + 0.19) > mix(1.0, 0.5, thin)) scale = 0.0;
	}
	if (scale > 0.0 && (v_flags & CLEARABLE) != 0 && cell >= 0 && society_on > 0.0 && tree_cleared(v_up, cell, seed)) scale = 0.0;
	float eff_grow = grow > 1.01 ? mix(1.0, grow, smoothstep(near_d, near_d + max(far_d - near_d, 1e-6) * 0.28, cam_d)) : grow;
	vec3 size = vec3(scale * eff_grow);
	if (scale > 0.0 && life_grow > 0.0 && cell >= 0) {
		float grown = stand_grown(fetch_f(cell).x, v_up, cover ? 0.02 + 0.20 * hash11(seed * 53.0) : 0.10 + 0.25 * hash11(seed * 53.0), cover ? 0.22 : 0.45);
		size *= growing(grown);
		if (grown <= 0.0) scale = 0.0;
	}
	v_kind = vec4(floor(COLOR.r * 15.0 + 0.5), ic.y, COLOR.a, 0.0);
	v_look = vec3(COLOR.g, 0.0, seed);
	v_n = v_up;
	v_at = VERTEX;
	v_bill_side = vec3(1.0, 0.0, 0.0);
	v_bill_up = v_up;
	v_high = 0;
	if (scale <= 0.0) {
		VERTEX = vec3(0.0);
	} else {
		if (cell >= 0 && !is_shadow) v_kind.w = season_ice(fetch_a(cell).a, fetch_d(cell).a, v_up);
		v_look.y = VERTEX.y;
		float t = u_planet_time;
		float ph = seed * 6.283;
		bool is_impostor = COLOR.a > 0.25 && COLOR.a <= 0.75;
		if (is_impostor) {
			float unit_m = length(MODEL_MATRIX[1].xyz);
			float habit = hash11(seed * 77.0);
			float spread = cover ? 1.0 : (mix(0.88, 1.26, habit) + step(12.5, ic.y) * 0.21);
			float sway_x = 0.0;
			if ((v_flags & SWAY) != 0) {
				float gust = 0.55 + 0.45 * sin(t * 0.37 + dot(origin, vec3(9.0e4, 7.0e4, 8.0e4)));
				sway_x = COLOR.b * gust * sin(t * 0.9 + ph) * (0.07 + 0.012 * max(VERTEX.y, 0.0)) * unit_m * size.x;
			}
			vec3 to_eye = is_shadow ? normalize(sun_dir) : normalize(MAIN_CAM_INV_VIEW_MATRIX[3].xyz - origin);
			VERTEX = place_impostor(origin, v_up, to_eye, VERTEX, NORMAL,
				vec2(unit_m * size.x * spread, unit_m * size.y), sway_x, seed, v_bill_side, v_bill_up, v_high);
			MODELVIEW_MATRIX = VIEW_MATRIX;
		} else {
			if ((v_flags & SWAY) != 0) {
				// The whole crown leans with the gusts that cross the land; its leaves shiver in them.
				float h = max(VERTEX.y, 0.0);
				float gust = 0.55 + 0.45 * sin(t * 0.37 + dot(origin, vec3(9.0e4, 7.0e4, 8.0e4)));
				VERTEX.xz += COLOR.b * gust * (vec2(sin(t * 0.9 + ph), cos(t * 0.71 + ph * 1.3)) * (0.07 + 0.012 * h)
					+ 0.045 * vec2(sin(t * 3.7 + VERTEX.x * 2.1 + ph), cos(t * 4.3 + VERTEX.z * 2.3)));
			}
			if (!cover) {
				// The same spread and lean as the shape the placement cleared the ground for (scenery.gdshader).
				float habit = hash11(seed * 77.0);
				VERTEX.xz *= mix(0.88, 1.26, habit) + step(12.5, ic.y) * 0.21;
				VERTEX.xz += max(VERTEX.y, 0.0) * vec2(habit - 0.5, hash11(habit * 3.6) - 0.5) * 0.135;
			}
			VERTEX *= size;
			v_n = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
		}
	}
}
#endif

vec3 slot_colour(int slot, int row) {
	return texelFetch(palette, ivec2(slot, clamp(row, 0, 15)), 0).rgb;
}

void fragment() {
	int slot = int(v_kind.x);
	int row = int(v_kind.y + 0.5);
	float seed = v_look.z;
	float shade = v_look.x;
	float vary = hash11(seed * 97.0 + 5.0);
	vec4 leaf = vec4(0.62, 0.0, 0.0, 1.0);
	bool bark = slot == 0 || slot == 3;
	float bark_mix = bark ? 1.0 : 0.0;
	vec3 nws = normalize(v_n);
	if (v_kind.z > 0.75) {
		leaf = texture(leaves, UV);
	} else if (v_kind.z > 0.25) {
		vec3 tn;
		if (v_high == 0) {
			leaf = texture(far_trees, UV);
			tn = texture(far_normal, UV).rgb * 2.0 - 1.0;
		} else {
			leaf = texture(far_high, UV);
			tn = texture(far_high_normal, UV).rgb * 2.0 - 1.0;
		}
		bark_mix = leaf.b;
		shade *= leaf.r;       // unlit crown ambient occlusion; real sun/sky lighting uses the normal map below
		leaf = vec4(0.40 + 0.45 * leaf.r, leaf.g * 0.85, 0.0, leaf.a);
		vec3 bill_fwd = normalize(cross(v_bill_side, v_bill_up));
		nws = normalize(v_bill_side * tn.x + v_bill_up * tn.y + bill_fwd * tn.z);
	}
	ALPHA = leaf.a;
	// Cut out, and nothing softer: a material that smooths its cut edge is drawn with the transparent
	// things, after the air, and stands in front of the haze and the storm instead of within them.
	ALPHA_SCISSOR_THRESHOLD = 0.42;

	// Leaves: the biome's two greens, one tree warmer than the next, the tips lighter than the depths.
	vec3 deep = slot_colour(1, row);
	vec3 light = slot_colour(2, row);
	float tone = hash11(seed * 41.0 + 3.7);
	vec3 green = mix(deep, light, clamp(0.15 + 0.55 * leaf.r + (slot == 2 ? 0.25 : 0.0) + 0.3 * (tone - 0.5), 0.0, 1.0));
	float l = dot(green, vec3(0.27, 0.62, 0.11));
	green = mix(green, l * vec3(0.98, 1.06, 0.34), 0.62);     // palettes made for flat faces: a real leaf is yellower
	if ((v_flags & DECIDUOUS) != 0) green *= mix(vec3(0.78, 0.95, 0.82), vec3(1.28, 1.12, 0.62), tone);
	else if (!cover) green *= mix(vec3(0.66, 0.88, 0.90), vec3(1.04, 1.02, 0.84), tone);
	if (cover) green *= mix(vec3(0.92, 1.0, 0.8), vec3(1.35, 1.18, 0.78), tone);
	else if (!bark && !palm) {
		// Every forest has trees that keep their own colours: larches among the spruces, a beech gone
		// copper, and in the warm woods whole crowns in flower.
		float odd = hash11(seed * 191.0 + 2.3);
		float lum = dot(green, vec3(0.3, 0.59, 0.11));
		bool turns = (v_flags & DECIDUOUS) != 0;
		if (row == 4) green = !turns && odd < 0.13 ? vec3(0.300, 0.190, 0.040) * mix(0.7, 1.2, tone) : green * vec3(1.40, 1.38, 1.45);
		else if (row == 9) green = turns && odd < 0.10 ? vec3(0.235, 0.160, 0.035) : green * vec3(1.55, 1.58, 1.62);
		else if (row == 8 && odd < 0.05) green = odd < 0.025 ? vec3(0.155, 0.062, 0.034) : vec3(0.275, 0.185, 0.045);
		else if (row == 12) green = mix(green, lum * vec3(1.38, 1.12, 0.42), 0.55);
		else if (row == 13) green = odd < 0.014 ? vec3(0.200, 0.115, 0.280) : (odd < 0.034 ? vec3(0.340, 0.085, 0.030) : (odd < 0.085 ? vec3(0.310, 0.225, 0.045) : green * mix(vec3(0.72, 0.95, 0.80), vec3(1.42, 1.18, 0.75), odd)));
		else if (row == 14) green = odd < 0.012 ? vec3(0.340, 0.125, 0.165) : (odd < 0.032 ? vec3(0.310, 0.245, 0.060) : green * mix(vec3(0.62, 0.98, 1.05), vec3(1.42, 1.15, 0.62), odd));
	}
	vec3 col = green * (0.28 + 1.25 * leaf.r * leaf.r + 0.25 * leaf.r) * mix(0.88, 1.12, vary);
	if ((v_flags & DECIDUOUS) != 0) {
		float amount;
		vec3 turned = autumn_leaf(society_season, seed, slot == 2, vary, amount);
		col = mix(col, turned * turned * (0.35 + 0.95 * leaf.r), amount * 0.92);
		col = mix(col, col * vec3(0.78, 0.72, 0.66), smoothstep(3.2, 3.6, society_season) * (1.0 - smoothstep(3.8, 3.98, society_season)));
	}
	if (leaf.b > 0.02) {
		vec3 bloom = slot_colour(15, row);
		if ((v_flags & PURPLE) != 0) bloom = mix(vec3(0.21, 0.068, 0.64), vec3(0.52, 0.115, 0.55), vary);
		else if (row == 10 || row == 6 || row == 5) bloom = vec3(0.52, 0.40, 0.16);
		else bloom = tone < 0.4 ? vec3(0.78, 0.74, 0.62) : (tone < 0.72 ? vec3(0.80, 0.52, 0.07) : bloom * 1.4);
		col = mix(col, bloom * (0.35 + 0.75 * leaf.r), leaf.b);
	}
	if (bark_mix > 0.0) {
		vec3 wood = slot == 3 ? slot_colour(3, row) * vec3(1.10, 1.08, 1.0) : slot_colour(0, row) * 0.85;
		float rough_bark = length(fwidth(v_at)) < 0.35
			? value_noise(vec3(v_at.x * 9.0, v_at.y * (slot == 3 ? 7.0 : 1.4), v_at.z * 9.0))
			: 0.5;
		wood *= slot == 3 ? mix(0.35, 1.0, smoothstep(0.24, 0.42, rough_bark)) : 0.55 + 0.75 * rough_bark;
		col = mix(col, wood * (v_kind.z > 0.25 ? 0.5 + leaf.r : 1.0), bark_mix);
	}

	// Snow lies on the tops and in the forks.
	float ice = v_kind.w;
	if (ice > 0.15) {
		float held = bark ? 0.15 : smoothstep(0.05, 0.75, dot(nws, v_up) + 0.55 * (leaf.r - 0.5));
		col = mix(col, tc_snow.rgb * vec3(0.52, 0.62, 0.80) * (0.55 + 0.5 * leaf.r), smoothstep(0.15, 0.6, ice) * held * (cover ? 0.35 : mix(0.20, 0.72, vary) * smoothstep(0.30, 0.62, leaf.r + 0.25 * v_look.x)));
	}

	vec3 sun = normalize(sun_dir);
	float sun_h = dot(v_up, sun);
	float day = mix(1.0, smoothstep(-0.12, 0.16, sun_h), day_night);
	float night = (1.0 - day) * day_night;
	// Skylight reaches the top of a crown and little of its underside.
	float open = shade * (0.60 + 0.40 * clamp(dot(nws, v_up) * 0.5 + 0.5, 0.0, 1.0));
	vec3 emit = col * open * vec3(0.74, 0.76, 0.62) * day + (col * night_level * 0.35 + air_moonlight(col, dot(nws, v_up)) * 2.2) * shade * night;
	NORMAL = normalize((VIEW_MATRIX * vec4(nws, 0.0)).xyz);
	ALBEDO = col * (0.35 + 0.65 * shade) * step(0.5, day_night);
	// The planet itself stands between the plants and a sun that has set.
	float up_yet = mix(1.0, smoothstep(-0.05, 0.03, sun_h), day_night);
	ALBEDO *= up_yet;
	if (day_night < 0.5) emit = col * shade;
	else if (!bark) BACKLIGHT = col * vec3(1.20, 1.15, 0.50) * (0.16 + 0.42 * leaf.g) * shade * up_yet;
	// Under a storm leaves lose the sun that shines through them, and hang wet and dark.
	float storm = u_air_mood.y * u_air_on;
	ALBEDO *= 1.0 - 0.12 * storm;
	BACKLIGHT *= 1.0 - 0.75 * storm;
	ROUGHNESS = 0.78;
	SPECULAR = bark ? 0.10 : 0.03;   // at a low sun the standard gloss turns every leaf white
	EMISSION = emit * (1.0 - 0.38 * storm);
}
