// The sea close to the ground: what lies on its bed, the colour its depth gives it, the waves that turn
// over on a beach, the wash round the foot of a cliff, and the silt a river carries out.
//
// The terrain builder has shaped the bed (sim/coast.h): it shelves gently off a beach, with bars where the
// waves break, and drops at once under a cliff. So the depth says all this needs to know of the shore.
// Metres as in life, not as drawn.

// How far out from a beach water of this depth lies, metres (coast_profile_m's shelf, the other way round).
float surf_distance(float depth_m) {
	return 1000.0 * pow(max(depth_m, 0.0) / 6.5, 1.18);
}

// `col` and the rest hold the sea as it is seen from far off, and take the close view as `on` says.
void paint_sea(vec3 up, vec3 view_ws, vec2 gm, vec2 dx, vec2 dy, vec3 east, vec3 north, float depth_m, float silt,
		float ice, float warm, float stony, float volcanic, vec2 wind, vec4 air, float on,
		inout vec3 col, inout vec3 nw, inout float rough, inout float spec) {
	if (on <= 0.002) return;
	float px = max(length(dx), length(dy));
	float lod_base = log2(max(px, 1e-4) * 256.0);
	vec3 n2k = paint_noise_lod(gm + 700.0, 2048.0, lod_base - 11.0);
	vec3 n512 = paint_noise_lod(gm + 210.0, 512.0, lod_base - 9.0);
	vec3 n128 = px < 85.0 ? paint_noise_lod(gm + 33.0, 128.0, lod_base - 7.0) : vec3(0.5);
	vec3 n32 = px < 20.0 ? paint_noise_lod(gm + 11.0, 32.0, lod_base - 5.0) : vec3(0.5);
	vec3 n8 = px < 5.0 ? paint_noise_lod(gm + 5.0, 8.0, lod_base - 3.0) : vec3(0.5);
	float t = river_flow_time;
	float tropic = smoothstep(15.0, 23.0, warm);
	float cold = 1.0 - smoothstep(-1.0, 9.0, warm);
	float bottom_slope = length(vec2(dFdx(depth_m), dFdy(depth_m))) / max(px, 0.01);
	// (the slope is one number to each triangle of the ground: the noise breaks up their edges, and only a slope
	// that comes up to the land a few metres away is a cliff's foot, not the far side of a sandbar)
	float cliffy = smoothstep(0.035, 0.12, bottom_slope * (0.55 + 0.6 * n32.g + 0.3 * n8.r)) * (1.0 - smoothstep(12.0, 34.0, depth_m / max(bottom_slope, 0.001)))
		* (1.0 - smoothstep(9.0, 14.0, depth_m)) * (1.0 - smoothstep(0.05, 0.30, silt));

	// The bed: rippled sand, dark meadows of weed or coral heads on it, boulders under a cliff.
	vec3 sand = mix(vec3(0.300, 0.240, 0.160), vec3(0.480, 0.420, 0.310), 0.5 * n128.r + 0.5 * n32.g);
	sand = mix(sand, sand * vec3(0.62, 0.66, 0.70), max(0.8 * stony, 0.7 * cold));
	sand = mix(sand, vec3(0.035, 0.036, 0.040), 0.85 * volcanic);
	// (broad shapes only, without the noise's own fine grain)
	vec3 broad = paint_noise_lod(gm + 210.0, 512.0, max(lod_base - 9.0, 4.0));
	vec3 broader = paint_noise_lod(gm + 700.0, 2048.0, max(lod_base - 11.0, 3.5));
	float weedy = smoothstep(0.46, 0.60, 0.52 * broad.g + 0.08 * n128.b + 0.40 * broader.r + 0.08 * smoothstep(1.0, 4.0, depth_m));
	weedy *= smoothstep(0.7, 1.8, depth_m);
	vec3 weed = mix(vec3(0.018, 0.034, 0.018), vec3(0.060, 0.052, 0.026), n32.r);
	weed = mix(weed, mix(vec3(0.050, 0.060, 0.040), vec3(0.200, 0.150, 0.090), n32.b), tropic);
	vec3 bed = mix(sand, weed, 0.85 * weedy);
	bed = mix(bed, mix(vec3(0.030, 0.034, 0.032), vec3(0.120, 0.110, 0.095), n32.g), cliffy * 0.9);

	// The water takes the red out of the light first, then gives back its own colour.
	vec3 clear = mix(vec3(0.42, 0.105, 0.085), vec3(0.36, 0.055, 0.040), tropic) + vec3(0.10, 0.06, 0.07) * cold;
	// (from high up a shoal is never only its sand: the light has come in and out through some metres of water)
	vec3 through = exp(-clear * max(depth_m, 5.0 * smoothstep(25.0, 220.0, px)) * 1.7);
	vec3 shelf = mix(vec3(0.010, 0.085, 0.100), vec3(0.013, 0.090, 0.108), tropic);
	shelf = mix(shelf, vec3(0.012, 0.070, 0.088), cold);
	vec3 open_sea = mix(vec3(0.0045, 0.030, 0.062), vec3(0.0050, 0.042, 0.092), tropic);
	// From high up shallows are a chart of their own: pale banks, meadows of weed, and the dark channels the tide keeps open.
	float high = smoothstep(25.0, 220.0, px);
	float bank = 0.0;
	if (high > 0.0 && depth_m < 260.0) {
		vec3 q = up * radius_m * 0.001;
		q += 5.0 * vec3(soft_noise(q / 19.0 + 2.0).x, soft_noise(q / 19.0 + 12.0).x, soft_noise(q / 19.0 + 22.0).x);
		bank = 0.9 * soft_value(q / 58.0 + 3.0) + 0.65 * soft_value(q / 21.0 + 8.0) + 0.45 * soft_value(q / 8.0 + 5.0) + 0.3 * soft_value(q / 3.0 + 15.0) * smoothstep(1500.0, 500.0, px);
	}
	float seen_m = depth_m * mix(1.0, exp2(-1.5 * bank), high) + 6.0 * high * smoothstep(0.10, -0.45, bank);
	vec3 body = mix(shelf, open_sea, 1.0 - exp(-max(seen_m - 3.0, 0.0) / 34.0));
	body = mix(body, mix(vec3(0.012, 0.082, 0.096), vec3(0.050, 0.122, 0.112), smoothstep(-0.40, 0.55, bank)), 0.62 * high * exp(-seen_m / 30.0));
	body = mix(body, body * vec3(1.2, 1.05, 0.36) + vec3(0.003, 0.020, 0.011), u_early_air);   // (iron_sea)
	body *= mix(0.82, 1.16, 0.6 * n2k.g + 0.4 * n512.r);
	vec3 water = bed * through * 0.92 + body * (1.0 - through);

	// Silt hangs in the water off a river's mouth, drawn out in curls where it meets the clear.
	if (silt > 0.004) {
		float curl = silt * 1.05 + smoothstep(0.0, 0.25, silt) * (0.80 * (broader.b - 0.5) + 0.34 * (broad.b - 0.5));
		float muddy = smoothstep(0.02, 0.85, curl);
		vec3 mud = mix(vec3(0.030, 0.092, 0.078), vec3(0.105, 0.088, 0.048), smoothstep(0.22, 0.80, curl));
		water = mix(water, mud, 0.80 * muddy);
	}

	// The face of the water: long swell, wind waves on it, each fading out as it shrinks past a pixel.
	float blow = clamp(length(wind) / 11.0, 0.15, 1.0);
	float m = surf_distance(depth_m);
	vec2 w = vec2(0.0);
	w += (textureLod(water_normal_tex, gm / 512.0 + vec2(0.0030, 0.0017) * t, lod_base - 9.0).rg - 0.5) * 0.40;
	if (px < 85.0) w += (textureLod(water_normal_tex, gm.yx / 128.0 - vec2(0.0042, 0.0070) * t, lod_base - 7.0).rg - 0.5) * 0.42;
	if (px < 20.0) w += (textureLod(water_normal_tex, gm / 32.0 + vec2(0.011, 0.016) * t, lod_base - 5.0).rg - 0.5) * 0.62;
	if (px < 5.0) w += (textureLod(water_normal_tex, gm.yx / 8.0 - vec2(0.030, 0.021) * t, lod_base - 3.0).rg - 0.5) * 0.60;
	float calm_lane = smoothstep(0.32, 0.68, 0.55 * n2k.r + 0.45 * n512.g);
	float chop = mix(0.16, 0.38, blow) * mix(0.55, 1.0, calm_lane) * mix(0.45, 1.0, smoothstep(0.4, 5.0, depth_m));
	vec3 wave = normalize(up + (east * w.x + north * w.y) * chop);
	float ndv = clamp(dot(view_ws, wave), 0.0, 1.0);
	float fresnel = 0.02 + 0.98 * pow(1.0 - ndv, mix(4.8, 3.9, calm_lane));
	vec3 away = reflect(-view_ws, wave);
	away = normalize(away + up * max(0.04 - dot(away, up), 0.0));
	vec3 sky = sample_ocean_sky(away, up, sun_dir, air.x, air.y);
	sky /= 1.0 + 1.1 * dot(sky, vec3(0.3, 0.59, 0.11));
	water = mix(water, sky * vec3(0.80, 0.97, 1.08), clamp(fresnel * mix(0.80, 0.58, calm_lane), 0.0, 0.74));

	// Waves come in to a beach in lines, stand up on the bar, break and run in as foam. Each line is
	// broken along its length, no two alike, and dies out as it shrinks past a pixel.
	float beach = (1.0 - cliffy) * (1.0 - 0.8 * smoothstep(0.1, 0.5, silt));
	float lines = (1.0 - smoothstep(1.6, 7.0, px)) * beach;
	float foam = 0.0;
	if (lines > 0.002 && m < 700.0) {
		float bent = m + 46.0 * (n512.r - 0.5) + 22.0 * (n128.g - 0.5) + 5.0 * (n32.r - 0.5);
		float beat = bent / 46.0 + t * 0.16;
		float crest = fract(beat);
		float which = fract(sin(floor(beat) * 12.9898) * 43758.5453);
		float along = smoothstep(0.40, 0.58, 0.5 * n512.b + 0.5 * n128.r + 0.24 * (which - 0.5));
		float breaking = 1.0 - smoothstep(95.0, 250.0, bent + 90.0 * (which - 0.5));
		float edge = 0.02 + 0.35 * px / 46.0;
		float lip = smoothstep(0.0, edge, crest) * (1.0 - smoothstep(0.05 + edge, 0.17 + edge, crest));
		float trail = (1.0 - smoothstep(0.08, 0.95, crest)) * smoothstep(0.42, 0.66, 0.5 * n8.g + 0.5 * n32.b);
		foam = (lip * 0.95 + trail * 0.55) * along * breaking * mix(0.6, 1.0, blow);
		// Farther out the swell only darkens the water in front of it.
		float swell = sin(6.2831853 * beat) * (1.0 - smoothstep(180.0, 650.0, m)) * (1.0 - breaking);
		water *= 1.0 + 0.11 * swell * lines;
	}
	// The lace of foam the waves leave where they run up, and round rocks and the foot of a cliff.
	float lace = 0.45 * n32.r + 0.35 * n8.b + 0.20 * n128.b;
	float wash = (1.0 - smoothstep(6.0, 34.0, m + 26.0 * (n128.r - 0.5))) * smoothstep(0.38, 0.56, lace) * beach;
	float surge = 0.5 + 0.5 * sin(t * 0.7 + 12.0 * n128.g);
	float rocks = cliffy * (1.0 - smoothstep(0.8, 4.8 + 2.0 * surge, depth_m + 4.0 * (n128.b - 0.5))) * smoothstep(0.40, 0.60, lace + 0.10 * surge);
	foam = max(foam * lines, max(wash * 0.85, rocks) * (1.0 - smoothstep(3.0, 16.0, px)));
	foam = max(foam, 0.30 * beach * (1.0 - smoothstep(0.02, 0.16, depth_m)) * (1.0 - smoothstep(4.0, 20.0, px)));
	// From higher up only a pale line is left of the surf.
	foam = max(foam, 0.14 * beach * smoothstep(1.6, 7.0, px) * (1.0 - smoothstep(20.0, 70.0, px)) * (1.0 - smoothstep(30.0, 130.0, m + 70.0 * (n512.r - 0.5))));
	foam *= 1.0 - ice;
	water = mix(water, vec3(0.56, 0.60, 0.61), clamp(foam, 0.0, 1.0) * 0.85);

	float slick = mix(mix(0.12, 0.24, calm_lane * blow), 0.62, foam);
	float shine = mix(0.32, 0.12, foam);

	// In the cold the sea freezes: floes under blown snow, grey ice swept bare between them, ridges where
	// they have been driven together, and a crack along the land where the tide lifts the sheet.
	float frozen = smoothstep(0.22, 0.60, ice + 0.30 * (n512.b - 0.5));
	if (px > 6.0 && ice > 0.0) frozen = mix(frozen, pack_ice(up * radius_m * 0.001, clamp(1.3 * ice, 0.0, 1.0), px * 0.001, -30.0).a, smoothstep(6.0, 25.0, px));
	if (frozen > 0.0) {
		vec3 ice_nw = up;
		float drift = smoothstep(0.36, 0.62, 0.45 * n512.r + 0.35 * n128.b + 0.20 * n32.r);
		drift = mix(drift, 0.86 + 0.5 * (n2k.g - 0.5), smoothstep(6.0, 45.0, px));   // from higher up it is all blown over
		vec3 bare = mix(vec3(0.045, 0.150, 0.300), vec3(0.095, 0.245, 0.450), n128.g);
		vec3 sheet = mix(bare, mix(vec3(0.205, 0.340, 0.700), vec3(0.265, 0.415, 0.800), 0.6 * n32.g + 0.4 * n8.b), drift);
		// Where the slow noises cross their middle runs a line that never ends: ridges by one, cracks by the other.
		float ridge = (1.0 - smoothstep(0.004, 0.018 + 0.0010 * px, abs(n512.g - 0.5 + 0.05 * (n32.b - 0.5)))) * smoothstep(0.42, 0.56, n128.r) * (1.0 - smoothstep(12.0, 40.0, px));
		float lead = 1.0 - smoothstep(0.003, 0.010 + 0.0008 * px, abs(0.7 * n2k.b + 0.3 * n512.b - 0.5 + 0.02 * (n128.r - 0.5)));
		sheet = mix(sheet, vec3(0.330, 0.490, 0.860), 0.75 * ridge);
		sheet = mix(sheet, vec3(0.012, 0.060, 0.120), 0.80 * lead * (1.0 - smoothstep(12.0, 40.0, px)) * (1.0 - 0.5 * smoothstep(0.75, 1.0, ice)));
		float hinge = (1.0 - smoothstep(0.10, 0.34, abs(depth_m - 0.55 - 0.7 * (n32.r - 0.5)))) * (1.0 - smoothstep(4.0, 20.0, px));
		sheet = mix(sheet, vec3(0.040, 0.150, 0.310), 0.60 * hinge);
		if (px > 6.0) {
			vec3 q = up * radius_m * 0.001;
			sheet = mix(sheet, pack_ice(q, 1.0, px * 0.001, -30.0).rgb, smoothstep(6.0, 25.0, px));
			ice_nw = normalize(up - smoothstep(6.0, 25.0, px) * ice_bump(q, px * 0.001));
		}
		water = mix(water, sheet, frozen);
		wave = normalize(mix(wave, normalize(ice_nw + (east * (n32.r - 0.5) + north * (n32.b - 0.5)) * 0.10 * drift), frozen));
		slick = mix(slick, mix(0.34, 0.78, drift), frozen);
		shine = mix(shine, 0.16, frozen);
	}

	col = mix(col, water, on);
	nw = normalize(mix(nw, wave, on));
	rough = mix(rough, slick, on);
	spec = mix(spec, shine, on);
}
