// Sprint 13: the scenery and the places' models (game/assets/art), one
// shader for all of them. The meshes carry palette slots, not colours (vertex
// COLOR: r slot / 15, g baked shade, b sway); the colour comes from the
// palette texture by slot and biome (game/scripts/scenery_palette.gd), so one
// mesh serves every biome.
//
// INSTANCE_CUSTOM (game/scripts/scenery_view.gd and places_view.gd):
//   x  the district (cell) it stands in, -1 for none: the live state read here
//   y  the palette row (the biome)
//   z  a seed, 0..1 (colour variation, sway phase, which trees a field clears);
//      for a village building (FOOD) the integer part is its group id, for a STYLED item its people id
//   w  flags (integer part, below) + age 0..1 (fraction: how long abandoned)
//
// What it may show of the game's state, and only from that state:
//   - lights at night only where people live (INHABITED);
//   - an amber roof where the year ahead looks thin (LEAN), red and slowly
//     breathing where they are hungry (HUNGRY);
//   - grey, sinking and grown over where a place was left (ABANDONED), and
//     charred where it burned (BURNED), less so as the decades pass;
//   - a ruin (RUIN, kind 3: the ruins family, Ruins That Remain) has its own forms by material and
//     stage, so it keeps its own colours (a people's wall colour on its daub) and only settles a
//     little into the ground as the age fraction (progress through the stage) runs, its works
//     flatter as they age; charred (with BURNED) only while it is fresh;
//   - trees cleared where the core has fields or many people (CLEARABLE);
//   - snow where the season's snow lies (texture A and D, as on the land).
// Motion is ambient and stops with time (u_planet_time): leaves and loose
// ends sway (SWAY), and only boats moored at a harbour with open sea trade
// rock on the water (BOB).
//
// Built From Every Age: a corner may carry a fixed material in COLOR.a
// (1 - m / 32; m 0, alpha 1, is the palette slot as above). A material keeps
// its own colour in every biome (gold stays gold, glass stays glass), so the
// structures show what a people builds with. The slot still says what the
// part is for: roofs (6) still show the food outlook and openings (13) still
// light at night. Only a material that takes paint (plaster, boards, barn red)
// takes the people's wall, trim and accent colours, and never on its roof.
// The table is MATERIALS in game/assets/art/src/societas_art.py.
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/surface_detail.gdshaderinc"

// Trees give way to the fields the ground paints (farmland.gdshaderinc): the
// same district record, holding radius and cultivated margin, without the
// strip pattern. Only the instance's own district is asked.
uniform sampler2D farm_layout : filter_nearest, repeat_disable;
uniform sampler2D terrain_noise_tex : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform float shadow_max_dist = 100.0;

vec4 field_record(int i) {
	return texelFetch(farm_layout, ivec2(i % 1024, i / 1024), 0);
}

float field_noise_2d(vec2 q, float s) {
	return textureLod(terrain_noise_tex, q * 0.18 + vec2(s * 0.37, s * 0.71), 0.0).r;
}

bool in_painted_field(vec3 up, int c) {
	if (c < 0 || textureSize(farm_layout, 0).x < 2) return false;
	vec4 lookup = field_record(c / 4);
	int m = c % 4;
	int index = int(m == 0 ? lookup.x : (m == 1 ? lookup.y : (m == 2 ? lookup.z : lookup.w)));
	if (index == 0) return false;
	float radius = radius_m * 0.001;
	vec4 district = field_record(index);
	float distance_km = length(up - district.xyz) * radius;
	float reach = district.w;
	if (distance_km >= reach) return false;
	float worked = max(fetch_g(c).g, fetch_herds(c));
	if (worked <= 0.0) return false;
	vec4 site = field_record(index + 1);
	vec4 axis = field_record(index + 2);
	vec3 delta = (up - site.xyz) * radius;
	float d = length(delta);
	if (d <= site.w) return false;
	vec2 q = vec2(dot(delta, axis.xyz), dot(delta, cross(site.xyz, axis.xyz)));
	float seed = float(c % 997) * 0.083;
	float pocket = field_noise_2d(q * 0.39, seed);
	float fold = field_noise_2d(q * 1.08, seed + 4.2);
	float valley = field_noise_2d(q * vec2(0.145, 0.32), seed + 9.1);
	float suitability = 0.43 * pocket + 0.21 * fold + 0.44 * worked + 0.48 * valley - 0.04;
	suitability -= 0.40 * distance_km / reach + 0.49 * d / reach;
	suitability = max(suitability, 0.75 * (1.0 - smoothstep(0.2, 1.8, d)));
	float yard = site.w * (1.0 + 0.38 * field_noise_2d(q * 16.0, seed));
	float edge = smoothstep(yard, yard + 0.015, d)
		* (1.0 - smoothstep(0.47 + 0.34 * valley, 0.77 + 0.23 * pocket, distance_km / reach));
	return suitability >= 0.06 && edge > 0.05;
}

global uniform float u_camera_altitude;
global uniform float u_zoom_blend;
global uniform float u_planet_time;
global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)

uniform sampler2D palette : source_color, filter_nearest, repeat_disable;
uniform int kind = 0;                 // 0 plants, 1 buildings, 2 roads, 3 stone and wood, 4 moored boats, 5 trade boats, 6 opening, 7 ground cover
uniform float society_season = 1.0;   // the society's season, 0..4 (0, 1 and 2 grow; the harvest ends 2; 3 is lean)
// Each village's food outlook by group id (places_view.gd _sync_food): 0 enough, 1/3 lean, 2/3 hungry.
uniform sampler2D village_food : filter_nearest, repeat_disable;
// Peoples You Can Tell Apart (game/scripts/people_look.gd): a village's people by group id (RG8: R + 256 G
// = people id + 1, 0 none), and each people's colours (RGBA8, 256 wide, bands of 10 rows: wall, roof, trim,
// accent, lender trims, field style; alpha 0 = no look, the biome palette stays). Read for FOOD and STYLED items of kinds 1 and 3.
uniform sampler2D village_people : filter_nearest, repeat_disable;
uniform sampler2D people_look : source_color, filter_nearest, repeat_disable;
// The distance band a node draws (world units from the camera, places_view.gd): an
// instance shows only while the camera is in [lod_near, lod_far) of it, so a
// place changes its level of detail without new buffers.
instance uniform float lod_near = 0.0;
instance uniform float lod_far = 100.0;
instance uniform bool foliage_range = false;
// foliage_range measures from the instance's direction on the unit sphere; the land is drawn exaggerated, so on
// high ground that distance counts the drawn height as well. The fine scenery (scenery_view.gd FINE_SPECS)
// measures to the instance itself.
instance uniform bool true_range = false;
// A multiplier on the instance's size (the fine tree cards stand a little larger, so a stand's crowns merge into a canopy).
instance uniform float grow = 1.0;
instance uniform vec2 foliage_blend = vec2(0.0);
instance uniform float fade_out = 0.0;
// A far tree card thins out between these distances (world units; 0 = never): the
// ones that stay grow to cover the gap, so the canopy keeps its weight while the
// terrain's own crown pattern takes over (scenery_view.gd FAR_THIN_KM).
instance uniform vec2 thin_range = vec2(0.0);

const int INHABITED = 1;
const int LEAN = 2;
const int HUNGRY = 4;
const int BURNED = 8;
const int ABANDONED = 16;
const int CLEARABLE = 32;
const int BOB = 64;
const int SWAY = 128;
const int DECIDUOUS = 256;
const int FOOD = 2048;
const int LANTERN = 4096;   // tested under kind == 3 only (A Living Town's lanterns)
const int WALK = 8192;      // tested under kind == 6 only (the opening's provisioning trips)
const int HEARTH = 16384;   // tested under kind == 6 only; its own bit, not LANTERN's
const int STYLED = 262144;  // the seed's integer part is a people id: its wall, roof, trim and accent colours (kinds 1 and 3)
const int BUFF_RED = 65536;  // kind 3 rock slots: desert rock, red-buff
const int BUFF_PALE = 131072; // paler buff
const int RUIN = 32768;     // tested under kind == 3 only (the bit PURPLE uses under kind 7): a ruin's model, the age fraction its progress
const int PURPLE = 32768;   // tested under kind == 7 only: lupin spikes and heather bloom (the paint slot) turn purple

// Fixed materials by index (sRGB), and per material: roughness, metallic, surface pattern, flags.
// Patterns: 0 none, 1 brick courses, 2 block courses, 3 roof courses, 4 log courses, 5 ribs, 6 cell grid, 7 window grid.
// Flags: 1 takes paint (a people's wall colour on slot 7), 2 glass (lit from within at night), 4 gleams.
const vec3 MAT_SRGB[32] = {
	vec3(0.0), vec3(0.47, 0.36, 0.25), vec3(0.66, 0.58, 0.36), vec3(0.58, 0.42, 0.28),
	vec3(0.62, 0.28, 0.19), vec3(0.91, 0.88, 0.81), vec3(0.80, 0.74, 0.62), vec3(0.47, 0.33, 0.21),
	vec3(0.82, 0.92, 0.98), vec3(0.56, 0.59, 0.63), vec3(0.24, 0.34, 0.42), vec3(1.00, 0.77, 0.30),
	vec3(0.40, 0.66, 0.57), vec3(0.28, 0.30, 0.34), vec3(0.67, 0.66, 0.63), vec3(0.94, 0.93, 0.90),
	vec3(0.74, 0.35, 0.21), vec3(0.34, 0.41, 0.21), vec3(0.89, 0.85, 0.73), vec3(0.72, 0.67, 0.38),
	vec3(0.68, 0.13, 0.10), vec3(0.14, 0.43, 0.72), vec3(0.23, 0.56, 0.43), vec3(0.74, 0.46, 0.31),
	vec3(0.24, 0.23, 0.23), vec3(0.56, 0.31, 0.19), vec3(0.11, 0.11, 0.12), vec3(0.86, 0.82, 0.72),
	vec3(0.66, 0.45, 0.23), vec3(0.10, 0.14, 0.28), vec3(0.58, 0.14, 0.11), vec3(0.42, 0.30, 0.18)
};
const vec4 MAT_PROP[32] = {
	vec4(0.88, 0.0, 0.0, 0.0), vec4(0.95, 0.0, 0.0, 0.0), vec4(0.9, 0.0, 0.0, 0.0), vec4(0.6, 0.0, 0.0, 0.0),
	vec4(0.85, 0.0, 1.0, 0.0), vec4(0.8, 0.0, 0.0, 1.0), vec4(0.8, 0.0, 2.0, 0.0), vec4(0.75, 0.0, 4.0, 1.0),
	vec4(0.15, 0.0, 2.0, 0.0), vec4(0.35, 0.8, 0.0, 0.0), vec4(0.05, 0.35, 7.0, 2.0), vec4(0.25, 1.0, 0.0, 4.0),
	vec4(0.55, 0.2, 3.0, 0.0), vec4(0.6, 0.0, 3.0, 0.0), vec4(0.9, 0.0, 0.0, 0.0), vec4(0.3, 0.0, 0.0, 0.0),
	vec4(0.7, 0.0, 3.0, 0.0), vec4(1.0, 0.0, 0.0, 0.0), vec4(0.6, 0.0, 0.0, 0.0), vec4(0.55, 0.0, 4.0, 0.0),
	vec4(0.35, 0.0, 0.0, 0.0), vec4(0.25, 0.1, 3.0, 4.0), vec4(0.3, 0.1, 3.0, 0.0), vec4(0.85, 0.0, 2.0, 0.0),
	vec4(0.8, 0.0, 2.0, 0.0), vec4(0.6, 0.3, 5.0, 0.0), vec4(0.7, 0.0, 0.0, 0.0), vec4(0.95, 0.0, 0.0, 0.0),
	vec4(0.35, 0.9, 0.0, 4.0), vec4(0.1, 0.5, 6.0, 0.0), vec4(0.7, 0.0, 4.0, 1.0), vec4(0.85, 0.0, 4.0, 0.0)
};
const int MAT_GLASS = 10;

varying vec2 v_sry;   // palette slot, palette row (the biome)
varying flat int v_mat;   // the fixed material (0: the palette slot)
varying vec3 model_pos;
varying flat int v_flags;
// The baked shade and the instance's age, seed and district share one varying (the shader is at the
// varying limit since the close detail's normal and basis).
varying vec4 v_pack;
#define v_shade v_pack.x
#define v_age v_pack.y
#define v_seed v_pack.z
#define v_cell v_pack.w
varying vec3 v_up;
varying vec3 v_normal_ws;
varying vec3 v_model_n;   // the model-space normal and the model's turn into the world, for the close detail
varying mat3 v_basis;
varying flat int v_people;      // the people this item shows (-1: none)
varying flat vec3 v_own_col;    // matching people_look colour for this vertex's slot
varying flat float v_ice_val;   // hoisted per-instance seasonal ice
varying flat int v_wmark;       // hoisted per-instance rock weathering mark

float hash11(float p) {
	p = fract(p * 0.1031);
	p *= p + 33.33;
	p *= p + p;
	return fract(p);
}

// The surface pattern of a material (a multiplier, near 1), faded before it aliases. `q` is the model-space point.
float material_pattern(int pattern, vec3 q) {
	if (pattern == 0 || pattern == 3) return 1.0;
	float run = q.x + q.z;   // along the wall, whichever way it faces
	if (pattern == 1 || pattern == 2 || pattern == 4) {
		float h = pattern == 1 ? 0.28 : (pattern == 2 ? 0.62 : 0.36);
		float course = q.y / h;
		float row = floor(course);
		float l = pattern == 1 ? 0.56 : 1.3;
		float joint = fract(run / l + 0.5 * mod(row, 2.0));
		float detail = 1.0 - smoothstep(0.25, 0.8, fwidth(course));
		float bed = smoothstep(0.0, 0.09, fract(course)) * smoothstep(1.0, 0.91, fract(course));
		float head = pattern == 4 ? 1.0 : smoothstep(0.0, 0.05, joint) * smoothstep(1.0, 0.95, joint);
		float tone = 0.9 + 0.2 * hash11(row * 7.3 + floor(run / l + 0.5 * mod(row, 2.0)) * 3.1);
		float log_round = pattern == 4 ? 0.78 + 0.22 * sin(fract(course) * PI) : 1.0;
		return mix(1.0, mix(1.12, tone * log_round, bed * head), detail);
	}
	if (pattern == 5) {
		float rib = run * 6.0;
		return mix(1.0, 0.84 + 0.16 * abs(sin(rib * PI)), 1.0 - smoothstep(0.3, 0.9, fwidth(rib)));
	}
	// 6 cells, 7 window grid: frames between panes.
	vec2 g = pattern == 6 ? vec2(run, q.y) / 1.1 : vec2(run / 1.6, q.y / 1.5);
	vec2 f = abs(fract(g) - 0.5);
	float frame = step(0.44, max(f.x, f.y));
	float detail = 1.0 - smoothstep(0.3, 0.9, max(fwidth(g.x), fwidth(g.y)));
	return mix(1.0, mix(1.0, pattern == 6 ? 2.2 : 1.9, frame), detail);
}

void vertex() {
	vec4 ic = INSTANCE_CUSTOM;
	v_cell = ic.x;
	v_flags = int(floor(ic.w));
	v_age = fract(ic.w);
	v_seed = ((v_flags & (FOOD | STYLED)) != 0) ? fract(ic.z) : ic.z;
	vec3 origin = (MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	// Rotate the already rebased instance origin, as the terrain does.
	MODELVIEW_MATRIX[3] = VIEW_MATRIX * vec4(origin, 1.0);
	v_up = normalize(origin + u_world_origin);
	// Scenery tiles are indexed on the sphere. Use the same distance here and
	// give each instance a stable switch point, shared by its two LODs.
	// The main camera, not the current one: in the sun's shadow pass the camera is the light, and the bands would hide every caster.
	float cam_d = distance(MAIN_CAM_INV_VIEW_MATRIX[3].xyz + u_world_origin, (foliage_range && !true_range) ? v_up : origin + u_world_origin);
	vec2 jitter = foliage_blend * (2.0 * hash11(v_seed + 0.37) - 1.0);
	float near_d = lod_near + jitter.x;
	float far_d = lod_far + jitter.y;
	float scale = (cam_d >= near_d && cam_d < far_d) ? 1.0 : 0.0;
	if (scale > 0.0 && distance(INV_VIEW_MATRIX[3].xyz, MAIN_CAM_INV_VIEW_MATRIX[3].xyz) > 0.0005 && cam_d > shadow_max_dist) {
		scale = 0.0;
	}
	if (scale > 0.0 && fade_out > 0.0) {
		scale *= 1.0 - smoothstep(max(near_d, far_d - fade_out), far_d, cam_d);
	}
	if (scale > 0.0 && thin_range.y > 0.0) {
		float thin = smoothstep(thin_range.x, thin_range.y, cam_d);
		if (fract(v_seed * 7.31 + 0.19) > mix(1.0, 0.5, thin)) scale = 0.0;
	}
	int cell = int(round(v_cell));
	// Land the core has put under fields or under many people is cleared of trees.
	if (scale > 0.0 && (v_flags & CLEARABLE) != 0 && cell >= 0 && society_on > 0.0) {
		float g_raw = texelFetch(data_g, texel(cell), 0).g;
		float fields = g_raw < 0.755 ? g_raw / 0.75 : 0.0;
		float herds = g_raw >= 0.755 ? clamp((g_raw - 0.76) / 0.24, 0.0, 1.0) : 0.0;
		float population = culture_tex_on > 0.0 ? fetch_h(cell).b : 0.0;
		if (fields > 0.004 || population > 0.62) {
			float pockets = working_land(v_up);
			if (v_seed < woodland_clearance(fields, population, pockets)) {
				scale = 0.0;
			}
		}
		// A few hedgerow trees stay on a field's margins; none stand in the crop.
		if (scale > 0.0 && (fields > 0.0 || herds > 0.0) && fract(v_seed * 13.7) > 0.03 && in_painted_field(v_up, cell)) {
			scale = 0.0;
		}
	}
	v_people = -1;
	v_own_col = vec3(0.0);
	v_ice_val = 0.0;
	v_wmark = 0;
	v_mat = 0;
	if (scale <= 0.0) {
		v_sry = vec2(0.0);
		v_shade = 0.0;
		model_pos = vec3(0.0);
		v_normal_ws = v_up;
		v_model_n = vec3(0.0, 1.0, 0.0);
		v_basis = mat3(1.0);
		VERTEX = vec3(0.0);
	} else {
		float v_slot = floor(COLOR.r * 15.0 + 0.5);
		int slot_i = int(v_slot);
		v_mat = clamp(int(round((1.0 - COLOR.a) * 32.0)), 0, 31);
		v_shade = COLOR.g;
		model_pos = VERTEX;
		float sway = COLOR.b;
		v_sry = vec2(v_slot, ic.y);
		if (cell >= 0) {
			v_ice_val = season_ice(fetch_a(cell).a, fetch_d(cell).a, v_up);
			if (kind == 3 && (slot_i == 3 || slot_i == 4) && culture_tex_on > 0.0) {
				v_wmark = int(round(fetch_h(cell).a * 255.0)) >> 4;
			}
		}
		if ((v_flags & FOOD) != 0) {
			// The village's outlook, live: no relayout when it changes.
			int gid = int(floor(ic.z));
			int outlook = int(round(texelFetch(village_food, ivec2(gid % 256, (gid / 256) % 256), 0).r * 3.0));
			v_flags = (v_flags & ~(LEAN | HUNGRY)) | (outlook == 1 ? LEAN : (outlook == 2 ? HUNGRY : 0));
			vec4 vp = texelFetch(village_people, ivec2(gid % 256, (gid / 256) % 256), 0);
			v_people = int(round(vp.r * 255.0)) + 256 * int(round(vp.g * 255.0)) - 1;
		} else if ((v_flags & STYLED) != 0) {
			v_people = int(floor(ic.z));
		}
		if (v_people >= 0 && (kind == 1 || kind == 3)) {
			int look_row = -1;
			if (slot_i == 7 || (slot_i == 5 && kind == 1 && v_mat == 0)) look_row = 0;
			else if (slot_i == 6) look_row = 1;
			else if (slot_i == 15) look_row = 2;
			else if (slot_i == 12) look_row = 3;
			if (look_row >= 0) {
				int px = v_people % 256;
				int py = ((v_people / 256) % 4) * 10;   // PeopleLook.ROWS
				vec4 picked = texelFetch(people_look, ivec2(px, py + look_row), 0);
				if (picked.a < 0.5) {
					v_people = -1;
				} else {
					v_own_col = picked.rgb;
				}
			} else {
				v_people = -1;
			}
		} else {
			v_people = -1;
		}
		float t = u_planet_time;
		// A left place sinks into the ground over the decades.
		if (kind == 3 && (v_flags & RUIN) != 0) {
			// A ruin's form is its stage's; within the stage it settles a little and flattens.
			VERTEX.y -= v_age * 0.3;
			VERTEX.y *= 1.0 - 0.5 * v_age;
		} else if ((v_flags & (ABANDONED | BURNED)) != 0) {
			VERTEX.y -= v_age * 1.4;
			VERTEX.y *= 1.0 - 0.45 * v_age;
		}
		if ((v_flags & SWAY) != 0) {
			float ph = v_seed * 6.283;
			float h = max(VERTEX.y, 0.0);
			VERTEX.xz += sway * vec2(sin(t * 0.9 + ph), cos(t * 0.71 + ph * 1.3)) * (0.10 + 0.012 * h);
		}
		if ((v_flags & BOB) != 0) {
			float ph = v_seed * 6.283;
			VERTEX.y += 0.12 * sin(t * 1.15 + ph) + VERTEX.x * 0.03 * sin(t * 0.83 + ph * 2.0);
		}
		if (kind == 6) {
			if ((v_flags & HEARTH) != 0) {
				VERTEX.x += sway * 0.22 * sin(t * (v_slot == 12.0 ? 1.8 : 9.0) + VERTEX.y * 2.7);
				VERTEX.y += sway * 0.12 * sin(t * 6.3 + v_slot);
			}
			if ((v_flags & WALK) != 0) {
				// Show the recorded provisioning trip once within the visible season.
				float journey = smoothstep(0.0, 0.78, fract(society_season));
				VERTEX.z += 1.15 * journey;
				VERTEX.y += 0.07 * sin(journey * 50.0) * sin(journey * PI);
			}
		}
		// Individual trees vary in crown spread and lean. The same seed at
		// all distances keeps the stem planted across detail transitions.
		if (kind == 0) {
			float habit = hash11(v_seed * 77.0);
			float tropics = step(12.5, ic.y);
			VERTEX.xz *= mix(0.88, 1.26, habit) + tropics * 0.21;
			VERTEX.xz += max(VERTEX.y, 0.0) * vec2(habit - 0.5, hash11(habit * 3.6) - 0.5) * 0.135;
		}
		// Sprint 14: no scale by the camera's height. A model keeps its size on the land at every
		// zoom (they grew up to 2.4 times from afar before, so places outgrew the trees and fields).
		VERTEX *= scale * grow;
		v_normal_ws = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
		v_model_n = NORMAL;
		v_basis = mat3(normalize(MODEL_MATRIX[0].xyz), normalize(MODEL_MATRIX[1].xyz), normalize(MODEL_MATRIX[2].xyz));
	}
}

void fragment() {
	int slot = int(v_sry.x);
	int row = int(v_sry.y + 0.5);
	vec3 col = texelFetch(palette, ivec2(slot, clamp(row, 0, 15)), 0).rgb;
	// Each plant and stone its own shade.
	float vary = hash11(v_seed * 97.0 + float(slot) * 13.0);
	col *= mix(0.86, 1.12, vary);
	int mat = v_mat;
	vec4 mprop = MAT_PROP[mat];
	int mflags = int(mprop.w);
	if (mat > 0) {
		// A fixed material: its own colour in every biome, its own surface.
		col = pow(MAT_SRGB[mat], vec3(2.2)) * mix(0.92, 1.07, vary) * material_pattern(int(mprop.z), model_pos);
	}
	int cell = int(round(v_cell));

	// The track and its kerbs use the same stone and soil slots as
	// buildings. Keep their long runs close to the surrounding earth.
	if (kind == 2) {
		vec3 earth = slot == 3 || slot == 4 ? vec3(0.195, 0.153, 0.107) : vec3(0.145, 0.087, 0.043);
		col = mix(earth, col, 0.12);
	}

	// A people's own look (people_look.gd): walls (daub), roofing (thatch), trim (paint) and accent (cloth)
	// take its colours, mostly, so the place still stands in its land. Left, burned and the food outlook
	// act on the result below, so they still win.
	// A fixed material keeps its own colour, unless it takes paint (and then not on the roof).
	if (v_people >= 0 && (mat == 0 || ((mflags & 1) != 0 && slot != 6))) {
		float amount = 0.0;
		// Seen from the middle zoom (the LOD1 band) the models are small: the people's colour takes over more.
		float far_look = lod_near > 0.0 ? 0.16 : 0.0;
		if (slot == 7 || slot == 6) { amount = 0.78 + far_look; }
		else if (slot == 15 || slot == 12) { amount = 0.88; }
		else if (slot == 5 && kind == 1 && mat == 0) { amount = 0.30; }   // timber walls and beams take the wall's lightness
		col = mix(col, v_own_col * mix(0.86, 1.12, vary), amount);
	}

	// Lupin and heather bloom: the paint slot, purple (a poppy keeps the palette's red).
	if (kind == 7 && slot == 15 && (v_flags & PURPLE) != 0) {
		vec3 bloom = mix(vec3(0.46, 0.26, 0.80), vec3(0.72, 0.34, 0.74), vary);
		col = bloom * bloom;
	}
	if (kind == 3 && (slot == 3 || slot == 4) && (v_flags & (BUFF_RED | BUFF_PALE)) != 0) {
		// Desert rock leans toward ochre but keeps its own light and dark (the model's strata and shaded sides):
		// the hue is pulled toward a buff of the same luminance, not replaced.
		bool red = (v_flags & BUFF_RED) != 0;
		vec3 dir = red ? vec3(1.0, 0.54, 0.26) : vec3(1.0, 0.90, 0.76);
		float l = dot(col, vec3(0.3, 0.59, 0.11));
		vec3 buff = dir / dot(dir, vec3(0.3, 0.59, 0.11)) * l * (red ? 1.15 : 1.1);
		col = mix(col, buff, red ? 0.9 : 0.3);
	}
	if (v_wmark > 0) {
		float layer = v_wmark == 4 ? model_pos.x : model_pos.y;
		float vein = abs(fract(layer * 3.0 + v_seed + 0.07 * sin(model_pos.z * 18.0)) - 0.5);
		float width = v_wmark == 7 ? 0.035 : 0.13;
		col = mix(col, weathering(v_wmark), 0.8 * (1.0 - smoothstep(width, width + 0.05, vein)));
	}
	bool crown = kind == 0 && (slot == 1 || slot == 2);
	// Tree to tree: broadleaf crowns run from yellow-green to deep green by the tree's seed,
	// evergreens only a little (they stay green).
	if (crown) {
		float tone = hash11(v_seed * 41.0 + 3.7);
		if ((v_flags & DECIDUOUS) != 0) {
			col *= mix(vec3(0.74, 0.90, 0.80), vec3(1.30, 1.16, 0.52), tone);
		} else {
			col *= mix(vec3(0.36, 0.65, 0.87), vec3(0.70, 0.88, 0.79), tone);
		}
	}
	// Group leaf clusters in model space so the dapple stays attached as branches move.
	if (crown || (kind == 7 && (slot == 1 || slot == 2))) {
		float lightness = dot(col, vec3(0.27, 0.62, 0.11));
		col = mix(col, lightness * vec3(0.60, 0.69, 0.29), 0.73);
		if (row == 4 || row == 9) {
			col *= mix(vec3(0.42, 0.64, 0.84), vec3(0.78, 0.87, 0.91), vary);
		} else if (row == 5 || row == 6 || row == 10 || row == 12) {
			col *= vec3(1.29, 0.93, 0.61);
		} else if (row == 13 || row == 14) {
			col *= mix(vec3(0.52, 0.72, 1.14), vec3(1.08, 0.94, 0.96), vary);
		}
		float near_leaf = 1.0 - smoothstep(0.14, 0.75, length(fwidth(model_pos)));
		if (near_leaf > 0.0) {
			float fleck = value_noise(model_pos * 2.8 + vec3(v_seed * 4.1));
			fleck = mix(fleck, value_noise(model_pos * 6.5), 0.35 * near_leaf);
			col *= mix(1.0, 0.48 + 0.98 * smoothstep(0.22, 0.79, fleck), near_leaf);
			// Gaps are anchored to the branches. Dissolve the smallest holes
			// before a leaf cluster shrinks below a pixel.
			if (fleck < 0.355 * near_leaf) discard;
		}
	}
	// Leaves turn in autumn and thin in the lean season (broadleaf trees of the temperate biomes).
	// Each tree turns red, orange or gold, and a few turn late or hold their green.
	if ((v_flags & DECIDUOUS) != 0 && (slot == 1 || slot == 2)) {
		float autumn = smoothstep(2.2, 2.8, society_season) * (1.0 - smoothstep(3.6, 3.95, society_season));
		float pick = hash11(v_seed * 71.0 + 1.3);
		float late = hash11(v_seed * 29.0 + 5.1);
		vec3 gold = vec3(0.93, 0.68, 0.14);
		vec3 orange = vec3(0.92, 0.40, 0.08);
		vec3 red = vec3(0.78, 0.15, 0.09);
		vec3 turned = pick < 0.34 ? red : (pick < 0.68 ? orange : gold);
		turned *= (slot == 2 ? 1.12 : 0.94) * mix(0.9, 1.1, vary);
		float amount = clamp(autumn * 1.4 - 0.4 * late, 0.0, 1.0) * (late > 0.92 ? 0.3 : 1.0);
		col = mix(col, turned * turned, amount * 0.92);
		col = mix(col, col * vec3(0.78, 0.72, 0.66), smoothstep(3.2, 3.6, society_season) * (1.0 - smoothstep(3.8, 3.98, society_season)));
	}
	// A crown reads as a rounded volume: darker beneath and low down, lighter on top.
	vec3 nws0 = normalize(v_normal_ws);
	if (crown) {
		float under = smoothstep(0.55, -0.6, dot(nws0, v_up));
		col *= mix(1.03, 0.68, under);
		col *= mix(vec3(0.64, 0.79, 0.88), vec3(1.18, 1.04, 0.87), smoothstep(0.35, 0.94, v_shade));
	}
	bool built = kind == 1;
	bool roof = slot == 6 || (slot == 4 && built);
	// Courses follow the roof pitch. Fade the seams before they alias at district scale.
	if (built && roof && (mat == 0 || int(mprop.z) == 3)) {
		float course = model_pos.y * 1.85;
		float tile = model_pos.x * 1.4 + floor(course) * 0.5;
		float detail = 1.0 - smoothstep(0.28, 0.85, fwidth(course));
		float seam = smoothstep(0.0, 0.24, fract(course));
		float reed = hash11(floor(tile) + floor(course) * 14.0);
		col *= mix(1.0, (0.53 + 0.46 * seam) * (0.74 + reed * 0.32), detail);
	}
	// Close-range surface detail (surface_detail.gdshaderinc): bark, leaves, planks, thatch, daub,
	// stone, cloth and the rest, modelled in Blender, laid on in the model's own metres by what each
	// face is made of. It only modulates the colour above, so the people's colours and every state
	// below still show; from afar it is not drawn.
	int detail_layer = model_layer(slot, mat, kind);
	vec3 mp_dx = dFdx(model_pos);
	vec3 mp_dy = dFdy(model_pos);
	float sd_on = detail_layer >= 0 ? sd_fade_model(max(length(mp_dx), length(mp_dy))) : 0.0;
	float sd_rough = 0.85;
	if (sd_on > 0.001) {
		vec3 n_model = normalize(v_model_n);
		vec3 n_bent;
		SurfaceDetail sd = model_detail(model_pos, mp_dx, mp_dy, n_model, detail_layer, n_bent);
		col *= mix(vec3(1.0), sd.tint * mix(1.0, sd.ao, 0.6), sd_on);
		vec3 n_world = normalize(v_basis * mix(n_model, n_bent, sd_on));
		vec3 n_view = normalize((VIEW_MATRIX * vec4(n_world, 0.0)).xyz);
		NORMAL = FRONT_FACING ? n_view : -n_view;
		sd_rough = sd.rough;
	}
	// A left place: grey, grown over on top; charred where it burned.
	float left = ((v_flags & ABANDONED) != 0) ? 1.0 : 0.0;
	if (left > 0.0) {
		float g = dot(col, vec3(0.3, 0.59, 0.11));
		col = mix(col, vec3(g) * vec3(0.92, 0.94, 0.90), 0.6) * 0.82;
		float top = smoothstep(0.35, 0.9, dot(normalize(v_normal_ws), v_up));
		col = mix(col, texelFetch(palette, ivec2(14, clamp(row, 0, 15)), 0).rgb, top * (0.35 + 0.5 * v_age));
	}
	if (kind == 3 && (v_flags & RUIN) != 0) {
		// Weathering: paler and greyer as the stage runs, a little moss on the tops.
		float g = dot(col, vec3(0.3, 0.59, 0.11));
		col = mix(col, vec3(g), 0.2 + 0.25 * v_age) * 0.94;   // never as bright as a lived-in place, even fresh
		float top = smoothstep(0.35, 0.9, dot(normalize(v_normal_ws), v_up));
		if (slot != 14 && slot != 13) col = mix(col, texelFetch(palette, ivec2(14, clamp(row, 0, 15)), 0).rgb, top * 0.3 * v_age);
		if (slot == 13) {
			// Char (the scorch a fire leaves): dark ash, not a hole, and it greens over as the years pass.
			col = max(col, vec3(0.13, 0.115, 0.1));
			col = mix(col, texelFetch(palette, ivec2(14, clamp(row, 0, 15)), 0).rgb * 0.9, smoothstep(0.05, 0.8, v_age) * 0.92);
		}
	}
	if ((v_flags & BURNED) != 0 && (slot == 5 || slot == 6 || slot == 7 || slot == 0)) {
		col = mix(col, vec3(0.06, 0.05, 0.045), 0.85 * (1.0 - 0.6 * v_age));
	}

	// Preserve the -1 sentinel for spans without a cell. Truncating -0.5
	// to zero gave tropical roads the snow cover of district zero.
	vec3 nws = normalize(v_normal_ws);
	if (cell >= 0 && v_ice_val > 0.15) {
		float ice = v_ice_val;
		float up_d = dot(nws, v_up);
		float facing = smoothstep(0.25, 0.75, up_d);
		float cover = 0.9;
		if (kind == 0) {
			// Snow rests on the crown's tiers (the same ice as the ground beneath), not on bark.
			float pocket = value_noise(model_pos * 1.65 + vec3(v_seed));
			facing = slot == 0 ? 0.0 : smoothstep(0.11, 0.81, up_d + 0.53 * (pocket - 0.5));
			cover = mix(0.15, 0.46, hash11(v_seed * 13.0 + 0.7)) * smoothstep(0.34, 0.71, pocket);
		} else if (kind == 7) {
			facing = slot == 0 ? 0.0 : facing;
			cover = 0.3;   // low growth shows through the snow
		} else if (kind == 3 && (slot == 3 || slot == 4)) {
			facing = smoothstep(0.15, 0.6, up_d);   // stones are capped on their tops
		}
		col = mix(col, tc_snow.rgb, smoothstep(0.15, 0.6, ice) * facing * cover);
	}

	// Night, day and the hearths.
	vec3 sun = normalize(sun_dir);
	float sun_h = dot(v_up, sun);
	float day = mix(1.0, smoothstep(-0.12, 0.16, sun_h), day_night);
	float night = (1.0 - day) * day_night;
	vec3 emit = col * v_shade * vec3(0.20, 0.22, 0.26) * day;  // skylight fill, so shaded sides aren't black
	emit += col * night_level * 0.35 * night;
	if (crown) {
		// Transmitted light softens the backs of the leaf clusters.
		float backlight = 1.0 - smoothstep(-0.28, 0.52, dot(nws, sun));
		emit += (col * 0.32 + vec3(0.009, 0.014, 0.006)) * backlight * day;
		// A soft sunlit rim on the sun's side, warm, so crowns lift off the ground behind them.
		float rim = pow(1.0 - clamp(dot(nws, -CAMERA_DIRECTION_WORLD), 0.0, 1.0), 2.5);
		emit += col * vec3(1.0, 0.84, 0.58) * rim * smoothstep(-0.1, 0.5, dot(nws, sun)) * 0.45 * day;
	}
	if (built) {
		if (slot == 6 && mat == 0) col *= vec3(0.78, 0.54, 0.32);
		if (slot == 4 && mat == 0) col *= vec3(0.7, 0.79, 0.97);
		bool lived = (v_flags & INHABITED) != 0;
		bool glass = (mflags & 2) != 0;
		if (lived && slot == 13) {
			// A recess catches very little daylight. Warm light takes over at dusk.
			emit += vec3(1.35, 0.61, 0.14) * ((glass ? 0.012 : 0.026) + 1.15 * night);
		} else if (lived && glass) {
			// A wall of glass: some of its panes lit at night, room by room.
			vec2 pane = floor(vec2(model_pos.x + model_pos.z, model_pos.y) / vec2(1.6, 1.5));
			float on = step(0.45, hash11(pane.x * 17.0 + pane.y * 3.7 + v_seed * 11.0));
			emit += vec3(1.25, 0.82, 0.42) * on * 0.9 * night;
		}
		// The year ahead (the core's food outlook): amber where it looks thin, red where they are hungry.
		if (roof && (v_flags & HUNGRY) != 0) {
			float breathe = 0.75 + 0.25 * sin(u_planet_time * 3.0 + v_seed * 6.0);
			col = mix(col, vec3(0.80, 0.16, 0.10), 0.62);
			emit += vec3(0.9, 0.12, 0.06) * 0.22 * breathe;
		} else if (roof && (v_flags & LEAN) != 0) {
			col = mix(col, vec3(0.92, 0.50, 0.12), 0.45);
		}
	}
	if (mat > 0) {
		// Glass shows the sky by day; gold and glaze catch the light; ice glows faintly from within.
		if ((mflags & 2) != 0) emit += vec3(0.10, 0.15, 0.22) * day;
		if ((mflags & 4) != 0) emit += col * 0.16 * day;
		if (mat == 8) emit += col * 0.10;
	}
	if (kind == 3 && (v_flags & LANTERN) != 0 && slot == 13) {
		// Ambient town street lanterns: warm evening glow, strictly independent of economic state.
		emit += vec3(1.50, 0.96, 0.36) * (0.28 + 1.35 * night);
	}
	if (kind == 5) {
		// Trade boats and town carriers: sails, imported paint bands, and golden grain read clearly.
		if (slot == 12) emit += col * 0.35;
		if (slot == 15) emit += col * 0.22;
		if (slot == 10) emit += col * 0.14;
	}

	ALBEDO = col * v_shade * step(0.5, day_night);  // lit by the sun; none in even lighting (below)
	if (day_night < 0.5) {
		// Even lighting (Part 1's instruments): drawn in its own colour.
		emit = col * v_shade;
	}
	if (kind == 6 && (v_flags & HEARTH) != 0 && (slot == 15 || slot == 10)) {
		emit += (slot == 15 ? vec3(1.2, 0.25, 0.052) : vec3(1.6, 0.88, 0.19)) *
			(0.81 + 0.19 * sin(u_planet_time * 8.0 + v_seed * 6.0));
	}
	ROUGHNESS = mix(mat > 0 ? mprop.x : (slot == 12 ? 0.7 : 0.88), sd_rough, 0.5 * sd_on);
	SPECULAR = mat > 0 ? mix(0.12, 0.6, 1.0 - mprop.x) : 0.12;
	METALLIC = mat > 0 ? mprop.y : 0.0;
	EMISSION = emit;
}
