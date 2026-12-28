// Lakes, inland seas and dry salt pans close to the ground, in the painted land's own terms.
//
// The terrain builder has already shaped the ground (sim/lake_water.h): the water's surface is flat at
// the lake's level, and each vertex carries its distance from the waterline. This only colours what is
// there: the shore, the water by its depth and what lives in it, the sky it mirrors, its ice.

struct LakeLook {
	vec3 colour;
	vec3 normal_ws;
	float rough;
	float spec;
	float water;     // how much of the pixel is open water or its ice
};

// `edge` as lake_edge_value packs it: km from the waterline, above 0 in the water, and below -14 the
// share of dry pan. `lake` is (level m, salinity, log10 km2, presence).
void paint_lake(vec3 up, vec3 view_ws, vec2 gm, vec2 dx, vec2 dy, vec3 east, vec3 north, float edge, float depth_m,
		vec4 lake, float km, float ice, float rain, float warm, vec2 wind, vec4 air, float silt, float on, inout LakeLook o) {
	o.water = 0.0;
	float px = max(length(dx), length(dy));
	float lod_base = log2(max(px, 1e-4) * 256.0);
	vec3 n2k = paint_noise_lod(gm + 300.0, 2048.0, lod_base - 11.0);
	// Each scale leaves before its pattern can be seen to repeat.
	vec3 n512 = mix(paint_noise_lod(gm, 512.0, lod_base - 9.0), vec3(0.5), smoothstep(25.0, 75.0, px));
	n2k = mix(n2k, vec3(0.5), smoothstep(120.0, 360.0, px));
	vec3 n128 = px < 40.0 ? mix(paint_noise_lod(gm + 40.0, 128.0, lod_base - 7.0), vec3(0.5), smoothstep(12.0, 40.0, px)) : vec3(0.5);
	vec3 n32 = px < 20.0 ? paint_noise_lod(gm, 32.0, lod_base - 5.0) : vec3(0.5);
	vec3 n8 = px < 5.0 ? paint_noise_lod(gm + 3.0, 8.0, lod_base - 3.0) : vec3(0.5);

	if (edge < -14.0) {
		// A dry lake floor: salt risen into plates, grey clay where the last water stood.
		float share = -edge / 14.0 - 1.0 + 0.16 * (n2k.r - 0.5) + 0.07 * (n512.g - 0.5) + 0.02 * (n128.r - 0.5);
		float floor_on = smoothstep(0.44, 0.50, share) * on;
		if (floor_on <= 0.0) return;
		float whole = smoothstep(0.47, 0.62, share + 0.10 * (n512.b - 0.5));
		vec3 clay = mix(vec3(0.175, 0.138, 0.102), vec3(0.265, 0.215, 0.165), n128.g);
		vec3 crust = mix(vec3(0.270, 0.262, 0.252), vec3(0.440, 0.434, 0.425), smoothstep(0.3, 0.7, 0.35 * n2k.g + 0.35 * n512.r + 0.3 * n32.r));
		crust = mix(crust, vec3(0.330, 0.245, 0.210), 0.55 * smoothstep(0.55, 0.70, n2k.b));   // iron and old algae
		float near = 1.0 - smoothstep(0.6, 2.4, px);
		if (near > 0.0) {
			vec2 plate = mud_plates(gm / 8.0 + 0.5 * (n32.rg - 0.5));
			float ridge = 1.0 - smoothstep(0.02, 0.10 + px * 0.1, plate.x);
			crust *= mix(1.0, 0.93 + 0.12 * plate.y, near);
			crust = mix(crust, vec3(0.54, 0.535, 0.525), 0.75 * ridge * near);
		}
		vec3 bed = mix(clay, crust, whole);
		bed = mix(bed, vec3(0.220, 0.360, 0.740), 0.85 * smoothstep(0.35, 0.8, ice));
		o.colour = mix(o.colour, bed, floor_on);
		o.normal_ws = normalize(mix(o.normal_ws, up, 0.9 * floor_on));
		o.rough = mix(o.rough, 0.82, floor_on);
		o.spec = mix(o.spec, 0.18, floor_on);
		return;
	}

	float sal = clamp(lake.g, 0.0, 1.0);
	float salty = smoothstep(0.42, 0.58, sal);
	float wide = smoothstep(3.4, 4.4, lake.b);   // the wind's fetch: waves and surf
	float wobble = 34.0 * (n128.r - 0.5) + 15.0 * (n32.g - 0.5) + 4.0 * (n8.r - 0.5);
	float m = edge * 1000.0 + wobble;             // metres from the waterline
	float aa = max(0.8 * px, 0.05);
	float wet = smoothstep(-aa, aa, m) * on;
	// Snow blows over the edge of the ice both ways: from higher up a frozen lake has no sharp rim.
	float drifted = smoothstep(6.0, 25.0, px) * smoothstep(0.3, 0.8, ice);
	if (drifted > 0.0) {
		float over = 1500.0 * soft_noise(up * radius_m * 0.001 / 5.0).x + 700.0 * soft_noise(up * radius_m * 0.001 / 1.7).x;
		wet = mix(wet, smoothstep(-1500.0, 1500.0, edge * 1000.0 + over) * on, drifted);
	}
	float still = u_planet_time * current_shimmer;

	// The shore. Pale shingle and sand, damp at the water's edge, each year's old waterline a faint step.
	float reach = mix(24.0, 70.0, n512.r) * mix(1.0, 1.7, wide);
	vec3 grit = mix(vec3(0.150, 0.118, 0.082), vec3(0.300, 0.248, 0.180), 0.55 * n32.b + 0.45 * n8.g);
	float shore = (1.0 - smoothstep(0.35, 1.0, -m / reach + 0.5 * (n32.r - 0.5))) * on;
	float reeds = (1.0 - salty) * smoothstep(1.0, 6.0, warm) * smoothstep(320.0, 640.0, rain) * (1.0 - smoothstep(0.2, 0.6, ice));
	reeds *= smoothstep(0.47, 0.58, 0.55 * n512.b + 0.45 * n128.g) * (1.0 - 0.5 * wide);
	float reed_band = reeds * smoothstep(-26.0, -8.0, m) * (1.0 - smoothstep(9.0, 21.0, m + 14.0 * (n8.b - 0.5)));
	vec3 reed = mix(vec3(0.036, 0.050, 0.014), vec3(0.165, 0.150, 0.056), 0.5 * n8.b + 0.5 * n32.r);
	if (salty > 0.0) {
		// Salt lakes draw back: ring upon ring of white strandlines.
		float back = mix(260.0, 820.0, n2k.g) * mix(0.55, 1.25, sal);
		float ring = 0.5 + 0.5 * sin((m + 60.0 * (n512.g - 0.5)) * 0.085);
		float white = (1.0 - smoothstep(0.1, 1.0, -m / back + 0.45 * (n128.b - 0.5))) * salty;
		vec3 crust = mix(vec3(0.250, 0.215, 0.178), vec3(0.440, 0.430, 0.412), clamp(0.35 + 0.45 * ring + 0.5 * (n32.r - 0.5), 0.0, 1.0));
		grit = mix(grit, crust, 0.9 * white);
		shore = max(shore, white * on);
	}
	float damp = 1.0 - smoothstep(0.0, 9.0 + 7.0 * wide, -m);
	grit *= mix(1.0, 0.50, damp * (1.0 - 0.5 * salty));
	grit = mix(grit, vec3(0.200, 0.340, 0.720), 0.8 * smoothstep(0.3, 0.7, ice) * (1.0 - 0.6 * damp));
	vec3 land = mix(o.colour, grit, shore * 0.92);
	land = mix(land, reed, reed_band * on);

	// The water. What it is made of: clear, stained by peat, green with life, or milk-blue from the ice.
	float cold = 1.0 - smoothstep(-2.0, 7.0, warm);
	float hot = smoothstep(17.0, 24.0, warm) * smoothstep(700.0, 1500.0, rain);
	vec3 deep = vec3(0.0060, 0.0290, 0.0460);
	deep = mix(deep, vec3(0.0110, 0.0900, 0.1150), 0.80 * cold * (1.0 - salty));
	deep = mix(deep, vec3(0.0110, 0.0420, 0.0330), 0.60 * hot);
	deep = mix(deep, vec3(0.0090, 0.0780, 0.0920), salty);
	vec3 shelf = mix(vec3(0.030, 0.066, 0.052), vec3(0.052, 0.180, 0.165), max(salty, 0.8 * cold));
	shelf = mix(shelf, vec3(0.055, 0.060, 0.026), 0.7 * hot);
	float away = max(m, 0.0) + 190.0 * (n512.r - 0.5) + 50.0 * (n128.b - 0.5);
	float shallow = exp(-max(away, 0.0) / mix(75.0, 340.0, max(salty, 0.6 * cold)));
	vec3 body = mix(deep, shelf, 0.85 * shallow);
	body = mix(body, mix(vec3(0.140, 0.120, 0.080), vec3(0.330, 0.320, 0.290), salty), 0.80 * exp(-max(m, 0.0) / mix(7.0, 20.0, salty)));  // the bed through the first water
	body *= mix(0.86, 1.12, n2k.r);
	// Looked down on from high up a lake has little sky to give back, and beside the rivers and the pale coast it
	// would be a black hole in the land: the light in its water shows, and its shallows as a wide paler rim.
	float above = smoothstep(50.0, 220.0, px) * smoothstep(0.10, 0.45, dot(view_ws, up)) * (1.0 - 0.6 * hot);
	body = mix(body, mix(vec3(0.010, 0.066, 0.104), vec3(0.046, 0.190, 0.188), exp(-max(m + 2400.0 * (n2k.b - 0.5), 0.0) / 2300.0)), 0.85 * above);
	// What a river brings in hangs in the water off its mouth.
	float muddy = 0.8 * smoothstep(0.02, 0.95, silt * 1.05 + 0.5 * silt * (n512.b + n128.b - 1.0));
	body = mix(body, mix(vec3(0.026, 0.062, 0.052), vec3(0.088, 0.076, 0.044), muddy), 0.75 * muddy);

	// Wind: cat's-paws and long slicks, and waves that die away as they shrink past a pixel.
	float blow = clamp(length(wind) / 11.0, 0.12, 1.0);
	float drift = river_flow_time;
	float lanes = smoothstep(0.34, 0.66, 0.6 * paint_noise_lod(vec2(gm.x + 2.0 * gm.y, 3.0 * gm.y - gm.x) + 2.0 * drift, 4096.0, lod_base - 10.415).g + 0.4 * n512.b);
	vec2 w = vec2(0.0);
	w += (textureLod(water_normal_tex, gm / 256.0 + vec2(0.004, 0.002) * drift, lod_base - 8.0).rg - 0.5) * 0.8;
	if (px < 42.0) w += (textureLod(water_normal_tex, gm / 64.0 - vec2(0.006, 0.011) * drift, lod_base - 6.0).rg - 0.5) * 0.9;
	if (px < 10.0) w += (textureLod(water_normal_tex, gm.yx / 16.0 + vec2(0.017, 0.012) * drift, lod_base - 4.0).rg - 0.5) * 0.7;
	float chop = mix(0.10, 0.30, blow) * mix(0.55, 1.0, wide) * mix(0.45, 1.0, lanes);
	vec3 wave = normalize(up + (east * w.x + north * w.y) * chop);
	float ndv = clamp(dot(view_ws, wave), 0.0, 1.0);
	float fresnel = 0.02 + 0.98 * pow(1.0 - ndv, mix(4.6, 3.4, lanes));
	vec3 away_dir = reflect(-view_ws, wave);
	away_dir = normalize(away_dir + up * max(0.04 - dot(away_dir, up), 0.0));
	vec3 sky = sample_ocean_sky(away_dir, up, sun_dir, air.x, air.y);
	sky /= 1.0 + 1.1 * dot(sky, vec3(0.3, 0.59, 0.11));
	sky *= vec3(0.84, 0.99, 1.08) * mix(1.0, 0.45, smoothstep(20.0, 110.0, px));   // and gives it back a little bluer than it came
	vec3 water = mix(body, sky, clamp(fresnel * mix(0.78, 0.54, lanes), 0.0, 0.80));

	// Surf: the last few waves turn over on an open shore.
	float roll = sin((m + 9.0 * (n32.b - 0.5)) * 0.42 - still * 0.9);
	float surf = smoothstep(0.55, 0.95, roll + 0.5 * (n8.g - 0.5)) * (1.0 - smoothstep(6.0, 30.0, m)) * wide * blow;
	surf = max(surf, (1.0 - smoothstep(0.5, 2.6, abs(m))) * 0.6 * smoothstep(0.35, 0.6, n8.r));
	surf *= (1.0 - smoothstep(1.2, 4.0, px)) * (1.0 - ice);
	water = mix(water, vec3(0.52, 0.56, 0.57), 0.75 * surf);

	float frozen = smoothstep(0.18, 0.62, ice + 0.35 * (n512.b - 0.5) + 0.25 * shallow);
	if (px > 6.0 && ice > 0.0) frozen = mix(frozen, pack_ice(up * radius_m * 0.001, clamp(1.4 * ice, 0.0, 1.0), px * 0.001, -30.0).a, smoothstep(6.0, 25.0, px));
	float rough = mix(mix(0.13, 0.26, lanes * blow), 0.60, surf);
	if (frozen > 0.0) {
		// Black ice near the middle, snow blown over it in long tongues, cracks healed white.
		float tongue = smoothstep(0.40, 0.60, 0.5 * n512.r + 0.3 * n128.g + 0.2 * n32.g);
		tongue = mix(tongue, 0.86 + 0.5 * (n2k.g - 0.5), smoothstep(6.0, 45.0, px));   // from higher up it is all snow
		float crack = min(abs(n512.g - 0.5), abs(n128.r - 0.5) * 1.6);
		vec3 black = mix(vec3(0.022, 0.105, 0.230), vec3(0.070, 0.220, 0.400), n128.b);
		black = mix(black, vec3(0.28, 0.44, 0.80), 0.8 * (1.0 - smoothstep(0.004, 0.014 + px * 0.0006, crack)));
		vec3 cover = mix(black, vec3(0.225, 0.370, 0.770), tongue);
		vec3 ice_nw = up;
		if (px > 6.0) {
			vec3 q = up * radius_m * 0.001;
			cover = mix(cover, pack_ice(q, 1.0, px * 0.001, -30.0).rgb, smoothstep(6.0, 25.0, px));
			ice_nw = normalize(up - smoothstep(6.0, 25.0, px) * ice_bump(q, px * 0.001));
		}
		water = mix(water, cover, frozen);
		wave = normalize(mix(wave, ice_nw, frozen));
		rough = mix(rough, mix(0.24, 0.62, tongue), frozen);
	}
	water = mix(water, reed, reed_band * 0.85);

	o.colour = mix(land, water, wet);
	o.normal_ws = normalize(mix(o.normal_ws, wave, wet));
	o.normal_ws = normalize(mix(o.normal_ws, up, 0.55 * shore * (1.0 - wet)));
	float sheen = smoothstep(20.0, 110.0, px) * (1.0 - frozen);   // (from high up the sun would turn it to a silver plate)
	o.rough = mix(mix(o.rough, 0.72 - 0.30 * damp, shore), mix(rough, 0.46, sheen), wet);
	o.spec = mix(mix(o.spec, 0.20, shore), mix(0.30, 0.06, sheen), wet);
	o.water = wet;
}
