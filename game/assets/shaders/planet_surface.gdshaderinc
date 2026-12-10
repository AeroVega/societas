// Shared spatial-shader surface synthesis for the planetary globe (globe.gdshader)
// and regional close-up patch (region.gdshader):
//   - World-space triplanar FastNoiseLite + multi-octave procedural terrain detail
//   - Elevation, moisture, and slope (NORMAL.y / radial slope) biome blending
//   - Bathymetric Beer-Lambert ocean absorption, dual-layer animated wave normals,
//     Fresnel sky reflections, and organic shoreline foam
//   - Zoom-adaptive anti-aliased hex contour lines and night-side hearth lights
//   - Physically plausible DirectionalLight3D + soft PCF shadow lighting with
//     atmospheric Rayleigh transmission and GGX specular.

global uniform float u_camera_altitude;  // camera height above unit sphere (0.006 close-up .. 5.0 orbit)
global uniform float u_zoom_blend;       // 0.0 regional/close-up -> 1.0 planetary/orbital
global uniform float u_planet_time;      // continuous view animation time (seconds)

uniform sampler2D terrain_noise_tex : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler2D terrain_normal_tex : hint_normal, filter_linear_mipmap, repeat_enable;
uniform sampler2D water_normal_tex : hint_normal, filter_linear_mipmap, repeat_enable;

uniform float hex_grid_opacity = 0.05;   // faint hex contours at regional zoom (sprint 10: stronger only while a tool that works on districts is armed)

// Sprint 10, the land you can read. Relief shading from a light fixed to the
// view (upper left of the screen, like a map's hillshade), so slopes, ridges
// and cuts read at any hour of the planet's day; contour lines every few
// hundred metres of the simulation's own heights; the land's cover drawn as
// patterns (canopy, grass, scrub, sand); fields as parcels around the
// villages that farm them; herds as specks where people herd.
uniform float land_relief = 1.0;         // 0: off (tool runs comparing before and after), 1: on
uniform float land_contours = 1.0;
uniform float land_patterns = 1.0;
uniform float society_season = 1.0;    // Part 2 crop & deciduous season, 0..4 (default 1.0 on globe)

// A point's place on the local map: km east and north of the known land's
// centre (a projection flat enough over a region a few thousand km across).
vec2 local_km(vec3 up) {
	vec3 e0 = east_at(region_dir);
	vec3 n0 = cross(region_dir, e0);
	return vec2(dot(up, e0), dot(up, n0)) * (radius_m * 0.001);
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

// The land's cover as a pattern over its colour: forest crowns where it is
// wet, grass where it is drier, scattered bushes on dry land, wind-laid
// ripples in the desert. Strength follows how much plant cover life gives.
vec3 cover_pattern(vec3 col, vec2 lp, float annual_t, float annual_rain, float plants, float h) {
	float warm = smoothstep(-4.0, 6.0, annual_t);
	float forest = smoothstep(700.0, 1300.0, annual_rain) * warm * plants;
	float grass = smoothstep(220.0, 450.0, annual_rain) * (1.0 - smoothstep(800.0, 1300.0, annual_rain)) * warm * plants;
	float dry = (1.0 - smoothstep(220.0, 500.0, annual_rain));
	// Forest: crowns about 0.7 km across close up (a stylised canopy), and
	// from farther a darker, mottled stand.
	if (forest > 0.01) {
		float near = pattern_shown(lp, 0.7);
		vec2 c = cellular(lp / 0.7);
		float crown = 1.0 - smoothstep(0.15, 0.62, c.x);
		float lit = mix(0.62, 1.10, crown) * mix(0.92, 1.06, c.y);
		vec2 c2 = cellular(lp / 4.5);
		float stand = mix(0.80, 1.0, smoothstep(0.1, 0.7, c2.x));
		// Broad, irregular stands persist after individual crowns get too small
		// to resolve. Filter the fine pattern before its crowns reach pixel size.
		float stand_detail = pattern_shown(lp, 4.5);
		vec3 canopy = vec3(0.82, 0.98, 0.84) * mix(0.86, stand, stand_detail);
		col = mix(col, col * mix(canopy, vec3(lit * stand), near), forest * land_patterns);
	}
	// Grassland: smooth and pale, faint streaks.
	if (grass > 0.01) {
		float near = pattern_shown(lp, 0.5);
		float streak = 0.5 + 0.5 * sin((lp.x * 0.8 + lp.y * 2.6) * 3.0 + hash12(floor(lp * 0.5)) * 6.0);
		col = mix(col, col * vec3(1.06, 1.07, 0.96) * mix(1.0, mix(0.96, 1.03, streak), near), grass * 0.6 * land_patterns);
	}
	// Dry land: bushes as scattered dark dots; in the desert, ripples.
	if (dry > 0.01 && h > 0.0) {
		float near = pattern_shown(lp, 0.45);
		vec2 c = cellular(lp / 0.45);
		float bush = (1.0 - smoothstep(0.08, 0.18, c.x)) * step(0.45, c.y) * plants;
		col = mix(col, col * vec3(0.62, 0.66, 0.52), bush * near * dry * 0.8 * land_patterns);
		float dune = 0.5 + 0.5 * sin(dot(lp, vec2(0.55, 0.83)) * 9.0 + 2.0 * sin(lp.x * 0.7));
		col *= mix(1.0, mix(0.95, 1.04, dune), dry * (1.0 - plants) * near * land_patterns);
	}
	return col;
}

// Fields and herds (Part 2), from texture G (fetch_g, fetch_herds): the
// share of a district's land a farming village works (interpolated, so
// fields thin out away from the village), and a herding camp's stocking. Parcels
// about 2.4 by 1.5 km close up, crop tone per parcel by the season's crop;
// from farther a patchwork tone. Herds: small clusters of specks, no more
// than the simulation knows (that people herd here, and how much).
vec3 farm_pattern(vec3 col, vec2 lp, vec4 soc, float herd_share, float land) {
	if (society_on <= 0.0) return col;
	float fields = clamp(soc.g, 0.0, 1.0) * land;
	float herds = clamp(herd_share, 0.0, 1.0) * land;
	if (fields > 0.004) {
		// Parcels in rows, each row offset: a patchwork.
		// Each stretch of land (about 9 km) lays its parcels its own way.
		vec2 block = floor(lp / 9.0);
		float ang = hash12(block + 4.7) * 3.14159;
		vec2 rl = mat2(vec2(cos(ang), sin(ang)), vec2(-sin(ang), cos(ang))) * lp;
		vec2 size = vec2(2.2, 1.3) * mix(0.75, 1.25, hash12(block + 1.3));
		vec2 q = rl / size;
		q.x += hash12(vec2(floor(q.y), 3.0)) * 3.0;
		vec2 cell = floor(q);
		vec2 f = fract(q);
		// Worked land comes in blocks: neighbouring parcels are mostly farmed together.
		float pick = 0.3 * hash12(cell) + 0.7 * value_noise(vec3(cell * 0.3, 1.7));
		float in_field = step(pick, fields * 0.9);
		float px = max(length(fwidth(lp)), 1e-5);
		float near = 1.0 - smoothstep(1.3 * 0.25, 1.3 * 0.7, px);
		float crop = soc.b;
		float season_ripe = smoothstep(1.3, 2.2, society_season);
		float is_lean = step(3.0, society_season);
		vec3 ripe = vec3(0.62, 0.57, 0.33);
		vec3 green = vec3(0.40, 0.50, 0.24);
		vec3 fallow = vec3(0.47, 0.40, 0.29);
		vec3 withered = vec3(0.46, 0.37, 0.25);
		vec3 stubble = vec3(0.56, 0.45, 0.26);
		float tone = hash12(cell + 9.1);
		vec3 season_crop = mix(green, ripe, smoothstep(0.3, 0.9, tone) * 0.45 + 0.55 * season_ripe);
		vec3 grown = mix(season_crop, stubble, is_lean * 0.78);
		vec3 parcel = tone < 0.15 ? fallow : mix(withered, grown, smoothstep(0.35, 0.9, crop));
		parcel *= mix(0.92, 1.06, hash12(cell + 2.2));
		parcel = mix(parcel, vec3(0.33, 0.43, 0.47), smoothstep(0.1, 0.5, soc.a));  // flooded
		// Furrows along each parcel, and a hedge or path between parcels.
		float furrow = 0.5 + 0.5 * sin((tone > 0.5 ? f.x : f.y) * 34.0);
		parcel *= mix(0.95, 1.04, furrow * near);
		vec2 edge = min(f, 1.0 - f) * size;
		float hedge = 1.0 - smoothstep(0.03, 0.08, min(edge.x, edge.y));
		parcel = mix(parcel, col * 0.6, hedge * near * 0.6);
		// Mid-far quilted farmland patchwork (4.8 km) bridges close-up models/parcels to continental wash.
		vec3 mid_season = mix(mix(green, ripe, season_ripe * 0.75), stubble, is_lean * 0.75);
		vec3 far_tone = mix(col, mix(withered, mid_season, smoothstep(0.35, 0.9, crop)), fields * 0.72);
		float mid_q = 1.0 - smoothstep(4.8 * 0.25, 4.8 * 0.7, px);
		if (mid_q > 0.005) {
			vec2 m_cell = floor(rl / 4.8);
			float m_pick = hash12(m_cell + 19.3);
			float m_block = 0.35 * m_pick + 0.65 * hash12(floor(m_cell * 0.5) + 7.4);
			float m_in = smoothstep(m_block - 0.12, m_block + 0.12, fields * 1.15);
			vec3 m_col = mix(withered, mix(mid_season * mix(0.88, 1.10, m_pick), fallow, step(0.84, m_pick) * 0.65), smoothstep(0.35, 0.9, crop));
			far_tone = mix(far_tone, mix(far_tone, m_col, m_in * 0.85), mid_q);
		}
		vec3 near_col = mix(col, parcel, in_field);
		col = mix(far_tone, near_col, near);
	}
	if (herds > 0.004) {
		float near = pattern_shown(lp, 1.3);
		// Herds gather in patches of the pasture; each patch a cluster of
		// specks a few pixels across close up (a stylised herd, not a head count).
		vec2 herd_patch = cellular(lp / 5.0);
		float gather = step(herd_patch.y, 0.3 + herds * 0.6) * (1.0 - smoothstep(0.25, 0.5, herd_patch.x));
		vec2 c = cellular(lp / 1.1);
		float speck = (1.0 - smoothstep(0.12, 0.22, c.x)) * step(0.2, c.y);
		vec3 hide = mix(vec3(0.36, 0.27, 0.20), vec3(0.16, 0.12, 0.10), step(0.6, c.y));
		col = mix(col, hide, speck * gather * near);
		// Grazed ground: trampled paler around the herds, and from farther a
		// speckled tone where they range.
		col = mix(col, col * vec3(1.05, 1.02, 0.90), herds * 0.3);
		col = mix(col, col * 0.82, gather * (1.0 - near) * 0.5 * herds);
	}
	return col;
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

// Triplanar projection blend weights from radial/world direction.
vec3 triplanar_weights(vec3 dir) {
	vec3 w = pow(abs(dir), vec3(4.0));
	return w / max(w.x + w.y + w.z, 1e-5);
}

// Single-fetch triplanar scalar sample from a seamless mipmapped FastNoiseLite texture.
float sample_triplanar_scalar(sampler2D tex, vec3 p, vec3 w, float scale) {
	float sx = texture(tex, p.yz * scale).r;
	float sy = texture(tex, p.xz * scale).r;
	float sz = texture(tex, p.xy * scale).r;
	return sx * w.x + sy * w.y + sz * w.z;
}

// Multi-channel triplanar sample (RGB: FBM, ridged mountain, fine grain).
vec3 sample_triplanar_rgb(sampler2D tex, vec3 p, vec3 w, float scale) {
	vec3 sx = texture(tex, p.yz * scale).rgb;
	vec3 sy = texture(tex, p.xz * scale).rgb;
	vec3 sz = texture(tex, p.xy * scale).rgb;
	return sx * w.x + sy * w.y + sz * w.z;
}

// Whiteout triplanar normal blending (Ben Golus) in planet object/world space.
// Unpacks tangent-space normal maps and blends seamlessly across all 3 axes around `base_n`.
vec3 sample_triplanar_normal_ws(sampler2D tex, vec3 p, vec3 base_n, vec3 w, float scale, float strength) {
	vec3 tx = texture(tex, p.yz * scale).xyz * 2.0 - 1.0;
	vec3 ty = texture(tex, p.xz * scale).xyz * 2.0 - 1.0;
	vec3 tz = texture(tex, p.xy * scale).xyz * 2.0 - 1.0;
	tx.xy *= strength;
	ty.xy *= strength;
	tz.xy *= strength;
	vec3 nx = vec3(abs(tx.z) * base_n.x, tx.x + base_n.y, tx.y + base_n.z);
	vec3 ny = vec3(ty.x + base_n.x, abs(ty.z) * base_n.y, ty.y + base_n.z);
	vec3 nz = vec3(tz.x + base_n.x, tz.y + base_n.y, abs(tz.z) * base_n.z);
	return normalize(nx * w.x + ny * w.y + nz * w.z);
}

// Surface output bundle produced by evaluate_planet_surface().
struct PlanetSurface {
	vec3 albedo;
	vec3 normal_ws;
	float roughness;
	float specular;
	float ao;
	vec3 emission;
};

// Procedural sky reflection colour for Fresnel ocean reflections, driven by sun
// elevation, optical depth `tau_air`, and local haze/ash.
vec3 sample_ocean_sky(vec3 refl_dir, vec3 up, vec3 sun, float ash, float haze) {
	float elev = clamp(dot(refl_dir, up), 0.0, 1.0);
	float sun_h = dot(up, sun);
	float day = mix(1.0, smoothstep(-0.14, 0.22, sun_h), day_night);
	float dusk = day_night * exp(-pow((sun_h + 0.01) / 0.11, 2.0));
	// Clear Rayleigh sky zenith vs horizon, shifted by the planet's tau_air.
	vec3 sky_ratio = clamp(tau_air / vec3(0.131, 0.199, 0.354), vec3(0.35), vec3(2.2));
	vec3 zenith = vec3(0.08, 0.24, 0.52) * mix(vec3(1.0), sky_ratio, 0.35);
	vec3 horizon = vec3(0.42, 0.62, 0.80) * mix(vec3(1.0), vec3(1.1, 0.95, 0.8), clamp(haze * 0.5, 0.0, 1.0));
	vec3 day_sky = mix(horizon, zenith, pow(elev, 0.55));
	// Warm sunset/sunrise reflection near the terminator.
	vec3 dusk_sky = mix(vec3(0.92, 0.42, 0.16), vec3(0.28, 0.22, 0.36), pow(elev, 0.65));
	vec3 night_sky = vec3(0.008, 0.014, 0.032);
	vec3 sky = mix(night_sky, day_sky, day);
	sky = mix(sky, dusk_sky, dusk * 0.65);
	sky *= exp(-ash * 0.45);
	return sky;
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
		float herd_share,
		float field_scale,
		float forest_cover,
		float river_opening,
		float boulder_gate) {
	PlanetSurface s;
	vec3 tw = triplanar_weights(up);

	// Zoom-adaptive triplanar detail scales: crisp from orbit down to close-up.
	float close_w = 1.0 - smoothstep(0.03, 0.42, u_camera_altitude);
	float mid_w = 1.0 - smoothstep(0.18, 1.6, u_camera_altitude);

	vec3 n_macro = sample_triplanar_rgb(terrain_noise_tex, up, tw, 11.0);
	vec3 n_meso = sample_triplanar_rgb(terrain_noise_tex, up, tw, 58.0);
	float n_micro = close_w > 0.005 ? sample_triplanar_scalar(terrain_noise_tex, up, tw, 310.0) : 0.5;

	float fbm_val = n_macro.r * 0.52 + n_meso.r * 0.34 + mix(0.5, n_micro, close_w) * 0.14;
	float ridge_val = n_macro.g * 0.48 + n_meso.g * 0.38 + mix(0.5, n_micro, close_w) * 0.14;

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
	if (land > 0.001) {
		// --- 1. Terrain Albedo & Slope/Elevation/Moisture Blending ---
		float h = max(elev - ocean_level, 0.0);
		float steepness = clamp(1.0 - dot(macro_nw, up), 0.0, 1.0);
		float moisture = smoothstep(120.0, 2200.0, annual_rain);

		// Base geological rock (respects Societas art rule: no green before life arrives).
		vec3 arid_sandstone = mix(tc_rock_dry.rgb * vec3(1.06, 0.99, 0.90), tc_rock_dry.rgb * vec3(0.86, 0.78, 0.68), n_macro.r);
		float strata = 0.5 + 0.5 * sin(h * 0.0085 + n_macro.r * 5.2 + n_meso.r * 1.8);
		arid_sandstone *= mix(0.92, 1.07, strata * (1.0 - moisture));

		vec3 basalt_loam = mix(tc_rock_wet.rgb * 0.90, tc_rock_wet.rgb * 1.12, n_meso.r);
		vec3 rock = mix(arid_sandstone, basalt_loam, moisture);

		// Alpine rock at elevation & exposed cliff faces driven by slope (1 - dot(N, up)).
		high_mask = smoothstep(450.0, 2600.0, h + (ridge_val - 0.5) * 450.0);
		float peak_mask = smoothstep(2300.0, 5200.0, h + (ridge_val - 0.5) * 550.0);
		vec3 alpine_rock = mix(tc_rock_high.rgb, tc_rock_peak.rgb, peak_mask);
		alpine_rock *= mix(0.84, 1.16, ridge_val);
		rock = mix(rock, alpine_rock, high_mask);

		// Coastal sand & wet tidal shoreline (gentle slopes right above sea level).
		float beach_mask = smoothstep(210.0, 0.0, h + (n_meso.r - 0.5) * 70.0)
				* smoothstep(0.28, 0.04, steepness)
				* (1.0 - smoothstep(0.15, 0.55, ice));
		vec3 coastal_sand = vec3(0.76, 0.68, 0.52) * mix(0.91, 1.08, n_meso.b);
		wet_shore = smoothstep(42.0, 0.0, h) * beach_mask;
		coastal_sand = mix(coastal_sand, coastal_sand * 0.68, wet_shore);
		land_col = mix(rock, coastal_sand, beach_mask * 0.85);

		// Life & biome vegetation (only once life has arrived in the simulation).
		float has_life = life.x < 1e6 ? life_shown(life.x, 30.0) : 0.0;
		float veg_cover = smoothstep(0.02, 0.55, life.y) * has_life * (1.0 - clamp(ice, 0.0, 1.0));
		// Suppress vegetation on beaches, very steep cliffs, and extreme alpine peaks.
		float veg_slope = smoothstep(0.32, 0.06, steepness) * (1.0 - beach_mask * 0.78) * (1.0 - peak_mask * 0.85);
		float plants = veg_cover * veg_slope;
		if (plants > 0.001 || life.z > 0.001) {
			vec3 veg = vegetation_colour(annual_t, annual_rain);
			// Organic canopy & clearing variation via triplanar noise.
			float canopy = n_macro.r * 0.45 + n_meso.r * 0.35 + mix(0.5, n_micro, close_w) * 0.20;
			veg *= mix(0.80, 1.18, canopy);
			land_col = mix(land_col, veg, plants * 0.90);
			// Paid rain darkens soil and greens vegetation.
			land_col = mix(land_col, land_col * 0.62, life.z * 0.55);
			land_col = mix(land_col, life_grass.rgb * mix(0.85, 1.15, canopy), life.z * 0.45 * has_life);
		}

		// Sprint 10: the cover as a pattern (canopy, grass, bushes, ripples).
		vec2 lp = local_km(up);
		land_col = cover_pattern(land_col, lp, annual_t, annual_rain, plants, h);
		// Regional canopy follows the same biome density as the tree placements.
		// The underlying height and slope shading still define the terrain.
		float woodland = forest_cover * (1.0 - smoothstep(2300.0, 3300.0, h)) * (1.0 - clamp(soc.g * 1.6, 0.0, 1.0));
		vec3 canopy = land_col * mix(vec3(0.48, 0.66, 0.47), vec3(0.75, 0.91, 0.72), n_meso.r);
		float dec_w = smoothstep(2.0, 9.0, annual_t) * (1.0 - smoothstep(18.0, 25.0, annual_t)) * smoothstep(450.0, 850.0, annual_rain);
		float autumn = smoothstep(2.2, 2.8, society_season) * (1.0 - smoothstep(3.6, 3.95, society_season));
		canopy = mix(canopy, mix(land_col, mix(vec3(0.50, 0.34, 0.12), vec3(0.56, 0.22, 0.10), n_meso.r), 0.62), autumn * dec_w * 0.72);
		land_col = mix(land_col, canopy, woodland);

		// Steep rock cliffs cut through vegetation and sediment.
		cliff_mask = smoothstep(0.09, 0.32, steepness + (ridge_val - 0.5) * 0.08);
		land_col = mix(land_col, alpine_rock * 0.90, cliff_mask * 0.72);
		float dry_scree = 1.0 - smoothstep(250.0, 550.0, annual_rain);
		float rock_pot = clamp(0.10 + 0.85 * smoothstep(0.06, 0.28, steepness) + 0.45 * high_mask + 0.35 * dry_scree, 0.0, 1.0);
		float bw = boulder_gate * rock_pot * (1.0 - clamp(ice * 0.65, 0.0, 0.85)) * (1.0 - smoothstep(0.45, 0.85, plants)) * smoothstep(0.36, 0.76, ridge_val * 0.55 + n_meso.b * 0.45) * (1.0 - clamp(soc.g * 1.4, 0.0, 1.0));
		land_col = mix(land_col, mix(tc_rock_high.rgb * 0.74, tc_rock_dry.rgb * 0.66, n_macro.g), bw * 0.88);

		// Society fields, seasonal soil moisture, and river-plain floods (Part 2).
		// Sprint 10: the season's soil water and floods as before; fields as
		// parcels around the villages, herds as specks on their pasture.
		land_col = with_society(land_col, 1.0 - clamp(ice, 0.0, 1.0), vec4(soc.r, 0.0, soc.b, soc.a), up, field_scale);
		land_col = farm_pattern(land_col, lp, soc, herd_share, 1.0 - clamp(ice, 0.0, 1.0));

		// Slope-modulated snow & ice accumulation: clings to flats, bares jagged cliffs.
		float snow_hold = smoothstep(0.48, 0.14, steepness);
		snow_amt = clamp(ice * mix(0.35, 1.15, snow_hold) + (n_meso.r - 0.5) * 0.12 * ice, 0.0, 1.0);
		vec3 snow_col = tc_snow.rgb * mix(0.94, 1.03, n_meso.b);
		land_col = mix(land_col, snow_col, snow_amt);

		// Subtle procedural micro-contrast & valley crevice darkening.
		float micro_grain = mix(0.84, 1.16, fbm_val);
		land_col *= mix(1.0, micro_grain, 0.72 + 0.28 * mid_w);
		crevice = clamp(1.0 - (1.0 - ridge_val) * (0.32 + 0.38 * high_mask + 0.32 * cliff_mask), 0.50, 1.0);

		// Sprint 10: relief shading and contour lines, strongest close to the
		// ground (from orbit the globe's own light does the work).
		float near_ground = 1.0 - smoothstep(0.35, 1.4, u_camera_altitude);
		if (land_relief > 0.0) {
			land_col *= mix(1.0, hillshade(macro_nw, up), near_ground * land_relief);
		}
		if (land_contours > 0.0 && near_ground > 0.01) {
			float index_line;
			float line = contour_mask(smooth_elev - ocean_level, index_line);
			vec3 ink = land_col * vec3(0.38, 0.33, 0.28);
			land_col = mix(land_col, ink, max(line * 0.55, index_line * 0.8) * near_ground * land_contours * (1.0 - snow_amt * 0.4));
		}

		// --- 2. Triplanar Terrain Detail Normal ---
		float bump_amp = (0.18 + 0.48 * high_mask + 0.38 * cliff_mask + 0.24 * woodland + bw * 0.42) * (1.0 - snow_amt * 0.50) * (1.0 - beach_mask * 0.45);
		n_land = sample_triplanar_normal_ws(terrain_normal_tex, up, macro_nw, tw, 24.0, bump_amp * 0.85);
		if (mid_w > 0.01) {
			n_land = sample_triplanar_normal_ws(terrain_normal_tex, up, n_land, tw, 115.0, bump_amp * 0.70 * mid_w);
		}
		if (close_w > 0.01) {
			n_land = sample_triplanar_normal_ws(terrain_normal_tex, up, n_land, tw, 440.0, (0.12 + bump_amp * 0.48) * close_w);
		}
	}

	vec3 water_col = vec3(0.0);
	vec3 n_water = up;
	float sea_ice_amt = clamp(ice, 0.0, 1.0);
	float wind_rough = clamp(length(wind) / 14.0, 0.0, 1.0);
	float foam = 0.0;
	if (land < 0.999) {
		// --- 3. Bathymetric Ocean, Dual-Layer Ripples, Fresnel Reflections & Shoreline Foam ---
		float depth_m = max(ocean_level - elev, 0.0);
		sea_ice_amt = clamp(ice, 0.0, 1.0);

		// Beer-Lambert depth absorption: rich turquoise shelf -> pelagic cerulean -> deep navy.
		float shallow_w = exp(-depth_m / 240.0);
		float shelf_w = exp(-depth_m / 1550.0);
		vec3 col_shallow = vec3(0.075, 0.40, 0.48);
		vec3 col_pelagic = vec3(0.028, 0.17, 0.34);
		vec3 col_abyss = vec3(0.010, 0.042, 0.13);
		water_col = mix(col_abyss, col_pelagic, shelf_w);
		water_col = mix(water_col, col_shallow, shallow_w * 0.82);

		// Subtle seafloor sand scatter in ultra-shallow shelves (muted at orbital altitude).
		float shallow_sand = exp(-depth_m / 60.0) * (1.0 - sea_ice_amt) * mix(0.65, 0.20, u_zoom_blend);
		water_col += vec3(0.05, 0.10, 0.09) * shallow_sand * (0.65 + 0.35 * n_meso.r);

		// Preserve simulation's ocean currents, productive sea life, and steaming seas.
		water_col = current_colour(water_col, up, current);
		if (life.x < 1e6) {
			float sea_life = smoothstep(0.1, 0.8, life.y) * life_shown(life.x, 60.0) * (1.0 - sea_ice_amt);
			water_col = mix(water_col, life_sea.rgb, sea_life * 0.40);
		}
		water_col = mix(water_col, vec3(0.70, 0.74, 0.77), air.b * 0.42 * (0.6 + 0.4 * n_macro.r));

		// Animated dual-layer normal-mapped ocean ripples (zoom-adaptive to avoid orbital aliasing).
		vec3 east = east_at(up);
		vec3 north = cross(up, east);
		vec3 flow_dir = east * (current.x * 0.35 + wind.x * 0.04 + 0.25) + north * (current.y * 0.35 + wind.y * 0.04 + 0.15);
		float anim_t = u_planet_time * current_shimmer;
		float wave_scale_a = mix(290.0, 26.0, u_zoom_blend);
		float wave_scale_b = mix(640.0, 58.0, u_zoom_blend);
		vec3 p_wave_a = up + flow_dir * (anim_t * mix(0.00018, 0.0014, u_zoom_blend));
		vec3 p_wave_b = up - flow_dir.yzx * (anim_t * mix(0.00014, 0.0011, u_zoom_blend)) + vec3(0.37, 0.19, 0.53);
		wind_rough = clamp(length(wind) / 14.0, 0.0, 1.0);
		float ripple_amp = mix(0.24, 0.095, u_zoom_blend) * (0.65 + 0.55 * wind_rough) * (1.0 - sea_ice_amt);

		n_water = sample_triplanar_normal_ws(water_normal_tex, p_wave_a, up, tw, wave_scale_a, ripple_amp);
		n_water = sample_triplanar_normal_ws(water_normal_tex, p_wave_b, n_water, tw, wave_scale_b, ripple_amp * 0.72);

		// Fresnel atmospheric sky reflection on open water.
		float ndotv = clamp(dot(n_water, view_ws), 0.0, 1.0);
		float fresnel = 0.02 + 0.98 * pow(1.0 - ndotv, 5.0);
		vec3 refl_dir = reflect(-view_ws, n_water);
		vec3 sky_refl = sample_ocean_sky(refl_dir, up, sun_dir, air.x, air.y);
		water_col = mix(water_col, sky_refl, clamp(fresnel * 0.62, 0.0, 0.68) * (1.0 - sea_ice_amt));

		// Organic shoreline foam where terrain meets sea level (visible at regional/close zoom,
		// fades cleanly at orbital altitude so continents never get a neon coastline halo).
		float foam_zoom = 1.0 - smoothstep(0.18, 0.68, u_zoom_blend);
		if (foam_zoom > 0.005) {
			float foam_range = mix(42.0, 85.0, u_zoom_blend);
			float shore_norm = clamp(depth_m / foam_range, 0.0, 1.0);
			float foam_noise = sample_triplanar_scalar(terrain_noise_tex, up + vec3(anim_t * 0.0002), tw, mix(560.0, 140.0, u_zoom_blend));
			float foam_fine = sample_triplanar_scalar(terrain_noise_tex, up - vec3(anim_t * 0.00015), tw, mix(1150.0, 280.0, u_zoom_blend));
			float surf_wave = 0.5 + 0.5 * sin(shore_norm * 16.0 - anim_t * 1.8 + foam_noise * 5.0);
			float lacy = foam_noise * 0.65 + foam_fine * 0.35;
			float surf_foam = (1.0 - smoothstep(0.0, 1.0, shore_norm)) * smoothstep(0.46, 0.82, lacy + surf_wave * 0.28);
			float crest_foam = (1.0 - smoothstep(0.0, 0.16, shore_norm)) * smoothstep(0.32, 0.72, lacy + 0.18);
			foam = clamp(max(surf_foam * 0.52, crest_foam * 0.72), 0.0, 1.0) * (1.0 - land) * (1.0 - clamp(sea_ice_amt * 1.4, 0.0, 1.0)) * foam_zoom * (1.0 - river_opening);
			water_col = mix(water_col, vec3(0.84, 0.90, 0.93), foam * 0.68);
		}

		// Sea ice blends cleanly over the water.
		water_col = mix(water_col, tc_sea_ice.rgb * mix(0.92, 1.04, n_meso.r), sea_ice_amt);
	}

	// --- 4. Combine Land & Water Material Properties ---
	s.albedo = mix(water_col, land_col, land);
	s.normal_ws = normalize(mix(n_water, n_land, land));

	float land_rough = mix(0.88, 0.68, high_mask + cliff_mask * 0.5);
	land_rough = mix(land_rough, 0.30, wet_shore);
	land_rough = mix(land_rough, 0.44, snow_amt);
	float water_rough = mix(0.08 + 0.09 * wind_rough, 0.52, max(foam * 0.7, sea_ice_amt));
	s.roughness = clamp(mix(water_rough, land_rough, land), 0.06, 0.96);

	float land_spec = mix(0.16, 0.40, max(wet_shore, snow_amt));
	float water_spec = mix(0.92, 0.38, max(foam * 0.6, sea_ice_amt));
	s.specular = mix(water_spec, land_spec, land);

	s.ao = mix(1.0, crevice, land);
	s.emission = vec3(0.0);
	return s;
}

// Clean anti-aliased hex contour lines from 3-cell barycentric weights (w0, w1, w2).
// Hugs the exact terrain surface and normal; fades in smoothly at regional zoom.
float hex_contour_mask(vec3 bary) {
	float zoom_vis = 1.0 - smoothstep(0.15, 0.58, u_zoom_blend);
	if (zoom_vis <= 0.001) return 0.0;
	// Voronoi/hex cell edges lie where the two largest barycentric weights match.
	float m1 = max(bary.x, max(bary.y, bary.z));
	float m3 = min(bary.x, min(bary.y, bary.z));
	float m2 = (bary.x + bary.y + bary.z) - m1 - m3;
	float edge_d = max(m1 - m2, 0.0);
	float fw = max(fwidth(edge_d), 1e-4);
	float line = 1.0 - smoothstep(fw * 0.22, fw * 1.15, edge_d);
	return line * zoom_vis;
}

// Overlay indicators (brush ring, shockwave, weather/problem marks, probe, first-life ring).
// Separated from terrain lighting so rings remain crisp on both day and night sides.
vec3 apply_surface_indicators(vec3 col, vec3 up, inout vec3 glow_out) {
	if (cursor_angle > 0.0) {
		float ang = acos(clamp(dot(up, cursor_dir), -1.0, 1.0));
		float ring = 1.0 - smoothstep(0.0, cursor_width, abs(ang - cursor_angle));
		col = mix(col, cursor_color, ring * 0.85);
		glow_out += cursor_color * ring * 0.45;
	}
	if (shock_radius > 0.0) {
		float ang = acos(clamp(dot(up, shock_dir), -1.0, 1.0));
		float ahead = ang - shock_radius;
		float edge = 1.0 - smoothstep(0.0, 0.004 + shock_radius * 0.04, abs(ahead));
		float trail = ahead < 0.0 ? exp(ahead / (0.25 * shock_radius + 1e-4)) * 0.45 : 0.0;
		float s_amt = clamp(max(edge, trail), 0.0, 1.0) * shock_alpha;
		col = mix(col, vec3(1.0, 0.92, 0.78), s_amt);
		glow_out += vec3(1.2, 0.98, 0.78) * edge * shock_alpha * 0.8;
	}
	float breathe = 0.72 + 0.28 * sin(TIME * 3.1);
	for (int i = 0; i < mark_count; i++) {
		float ang = acos(clamp(dot(up, marks[i].xyz), -1.0, 1.0));
		float width = max(marks[i].w * 0.045, 0.0012);
		float ring = 1.0 - smoothstep(0.0, width, abs(ang - marks[i].w));
		float inside = (1.0 - smoothstep(marks[i].w * 0.85, marks[i].w, ang)) * 0.08;
		float m_amt = clamp(max(ring * 0.9, inside), 0.0, 1.0) * mark_colors[i].a * breathe;
		col = mix(col, mark_colors[i].rgb, m_amt);
		glow_out += mark_colors[i].rgb * ring * mark_colors[i].a * breathe * 0.55;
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
	vec3 sun_irrad = light_col * trans * (1.0 / PI);

	float ndotl = max(dot(normal_vs, light_vs), 0.0);
	// Direct shadowed grazing relief + subtle sky-scatter fill in shadow troughs.
	float direct_diff = ndotl * atten;
	float sky_bounce = 0.075 * smoothstep(-0.22, 0.55, dot(normal_vs, light_vs)) * (0.45 + 0.55 * atten);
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
		float F = F0 + (1.0 - F0) * pow(1.0 - vdoth, 5.0);
		float spec = (D * G * F) / max(4.0 * ndotv * ndotl, 0.001);
		specular_out += light_col * trans * spec * ndotl * atten * term * pbr_mode * 0.72;
	}
}
