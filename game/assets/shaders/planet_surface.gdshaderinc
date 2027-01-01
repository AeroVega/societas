// The same drainage and elevation hierarchy on the orbital and streamed meshes.
uniform bool basins_on = false;
uniform sampler2D basins : filter_linear_mipmap, repeat_enable;

vec3 regional_colour(vec3 colour, vec3 up, vec3 normal_ws, float land, float above, float ice, float km) {
	float high = smoothstep(65.0, 960.0, km);
	float shade = dot(normal_ws - up, sun_dir);
	float coast = 1.0 - smoothstep(0.0, 145.0, abs(above));
	float ridges = smoothstep(340.0, 2700.0, above);
	vec3 ground = colour * mix(vec3(0.88, 0.96, 0.92), vec3(0.88, 0.79, 0.74), ridges);
	ground = mix(ground, vec3(0.25, 0.29, 0.32), 0.21 * ridges);
	ground *= clamp(1.0 + shade * 1.15, 0.63, 1.31);
	ground = mix(ground, vec3(0.64, 0.54, 0.34), 0.36 * coast);
	if (basins_on && km > 240.0) {
		vec2 uv = vec2(0.5 + atan(up.z, up.x) / (2.0 * PI), 0.5 - asin(clamp(up.y, -1.0, 1.0)) / PI);
		float ink = textureLod(basins, uv, clamp(log2(km / 3700.0), 0.0, 3.5)).r;
		ground = mix(ground, vec3(0.017, 0.135, 0.17), smoothstep(0.06, 0.75, ink) * smoothstep(240.0, 980.0, km));
	}
	vec3 water = mix(colour * vec3(0.65, 0.78, 0.91), vec3(0.022, 0.165, 0.190), coast * 0.66);
	return mix(colour, mix(water, ground, land), high * (1.0 - smoothstep(0.2, 0.9, ice)));
}

// The great rivers from high up: a dark thread in a band of damp ground.
// (`from_km`: how high the eye must be; lower down the streamed ground draws each river itself)
vec3 far_rivers(vec3 ground, vec3 up, Relief r, float snow, float km, float from_km) {
	if (!basins_on) return ground;
	vec2 uv = vec2(0.5 + atan(up.z, up.x) / (2.0 * PI), 0.5 - asin(clamp(up.y, -1.0, 1.0)) / PI);
	float ink = textureLod(basins, uv, 0.0).r * smoothstep(from_km, 1.7 * from_km, km) * (1.0 - snow);
	ground = mix(ground, ground * vec3(0.70, 0.78, 0.68), 0.45 * smoothstep(0.05, 0.6, ink));
	return mix(ground, vec3(0.034, 0.088, 0.108), 0.70 * smoothstep(0.66, 0.95, ink));
}

// Shared spatial-shader surface synthesis for the planetary globe (globe.gdshader)
// and regional close-up patch (region.gdshader):
//   - World-space triplanar FastNoiseLite + multi-octave procedural terrain detail
//   - Elevation, moisture, and slope (NORMAL.y / radial slope) biome blending
//   - Bathymetric Beer-Lambert ocean absorption, dual-layer animated wave normals,
//     Fresnel sky reflections, and organic shoreline foam
//   - Night-side hearth lights
//   - Physically plausible DirectionalLight3D + soft PCF shadow lighting with
//     atmospheric Rayleigh transmission and GGX specular.

global uniform float u_camera_altitude;  // camera height above unit sphere (0.006 close-up .. 5.0 orbit)
global uniform float u_zoom_blend;       // 0.0 regional/close-up -> 1.0 planetary/orbital
global uniform float u_planet_time;      // continuous view animation time (seconds)

#include "res://assets/shaders/air.gdshaderinc"

uniform sampler2D terrain_noise_tex : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler2D terrain_normal_tex : hint_normal, filter_linear_mipmap, repeat_enable;
uniform sampler2D water_normal_tex : hint_normal, filter_linear_mipmap, repeat_enable;


// Sprint 10, the land you can read. Relief shading from a light fixed to the
// view (upper left of the screen, like a map's hillshade), so slopes, ridges
// and cuts read at any hour of the planet's day; contour lines every few
// hundred metres of the simulation's own heights; the land's cover drawn as
// patterns (canopy, grass, scrub, sand). Fields and grazing land are drawn by the region pass.
uniform float land_relief = 1.0;         // 0: off (tool runs comparing before and after), 1: on
uniform float land_contours = 1.0;
uniform float land_patterns = 1.0;
uniform float society_season = 1.0;    // Part 2 crop & deciduous season, 0..4 (default 1.0 on globe)

// Three numbers of a whole cell's own (PCG3D, Jarzynski and Olano 2020). hash12 and hash22 come
// close to repeating every 97 cells, which shows as a pattern over open country.
vec3 cell_hash(vec2 cell) {
	uvec3 v = uvec3(uvec2(ivec2(cell) + ivec2(1048576)), 7u) * 1664525u + 1013904223u;
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	v ^= v >> uvec3(16u);
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	return vec3(v) / 4294967295.0;
}

vec2 hash22(vec2 p) {
	vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.xx + p3.yz) * p3.zy);
}

float hash12(vec2 p) {
	vec3 p3 = fract(vec3(p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

// Cellular noise: the distance to the nearest scattered point (x), and a
// hash of that point's cell (y).
vec2 cellular(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	float best = 8.0;
	float id = 0.0;
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			vec2 o = vec2(float(x), float(y));
			vec2 r = o + hash22(i + o) * 0.8 + 0.1 - f;
			float d = dot(r, r);
			if (d < best) {
				best = d;
				id = hash12(i + o + 17.0);
			}
		}
	}
	return vec2(sqrt(best), id);
}

// How much of a pattern of this size (km) shows at this pixel: 1 when it
// spans several pixels, 0 when it would shimmer.
float pattern_shown(vec2 lp, float size_km) {
	float px = max(length(fwidth(lp)), 1e-5);
	return 1.0 - smoothstep(size_km * 0.25, size_km * 0.7, px);
}

// pattern_shown for a pixel size (km) already measured.
float shown_at(float px, float size_km) {
	return 1.0 - smoothstep(size_km * 0.25, size_km * 0.7, px);
}

// The land's cover as a pattern over its colour: forest crowns where it is
// wet, grass where it is drier, scattered bushes on dry land, wind-laid
// ripples in the desert. Strength follows how much plant cover life gives.
// `bare` (salt crusts, basalt) keeps the dry land's bushes and ripples off.
vec3 cover_pattern(vec3 col, vec2 lp, float px, float annual_t, float annual_rain, float plants, float h, float bare) {
	float warm = smoothstep(-4.0, 6.0, annual_t);
	float forest = smoothstep(700.0, 1300.0, annual_rain) * warm * plants;
	float grass = smoothstep(220.0, 450.0, annual_rain) * (1.0 - smoothstep(800.0, 1300.0, annual_rain)) * warm * plants;
	float dry = (1.0 - smoothstep(220.0, 500.0, annual_rain)) * (1.0 - bare);
	// Forest: a darker, greener floor mottled in soft, irregular stands (the
	// instanced trees and, past them, the terrain's crowns draw the trees; a
	// cell pattern here read as cobbles close up).
	if (forest > 0.01) {
		vec3 n = texture(terrain_noise_tex, lp / 5.0).rgb;
		float stand = mix(0.84, 1.04, n.r * 0.7 + n.b * 0.3);
		col = mix(col, col * vec3(0.80, 0.97, 0.80) * stand, forest * land_patterns);
	}
	// Grassland: smooth and pale, faint streaks.
	if (grass > 0.01) {
		float near = shown_at(px, 0.5);
		float streak = 0.5 + 0.5 * sin((lp.x * 0.8 + lp.y * 2.6) * 3.0 + 3.0 * sin(lp.x * 0.37 + lp.y * 0.21));
		col = mix(col, col * vec3(1.06, 1.07, 0.96) * mix(1.0, mix(0.96, 1.03, streak), near), grass * 0.6 * land_patterns);
	}
	// Dry land: bushes as scattered dark dots; in the desert, ripples.
	if (dry > 0.01 && h > 0.0) {
		float near = shown_at(px, 0.45);
		if (near > 0.001) {
			if (plants > 0.001) {
				vec2 c = cellular(lp / 0.45);
				float bush = (1.0 - smoothstep(0.08, 0.18, c.x)) * step(0.45, c.y) * plants;
				col = mix(col, col * vec3(0.62, 0.66, 0.52), bush * near * dry * 0.8 * land_patterns);
			}
			if (plants < 0.999) {
				float dune = 0.5 + 0.5 * sin(dot(lp, vec2(0.55, 0.83)) * 9.0 + 2.0 * sin(lp.x * 0.7));
				col *= mix(1.0, mix(0.95, 1.04, dune), dry * (1.0 - plants) * near * land_patterns);
			}
		}
	}
	return col;
}

// --- A Richer Landscape: the ground kinds and the ground's own detail --------------
// GroundKind (scripts/ground_kind.gd, docs/ground-kind.md) gives each cell one
// kind; the region patch blends its three cells' kinds per vertex, so a
// fragment knows the mix. All zero (the globe before Part 2, ground_on 0):
// the ground keeps its earlier, kind-free colours.
struct GroundMix {
	vec4 k0;         // loam, peat, sand, salt
	vec4 k1;         // sandstone, limestone, granite, basalt
	vec4 k2;         // moraine, alluvium, shingle, (none)
	float volcanic;  // 0 to 1: near a volcano or hotspot
	vec4 far;        // the globe's form: bare-ground colour worked out per vertex, and how much of it is rock
	float far_on;    // 1 when `far` is used instead of the weights
};

// From the three varyings ground_weights fills; `k2v.w` is the volcanic
// influence (there is no kind 11), so the mix costs three vec4 varyings.
GroundMix ground_mix(vec4 k0, vec4 k1, vec4 k2v) {
	GroundMix g;
	g.k0 = k0;
	g.k1 = k1;
	g.k2 = vec4(k2v.xyz, 0.0);
	g.volcanic = k2v.w;
	g.far = vec4(0.0);
	g.far_on = 0.0;
	return g;
}

// The globe's mix: seen from far off it needs only the ground's colour, so
// its vertices work that out (ground_far) and pass one vec4, which keeps the
// dense globe mesh cheap. `on` is ground_on.
GroundMix ground_mix_far(vec4 far, float on) {
	GroundMix g = ground_mix(vec4(0.0), vec4(0.0), vec4(0.0));
	g.far = far;
	g.far_on = on;
	return g;
}

// The shared noise texture laid flat over the local map, a tile `tile_km`
// across: r broad FBM (about 6 features a tile), g ridged, b fine grain
// (about 16 a tile). Mipmapped, so fine detail fades to its mean with
// distance instead of shimmering.
vec3 ground_noise(vec2 lp, float tile_km) {
	return texture(terrain_noise_tex, lp / tile_km).rgb;
}

// The same over open country, where one tile after another would show: two
// turned copies whose sizes share no multiple, brought back to one's contrast.
vec3 ground_noise_open(vec2 lp, float tile_km) {
	vec2 turned = vec2(0.8253 * lp.x - 0.5646 * lp.y, 0.5646 * lp.x + 0.8253 * lp.y);
	vec3 sum = texture(terrain_noise_tex, lp / tile_km).rgb + texture(terrain_noise_tex, turned / (tile_km * 2.618) + 0.37).rgb;
	return clamp((sum * 0.5 - 0.5) * 1.41 + 0.5, 0.0, 1.0);
}

// Bare-ground colours of the kinds (loam is coloured by the climate instead).
const vec3 GK_PEAT = vec3(0.17, 0.13, 0.10);
const vec3 GK_SAND = vec3(0.78, 0.68, 0.50);
const vec3 GK_SALT = vec3(0.86, 0.88, 0.90);  // cool, so the close view's warm sun lights it white
const vec3 GK_SANDSTONE = vec3(0.62, 0.45, 0.33);
const vec3 GK_LIMESTONE = vec3(0.74, 0.72, 0.64);
const vec3 GK_GRANITE = vec3(0.54, 0.51, 0.49);
const vec3 GK_BASALT = vec3(0.032, 0.035, 0.045);  // near-black, cool against the warm close sun
const vec3 GK_MORAINE = vec3(0.52, 0.50, 0.46);
const vec3 GK_ALLUVIUM = vec3(0.42, 0.36, 0.27);
const vec3 GK_SHINGLE = vec3(0.58, 0.56, 0.52);

// Sharpens the cells' blend so the kinds meet along ragged lines rather than
// in soft hexagons: each weight is nudged by its own noise, cubed and
// renormalised. `a` and `b` are two noise samples a few km across.
GroundMix ground_sharpen(GroundMix g, vec3 a, vec3 b) {
	float total = dot(g.k0 + g.k1 + g.k2, vec4(1.0));
	vec4 s0 = g.k0 * (0.35 + vec4(a.r, b.g, a.b, b.r));
	vec4 s1 = g.k1 * (0.35 + vec4(b.b, a.g, 1.0 - a.r, 1.0 - b.g));
	vec4 s2 = g.k2 * (0.35 + vec4(1.0 - a.b, 1.0 - b.r, 0.5 * (a.g + b.b), 0.0));
	s0 *= s0 * s0;
	s1 *= s1 * s1;
	s2 *= s2 * s2;
	float inv = total / max(dot(s0 + s1 + s2, vec4(1.0)), 1e-6);
	g.k0 = s0 * inv;
	g.k1 = s1 * inv;
	g.k2 = s2 * inv;
	return g;
}

// The bare ground of the mix: loam by the climate (pale where dry, dark
// where wet, red in the wet tropics, grey in the cold), varying by region;
// ash darkens it near volcanoes.
vec3 ground_colour(GroundMix g, float annual_t, float annual_rain, float moisture, vec3 regional) {
	vec3 loam = mix(vec3(0.54, 0.43, 0.30), vec3(0.28, 0.21, 0.14), moisture);
	loam = mix(loam, vec3(0.48, 0.25, 0.14), smoothstep(17.0, 24.0, annual_t) * smoothstep(800.0, 1600.0, annual_rain));
	loam = mix(loam, vec3(0.36, 0.33, 0.29), 1.0 - smoothstep(-2.0, 6.0, annual_t));
	loam *= mix(vec3(0.90, 0.95, 1.06), vec3(1.08, 1.0, 0.90), regional.r);
	vec3 col = g.k0.x * loam + g.k0.y * GK_PEAT + g.k0.z * GK_SAND + g.k0.w * GK_SALT
		+ g.k1.x * GK_SANDSTONE + g.k1.y * GK_LIMESTONE + g.k1.z * GK_GRANITE + g.k1.w * GK_BASALT
		+ g.k2.x * GK_MORAINE + g.k2.y * mix(GK_ALLUVIUM, GK_ALLUVIUM * 0.72, moisture) + g.k2.z * GK_SHINGLE + g.far.rgb;
	col *= mix(0.92, 1.08, regional.g);
	return mix(col, col * vec3(0.42, 0.40, 0.40), clamp(g.volcanic * 1.2, 0.0, 0.85) * (1.0 - g.k1.w));
}

// The rock a cliff of this mix shows: its own rock where the kind is rock,
// granite under till, sandstone under sand, `fallback` (the climate's rock)
// under soils.
vec3 ground_rock(GroundMix g, vec3 fallback) {
	float own = g.k1.x + g.k1.y + g.k1.z + g.k1.w + g.k2.x + g.k0.z + g.k0.w + g.far.a;
	vec3 rock = g.k1.x * GK_SANDSTONE + g.k1.y * GK_LIMESTONE + g.k1.z * GK_GRANITE + g.k1.w * GK_BASALT * 1.4
		+ g.k2.x * GK_GRANITE + (g.k0.z + g.k0.w) * GK_SANDSTONE * 1.05 + g.far.rgb * g.far.a;
	return rock + fallback * (1.0 - own);
}

// The globe's per-vertex form of a cell's kind (see ground_mix_far): the
// bare ground's colour by the cell's climate, and how much of it is rock.
vec4 ground_far(vec4 k0, vec4 k1, vec4 k2v, float annual_t, float annual_rain) {
	GroundMix g = ground_mix(k0, k1, k2v);
	vec3 col = ground_colour(g, annual_t, annual_rain, smoothstep(120.0, 2200.0, annual_rain), vec3(0.5));
	return vec4(col, k1.x + k1.y + k1.z + k1.w + k2v.x);
}

// Strata: bands of rock by height (about 85 m and 23 m apart, wavering), each
// faded before it gets thinner than a pixel. 0.5 means no banding.
float strata_bands(float h, float waver, float px_h) {
	float b1 = 0.5 + 0.5 * sin((h + waver * 60.0) * (6.2832 / 85.0));
	float b2 = 0.5 + 0.5 * sin((h + waver * 25.0) * (6.2832 / 23.0) + 1.7);
	b1 = mix(0.5, smoothstep(0.25, 0.75, b1), 1.0 - smoothstep(85.0 * 0.15, 85.0 * 0.45, px_h));
	b2 = mix(0.5, b2, 1.0 - smoothstep(23.0 * 0.15, 23.0 * 0.45, px_h));
	return b1 * 0.65 + b2 * 0.35;
}

// One layer of tree crowns seen from above, about one crown a unit, from
// the shared noise texture (its fine channel, 16 features a tile) rather
// than a search of scattered cells: crowns are the blobs above a threshold
// that falls as `density` rises. A second read a little towards the sun gives
// the lit side (where the blob falls away towards the sun) and the shadow a
// crown casts on the ground beside it. x: crown cover, y: across the crown
// towards the sun (-1 to 1), z: shadow, w: a colour hash. `con` is 1 where
// the stand is conifer.
vec4 crown_layer(vec2 p, vec2 sun2, float conifer, float density, out float con) {
	vec2 uv = p / 16.0;
	vec3 n = texture(terrain_noise_tex, uv).rgb;
	float towards_sun = texture(terrain_noise_tex, uv + sun2 * (0.35 / 16.0)).b;
	float thr = mix(0.70, 0.42, density);
	float cover = smoothstep(thr - 0.03, thr + 0.06, n.b);
	float lit = clamp((n.b - towards_sun) * 9.0, -1.0, 1.0);
	float shadow = smoothstep(thr - 0.02, thr + 0.08, towards_sun) * (1.0 - cover);
	con = step(n.g, conifer);
	return vec4(cover, lit, shadow, fract(n.r * 6.0));
}

// A crown layer as colour over the forest floor.
vec3 crown_colour(vec4 c, float con, vec3 floor_col, vec3 leaf, vec3 needle, float autumn, float snow) {
	vec3 broad = leaf * mix(vec3(0.72, 0.80, 0.64), vec3(1.22, 1.16, 0.78), c.w);
	vec3 fall = mix(mix(vec3(0.56, 0.18, 0.08), vec3(0.66, 0.34, 0.10), step(0.33, c.w)), vec3(0.66, 0.52, 0.14), step(0.66, c.w));
	broad = mix(broad, fall, autumn * step(0.2, fract(c.w * 7.0)));
	vec3 pine = needle * mix(0.82, 1.10, c.w);
	pine = mix(pine, vec3(0.86, 0.90, 0.95), snow * smoothstep(-0.3, 0.5, c.y) * 0.75);
	vec3 crown = mix(broad, pine, con) * mix(0.58, 1.22, c.y * 0.5 + 0.5);
	vec3 ground = floor_col * mix(1.0, 0.45, c.z);
	return mix(ground, crown, c.x);
}

// The forest beyond the instanced trees: crowns at a size a few pixels
// across wherever the camera is (`px` km a pixel), faded between two sizes
// an octave apart so they never pop, with the lit side towards the sun, a
// shaded side and a small shadow. `density` (0 to 1) thins the stand.
vec3 far_canopy(vec3 floor_col, vec2 lp, float px, vec2 sun2, float density, float conifer, vec3 leaf,
		vec3 needle, float autumn, float snow) {
	float level = log2(max(px * 6.0 / 0.12, 1.0));
	float l0 = floor(level);
	// The larger size fades in over the last third of the octave only: one
	// layer for most pixels, still no pop.
	float t = smoothstep(0.66, 1.0, level - l0);
	float size = 0.12 * exp2(l0);
	float con;
	vec3 a = crown_colour(crown_layer(lp / size, sun2, conifer, density, con), con, floor_col, leaf, needle, autumn, snow);
	if (t > 0.01) {
		vec3 b = crown_colour(crown_layer(lp / (size * 2.0) + 17.3, sun2, conifer, density, con), con, floor_col, leaf, needle, autumn, snow);
		a = mix(a, b, t);
	}
	return a;
}

// Far stones and scree: small round stones with a lit top and a shadow,
// `share` of the cells holding one; one layer of cells one unit across.
vec3 stone_layer(vec3 col, vec2 p, vec2 sun2, float share, vec3 stone, float snow) {
	vec2 i = floor(p);
	vec3 own = cell_hash(i);
	vec2 hh = own.xy;
	float present = step(own.z, share);
	vec2 r = p - (i + 0.3 + 0.4 * hh);
	float rad = mix(0.14, 0.30, hh.y);
	float body = (1.0 - smoothstep(rad * 0.75, rad, length(r))) * present;
	float shade = (1.0 - smoothstep(rad * 0.6, rad * 1.05, length(r + sun2 * rad * 0.5))) * present;
	float lit = clamp(dot(r, sun2) / rad, -1.0, 1.0);
	vec3 s = stone * mix(0.62, 1.25, lit * 0.5 + 0.5) * mix(0.85, 1.12, hh.x);
	s = mix(s, vec3(0.88, 0.91, 0.95), snow * smoothstep(-0.2, 0.4, lit));
	col *= 1.0 - 0.35 * shade * (1.0 - body);
	return mix(col, s, body);
}

// Stones a few pixels across wherever the camera is, blended between two
// sizes an octave apart like the crowns.
vec3 far_stones(vec3 col, vec2 lp, float px, vec2 sun2, float share, vec3 stone, float snow) {
	float level = log2(max(px * 4.0 / 0.05, 1.0));
	float l0 = floor(level);
	float t = smoothstep(0.66, 1.0, level - l0);
	float size = 0.05 * exp2(l0);
	vec3 a = stone_layer(col, lp / size + 41.7, sun2, share, stone, snow);
	if (t > 0.01) {
		a = mix(a, stone_layer(col, lp / (size * 2.0) + 9.1, sun2, share, stone, snow), t);
	}
	return a;
}

// Relief shading: the light fixed to the view, upper left. `n` is the
// terrain's shape (the mesh, no fine detail), so a shade is a real slope.
float hillshade(vec3 n, vec3 up) {
	// From the upper left of the screen, 35 degrees above the horizon: low
	// enough that gentle slopes read, high enough that valleys aren't black.
	vec3 m = normalize(map_light);
	vec3 h = m - up * dot(m, up);
	vec3 l = length(h) > 1e-4 ? normalize(up * 0.57 + normalize(h) * 0.82) : up;
	float s = 1.0 + 2.8 * (dot(n, l) - dot(up, l));
	return clamp(s, 0.5, 1.5);
}

// Contour lines of the simulation's heights: every 250 m close up, 500 m
// from farther, a stronger line every 1,000 m. Land only.
float contour_mask(float elev_above_sea, out float index_line) {
	float interval = u_camera_altitude < 0.06 ? 250.0 : 500.0;
	float e = elev_above_sea;
	float fw = max(fwidth(e), 1e-3);
	float d = abs(fract(e / interval + 0.5) - 0.5) * interval;
	float line = 1.0 - smoothstep(0.5 * fw, 1.6 * fw, d);
	float di = abs(fract(e / 1000.0 + 0.5) - 0.5) * 1000.0;
	index_line = 1.0 - smoothstep(0.7 * fw, 2.1 * fw, di);
	// Fade where lines would crowd into a smear (steep slopes far away).
	float crowd = smoothstep(interval * 0.18, interval * 0.45, fw);
	index_line *= 1.0 - smoothstep(600.0, 900.0, fw);
	return line * (1.0 - crowd) * step(1.0, e);
}

// Triplanar projection blend weights from radial/world direction (sharp octic falloff
// with smooth soft-thresholding so >70% of pixels fetch a single axis with zero seam).
vec3 triplanar_weights(vec3 dir) {
	vec3 a = dir * dir;
	vec3 b = a * a;
	vec3 w = b * b;
	w /= max(w.x + w.y + w.z, 1e-5);
	w = max(w - vec3(0.07), vec3(0.0));
	return w / max(w.x + w.y + w.z, 1e-5);
}

// Single-fetch triplanar scalar sample from a seamless mipmapped FastNoiseLite texture.
// Axes with negligible blend weight (< 0.004) are skipped and remaining weights renormalized.
float sample_triplanar_scalar(sampler2D tex, vec3 p, vec3 w, float scale) {
	float sum = 0.0;
	float wsum = 0.0;
	if (w.x > 0.004) { sum += texture(tex, p.yz * scale).r * w.x; wsum += w.x; }
	if (w.y > 0.004) { sum += texture(tex, p.xz * scale).r * w.y; wsum += w.y; }
	if (w.z > 0.004) { sum += texture(tex, p.xy * scale).r * w.z; wsum += w.z; }
	return sum / max(wsum, 1e-5);
}

// Parallel-fetch 3-octave whiteout triplanar normal blend: issues all active axis
// texture reads back-to-back before combining sequentially, matching 3 chained calls.
vec3 sample_triplanar_normals_3(sampler2D tex, vec3 p, vec3 base_n, vec3 w,
		float s0, float a0, bool use1, float s1, float a1, bool use2, float s2, float a2) {
	vec3 tx0 = vec3(0.0, 0.0, 1.0), tx1 = vec3(0.0, 0.0, 1.0), tx2 = vec3(0.0, 0.0, 1.0);
	vec3 ty0 = vec3(0.0, 0.0, 1.0), ty1 = vec3(0.0, 0.0, 1.0), ty2 = vec3(0.0, 0.0, 1.0);
	vec3 tz0 = vec3(0.0, 0.0, 1.0), tz1 = vec3(0.0, 0.0, 1.0), tz2 = vec3(0.0, 0.0, 1.0);
	bool hx = w.x > 0.004;
	bool hy = w.y > 0.004;
	bool hz = w.z > 0.004;
	if (hx) {
		tx0 = texture(tex, p.yz * s0).xyz * 2.0 - 1.0;
		if (use1) tx1 = texture(tex, p.yz * s1).xyz * 2.0 - 1.0;
		if (use2) tx2 = texture(tex, p.yz * s2).xyz * 2.0 - 1.0;
	}
	if (hy) {
		ty0 = texture(tex, p.xz * s0).xyz * 2.0 - 1.0;
		if (use1) ty1 = texture(tex, p.xz * s1).xyz * 2.0 - 1.0;
		if (use2) ty2 = texture(tex, p.xz * s2).xyz * 2.0 - 1.0;
	}
	if (hz) {
		tz0 = texture(tex, p.xy * s0).xyz * 2.0 - 1.0;
		if (use1) tz1 = texture(tex, p.xy * s1).xyz * 2.0 - 1.0;
		if (use2) tz2 = texture(tex, p.xy * s2).xyz * 2.0 - 1.0;
	}
	vec3 n = base_n;
	{
		vec3 sum = vec3(0.0);
		if (hx) { vec2 d = tx0.xy * a0; sum += vec3(abs(tx0.z) * n.x, d.x + n.y, d.y + n.z) * w.x; }
		if (hy) { vec2 d = ty0.xy * a0; sum += vec3(d.x + n.x, abs(ty0.z) * n.y, d.y + n.z) * w.y; }
		if (hz) { vec2 d = tz0.xy * a0; sum += vec3(d.x + n.x, d.y + n.y, abs(tz0.z) * n.z) * w.z; }
		n = normalize(sum);
	}
	if (use1) {
		vec3 sum = vec3(0.0);
		if (hx) { vec2 d = tx1.xy * a1; sum += vec3(abs(tx1.z) * n.x, d.x + n.y, d.y + n.z) * w.x; }
		if (hy) { vec2 d = ty1.xy * a1; sum += vec3(d.x + n.x, abs(ty1.z) * n.y, d.y + n.z) * w.y; }
		if (hz) { vec2 d = tz1.xy * a1; sum += vec3(d.x + n.x, d.y + n.y, abs(tz1.z) * n.z) * w.z; }
		n = normalize(sum);
	}
	if (use2) {
		vec3 sum = vec3(0.0);
		if (hx) { vec2 d = tx2.xy * a2; sum += vec3(abs(tx2.z) * n.x, d.x + n.y, d.y + n.z) * w.x; }
		if (hy) { vec2 d = ty2.xy * a2; sum += vec3(d.x + n.x, abs(ty2.z) * n.y, d.y + n.z) * w.y; }
		if (hz) { vec2 d = tz2.xy * a2; sum += vec3(d.x + n.x, d.y + n.y, abs(tz2.z) * n.z) * w.z; }
		n = normalize(sum);
	}
	return n;
}

// Parallel-fetch 2-layer whiteout triplanar water normal blend.
vec3 sample_triplanar_water_2(sampler2D tex, vec3 pa, vec3 pb, vec3 base_n, vec3 w,
		float sa, float aa, float sb, float ab) {
	vec3 txa = vec3(0.0, 0.0, 1.0), txb = vec3(0.0, 0.0, 1.0);
	vec3 tya = vec3(0.0, 0.0, 1.0), tyb = vec3(0.0, 0.0, 1.0);
	vec3 tza = vec3(0.0, 0.0, 1.0), tzb = vec3(0.0, 0.0, 1.0);
	bool hx = w.x > 0.004;
	bool hy = w.y > 0.004;
	bool hz = w.z > 0.004;
	if (hx) { txa = texture(tex, pa.yz * sa).xyz * 2.0 - 1.0; txb = texture(tex, pb.yz * sb).xyz * 2.0 - 1.0; }
	if (hy) { tya = texture(tex, pa.xz * sa).xyz * 2.0 - 1.0; tyb = texture(tex, pb.xz * sb).xyz * 2.0 - 1.0; }
	if (hz) { tza = texture(tex, pa.xy * sa).xyz * 2.0 - 1.0; tzb = texture(tex, pb.xy * sb).xyz * 2.0 - 1.0; }
	vec3 n = base_n;
	{
		vec3 sum = vec3(0.0);
		if (hx) { vec2 d = txa.xy * aa; sum += vec3(abs(txa.z) * n.x, d.x + n.y, d.y + n.z) * w.x; }
		if (hy) { vec2 d = tya.xy * aa; sum += vec3(d.x + n.x, abs(tya.z) * n.y, d.y + n.z) * w.y; }
		if (hz) { vec2 d = tza.xy * aa; sum += vec3(d.x + n.x, d.y + n.y, abs(tza.z) * n.z) * w.z; }
		n = normalize(sum);
	}
	{
		vec3 sum = vec3(0.0);
		if (hx) { vec2 d = txb.xy * ab; sum += vec3(abs(txb.z) * n.x, d.x + n.y, d.y + n.z) * w.x; }
		if (hy) { vec2 d = tyb.xy * ab; sum += vec3(d.x + n.x, abs(tyb.z) * n.y, d.y + n.z) * w.y; }
		if (hz) { vec2 d = tzb.xy * ab; sum += vec3(d.x + n.x, d.y + n.y, abs(tzb.z) * n.z) * w.z; }
		n = normalize(sum);
	}
	return n;
}

// Surface output bundle produced by evaluate_planet_surface().
struct PlanetSurface {
	vec3 albedo;
	vec4 cover;   // plants, snow, cliffs, beach: what the close detail (surface_detail.gdshaderinc) draws on
	vec3 normal_ws;
	float roughness;
	float specular;
	float ao;
	vec3 emission;
};

// The sea before oxygen: green with iron, which stays dissolved in it as long as there is none.
vec3 iron_sea(vec3 water) {
	return mix(water, vec3(0.045, 0.155, 0.095) + water * vec3(0.55, 0.62, 0.30), u_early_air * 0.75);
}

// Procedural sky reflection colour for Fresnel ocean reflections, driven by sun
// elevation, optical depth `tau_air`, and local haze/ash. Low down it is the air pass's own sky and clouds,
// and the one passes into the other as that pass does (AirView.FULL to TOP).
vec3 sample_ocean_sky(vec3 refl_dir, vec3 up, vec3 sun, float ash, float haze) {
	vec3 low_sky = vec3(0.0);
	if (u_air_on > 0.003) {
		low_sky = air_reflected(air_dir(refl_dir), air_dir(sun), u_air_at, 1.0) * exp(-ash * 0.45);
		if (u_air_on > 0.997) return low_sky;
	}
	float elev = clamp(dot(refl_dir, up), 0.0, 1.0);
	float sun_h = dot(up, sun);
	float day = mix(1.0, smoothstep(-0.14, 0.22, sun_h), day_night);
	float dusk = day_night * exp(-pow((sun_h + 0.01) / 0.11, 2.0));
	// Clear Rayleigh sky zenith vs horizon, shifted by the planet's tau_air.
	vec3 sky_ratio = clamp(tau_air / vec3(0.131, 0.199, 0.354), vec3(0.35), vec3(2.2));
	vec3 zenith = vec3(0.08, 0.24, 0.52) * mix(vec3(1.0), sky_ratio, 0.35);
	vec3 horizon = vec3(0.42, 0.62, 0.80) * mix(vec3(1.0), vec3(1.1, 0.95, 0.8), clamp(haze * 0.5, 0.0, 1.0));
	zenith = mix(zenith, vec3(0.44, 0.28, 0.15), u_early_air);
	horizon = mix(horizon, vec3(0.74, 0.53, 0.32), u_early_air);
	vec3 day_sky = mix(horizon, zenith, pow(elev, 0.55));
	// Warm sunset/sunrise reflection near the terminator.
	vec3 dusk_sky = mix(vec3(0.92, 0.42, 0.16), vec3(0.28, 0.22, 0.36), pow(elev, 0.65));
	vec3 night_sky = vec3(0.008, 0.014, 0.032);
	vec3 sky = mix(night_sky, day_sky, day);
	sky = mix(sky, dusk_sky, dusk * 0.65);
	sky *= exp(-ash * 0.45);
	return mix(sky, low_sky, u_air_on);
}

// How much of the waves' slope shows along a view: toward the horizon only the crests are left in sight,
// and slopes that lean to and fro there would mirror the sky in upright stripes.
float wave_seen(vec3 up, vec3 view_ws) {
	return mix(0.06, 1.0, smoothstep(0.02, 0.32, dot(up, view_ws)));
}

// Evaluates procedural triplanar terrain and bathymetric water in True colour (overlay == 0).
PlanetSurface evaluate_true_colour_surface(
		vec3 up,
		vec3 macro_nw,
		vec3 view_ws,
		float land,
		float elev,
		float smooth_elev,
		float annual_t,
		float annual_rain,
		float ice,
		vec2 current,
		vec2 wind,
		vec4 air,
		vec3 life,
		vec4 soc,
		vec2 forest,
		float river_opening,
		float boulder_gate,
		GroundMix gm,
		float detail,
		int surface_face) {
	PlanetSurface s;
	vec3 tw = triplanar_weights(up);

	// Zoom-adaptive triplanar detail scales: crisp from orbit down to close-up.
	float close_w = 1.0 - smoothstep(0.03, 0.42, u_camera_altitude);
	float mid_w = 1.0 - smoothstep(0.18, 1.6, u_camera_altitude);
	bool orbit_full = u_camera_altitude >= 0.24 && u_air_on <= 0.001;

	vec3 n_macro = vec3(0.5);
	vec3 n_meso = vec3(0.5);

	// Sprint 12 (review F6.2): land and sea are each shaded only where they
	// show. `land` is the coast's one-pixel antialiased edge (0 or 1 elsewhere),
	// so the branches are coherent; where one is skipped its weight is zero.
	vec3 land_col = vec3(0.0);
	vec3 n_land = up;
	float high_mask = 0.0;
	float wet_shore = 0.0;
	float cliff_mask = 0.0;
	float snow_amt = 0.0;
	float crevice = 1.0;
	float cover_plants = 0.0;
	float cover_beach = 0.0;
	if (land > 0.001) {
		// Fused active-axis triplanar noise fetch: issues macro, meso, and micro taps in parallel.
		bool want_meso = !orbit_full || ice > 0.15;
		bool want_micro = close_w > 0.005;
		vec3 mac_s = vec3(0.0), mes_s = vec3(0.0);
		float mic_s = 0.0, wsum = 0.0;
		if (tw.x > 0.004) {
			mac_s += texture(terrain_noise_tex, up.yz * 11.0).rgb * tw.x;
			if (want_meso) mes_s += texture(terrain_noise_tex, up.yz * 58.0).rgb * tw.x;
			if (want_micro) mic_s += texture(terrain_noise_tex, up.yz * 310.0).r * tw.x;
			wsum += tw.x;
		}
		if (tw.y > 0.004) {
			mac_s += texture(terrain_noise_tex, up.xz * 11.0).rgb * tw.y;
			if (want_meso) mes_s += texture(terrain_noise_tex, up.xz * 58.0).rgb * tw.y;
			if (want_micro) mic_s += texture(terrain_noise_tex, up.xz * 310.0).r * tw.y;
			wsum += tw.y;
		}
		if (tw.z > 0.004) {
			mac_s += texture(terrain_noise_tex, up.xy * 11.0).rgb * tw.z;
			if (want_meso) mes_s += texture(terrain_noise_tex, up.xy * 58.0).rgb * tw.z;
			if (want_micro) mic_s += texture(terrain_noise_tex, up.xy * 310.0).r * tw.z;
			wsum += tw.z;
		}
		float inv_w = 1.0 / max(wsum, 1e-5);
		n_macro = mac_s * inv_w;
		n_meso = want_meso ? mes_s * inv_w : n_macro;
		float n_micro = want_micro ? mic_s * inv_w : 0.5;
		float fbm_val = n_macro.r * 0.52 + n_meso.r * 0.34 + mix(0.5, n_micro, close_w) * 0.14;
		float ridge_val = n_macro.g * 0.48 + n_meso.g * 0.38 + mix(0.5, n_micro, close_w) * 0.14;
		// --- 1. Terrain Albedo & Slope/Elevation/Moisture Blending ---
		float h = max(elev - ocean_level, 0.0);
		float steepness = clamp(1.0 - dot(macro_nw, up), 0.0, 1.0);
		float moisture = smoothstep(120.0, 2200.0, annual_rain);
		vec2 lp;
		vec3 e0, n0;
		cube_local_km(up, surface_face, lp, e0, n0);
		vec3 dux = dFdx(up) * (radius_m * 0.001);
		vec3 duy = dFdy(up) * (radius_m * 0.001);
		float fine_px = max(length(vec2(length(dux), length(duy))), 1e-5);
		float px_km = max(mix(sqrt(length(dux) * length(duy)), max(length(dux), length(duy)), 0.5), 1e-5);
		vec2 sun2 = vec2(dot(sun_dir, e0), dot(sun_dir, n0));
		sun2 = sun2 / max(length(sun2), 1e-4);
		vec3 w_east = east_at(up);
		vec3 w_north = cross(up, w_east);
		vec3 wind3 = w_east * wind.x + w_north * wind.y;
		vec2 wind_loc = vec2(dot(wind3, e0), dot(wind3, n0));

		// A Richer Landscape: the ground kinds, sharpened into ragged patches.
		float kinds_on = clamp(dot(gm.k0 + gm.k1 + gm.k2, vec4(1.0)) + gm.far_on, 0.0, 1.0);
		// Five flat noise samples serve all the ground's detail below (each
		// texture read counts on a full-screen patch).
		// `detail` is a literal 0 from the globe, which is seen from far off:
		// the compiler then drops the ragged edges and the fine patterns there.
		vec3 nk_9 = vec3(0.5), nk_2 = vec3(0.5), grit = vec3(0.5), country = vec3(0.5);
		GroundMix g = gm;
		if (detail > 0.0) {
			nk_9 = ground_noise_open(lp + 7.3, 9.0);
			country = ground_noise_open(lp, 24.0);
			nk_2 = ground_noise(lp + 3.1, 2.4);
			grit = ground_noise(lp, 0.45);
			g = ground_sharpen(gm, country, nk_9);
		}

		// Base geological rock (respects Societas art rule: no green before life arrives).
		vec3 arid_sandstone = mix(tc_rock_dry.rgb * vec3(1.06, 0.99, 0.90), tc_rock_dry.rgb * vec3(0.86, 0.78, 0.68), n_macro.r);
		float strata = 0.5 + 0.5 * sin(h * 0.0085 + n_macro.r * 5.2 + n_meso.r * 1.8);
		arid_sandstone *= mix(0.92, 1.07, strata * (1.0 - moisture));

		vec3 basalt_loam = mix(tc_rock_wet.rgb * 0.90, tc_rock_wet.rgb * 1.12, n_meso.r);
		vec3 rock = mix(arid_sandstone, basalt_loam, moisture);
		rock = mix(rock, ground_colour(g, annual_t, annual_rain, moisture, n_macro) * mix(0.9, 1.1, n_meso.r), kinds_on);

		// Alpine rock at elevation & exposed cliff faces driven by slope (1 - dot(N, up)).
		high_mask = smoothstep(450.0, 2600.0, h + (ridge_val - 0.5) * 450.0);
		float peak_mask = smoothstep(2300.0, 5200.0, h + (ridge_val - 0.5) * 550.0);
		vec3 alpine_rock = tc_rock_high.rgb;
		if (high_mask > 0.001 || steepness > 0.04 || boulder_gate > 0.001) {
			alpine_rock = mix(tc_rock_high.rgb, tc_rock_peak.rgb, peak_mask);
			alpine_rock = mix(alpine_rock, ground_rock(g, alpine_rock), kinds_on * (1.0 - peak_mask * 0.5));
			// Rock faces show their strata by height, strongest in sandstone and limestone.
			float layered = kinds_on > 0.0 ? 0.35 + 0.65 * (g.k1.x + g.k1.y) - 0.2 * (g.k1.z + g.k2.x) : 0.0;
			alpine_rock *= mix(0.84, 1.16, ridge_val);
			if (!orbit_full && layered > 0.001) {
				float bands = strata_bands(elev, n_meso.g - 0.5, fwidth(elev));
				alpine_rock *= mix(1.0, mix(0.78, 1.16, bands), layered);
				alpine_rock = mix(alpine_rock, alpine_rock * vec3(1.08, 0.94, 0.84), (bands - 0.5) * g.k1.x * 0.8);
			}
			rock = mix(rock, alpine_rock, high_mask);
		}

		// Coastal sand & wet tidal shoreline (gentle slopes right above sea level).
		float beach_mask = 0.0;
		vec3 coastal_sand = vec3(0.0);
		if (h < 250.0) {
			beach_mask = smoothstep(210.0, 0.0, h + (n_meso.r - 0.5) * 70.0)
					* smoothstep(0.28, 0.04, steepness)
					* (1.0 - smoothstep(0.15, 0.55, ice));
			// With ground kinds, a wide beach only where the shore is sand or
			// shingle; deltas and loamy coasts keep their silt and their plants.
			beach_mask *= mix(1.0, clamp(g.k0.z + g.k2.z + g.k0.w + g.k1.w + 0.3 + g.far_on, 0.0, 1.0), kinds_on);
			coastal_sand = vec3(0.75, 0.56, 0.36) * mix(0.86, 1.12, n_meso.b);
			// Shingle shores (cold or steep coasts, GroundKind) are pebbles, not sand.
			float pebbles = g.k2.z + g.k2.x * 0.5;
			coastal_sand = mix(coastal_sand, GK_SHINGLE * mix(0.70, 1.25, grit.b), clamp(pebbles * 1.4, 0.0, 1.0));
			coastal_sand = mix(coastal_sand, coastal_sand * vec3(0.06, 0.064, 0.08), clamp((g.volcanic * 1.2 + g.k1.w) * 1.6, 0.0, 0.92));  // black sand
			wet_shore = smoothstep(42.0, 0.0, h) * beach_mask;
			coastal_sand = mix(coastal_sand, coastal_sand * 0.68, wet_shore);
			land_col = mix(rock, coastal_sand, beach_mask * 0.85);
		} else {
			land_col = rock;
		}

		cover_beach = beach_mask;
		// The bare ground's own texture by kind: sand ripples across the wind,
		// salt crusts cracked into polygons, till and shingle strewn with
		// stones, silt smoothed by floods, ropy dark lava.
		if (kinds_on > 0.0) {
			vec2 wd = normalize(wind_loc + vec2(0.31, 0.17));
			float warp = nk_9.r;
			// The fine patterns are skipped where they would be under a pixel.
			float sand = g.k0.z * (1.0 - wet_shore);
			if (sand > 0.001 && fine_px < 0.063 && detail > 0.0) {
				float sand_ripple = 0.5 + 0.5 * sin(dot(lp, wd) * (6.2832 / 0.09) + warp * 14.0);
				land_col *= mix(1.0, mix(0.90, 1.05, sand_ripple), sand * shown_at(fine_px, 0.09));
			}
			if (g.k0.w > 0.02) {
				// Cracks: where either of two noise channels crosses its middle,
				// a net of thin lines (a pixel or so wide) that closes into
				// polygons about a kilometre across, large enough to read from
				// the near views (a stylised crust: real ones are metres across).
				float cracks = 0.0;
				if (fine_px < 0.224 && detail > 0.0) {
					vec2 cn = texture(terrain_noise_tex, lp / 8.0 + warp * 0.02).rb - 0.5;
					vec2 lines = abs(cn) / max(fwidth(cn), vec2(1e-4));
					cracks = (1.0 - smoothstep(0.6, 1.6, min(lines.x, lines.y))) * shown_at(fine_px, 0.32);
				}
				vec3 crust = GK_SALT * mix(0.95, 1.04, grit.r);
				crust = mix(crust, vec3(0.58, 0.55, 0.50), cracks * 0.75);
				land_col = mix(land_col, crust, g.k0.w * (1.0 - wet_shore));
			}
			float strewn = g.k2.x + g.k2.z * 0.8 + g.k2.y * 0.25;
			float stones = smoothstep(0.64, 0.72, grit.b) - smoothstep(0.30, 0.22, grit.b) * 0.6;
			land_col *= 1.0 + stones * 0.30 * strewn;
			land_col *= mix(1.0, mix(0.94, 1.05, nk_2.r), g.k2.y);
			land_col *= mix(1.0, mix(0.78, 1.30, nk_2.g), g.k1.w);
		}
		// What the grass and the snow below take from the noise samples, worked
		// out now so the samples are not held through the rest of the block.
		float grass_tone = smoothstep(0.36, 0.64, nk_9.g * 0.30 + nk_2.r * 0.40 + grit.r * 0.30);
		float tuft = grit.b - 0.5;
		float snow_tone = nk_2.g;
		float snow_hollow = smoothstep(0.44, 0.30, nk_9.g * 0.5 + nk_2.b * 0.5);
		float ripple_warp = (nk_2.r - 0.5) * 7.0 + (grit.r - 0.5) * 1.5;

		// Life & biome vegetation (only once life has arrived in the simulation).
		float has_life = life.x < 1e6 ? life_shown(life.x, 30.0) : 0.0;
		float veg_cover = smoothstep(0.02, 0.55, life.y) * has_life * (1.0 - clamp(ice, 0.0, 1.0));
		// Suppress vegetation on beaches, very steep cliffs, and extreme alpine peaks.
		float veg_slope = smoothstep(0.32, 0.06, steepness) * (1.0 - beach_mask * 0.78) * (1.0 - peak_mask * 0.85);
		// Salt pans, shingle and fresh till hold few plants.
		float veg_ground = 1.0 - 0.9 * g.k0.w - 0.5 * g.k2.z - 0.3 * g.k2.x - 0.25 * g.k0.z
			- 0.85 * g.k1.w * (1.0 - moisture);
		float plants = veg_cover * veg_slope * veg_ground;
		cover_plants = plants;
		// What the kinds add to the scree and the bumps further down, taken
		// now so the kind weights need not be held past the plants.
		float kinds_rock = 0.4 * (g.k2.x + g.k1.z + g.k1.w);
		float kinds_bump = 0.2 * (g.k2.x + g.k2.z);
		float kinds_bare = clamp(g.k0.w + g.k1.w, 0.0, 1.0);  // salt crusts and basalt: no desert ripples
		if (plants > 0.001 || life.z > 0.001) {
			vec3 veg = vegetation_colour(annual_t, annual_rain);
			// Organic canopy & clearing variation via triplanar noise.
			float canopy = n_macro.r * 0.45 + n_meso.r * 0.35 + mix(0.5, n_micro, close_w) * 0.20;
			veg *= mix(0.80, 1.18, canopy);
#ifdef PLAIN_GROUND
			land_col = mix(land_col, veg, plants * 0.90);
#else
			// Peat greens to moss, the till's grass is thin.
			veg = mix(veg, veg * vec3(0.78, 0.86, 0.70), g.k0.y);
			// The art's grass, never one flat colour: soft, irregular patches
			// (km-wide and, close up, tens of metres) from sunlit yellow-green
			// to deep green where the climate is green; elsewhere the climate's
			// own colour in lighter and darker patches. Darker where the stand is
			// dense (under the instanced trees).
			float tone = grass_tone;
			float lush = smoothstep(300.0, 900.0, annual_rain) * smoothstep(-2.0, 8.0, annual_t);
			vec3 art_grass = mix(vec3(0.075, 0.165, 0.040), vec3(0.235, 0.325, 0.075), tone);
			veg = mix(veg * mix(0.82, 1.16, tone), art_grass, lush * 0.75);
			veg *= mix(vec3(1.0), vec3(0.62, 0.80, 0.66), clamp(forest.x, 0.0, 1.0) * 0.8);
			// Tufts: a fine speckle that the mipmaps fade out with distance.
			veg *= 1.0 + tuft * 0.55;
			land_col = mix(land_col, veg, clamp(plants * 1.15, 0.0, 0.97));
#endif
			// Paid rain darkens soil and greens vegetation.
			land_col = mix(land_col, land_col * 0.62, life.z * 0.55);
			land_col = mix(land_col, life_grass.rgb * mix(0.85, 1.15, canopy), life.z * 0.45 * has_life);
		}

		// Sprint 10: the cover as a pattern (canopy, grass, bushes, ripples).
		if (!orbit_full) {
			land_col = cover_pattern(land_col, lp, fine_px, annual_t, annual_rain, plants, h, kinds_bare);
		}
		// Cooler hollows break up sunlit meadows beneath the tree layer.
		vec3 meadow = mix(vec3(0.48, 0.69, 0.95), vec3(1.04, 0.90, 0.78), smoothstep(0.21, 0.79, n_meso.g));
		land_col *= mix(vec3(1.0), meadow, clamp(plants * detail, 0.0, 1.0));
		// Regional canopy follows the same biome density as the tree placements:
		// beyond the instanced trees' far edge, individual crowns all the way to
		// the horizon (forest.x the stand's density, forest.y how much of the
		// trees' far edge this distance is past).
		float woodland = forest.y * step(0.005, forest.x) * (1.0 - smoothstep(2300.0, 3300.0, h)) * (1.0 - clamp(soc.g * 1.6, 0.0, 1.0));
		if (woodland > 0.001) {
			float dec_w = smoothstep(2.0, 9.0, annual_t) * (1.0 - smoothstep(18.0, 25.0, annual_t)) * smoothstep(450.0, 850.0, annual_rain);
			float autumn = smoothstep(2.2, 2.8, society_season) * (1.0 - smoothstep(3.6, 3.95, society_season)) * dec_w;
			float conifer = (1.0 - smoothstep(3.0, 11.0, annual_t)) * 0.75 + 0.25 * (1.0 - smoothstep(14.0, 20.0, annual_t));
			vec3 leaf = vegetation_colour(annual_t, max(annual_rain, 900.0));
			vec3 needle = leaf * vec3(0.52, 0.70, 0.66);
			vec3 under = land_col * vec3(0.62, 0.70, 0.60);
			vec3 crowns = far_canopy(under, lp, px_km, sun2, clamp(forest.x * 1.1, 0.0, 1.0), conifer, leaf, needle, autumn, clamp(ice * 1.6, 0.0, 1.0));
			land_col = mix(land_col, crowns, woodland);
		}

		// Steep rock cliffs cut through vegetation and sediment.
		cliff_mask = smoothstep(0.09, 0.32, steepness + (ridge_val - 0.5) * 0.08);
		land_col = mix(land_col, alpine_rock * 0.90, cliff_mask * 0.72);
		float dry_scree = 1.0 - smoothstep(250.0, 550.0, annual_rain);
		float rock_pot = clamp(0.10 + 0.85 * smoothstep(0.06, 0.28, steepness) + 0.45 * high_mask + 0.35 * dry_scree
			+ kinds_rock, 0.0, 1.0);
		float bw = boulder_gate * rock_pot * (1.0 - clamp(ice * 0.65, 0.0, 0.85)) * (1.0 - smoothstep(0.45, 0.85, plants)) * smoothstep(0.36, 0.76, ridge_val * 0.55 + n_meso.b * 0.45) * (1.0 - clamp(soc.g * 1.4, 0.0, 1.0));
		land_col = mix(land_col, mix(tc_rock_high.rgb * 0.74, tc_rock_dry.rgb * 0.66, n_macro.g), bw * 0.45);
		// Beyond the instanced boulders' far edge: the stones themselves, small
		// and lit, out to the horizon (snow-capped in the cold).
		if (boulder_gate > 0.001) {
			float share = boulder_gate * rock_pot * 0.55 * (1.0 - smoothstep(0.45, 0.85, plants)) * (1.0 - clamp(soc.g * 1.4, 0.0, 1.0));
			share *= mix(1.0, smoothstep(0.38, 0.72, country.b * 0.6 + nk_9.g * 0.4), detail);  // they lie in drifts, with open ground between
			if (share > 0.001) {
				vec3 stone = mix(alpine_rock, tc_rock_high.rgb, 0.4) * 0.92;
				land_col = far_stones(land_col, lp, px_km, sun2, share, stone, smoothstep(0.1, 0.5, ice));
			}
		}

		// Society fields, seasonal soil moisture, and river-plain floods (Part 2).
		// Sprint 10: the season's soil water and floods as before; fields as
		// parcels around the villages, herds as specks on their pasture.
		land_col = with_society(land_col, 1.0 - clamp(ice, 0.0, 1.0), soc);


		// Warm beaches keep a pale high-tide line even where grass would hide the sand.
		if (h < 45.0) {
			float strand = (1.0 - smoothstep(3.0, 33.0, h + (n_meso.b - 0.5) * 12.0))
				* (1.0 - smoothstep(0.08, 0.27, steepness)) * smoothstep(4.0, 15.0, annual_t);
			land_col = mix(land_col, coastal_sand * mix(0.81, 1.24, smoothstep(0.0, 8.0, h)), strand * 0.85);
		}

		// Slope-modulated snow & ice accumulation: clings to flats, bares jagged cliffs.
		if (ice > 0.001) {
			float snow_hold = smoothstep(0.48, 0.14, steepness);
#ifdef PLAIN_GROUND
			snow_amt = clamp(ice * mix(0.35, 1.15, snow_hold) + (n_meso.r - 0.5) * 0.12 * ice, 0.0, 1.0);
			vec3 snow_col = tc_snow.rgb * mix(0.94, 1.03, n_meso.b);
#else
			snow_amt = smoothstep(0.0, 0.6, ice * mix(0.4, 1.0, snow_hold) + (n_meso.r - 0.5) * 0.08 * ice);
			// The art's snow: bright white, an albedo cool enough that the close
			// view's warm sun (main.gd's SUN_COLOUR_NEAR) lights it white, not
			// cream; clear blue-lilac in hollows and on slopes turned from the sun;
			// close up wind ripples (sastrugi, about 220 m apart, across the wind,
			// in patches) lit on their sunward faces and blue on the lee, and
			// glints where single grains catch the sun.
			vec3 snow_col = vec3(0.64, 0.76, 0.95) * mix(0.82, 1.04, snow_tone);
			vec3 lilac = vec3(0.44, 0.62, 0.94);
			float sun_up = dot(macro_nw, sun_dir);
			float shade = smoothstep(0.60, 0.10, sun_up) * 0.80
				+ snow_hollow * 0.52 + (1.0 - snow_tone) * 0.16;
			float rip_near = shown_at(fine_px, 0.22) * detail;
			if (rip_near > 0.0 && snow_amt > 0.01) {
				vec2 wdir = normalize(wind_loc + vec2(0.23, 0.11));
				float phase = dot(lp, wdir) * (6.2832 / 0.22) + ripple_warp;
				float amp = smoothstep(0.30, 0.62, snow_tone) * rip_near;
				// A crest's slope along the wind is cos(phase); its face is lit where
				// that slope faces the sun.
				float face = cos(phase) * clamp(dot(wdir, sun2) * 1.6, -1.0, 1.0);
				snow_col *= 1.0 + max(face, 0.0) * amp * 0.12;
				shade += max(-face, 0.0) * amp * 0.90;
			}
			snow_col = mix(snow_col, snow_col * lilac, clamp(shade, 0.0, 1.0));
			// Glints: a sparse few cells, about two pixels across, flash on the
			// sunlit snow; gone from farther than the near views.
			float glint_on = (1.0 - smoothstep(0.02, 0.05, fine_px)) * detail * step(0.5, snow_amt);
			if (glint_on > 0.0) {
				float g = step(0.975, hash12(floor(lp / max(fine_px * 2.0, 0.004)) + 7.1));
				snow_col += vec3(0.70, 0.70, 0.65) * g * glint_on * smoothstep(0.15, 0.5, sun_up) * (1.0 - clamp(shade, 0.0, 1.0));
			}
#endif
			land_col = mix(land_col, snow_col, snow_amt);
		}

		// Subtle procedural micro-contrast & valley crevice darkening.
		// Snow stays clean: little of the grain and the crevice darkening on it.
		float micro_grain = mix(0.84, 1.16, fbm_val);
#ifdef PLAIN_GROUND
		vec2 snow_clean = vec2(0.8, 0.6);
#else
		vec2 snow_clean = vec2(0.95, 0.85);
#endif
		land_col *= mix(1.0, micro_grain, (0.72 + 0.28 * mid_w) * (1.0 - snow_amt * snow_clean.x));
		crevice = clamp(1.0 - (1.0 - ridge_val) * (0.32 + 0.38 * high_mask + 0.32 * cliff_mask) * (1.0 - snow_amt * snow_clean.y), 0.50, 1.0);

		// Sprint 10: relief shading and contour lines, strongest close to the
		// ground (from orbit the globe's own light does the work).
		float near_ground = 1.0 - smoothstep(0.35, 1.4, u_camera_altitude);
		if (land_relief > 0.0) {
			// On snow the relief's shade is blue rather than grey.
			float hs = mix(1.0, hillshade(macro_nw, up), near_ground * land_relief);
			land_col *= mix(vec3(hs), vec3(hs * 0.94, hs * 0.98, min(hs * 1.10, 1.0)), snow_amt);
		}
		// The contours are a map aid: they fade out at the closest zooms, where
		// the scenery is drawn and straight lines across the ground read wrong.
		float contour_zoom = near_ground * smoothstep(0.05, 0.12, fine_px);
		if (!orbit_full && land_contours > 0.0 && contour_zoom > 0.01) {
			float index_line;
			float line = contour_mask(mix(smooth_elev, elev, 0.68) - ocean_level, index_line);
			vec3 ink = land_col * vec3(0.38, 0.33, 0.28);
			land_col = mix(land_col, ink, max(line * 0.55, index_line * 0.8) * contour_zoom * land_contours * (1.0 - snow_amt * 0.4));
		}

		// --- 2. Triplanar Terrain Detail Normal ---
		// In full orbit (km >= 1300 km), orbit_look completely replaces open-land normals.
		if (!orbit_full || ice > 0.15) {
			float bump_amp = (0.18 + 0.48 * high_mask + 0.38 * cliff_mask + 0.24 * woodland + bw * 0.42 + kinds_bump) * (1.0 - snow_amt * 0.50) * (1.0 - beach_mask * 0.45);
			n_land = sample_triplanar_normals_3(terrain_normal_tex, up, macro_nw, tw,
				24.0, bump_amp * 0.85,
				mid_w > 0.01, 115.0, bump_amp * 0.70 * mid_w,
				close_w > 0.06, 440.0, (0.12 + bump_amp * 0.48) * close_w);
		} else {
			n_land = macro_nw;
		}
	}

	vec3 water_col = vec3(0.0);
	vec3 n_water = up;
	float sea_ice_amt = clamp(ice, 0.0, 1.0);
	float wind_rough = clamp(length(wind) / 14.0, 0.0, 1.0);
	if (land < 0.999) {
		// --- 3. Bathymetric Ocean, Dual-Layer Ripples, Fresnel Reflections & Shoreline Foam ---
		float depth_m = max(ocean_level - elev, 0.0);
		sea_ice_amt = clamp(ice, 0.0, 1.0);

		// Beer-Lambert depth absorption: rich turquoise shelf -> pelagic cerulean -> deep navy.
		float shallow_w = exp(-depth_m / 240.0);
		float shelf_w = exp(-depth_m / 1550.0);
		vec3 col_shallow = vec3(0.030, 0.190, 0.225);
		vec3 col_pelagic = vec3(0.028, 0.17, 0.34);
		vec3 col_abyss = vec3(0.010, 0.042, 0.13);
		water_col = mix(col_abyss, col_pelagic, shelf_w);
		water_col = mix(water_col, col_shallow, shallow_w * 0.82);

		// Subtle seafloor sand scatter in ultra-shallow shelves (muted at orbital altitude).
		float shallow_sand = exp(-depth_m / 60.0) * (1.0 - sea_ice_amt) * mix(0.65, 0.20, u_zoom_blend);
		if (land <= 0.001 && (shallow_sand > 0.001 || sea_ice_amt > 0.001)) {
			n_meso.r = sample_triplanar_scalar(terrain_noise_tex, up, tw, 58.0);
		}
		if (land <= 0.001 && air.b > 0.001) {
			n_macro.r = sample_triplanar_scalar(terrain_noise_tex, up, tw, 11.0);
		}
		water_col += vec3(0.045, 0.062, 0.042) * shallow_sand * (0.65 + 0.35 * n_meso.r);
		water_col = iron_sea(water_col);

		// Preserve simulation's ocean currents, productive sea life, and steaming seas.
		water_col = current_colour(water_col, up, current);
		if (life.x < 1e6) {
			float sea_life = smoothstep(0.1, 0.8, life.y) * life_shown(life.x, 60.0) * (1.0 - sea_ice_amt);
			water_col = mix(water_col, life_sea.rgb, sea_life * 0.40);
		}
		if (air.b > 0.001) {
			water_col = mix(water_col, vec3(0.70, 0.74, 0.77), air.b * 0.42 * (0.6 + 0.4 * n_macro.r));
		}

		// Animated dual-layer normal-mapped ocean ripples (zoom-adaptive to avoid orbital aliasing).
		wind_rough = clamp(length(wind) / 14.0, 0.0, 1.0);
		float ripple_amp = mix(0.24, 0.095, u_zoom_blend) * (0.65 + 0.55 * wind_rough) * (1.0 - sea_ice_amt) * wave_seen(up, view_ws);
		float anim_t = u_planet_time * current_shimmer;
		if (ripple_amp > 0.001 && (!orbit_full || sea_ice_amt > 0.15)) {
			vec3 east = east_at(up);
			vec3 north = cross(up, east);
			vec3 flow_dir = east * (current.x * 0.35 + wind.x * 0.04 + 0.25) + north * (current.y * 0.35 + wind.y * 0.04 + 0.15);
			float wave_scale_a = mix(290.0, 26.0, u_zoom_blend);
			float wave_scale_b = mix(640.0, 58.0, u_zoom_blend);
			vec3 p_wave_a = up + flow_dir * (anim_t * mix(0.00018, 0.0014, u_zoom_blend));
			vec3 p_wave_b = up - flow_dir.yzx * (anim_t * mix(0.00014, 0.0011, u_zoom_blend)) + vec3(0.37, 0.19, 0.53);
			n_water = sample_triplanar_water_2(water_normal_tex, p_wave_a, p_wave_b, up, tw,
				wave_scale_a, ripple_amp, wave_scale_b, ripple_amp * 0.72);
		}

		// Fresnel atmospheric sky reflection on open water.
		// In full orbit, orbit_look replaces ocean shading and blends water_col at 10% weight.
		if (sea_ice_amt < 0.999 && !(orbit_full && sea_ice_amt < 0.01 && u_air_on < 0.01)) {
			float ndotv = clamp(dot(n_water, view_ws), 0.0, 1.0);
			float omv = 1.0 - ndotv;
			float omv2 = omv * omv;
			float fresnel = 0.02 + 0.98 * (omv2 * omv2 * omv);
			vec3 refl_dir = reflect(-view_ws, n_water);
			vec3 sky_refl = sample_ocean_sky(refl_dir, up, sun_dir, air.x, air.y);
			water_col = mix(water_col, sky_refl, clamp(fresnel * 0.62, 0.0, 0.68) * (1.0 - sea_ice_amt));
		}

		// Lower down the sea is darker. Its shore is painted there (shore_paint.gdshaderinc).
		water_col *= mix(vec3(0.40, 0.69, 0.86), vec3(1.0), smoothstep(0.18, 0.68, u_zoom_blend));

		// Sea ice blends cleanly over the water.
		water_col = mix(water_col, tc_sea_ice.rgb * mix(0.92, 1.04, n_meso.r), sea_ice_amt);
	}

	// --- 4. Combine Land & Water Material Properties ---
	s.albedo = mix(water_col, land_col, land);
	s.normal_ws = normalize(mix(n_water, n_land, land));

	float land_rough = mix(0.88, 0.68, high_mask + cliff_mask * 0.5);
	land_rough = mix(land_rough, 0.30, wet_shore);
	land_rough = mix(land_rough, 0.44, snow_amt);
	float water_rough = mix(0.08 + 0.09 * wind_rough, 0.52, sea_ice_amt);
	s.roughness = clamp(mix(water_rough, land_rough, land), 0.06, 0.96);

	float land_spec = mix(0.16, 0.40, max(wet_shore, snow_amt));
	float water_spec = mix(0.92, 0.38, sea_ice_amt);
	s.specular = mix(water_spec, land_spec, land);

	s.ao = mix(1.0, crevice, land);
	s.cover = vec4(cover_plants, snow_amt, cliff_mask, cover_beach) * land;
	s.emission = vec3(0.0);
	return s;
}

// Lean ocean-only path for CLOSE_PAINTED_ONLY tiles (painted == 1.0 on all land pixels),
// identical to evaluate_true_colour_surface's ocean branch without compiling 500 lines of
// unused triplanar land shading into the close-range fragment shader.
PlanetSurface evaluate_close_ocean(
		vec3 up,
		vec3 view_ws,
		float land,
		float elev,
		float ice,
		vec2 current,
		vec2 wind,
		vec4 air,
		vec3 life,
		float river_opening) {
	PlanetSurface s;
	vec3 tw = triplanar_weights(up);
	float depth_m = max(ocean_level - elev, 0.0);
	float sea_ice_amt = clamp(ice, 0.0, 1.0);
	float shallow_w = exp(-depth_m / 240.0);
	float shelf_w = exp(-depth_m / 1550.0);
	vec3 water_col = mix(vec3(0.010, 0.042, 0.13), vec3(0.028, 0.17, 0.34), shelf_w);
	water_col = mix(water_col, vec3(0.030, 0.190, 0.225), shallow_w * 0.82);

	float shallow_sand = exp(-depth_m / 60.0) * (1.0 - sea_ice_amt) * mix(0.65, 0.20, u_zoom_blend);
	float n_meso_r = (shallow_sand > 0.001 || sea_ice_amt > 0.001) ? sample_triplanar_scalar(terrain_noise_tex, up, tw, 58.0) : 0.5;
	water_col += vec3(0.045, 0.062, 0.042) * shallow_sand * (0.65 + 0.35 * n_meso_r);
	water_col = iron_sea(water_col);
	water_col = current_colour(water_col, up, current);
	if (life.x < 1e6) {
		float sea_life = smoothstep(0.1, 0.8, life.y) * life_shown(life.x, 60.0) * (1.0 - sea_ice_amt);
		water_col = mix(water_col, life_sea.rgb, sea_life * 0.40);
	}
	if (air.b > 0.001) {
		float n_macro_r = sample_triplanar_scalar(terrain_noise_tex, up, tw, 11.0);
		water_col = mix(water_col, vec3(0.70, 0.74, 0.77), air.b * 0.42 * (0.6 + 0.4 * n_macro_r));
	}

	vec3 n_water = up;
	float wind_rough = clamp(length(wind) / 14.0, 0.0, 1.0);
	float ripple_amp = mix(0.24, 0.095, u_zoom_blend) * (0.65 + 0.55 * wind_rough) * (1.0 - sea_ice_amt) * wave_seen(up, view_ws);
	float anim_t = u_planet_time * current_shimmer;
	if (ripple_amp > 0.001) {
		vec3 east = east_at(up);
		vec3 north = cross(up, east);
		vec3 flow_dir = east * (current.x * 0.35 + wind.x * 0.04 + 0.25) + north * (current.y * 0.35 + wind.y * 0.04 + 0.15);
		float wave_scale_a = mix(290.0, 26.0, u_zoom_blend);
		float wave_scale_b = mix(640.0, 58.0, u_zoom_blend);
		vec3 p_wave_a = up + flow_dir * (anim_t * mix(0.00018, 0.0014, u_zoom_blend));
		vec3 p_wave_b = up - flow_dir.yzx * (anim_t * mix(0.00014, 0.0011, u_zoom_blend)) + vec3(0.37, 0.19, 0.53);
		n_water = sample_triplanar_water_2(water_normal_tex, p_wave_a, p_wave_b, up, tw,
			wave_scale_a, ripple_amp, wave_scale_b, ripple_amp * 0.72);
	}
	if (sea_ice_amt < 0.999) {
		float ndotv = clamp(dot(n_water, view_ws), 0.0, 1.0);
		float omv = 1.0 - ndotv;
		float omv2 = omv * omv;
		float fresnel = 0.02 + 0.98 * (omv2 * omv2 * omv);
		vec3 refl_dir = reflect(-view_ws, n_water);
		vec3 sky_refl = sample_ocean_sky(refl_dir, up, sun_dir, air.x, air.y);
		water_col = mix(water_col, sky_refl, clamp(fresnel * 0.62, 0.0, 0.68) * (1.0 - sea_ice_amt));
	}
	water_col *= mix(vec3(0.40, 0.69, 0.86), vec3(1.0), smoothstep(0.18, 0.68, u_zoom_blend));
	water_col = mix(water_col, tc_sea_ice.rgb * mix(0.92, 1.04, n_meso_r), sea_ice_amt);
	s.albedo = water_col;
	s.normal_ws = n_water;
	s.roughness = clamp(mix(0.08 + 0.09 * wind_rough, 0.52, sea_ice_amt), 0.06, 0.96);
	s.specular = mix(0.92, 0.38, sea_ice_amt);
	s.ao = 1.0;
	s.cover = vec4(0.0);
	s.emission = vec3(0.0);
	return s;
}

// The planet from high up, as a photograph would have it: mountains stand in their own shade, woods
// are deep and mottled, deserts tan, and the sea is navy with a bright shelf along the coasts.
void orbit_look(vec3 up, vec3 macro_nw, float land, float above, float ice, float pack_raw, float annual_t, float bare, float km,
		inout vec3 col, inout vec3 nw, inout float rough, inout float spec) {
	float on = smoothstep(260.0, 1300.0, km) * (1.0 - u_air_on);
	if (on <= 0.003) return;
	float open = 1.0 - smoothstep(0.15, 0.7, ice);
	vec3 tw = triplanar_weights(up);
	if (land > 0.001) {
		float broad = 0.0;
		vec3 fine = vec3(0.0);
		float wsum = 0.0;
		if (tw.x > 0.004) {
			broad += texture(terrain_noise_tex, up.yz * 9.0).r * tw.x;
			fine += texture(terrain_noise_tex, up.yz * 34.0).rgb * tw.x;
			wsum += tw.x;
		}
		if (tw.y > 0.004) {
			broad += texture(terrain_noise_tex, up.xz * 9.0).r * tw.y;
			fine += texture(terrain_noise_tex, up.xz * 34.0).rgb * tw.y;
			wsum += tw.y;
		}
		if (tw.z > 0.004) {
			broad += texture(terrain_noise_tex, up.xy * 9.0).r * tw.z;
			fine += texture(terrain_noise_tex, up.xy * 34.0).rgb * tw.z;
			wsum += tw.z;
		}
		float inv_w = 1.0 / max(wsum, 1e-5);
		broad *= inv_w;
		fine *= inv_w;
		float crest = 1.0 - abs(fine.r * 2.0 - 1.0);
		float arid = max(bare, smoothstep(0.90, 1.07, col.r / max(col.g, 0.01)));  // before life no ground is green
		vec3 wood = col * mix(vec3(0.34, 0.47, 0.22), vec3(0.62, 0.70, 0.34), smoothstep(0.35, 0.65, broad * 0.5 + fine.g * 0.5));
		vec3 sand = min(col, vec3(0.62, 0.52, 0.40)) * mix(vec3(0.40, 0.31, 0.22), vec3(0.72, 0.56, 0.40), smoothstep(0.34, 0.66, broad * 0.4 + fine.b * 0.6));
		vec3 ground = mix(wood, sand, arid) * mix(0.62, 1.20, crest);
		ground = mix(ground, vec3(0.46, 0.36, 0.22), 0.40 * (1.0 - smoothstep(20.0, 110.0, above)));
		col = mix(col, ground, on * open * land);
		float high = smoothstep(150.0, 1900.0, above);
		vec3 n = sample_triplanar_normals_3(terrain_normal_tex, up, normalize(mix(up, macro_nw, 1.35)), tw,
			11.0, 1.0 + 1.3 * high, true, 34.0, 1.0 + 1.1 * high, km < 3500.0, 92.0, 0.70);
		nw = normalize(mix(nw, n, on * land * mix(0.45, 1.0, open)));
		rough = mix(rough, 0.92, on * land);
		spec = mix(spec, 0.06, on * land);
	}
	if (land < 0.999) {
		float deep = max(-above, 0.0);
		vec3 sea = mix(vec3(0.0045, 0.0170, 0.0500), vec3(0.0100, 0.0420, 0.0880), exp(-(deep + 1600.0) / 5200.0));
		// Banks of pale sand and dark weed under the shallows.
		vec3 q = up * radius_m * 0.001;
		float bank = soft_value(q / 67.0 + 3.0) + 0.6 * soft_value(q / 23.0 + 8.0) + 0.35 * soft_value(q / 9.0 + 5.0);
		sea = mix(sea, mix(vec3(0.010, 0.074, 0.106), vec3(0.028, 0.128, 0.140), smoothstep(-0.60, 0.70, bank)), 0.90 * exp(-deep / 230.0));
		sea = mix(sea, vec3(0.092, 0.150, 0.118), 0.55 * exp(-deep / 26.0) * smoothstep(-0.10, 0.55, bank));   // sand just under the surface
		sea = mix(sea, sea * vec3(1.2, 0.95, 0.46) + vec3(0.005, 0.021, 0.014), u_early_air);
		sea = mix(sea, col, 0.10);
		float water = on * (1.0 - land);   // (the ice comes over it)
		col = mix(col, sea, water);
		rough = mix(rough, 0.24, water);
		spec = mix(spec, 0.16, water);
		// The swell breaks the sun's image into a rippled patch: finer than one can make out from lower down, so a sheen there.
		float chop = mix(0.05, 0.34, smoothstep(2000.0, 7000.0, km));
		rough = mix(rough, mix(0.27, 0.40, smoothstep(2000.0, 7000.0, km)), water);
		vec3 swell = sample_triplanar_normals_3(water_normal_tex, up, up, tw, 40.0, chop, km < 5000.0, 130.0, chop, false, 300.0, 0.0);
		nw = normalize(mix(nw, swell, water));
		if (pack_raw > 0.001) {
			vec4 sheet = pack_ice(up * radius_m * 0.001, pack_raw, max(length(fwidth(up)) * radius_m * 0.0006, 1e-4), annual_t);
			float pack = on * sheet.a * (1.0 - land);
			col = mix(col, sheet.rgb, pack);
			nw = normalize(mix(nw, normalize(up - ice_bump(up * radius_m * 0.001, max(length(fwidth(up)) * radius_m * 0.0006, 1e-4))), pack));
			rough = mix(rough, 0.75, pack);
		}
	}
}

// What the air between lays over far ground when the camera is low but above the air pass (air.gdshader).
void distant_air(vec3 up, vec3 view_ws, float view_dist, float km, float valley, vec4 air, float lit, inout vec3 col, inout vec3 emit) {
	if (u_air_on < 0.999) {
		float veil = (1.0 - u_air_on) * (1.0 - exp(-km / 22.0)) * (1.0 - smoothstep(0.003, 0.055, view_dist));
		if (veil > 0.001) {
			float forward = pow(max(0.0, dot(-view_ws, sun_dir)), 6.0);
			vec3 hue = mix(vec3(0.058, 0.095, 0.142), vec3(0.046, 0.069, 0.097)
				+ vec3(0.24, 0.156, 0.082) * forward, valley);
			emit += hue * veil * smoothstep(0.02, 0.46, dot(up, sun_dir)) * lit;
			col *= 1.0 - veil * 0.24;
		}
	}
	// Over hundreds of kilometres the air takes the land's own colour and gives its blue: far coasts and
	// deserts fade toward the sky instead of standing as a hard pale rim.
	// A camera near the ground looks through the thick of it, so there the horizon is reached sooner.
	float aloft = smoothstep(0.0015, 0.020, u_camera_altitude);
	float aerial = (1.0 - exp(-max(view_dist - mix(0.007, 0.028, aloft), 0.0) / mix(0.024, 0.14, aloft))) * smoothstep(0.55, 0.12, dot(up, view_ws))
		* (1.0 - smoothstep(0.10, 0.75, u_zoom_blend)) * lit * exp(-air.x);
	if (aerial > 0.001) {
		float day = smoothstep(-0.06, 0.34, dot(up, sun_dir));
		col *= 1.0 - 0.94 * aerial;
		emit += mix(mix(vec3(0.105, 0.175, 0.285), vec3(0.150, 0.160, 0.170), clamp(0.5 * air.y, 0.0, 1.0)), vec3(0.235, 0.155, 0.085), u_early_air) * aerial * day;
	}
	// The last of the land and the sea goes into the pale haze that stands along the horizon (air.gdshader).
	float limb = (1.0 - smoothstep(0.0, 0.13, dot(up, view_ws))) * aloft * u_air_on * lit * exp(-air.x) * (1.0 - 0.8 * u_air_mood.y);
	if (limb > 0.001) {
		limb *= limb;
		col *= 1.0 - 0.8 * limb;
		emit += mix(vec3(0.090, 0.110, 0.125), vec3(0.135, 0.092, 0.050), u_early_air) * limb * smoothstep(-0.06, 0.34, dot(up, sun_dir));
	}
}

// Shared lake, inland sea, and salt-pan shading (globe and close-up region).
// `lake` packs (surface_m, salinity 0..1, log10(area_km2), presence: 1 water, 0.25 salt pan).
// `shore_km` is the distance from its edge, above 0 inside, and `depth_m` the water's depth there.
void apply_lake_surface(
		vec3 up,
		vec3 view_ws,
		vec2 wind,
		vec4 air,
		float ice,
		float shore_km,
		float depth_m,
		vec4 lake,
		float land,
		inout vec3 col,
		inout vec3 final_nw,
		inout float rough,
		inout float spec) {
	if (land <= 0.001 || lake.a <= 0.02) return;

	// A lake keeps its colour until it is only a few pixels across.
	float pixel_km = max(length(fwidth(up)) * radius_m * 0.001, 1e-6);
	float calm = mix(1.0, 0.10, smoothstep(0.03, 0.35, pixel_km));   // from high up its waves are a sheen, not facets
	float far_vis = smoothstep(2.0, 5.0, pow(10.0, 0.5 * lake.b) / pixel_km);
	if (far_vis <= 0.005) return;

	// Dry salt pan / alkali playa (presence ~ 0.25).
	if (lake.a < 0.5) {
		far_vis *= 1.0 - 0.72 * u_zoom_blend;
		vec3 tw = triplanar_weights(up);
		float grain = sample_triplanar_scalar(terrain_noise_tex, up, tw, mix(180.0, 28.0, u_zoom_blend));
		vec3 alkali = mix(vec3(0.68, 0.67, 0.62), vec3(0.84, 0.82, 0.76), smoothstep(0.25, 0.78, grain)) * vec3(0.52, 0.47, 0.40);
		vec3 q = up * radius_m * 0.001;
		float frayed = shore_km + 8.0 * soft_noise(q / 17.0).x + 4.0 * soft_noise(q / 6.0 + 3.0).x + 2.0 * soft_noise(q / 2.2 + 8.0).x;
		// (close to, its shore is as sharp as can be seen, and fingers of dry mud run out into it)
		frayed += smoothstep(1.4, 0.5, pixel_km) * (1.6 * soft_noise(q / 0.9 + 18.0).x + 0.8 * soft_noise(q / 0.35 + 28.0).x);
		float brim = mix(0.8, 6.0, smoothstep(0.2, 1.6, pixel_km));
		float pan_cov = smoothstep(3.0 - brim, 3.0 + brim, frayed) * land * far_vis * (1.0 - smoothstep(0.35, 0.85, ice));
		alkali = mix(alkali, col * 1.25, 0.45 * smoothstep(-0.1, 0.4, soft_value(q / 9.0 + 41.0) + 0.6 * soft_value(q / 3.1 + 4.0)));
		col = mix(col, alkali, pan_cov * mix(0.40, 0.52, smoothstep(0.3, 1.6, pixel_km)));
		rough = mix(rough, 0.78, pan_cov * 0.7);
		spec = mix(spec, 0.22, pan_cov * 0.5);
		return;
	}

	float sal = clamp(lake.g, 0.0, 1.0);
	float size_w = smoothstep(3.6, 4.4, lake.b);  // waves & foam scale strictly by size, not salinity

	// Pale salt-crust ring on the dry bank just above a salty lake or inland sea.
	if (sal >= 0.4 && shore_km <= 0.0 && shore_km > -3.0) {
		float crust = (1.0 - smoothstep(0.0, 3.0, -shore_km)) * smoothstep(0.35, 0.85, sal) * land * far_vis;
		crust *= (1.0 - smoothstep(0.25, 0.75, ice));
		col = mix(col, vec3(0.76, 0.74, 0.67), crust * 0.42);
		rough = mix(rough, 0.82, crust * 0.5);
	}

	// Round it the ground is damp, and stained by the years when it stood higher.
	if (shore_km <= 0.0) {
		float damp = exp(shore_km / 2.4) * land * far_vis * (1.0 - ice);
		col *= mix(vec3(1.0), vec3(0.60, 0.66, 0.60), 0.70 * damp * clamp(1.0 + 1.5 * soft_noise(up * radius_m * 0.001 / 9.0).x, 0.0, 1.4));
	}
	float shore_aa = max(fwidth(shore_km), 0.01);
	float water_cov = clamp(shore_km / shore_aa + 0.5, 0.0, 1.0) * land * far_vis;
	if (water_cov <= 0.005) return;

	float dpos = max(min(depth_m, 60.0 * shore_km), 0.0);
	float lake_ice = clamp(ice, 0.0, 1.0);
	if (lake_ice > 0.01 && lake_ice < 0.99) {   // it freezes from the shore inward
		vec3 q = up * radius_m * 0.001;
		float out_km = 26.0 * lake_ice - 6.0 + 7.0 * soft_noise(q / 23.0 + 5.0).x + 4.0 * soft_noise(q / 8.0 + 15.0).x + 2.0 * soft_noise(q / 2.9 + 25.0).x;
		lake_ice = smoothstep(-0.8 - pixel_km, 0.8 + pixel_km, out_km - shore_km);
	}

	// Beer-Lambert depth tint: a lake is as dark as its depth, and the sky does the rest.
	float shallow_w = exp(-dpos / 55.0);
	float deep_w = exp(-dpos / 240.0);
	vec3 fresh_shallow = vec3(0.016, 0.062, 0.074);
	vec3 fresh_deep = vec3(0.006, 0.024, 0.042);
	vec3 salt_shallow = vec3(0.030, 0.118, 0.120);
	vec3 salt_deep = vec3(0.008, 0.048, 0.068);
	vec3 c_shallow = mix(fresh_shallow, salt_shallow, sal);
	vec3 c_deep = mix(fresh_deep, salt_deep, sal);
	vec3 wcol = mix(c_deep, c_shallow, shallow_w * 0.78 + 0.22 * deep_w);
	// From high up the light in the water shows, and its shallows as a paler rim, as wide as the lake allows.
	float shelf = max(shore_km, 0.0) / clamp(1.0 + 1.6 * soft_noise(up * radius_m * 0.001 / 21.0 + 3.0).x, 0.35, 2.2);   // wide shallows on one side, a steep bank on another
	wcol = mix(wcol, mix(mix(vec3(0.005, 0.030, 0.056), vec3(0.014, 0.088, 0.112), exp(-shelf / 3.6)), vec3(0.074, 0.168, 0.150), 0.38 * exp(-shelf / 1.5)), 0.80 * smoothstep(0.03, 0.30, pixel_km));

	// Animated dual-layer wave normals (stronger on Great Lakes & Inland Seas).
	vec3 tw = triplanar_weights(up);
	vec3 n_lake = up;
	float wind_rough = clamp(length(wind) / 14.0, 0.0, 1.0);
	float ripple_amp = mix(0.05, 0.20, size_w) * mix(1.0, 0.45, u_zoom_blend) * (0.6 + 0.6 * wind_rough) * (1.0 - lake_ice) * calm;
	float anim_t = u_planet_time * current_shimmer;
	if (ripple_amp > 0.001) {
		vec3 east = east_at(up);
		vec3 north = cross(up, east);
		vec3 flow_dir = east * (wind.x * 0.04 + 0.18) + north * (wind.y * 0.04 + 0.12);
		float s_a = mix(340.0, 32.0, u_zoom_blend);
		float s_b = mix(720.0, 68.0, u_zoom_blend);
		vec3 pa = up + flow_dir * (anim_t * mix(0.00016, 0.0011, u_zoom_blend));
		vec3 pb = up - flow_dir.yzx * (anim_t * mix(0.00012, 0.0009, u_zoom_blend)) + vec3(0.29, 0.41, 0.17);
		n_lake = sample_triplanar_water_2(water_normal_tex, pa, pb, up, tw, s_a, ripple_amp, s_b, ripple_amp * 0.7);
	}

	// Fresnel sky reflection.
	if (lake_ice < 0.999) {
		float ndotv = clamp(dot(n_lake, view_ws), 0.0, 1.0);
		float omv = 1.0 - ndotv;
		float omv2 = omv * omv;
		float fresnel = 0.02 + 0.98 * (omv2 * omv2 * omv);
		vec3 refl_dir = reflect(-view_ws, n_lake);
		vec3 sky_refl = sample_ocean_sky(refl_dir, up, sun_dir, air.x, air.y);
		sky_refl /= 1.0 + 1.1 * dot(sky_refl, vec3(0.3, 0.59, 0.11));   // (or the sun's image turns the whole lake to silver)
		wcol = mix(wcol, sky_refl, clamp(fresnel * 0.48, 0.0, 0.56) * (1.0 - lake_ice));
	}

	// Subtle shoreline surf foam on large lakes & inland seas when zoomed in.
	float foam = 0.0;
	float foam_zoom = (1.0 - smoothstep(0.18, 0.65, u_zoom_blend)) * size_w;
	if (foam_zoom > 0.01 && dpos < 32.0) {
		float sn = clamp(dpos / 32.0, 0.0, 1.0);
		float fn = sample_triplanar_scalar(terrain_noise_tex, up + vec3(anim_t * 0.00015), tw, mix(520.0, 140.0, u_zoom_blend));
		foam = (1.0 - smoothstep(0.0, 0.25, sn)) * smoothstep(0.38, 0.78, fn) * foam_zoom * (1.0 - lake_ice) * (1.0 - smoothstep(0.008, 0.030, pixel_km));
		wcol = mix(wcol, vec3(0.88, 0.93, 0.95), foam * 0.8);
	}

	// Seasonal ice cover over frozen lakes.
	if (lake_ice > 0.001) {
		vec4 sheet = pack_ice(up * radius_m * 0.001, 1.0, pixel_km, -30.0);
		// Snow drifts out from the shores: only the heart of a wide lake is swept to the ice.
		vec3 lying = mix(sheet.rgb, vec3(0.325, 0.372, 0.420), 0.35);
		float swept = (1.0 - 0.75 * smoothstep(0.25, 0.9, pixel_km)) * smoothstep(-2.0, 16.0, shore_km + 5.0 * soft_noise(up * radius_m * 0.001 / 17.0).x);
		wcol = mix(wcol, mix(mix(lying, col, 0.60), sheet.rgb, swept), lake_ice);
		n_lake = normalize(mix(n_lake, normalize(up - ice_bump(up * radius_m * 0.001, pixel_km)), lake_ice));
	}

	col = mix(col, wcol, water_cov);
	final_nw = normalize(mix(final_nw, n_lake, water_cov));
	float w_rough = mix(0.08 + 0.09 * wind_rough * size_w + 0.78 * (1.0 - calm), 0.52, max(foam * 0.7, lake_ice));
	rough = clamp(mix(rough, w_rough, water_cov), 0.06, 0.96);
	float w_spec = mix(mix(0.0, 0.88, max(calm - 0.10, 0.0) / 0.90), 0.36, max(foam * 0.6, lake_ice));   // (or from high up the sun would turn it to a silver plate)
	spec = mix(spec, w_spec, water_cov);
}

// Overlay indicators (brush ring, shockwave, weather/problem marks, probe, first-life ring).
// Separated from terrain lighting so rings remain crisp on both day and night sides.
vec3 apply_surface_indicators(vec3 col, vec3 up, inout vec3 glow_out) {
	if (cursor_angle > 0.0) {
		vec2 ring = cursor_ring(up);
		col = mix(col * (1.0 - 0.3 * ring.y), cursor_color, ring.x * 0.85);
		glow_out += cursor_color * ring.x * 0.2;
	}
	if (shock_radius > 0.0) {
		// The blast's front: a thin, broken line of raised dust, uneven as it crosses the land.
		float ang = angle_to(up, shock_dir);
		float ragged = value_noise(up * 38.0) - 0.5;
		float ahead = ang - shock_radius * (1.0 + 0.05 * ragged);
		float edge = 1.0 - smoothstep(0.0, 0.0016 + shock_radius * 0.012, abs(ahead));
		float trail = ahead < 0.0 ? exp(ahead / (0.12 * shock_radius + 1e-4)) * 0.38 : 0.0;
		float s_amt = clamp(max(edge * (0.55 + 0.9 * ragged), trail * (0.7 + ragged)), 0.0, 1.0) * shock_alpha;
		col = mix(col, vec3(0.86, 0.78, 0.66), s_amt);
		glow_out += vec3(1.2, 0.82, 0.55) * edge * shock_alpha * shock_alpha * 0.22;
	}
	if (mark_count > 0) {
		float breathe = 0.72 + 0.28 * sin(u_planet_time * 3.1);
		for (int i = 0; i < mark_count; i++) {
			float ang = acos(clamp(dot(up, marks[i].xyz), -1.0, 1.0));
			float width = max(fwidth(ang) * 2.2, 1e-7);   // a line of a few pixels at every height
			float ring = 1.0 - smoothstep(0.0, width, abs(ang - marks[i].w));
			float inside = (1.0 - smoothstep(marks[i].w * 0.85, marks[i].w, ang)) * 0.08;
			float m_amt = clamp(max(ring * 0.9, inside), 0.0, 1.0) * mark_colors[i].a * breathe;
			col = mix(col, mark_colors[i].rgb, m_amt);
			glow_out += mark_colors[i].rgb * ring * mark_colors[i].a * breathe * 0.2;
		}
	}
	if (probe_on > 0.0) {
		float ang = acos(clamp(dot(up, probe_dir), -1.0, 1.0));
		float ring = 1.0 - smoothstep(0.0, 0.004, abs(ang - 0.035));
		col = mix(col, vec3(1.0, 0.95, 0.80), ring * 0.9);
		glow_out += vec3(1.0, 0.95, 0.80) * ring * 0.5;
	}
	if (life_marker > 0.0) {
		float ang = acos(clamp(dot(up, life_dir), -1.0, 1.0));
		float r = life_marker * (0.6 + 0.4 * life_pulse);
		float ring = 1.0 - smoothstep(0.0, life_marker * 0.16, abs(ang - r));
		float core = 1.0 - smoothstep(0.0, life_marker * 0.28, ang);
		float l_amt = max(ring * (1.0 - 0.5 * life_pulse), core) * 0.9;
		col = mix(col, life_ring.rgb, l_amt);
		glow_out += life_ring.rgb * l_amt * 0.75;
	}
	return col;
}

// Physically plausible directional sun shading + GGX specular + Rayleigh twilight.
// Invoked from the spatial shader's `light()` block so Godot's DirectionalLight3D
// soft PCF shadow ATTENUATION and WorldEnvironment SSAO/SSIL work seamlessly.
void apply_planet_directional_light(
		vec3 up_ws,
		vec2 air_ash_haze,
		vec3 normal_vs,
		vec3 view_vs,
		vec3 light_vs,
		vec3 light_col,
		float atten,
		float rough,
		float spec_amt,
		inout vec3 diffuse_out,
		inout vec3 specular_out) {
	float pbr_mode = day_night * float(overlay == 0);
	if (pbr_mode <= 0.001) {
		return;
	}
	float sun_h = dot(up_ws, sun_dir);
	// Smooth twilight terminator across the planet's horizon.
	float term = smoothstep(-0.10, 0.14, sun_h);
	if (term <= 0.001) {
		return;
	}
	vec3 trans = sunlight(max(sun_h, 0.0), air_ash_haze.x, air_ash_haze.y);
	// Down on the land the eye opens as the sun sinks: its raking light still outshines the sky's, and
	// the long shadows stay dark.
	trans = mix(trans, sqrt(max(trans, vec3(0.0))), 0.45 * u_air_on);
	trans = mix(trans, vec3(dot(trans, vec3(0.3, 0.59, 0.11))), 0.45 * u_air_on);   // white things still look white in it
	trans *= mix(1.0, clamp(0.24 / max(sun_h, 0.05), 1.0, 1.55), u_air_on);
	vec3 sun_irrad = light_col * trans * (1.0 / PI);

	float ndotl = max(dot(normal_vs, light_vs), 0.0);
	// Direct shadowed grazing relief + subtle sky-scatter fill in shadow troughs.
	float direct_diff = ndotl * atten;
	float sky_bounce = 0.075 * smoothstep(-0.22, 0.55, dot(normal_vs, light_vs)) * (0.45 + 0.55 * atten);
	// Cool skylight separates overlapping slopes even in the sun's shadow.
	diffuse_out += sun_irrad * vec3(0.070, 0.103, 0.152) * (1.0 - ndotl * 0.8) * term * pbr_mode;
	diffuse_out += sun_irrad * (direct_diff + sky_bounce) * term * pbr_mode;

	// GGX microfacet specular (crisp solar glint across water ripples & ice/ridge sheen).
	if (ndotl > 0.001 && atten > 0.001 && spec_amt > 0.001) {
		vec3 H = normalize(light_vs + view_vs);
		float ndoth = max(dot(normal_vs, H), 0.0);
		float ndotv = max(dot(normal_vs, view_vs), 0.001);
		float vdoth = max(dot(view_vs, H), 0.0);
		float a = max(rough * rough, 0.004);
		float a2 = a * a;
		float denom = ndoth * ndoth * (a2 - 1.0) + 1.0;
		float D = a2 / (PI * denom * denom + 1e-6);
		float k = (rough + 1.0);
		k = (k * k) * 0.125;
		float G_v = ndotv / (ndotv * (1.0 - k) + k);
		float G_l = ndotl / (ndotl * (1.0 - k) + k);
		float G = G_v * G_l;
		float F0 = 0.04 * spec_amt;
		float omh = 1.0 - vdoth;
		float omh2 = omh * omh;
		float F = F0 + (1.0 - F0) * (omh2 * omh2 * omh);
		float spec = (D * G * F) / max(4.0 * ndotv * ndotl, 0.001);
		// Roll off only bright reflections, before bloom spreads a white
		// patch over the shelf. Preserve the colour and ripple contrast.
		vec3 glint = light_col * trans * spec * ndotl * atten * term * pbr_mode * 0.72;
		glint *= mix(mix(1.0, 0.13, smoothstep(0.02, 0.30, u_camera_altitude)), 0.03, smoothstep(0.45, 1.2, u_camera_altitude));   // from afar a sheen on the sea, not a second sun
		specular_out += glint / (1.0 + max(glint.r, max(glint.g, glint.b)) * 0.65);
	}
}
