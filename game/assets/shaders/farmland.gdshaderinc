// The fields as the ground paints them; farm_layout.gdshaderinc says where they lie.
// The cell triplet only finds candidates. Nobody interpolates an address,
// a compass bearing or the presence of a crop across a district boundary.
uniform float rotation_year = 0.0;
#include "farm_layout.gdshaderinc"

float farm_line(float d, float width, float px) {
	return (1.0 - smoothstep(max(0.0, width - px), width + px, d)) * min(1.0, width / px);
}

float farm_noise_lod(vec2 q, float s, float lod) {
	return textureLod(terrain_noise_tex, q * 0.18 + vec2(s * 0.37, s * 0.71), lod).r;
}

// Orchard bushes as round crowns standing on the ground: a ray from a point of the ground (metres,
// z up) toward `dir` against the crowns of the cells it passes over. Returns how far along the
// nearest-to-`dir` hit lies (0: none) and the crown's outward normal there.
const float BUSH_M = 7.5;
float orchard_hit(vec2 g, vec3 dir, float seed, float grown, out vec3 n) {
	float best = 0.0;
	n = vec3(0.0, 0.0, 1.0);
	vec2 slide = dir.xy / max(dir.z, 0.16);
	vec2 last = vec2(-1e6);
	for (int k = 0; k < 4; k++) {
		vec2 cell = floor((g + slide * (0.3 + float(k) * 1.0)) / BUSH_M);
		if (cell == last) continue;
		last = cell;
		float h = hash12(cell + seed);
		float h2 = fract(h * 57.3);
		if (h2 > 0.93) continue;                       // a gap where one died
		float rad = mix(1.25, 2.05, h) * grown;
		vec3 c = vec3((cell + 0.5 + 0.16 * (vec2(h2, fract(h * 91.7)) - 0.5)) * BUSH_M, rad * 0.80);
		vec3 o = vec3(g, 0.0) - c;
		o.z *= 1.12;
		vec3 d = vec3(dir.xy, dir.z * 1.12);
		float a = dot(d, d);
		float b = dot(o, d);
		float disc = b * b - a * (dot(o, o) - rad * rad);
		if (disc <= 0.0) continue;
		float t = (-b + sqrt(disc)) / a;
		if (t > best) {
			best = t;
			n = normalize((o + d * t) / rad);
		}
	}
	return best;
}

vec3 farmland(vec3 ground, vec3 up, float px, float altitude, float temp, float rain, float slope, float aerial_weight,
		vec3 view_ws, inout vec3 field_normal, float relief_weight) {
	float radius = radius_m * 0.001;
	int slot = 0;
	int id = 0;
	float reach = 0.0;
	float distance_km = 0.0;
	for (int k = 0; k < 3; k++) {
		int c = int((k == 0 ? v_districts.x : (k == 1 ? v_districts.y : v_districts.z)) + 0.5);
		int index = farm_index(c);
		if (index == 0) continue;
		vec4 district = farm_record(index);
		float d = length(up - district.xyz) * radius;
		if (d < district.w) {
			slot = index;
			id = c;
			reach = district.w;
			distance_km = d;
			break;
		}
	}
	if (slot == 0) return ground;
	float herds;
	vec4 state = fetch_g_and_herds(id, herds);
	if (state.g <= 0.0 && herds <= 0.0) return ground;
	vec4 site = farm_record(slot + 1);
	if (site.w <= 0.0 && herds <= 0.0) return ground;   // it has begun to farm since the layout was made: its fields come with the next
	vec4 axis = farm_record(slot + 2);
	vec4 lane = farm_record(slot + 3);
	vec3 delta = (up - site.xyz) * radius;
	float d = length(delta);
	vec4 counts = farm_record(slot + 4);
	float hold = farm_hold(up, slot, site, counts, d, radius);
	if (hold > 1.6) return ground;
	vec2 q = vec2(dot(delta, axis.xyz), dot(delta, cross(site.xyz, axis.xyz)));
	// No field within a place's own streets, yards and closes. Its ground is trodden bare in patches, the
	// more so toward the middle of a large one, with grass left where few pass.
	float clearance = 1.0;
	if (px < 0.25 && d <= counts.y + 0.025) {
		clearance = smoothstep(-0.004, 0.014, farm_built_gap(up, slot, site.xyz, delta, counts, radius));
		if (clearance < 1.0) {
			float town_lod = log2(max(px * 0.18 * 256.0, 1e-4));
			float broad = farm_noise_lod(q * 30.0, 1.7, town_lod + 4.91);
			float fine = farm_noise_lod(q * 124.0, 5.3, town_lod + 6.95);
			float crowded = counts.z > 0.0 ? 1.0 - smoothstep(0.35, 1.5, d / counts.z) : 0.0;
			float bare = smoothstep(0.62, 0.36, 0.72 * broad + 0.28 * fine + 0.20 - 0.38 * crowded);
			vec3 trodden = mix(vec3(0.235, 0.165, 0.105), vec3(0.128, 0.090, 0.058), smoothstep(350.0, 1500.0, rain));
			ground = mix(ground, mix(trodden, ground, 0.22) * (0.82 + 0.36 * fine), 0.80 * bare * (1.0 - clearance));
		}
	}
	int flags = int(axis.w);
	bool canal = (flags & 1) != 0;
	bool plough = (flags & 2) != 0;
	bool terrace = (flags & 4) != 0 && slope > 14.0;   // m per km: flatter ground needs no walls
	bool pasture = herds > 0.0;
	float seed = float(id % 997) * 0.083;
	vec2 tradition = vec2(0.0);
	if (people_on > 0.0 && lane.w >= 0.0) {
		int pid = int(lane.w);
		tradition = texelFetch(people_look, ivec2(pid % 256, ((pid / 256) % 4) * 10 + 9), 0).rg;
	}
	// Explicit mip LOD from pixel footprint avoids implicit-gradient helper stalls in branched farm code.
	float fn_lod_base = log2(max(px * 0.18 * 256.0, 1e-4));
	// Rough margins, sheltered pockets and fingers of cultivation. Looser
	// spacing near the limits of a holding, no regular disks round the towns.
	float pocket = farm_noise_lod(q * 0.39, seed, fn_lod_base - 1.36);
	float fold = farm_noise_lod(q * 1.08, seed + 4.2, fn_lod_base + 0.11);
	float worked = max(state.g, herds);
	float valley = farm_noise_lod(q * vec2(0.145, 0.32), seed + 9.1, fn_lod_base - 1.64);
	vec2 tilth = farm_tilth(site.w <= 0.0, hold, distance_km / reach, d, reach, worked, slope, pocket, fold, valley);
	float suitability = tilth.x;
	float edge = tilth.y;
	if (dot(lane.xyz, lane.xyz) > 0.1) {
		float path = abs(dot(delta, lane.xyz));
		edge *= mix(smoothstep(0.004, 0.012, path), 1.0, smoothstep(0.12, 0.4, d));
	}
	if (suitability < FARM_CLEARED || edge <= 0.0) return ground;
	// (a strip ahead of the fields: the ground among them, and a town's own yards, stay as they are)
	float felled = smoothstep(FARM_CLEARED, mix(FARM_CLEARED, FARM_WORKED, 0.6), suitability) * smoothstep(0.0, 0.12, edge)
		* (1.0 - smoothstep(FARM_WORKED, FARM_WORKED + 0.12, suitability)) * clearance
		* smoothstep(320.0, 760.0, rain) * (1.0 - smoothstep(0.55, 0.95, slope * 0.01));
	if (felled > 0.0) {
		vec3 rough = mix(vec3(0.105, 0.120, 0.036), vec3(0.168, 0.158, 0.062), smoothstep(0.30, 0.70, 0.5 * fold + 0.5 * pocket));
		ground = mix(ground, rough * (0.86 + 0.28 * pocket), 0.72 * felled);
	}
	if (suitability < FARM_WORKED) return ground;
	edge *= clearance;
	if (edge <= 0.0) return ground;

	// Split meandering bands at staggered headlands. High farms use actual
	// height for the cross-strip coordinate, so risers turn with the slope.
	float width = mix(0.137, 0.163, tradition.y) * (pasture ? 2.1 : 1.0);
	float run = (plough ? 1.05 : 0.45) + 0.24 * tradition.x + 0.18 * tradition.y;
	vec2 flat_km = q;
	if (terrace) {
		q.y = (altitude - ocean_level) * 0.010 + q.y * 0.45;   // strips some 160 m wide where it barely slopes, 70 m on a hillside
		width = 0.096;
		run = 0.48;
	} else {
		q.y += (pocket - 0.5) * 0.43 + (fold - 0.5) * 0.105 + 0.026 * sin(q.x * 2.3 + seed);
	}
	if (!terrace) {
		// Bend long edges with the bench but retain each holding's own axes.
		q.y += (altitude - ocean_level) * 0.004;
		width *= 0.51;
		run *= 0.74;
		edge *= smoothstep(0.12, 0.42, pocket * 0.65 + fold * 0.35);
	}
	float across = q.y / width + 0.16 * sin(q.y * 15.0 + seed) + seed;
	float row = floor(across);
	float row_pick = hash12(vec2(row, seed));
	float along = (q.x + (fold - 0.5) * 0.17 + 0.038 * sin(q.y * 5.0 + seed))
		/ (run * (0.67 + row_pick * 0.76)) + row_pick * 7.7;
	vec2 key = vec2(floor(along), row) + seed;
	float pick = hash12(key + 2.93);
	float variety = hash12(key + 16.1);
	float distant = smoothstep(width * 0.28, width * 1.35, px);
	float occupancy = smoothstep(0.125, 0.265, suitability - 0.14 * pick);
	occupancy = mix(occupancy, smoothstep(0.14, 0.39, suitability), distant);
	if (occupancy <= 0.0) return ground;

	// Living Resources: the crop the village grows (sim/living.h + 1, bits 3 to 5 of the
	// flags): the marsh grain in flooded paddies, the root crop in mounded beds, the
	// hot-country grain ripening red. 0: none given, guessed from the climate as before.
	int crop = (flags >> 3) & 7;
	bool wet = crop == 3 ? (!terrace && slope < 9.0)
		: (crop == 0 && !terrace && slope < 9.0 && temp > 14.0 && (rain > 1450.0 || (canal && state.r > 0.86)));
	bool tuber = crop == 4 || (crop == 0 && (temp < 11.0 || terrace));
	bool millet = crop == 2;
	bool orchard = !pasture && !wet && temp > 9.0 && variety > 0.86;
	// A village's own ground is a patchwork: beside the grain stand plots of greens and roots in dark
	// rows, sown late and never gold, and in the wet lands plots in white flower.
	bool greens = !pasture && !orchard && !wet && fract(pick * 7.13 + variety * 3.7) > 0.56;
	bool blossom = !pasture && !orchard && !greens && fract(pick * 11.7 + variety * 5.3) > 0.80;
	float season = society_season;
	float growth = smoothstep(0.05, 1.04, season + (variety - 0.5) * 0.38);
	if (wet) growth = max(growth, 0.72);   // a paddy is planted out as soon as it is flooded
	float ripe = smoothstep(0.72, 1.75, season + (pick - 0.5) * 0.5);
	float cut = smoothstep(2.72 + 0.2 * pick, 3.0, season);
	float health = smoothstep(0.18, 0.95, state.b);
	vec3 soil = mix(vec3(0.074, 0.043, 0.025), vec3(0.138, 0.080, 0.044), pick);
	vec3 green = wet ? mix(vec3(0.062, 0.132, 0.020), vec3(0.122, 0.178, 0.030), variety) : mix(vec3(0.074, 0.126, 0.022), vec3(0.150, 0.176, 0.036), variety);
	// Keep ripe grain distinct from the soil without outshining the village.
	// The holding's tint stays put through harvest and averages out at distance.
	vec3 grain_tint = mix(vec3(0.300, 0.176, 0.068), vec3(0.455, 0.327, 0.130), mix(pick, 0.5, distant));
	vec3 straw = tuber ? vec3(0.170, 0.175, 0.050) : (millet ? vec3(0.350, 0.150, 0.055) : grain_tint);
	if (greens) {
		ripe = 0.0;
		growth = 0.42 + 0.36 * variety;
		cut *= 0.4;
	}
	vec3 sprout = mix(green, straw, ripe);
	vec3 bed = soil;
	if (wet) {
		// Standing water between the shoots: the sky in it, over dark mud.
		vec3 sky = sample_ocean_sky(reflect(-view_ws, up), up, sun_dir, 0.0, 0.0);
		bed = mix(vec3(0.020, 0.036, 0.020), sky, 0.05 + 0.22 * pow(1.0 - clamp(dot(view_ws, up), 0.0, 1.0), 3.0));
	}
	if (blossom) sprout = mix(sprout, vec3(0.42, 0.42, 0.36), 0.42 * smoothstep(0.46, 0.62, farm_noise_lod(q * 74.0, seed + 2.0, fn_lod_base + 6.21)));
	float stand_cover = growth * ((wet ? 0.92 : 0.68) + (wet ? 0.08 : 0.32) * health);
	vec3 colour = mix(bed, sprout, stand_cover);
	colour = mix(colour, mix(soil, straw, 0.47), cut);
	// A visual rotation. Leave perennial trees and pasture in place.
	float fallow = step(0.87, fract(pick + rotation_year * 0.25));
	colour = mix(colour, mix(soil, ground, 0.21), fallow);
	// Herds in dry country graze what the ground gives: it stays the colour of its dust.
	vec3 grazed = mix(ground * vec3(0.94, 0.90, 0.84), green, smoothstep(200.0, 520.0, rain));
	if (pasture) colour = mix(ground, grazed, 0.63 - 0.26 * herds);
	if (orchard) colour = mix(mix(soil, ground, 0.55), vec3(0.062, 0.090, 0.024), 0.45);
	colour *= 0.77 + 0.38 * variety;
	if (distant > 0.0) {
		// From afar a pixel holds many plots, so it shows their mean and never whichever one it lands on: grain
		// that ripens and is cut, over half the ground in greens, orchards and rough grass that never do, and
		// broad shades where one holding's country passes into the next.
		vec3 mean = mix(ground, grazed, 0.4);
		if (!pasture) {
			float all_ripe = smoothstep(0.62, 1.85, season);
			float all_cut = smoothstep(2.72, 3.05, season);
			vec3 earth = vec3(0.106, 0.062, 0.035);
			vec3 leaf = wet ? vec3(0.092, 0.155, 0.025) : vec3(0.112, 0.151, 0.029);
			float standing = mix(0.35, 1.0, smoothstep(0.0, 1.1, season)) * (0.70 + 0.25 * health);
			vec3 grain = mix(mix(earth, mix(leaf, straw * 0.80, all_ripe), standing), mix(earth, straw, 0.42), all_cut);
			vec3 other = mix(mix(earth, leaf, 0.62), ground, 0.30);
			float grain_share = clamp((wet ? 0.86 : 0.40) + 1.1 * (fold - 0.5) + 0.7 * (pocket - 0.5), 0.10, 0.92);
			mean = mix(other, grain, grain_share) * (0.80 + 0.40 * valley);
		}
		colour = mix(colour, mean, distant);
	}

	vec2 margins = (0.5 - abs(fract(vec2(along, across)) - 0.5)) * vec2(run, width);
	colour = mix(colour, ground, 0.06 + 0.10 * variety);
	float side = min(margins.x, margins.y);
	float detail = 1.0 - distant;
	if (aerial_weight * detail > 0.001) {
		// Resolve shorter plots within long holdings and broken hedgerows
		// along the headlands. Keep the crop, harvest and irrigation layout.
		float plots = 2.0 + floor(3.0 * pick);
		float strip = along * plots;
		float plot = hash12(key + floor(fract(along) * plots) * 1.71);
		float divide = abs(fract(strip + 0.5) - 0.5) * run / plots;
		float margin = min(side, divide);
		float hedge_width = mix(0.0018, 0.006, smoothstep(0.001, 0.006, px));
		float hedge = farm_line(margin, hedge_width, px) * smoothstep(0.31, 0.63, farm_noise_lod(q * 9.0, seed, fn_lod_base + 3.17));
		vec3 tilled = colour * mix(0.69, 1.19, plot);
		colour = mix(colour, mix(tilled, vec3(0.031, 0.055, 0.017), hedge), aerial_weight * detail);
	}
	if (detail > 0.001) {
#ifndef NO_ULTRA_CLOSE
		// Ridges and furrows, crowns in the orchard, cut straw in stooks.
		float furrow = sin(q.y * (tuber ? 1900.0 : 3100.0)) * (1.0 - smoothstep(0.00035, 0.0011, px));
		float close_crop = 1.0 - smoothstep(0.00065, 0.002, px);
		if (close_crop > 0.0) {
			float clumps = farm_noise_lod(q * 103.0, seed, fn_lod_base + 6.69);
			// Uneven emergence, turns at the headland and dry gaps between raised rows.
			float blades = farm_noise_lod(q * vec2(117.0, 265.0), seed, fn_lod_base + 7.5);
			float tuft = hash12(floor(flat_km * vec2(2700.0, 3500.0)) + seed);
			blades += (tuft - 0.5) * (1.0 - smoothstep(0.00009, 0.00026, px));
			float head = 1.0 - smoothstep(0.0, 0.012, margins.x);
			float phase = (q.y + 0.0014 * head * head) * (tuber ? 1900.0 : 3100.0);
			float row = sin(phase + 1.4 * clumps + 0.58 * blades);
			float cover = smoothstep(0.24, 0.67, clumps * 0.55 + blades * 0.45);
			if (!pasture && !orchard) {
				float gaps = smoothstep(0.27, 0.98, -row) * (1.0 - smoothstep(0.00027, 0.0009, px));
				colour = mix(colour, bed, gaps * growth * (1.0 - cut) * (0.73 - 0.44 * cover) * close_crop);
				furrow = row * (1.0 - smoothstep(0.00035, 0.0011, px));
				// Trace a short height field through the standing crop in row space.
				// The nearest leaves hide the furrow behind them at a grazing angle.
				float stand = growth * (1.0 - cut) * (1.0 - fallow) * (0.55 + 0.45 * health);
				// Worked beds retain a low ridge of earth or stubble after harvest.
				float relief = relief_weight * mix(0.40, 1.0, stand) * (1.0 - fallow) * (1.0 - smoothstep(0.00037, 0.0011, px))
					* smoothstep(0.002, 0.007, side);
				if (relief > 0.001) {
					vec3 across_ws = cross(site.xyz, axis.xyz);
					float height_m = mix(0.14, tuber ? 0.46 : (millet ? 1.46 : 0.96), stand);
					float freq = tuber ? 1.9 : 3.1;
					float offset = dot(view_ws, across_ws) * height_m / max(0.16, dot(view_ws, up));
					float base = phase + 1.4 * clumps + 0.58 * blades;
					float level = 0.0;
					for (int i = 0; i < 6; i++) {
						float layer = 1.0 - float(i) / 6.0;
						float row_height = smoothstep(-0.87, 0.72, sin(base + freq * offset * layer));
						float top = row_height * (0.58 + 0.32 * cover + 0.16 * blades);
						level = max(level, layer * smoothstep(layer - 0.16, layer + 0.02, top));
					}
					float surface_phase = base + freq * offset * level;
					float tilt = cos(surface_phase) * (1.0 - smoothstep(0.55, 1.0, abs(sin(surface_phase))));
					float sunlight_phase = dot(sun_dir, across_ws) * height_m * freq / max(0.19, dot(sun_dir, up));
					float blocked = smoothstep(-0.64, 0.79, sin(surface_phase + sunlight_phase * (1.0 - level)));
					vec3 raised = mix(bed * 0.62, mix(colour, sprout, stand) * (0.55 + 0.68 * level), smoothstep(0.0, 0.46, level));
					raised *= 1.0 - 0.46 * blocked * (1.0 - level);
					colour = mix(colour, raised, 0.85 * relief);
					field_normal = normalize(field_normal - across_ws * tilt * 0.62 * relief * edge * occupancy);
				}
			}
			colour *= 1.0 + close_crop * (0.48 * (cover - 0.5) + 0.61 * (blades - 0.5));
			colour = mix(colour, soil, smoothstep(0.68, 1.04, head + (clumps - 0.5) * 0.7) * 0.43 * close_crop);
		}
		if (!pasture && !orchard) colour *= 1.0 + furrow * (0.19 - 0.08 * growth);
		if (orchard) {
			float fade = (1.0 - smoothstep(0.0006, 0.0022, px)) * smoothstep(0.0030, 0.0036, side);
			if (fade > 0.005) {
				vec3 across_ws = cross(site.xyz, axis.xyz);
				vec2 g = flat_km * 1000.0;
				vec3 to_eye = vec3(dot(view_ws, axis.xyz), dot(view_ws, across_ws), dot(view_ws, up));
				vec3 to_sun = vec3(dot(sun_dir, axis.xyz), dot(sun_dir, across_ws), dot(sun_dir, up));
				float leafy = mix(0.75, 1.0, growth) * (1.0 - 0.15 * cut);
				vec3 n;
				vec3 unused;
				float hit = orchard_hit(g, to_eye, seed, leafy, n);
				vec3 bush = vec3(0.0);
				float on_bush = 0.0;
				if (hit > 0.0) {
					vec3 at_m = vec3(g, 0.0) + to_eye * hit;
					float leaf = farm_noise_lod(at_m.xy * 0.0052 + at_m.z * vec2(0.0031, 0.0047), seed, 0.0);
					float leaf2 = farm_noise_lod(at_m.yx * 0.0017 + at_m.z * vec2(0.0011, 0.0023), seed + 3.0, 0.0);
					float light_leaf = clamp(0.30 + 0.55 * leaf + 0.75 * (leaf2 - 0.5) + 0.25 * n.z, 0.0, 1.0);
					bush = mix(vec3(0.020, 0.040, 0.010), vec3(0.150, 0.190, 0.042), light_leaf * light_leaf);
					bush *= 0.45 + 0.55 * smoothstep(0.0, 1.6, at_m.z);
					on_bush = fade * edge * occupancy;
					vec3 n_ws = axis.xyz * n.x + across_ws * n.y + up * n.z;
					field_normal = normalize(mix(field_normal, normalize(n_ws + (leaf - 0.5) * 0.9 * across_ws + (leaf2 - 0.5) * 0.9 * axis.xyz), on_bush));
				}
				float shade = orchard_hit(g, to_sun, seed, leafy, unused) > 0.0 ? 1.0 : 0.0;
				colour *= 1.0 - 0.66 * shade * fade;
				// Farther off than a bush can be told apart, the rows keep their mean tone.
				colour = mix(colour, bush, on_bush);
			}
			colour = mix(colour, vec3(0.062, 0.088, 0.022), 0.34 * (1.0 - fade));
		} else if (!pasture && cut > 0.0 && !tuber) {
			vec2 repeat_at = fract(flat_km / 0.016 + row_pick) - 0.5;
			float crown = 1.0 - smoothstep(0.15, 0.28, length(repeat_at * vec2(2.9, 2.1)));
			colour = mix(colour, straw, cut * (1.0 - fallow) * crown * (1.0 - smoothstep(0.0006, 0.003, px)));
		}
#else
		if (orchard) colour = mix(colour, vec3(0.062, 0.088, 0.022), 0.34);
#endif
		vec3 verge = pasture ? vec3(0.105, 0.062, 0.032) : mix(ground, vec3(0.040, 0.066, 0.018), 0.6);
		if (wet || terrace) verge = soil * 0.68;
		float hedge = farm_line(side, pasture ? 0.001 : 0.0035, px);
		// Hedge crowns break the silhouette of a bank, fence posts punctuate pasture.
		if (!wet && !terrace && !canal && side < 0.008 + px) {
			float hedge_seed = farm_noise_lod(q * 90.0, seed, fn_lod_base + 6.49);
			float radius_km = pasture ? 0.0016 : 0.003 + 0.004 * hedge_seed;
			hedge = max(hedge, farm_line(side, radius_km, px) * smoothstep(0.17, 0.44, hedge_seed));
			verge *= 0.58 + 0.84 * hedge_seed;
		}
		colour = mix(colour, verge, hedge * detail);
		if (terrace) colour *= 1.0 - 0.34 * farm_line(margins.y, 0.006, px);
		if (canal && !pasture) {
			float channel = min(margins.y, margins.x + 0.002);
			if (channel < 0.006 + px) {
				if (wet || crop == 3) {
					// An earth-banked channel, the sky lying in it.
					vec3 sky = sample_ocean_sky(reflect(-view_ws, up), up, sun_dir, 0.0, 0.0);
					float ruffle = farm_noise_lod(q * 34.0, seed, fn_lod_base + 5.09) * 0.7 + 0.3 * farm_noise_lod(q * 110.0, seed, fn_lod_base + 6.78);
					vec3 ditch = mix(vec3(0.016, 0.036, 0.046), sky, 0.22 + 0.72 * pow(1.0 - clamp(dot(view_ws, up), 0.0, 1.0), 1.6));
					ditch *= 0.80 + 0.85 * smoothstep(0.36, 0.68, ruffle);
					colour = mix(colour, ground * vec3(0.72, 0.80, 0.60), 0.8 * farm_line(channel, 0.0031, px) * detail);
					colour = mix(colour, soil * vec3(0.62, 0.58, 0.52), farm_line(channel, 0.0023, px) * detail);
					colour = mix(colour, ditch, farm_line(channel, 0.0015, px) * detail);
				} else {
					// A farm lane between grass verges, worn into two ruts.
					float worn = farm_noise_lod(q * 60.0, seed, fn_lod_base + 5.91);
					colour = mix(colour, ground * 0.92, farm_line(channel, 0.0040 + 0.0012 * worn, px) * detail);
					vec3 dust = mix(vec3(0.155, 0.098, 0.056), vec3(0.262, 0.178, 0.110), worn);
					dust = mix(dust, ground, 0.55 * (1.0 - smoothstep(0.0002, 0.0006, channel)) * (1.0 - smoothstep(0.0002, 0.0008, px)));
					colour = mix(colour, dust, farm_line(channel, 0.0016 + 0.0004 * worn, px) * detail);
				}
			}
		}
	}
	float micro_f = detail > 0.001 ? 0.10 * (farm_noise_lod(q * 45.0, seed, fn_lod_base + 5.49) - 0.5) * detail : 0.0;
	colour *= 0.91 + 0.16 * fold + micro_f;
	colour = mix(colour, vec3(0.055, 0.075, 0.066), smoothstep(0.06, 0.62, state.a));
	return mix(ground, colour, edge * occupancy * mix(0.89, 0.54, distant));
}
