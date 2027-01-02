// The land close to the ground, painted from a few materials: grass (lush, dry, trodden thin), bare
// soil, bedded rock with green benches, scree, sand and gravel, and snow. Each is chosen from what
// the simulation says of the place (rain, cold, slope, the kind of ground, what grows), and noise at
// falling scales only breaks up where one meets the next.
//
// Distances are metres on the ground (`gm`, wrapped at 4096 m, so every period here divides it).
// Heights are metres as drawn, which close in is their true size (RegionView.EXAGGERATION).

struct LandPaint {
	vec3 colour;
	vec2 bump;       // tangent-space slope for the normal, in gm's axes
	vec3 normal_ws;  // the slope's own normal, stepped where beds of rock stand out
	float rough;
	float rock;      // how much bare rock shows
	float grass;     // how much grows
	float snow;
};

vec3 paint_noise_lod(vec2 gm, float period, float lod) {
	return textureLod(terrain_noise_tex, gm / period, lod).rgb;
}

vec2 paint_slope_lod(vec2 gm, float period, float lod) {
	return textureLod(terrain_normal_tex, gm / period, lod).rg * 2.0 - 1.0;
}

// The colour of one bed of rock (`bed` counts them upward) in the kinds of ground here.
vec3 rock_bed(GroundMix g, float bed) {
	float pick = fract(sin(bed * 12.9898) * 43758.5453);
	float pick2 = fract(sin(bed * 78.233 + 4.1) * 24634.6345);
	vec3 red = mix(vec3(0.205, 0.088, 0.052), vec3(0.330, 0.172, 0.104), pick);
	vec3 cream = mix(vec3(0.350, 0.265, 0.180), vec3(0.480, 0.400, 0.305), pick);
	vec3 brown = mix(vec3(0.145, 0.088, 0.055), vec3(0.235, 0.150, 0.095), pick);
	vec3 layered = pick2 < 0.52 ? red : (pick2 < 0.72 ? cream : brown);
	vec3 grey = mix(vec3(0.170, 0.160, 0.155), vec3(0.315, 0.300, 0.285), pick);
	vec3 pale = mix(vec3(0.390, 0.365, 0.310), vec3(0.570, 0.545, 0.480), pick);
	vec3 dark = mix(vec3(0.036, 0.035, 0.040), vec3(0.080, 0.074, 0.074), pick);
	float own = g.k1.y + g.k1.z + g.k1.w + g.k2.x;
	vec3 rock = layered * max(1.0 - own, 0.0) + mix(layered, pale, 0.70) * g.k1.y + mix(layered, grey, 0.80) * (g.k1.z + g.k2.x) + dark * g.k1.w;
	return mix(rock, rock * vec3(0.30, 0.28, 0.30), clamp(g.volcanic * 0.9, 0.0, 0.8) * (1.0 - g.k1.w));
}

// Plates of dried mud: x how near the crack between two of them (0 on it), y a number for the plate.
vec2 mud_plates(vec2 q) {
	vec2 i = floor(q);
	vec2 f = q - i;
	float first = 9.0;
	float second = 9.0;
	float pick = 0.0;
	for (int k = 0; k < 9; k++) {
		vec2 c = vec2(float(k % 3), float(k / 3)) - 1.0;
		vec2 id = mod(i + c, 1024.0);
		vec2 h = fract(sin(vec2(dot(id, vec2(127.1, 311.7)), dot(id, vec2(269.5, 183.3)))) * 43758.5453);
		float d = length(c + 0.15 + 0.7 * h - f);
		if (d < first) {
			second = first;
			first = d;
			pick = h.x;
		} else {
			second = min(second, d);
		}
	}
	return vec2(second - first, pick);
}

// The nearest of the round bushes strewn one to a cell: xy the way from its middle, z how far, w its number.
vec4 near_bush(vec2 q) {
	vec2 i = floor(q);
	vec2 f = q - i;
	vec4 best = vec4(0.0, 0.0, 9.0, 0.0);
	for (int k = 0; k < 9; k++) {
		vec2 c = vec2(float(k % 3), float(k / 3)) - 1.0;
		vec2 id = mod(i + c, 1024.0);
		vec2 h = fract(sin(vec2(dot(id, vec2(127.1, 311.7)), dot(id, vec2(269.5, 183.3)))) * 43758.5453);
		vec2 off = f - (c + 0.15 + 0.7 * h);
		float d = length(off) / (0.55 + 0.75 * h.y);
		if (d < best.z) best = vec4(off, d, fract(h.x * 7.13 + h.y * 3.7));
	}
	return best;
}

// `growth` 0..1 what the simulation lets grow, `trees` the stand's density, `farm` what is worked,
// `far_trees` how far past the standing trees' reach this is.
// `gully`: -1 in a gully of a mountain's side to 1 on the crest between two; 0 where there is no mountain.
// `lp` is the same place on the tile's face, km, unwrapped.
LandPaint land_paint(vec3 up, vec3 base_n, vec2 lp, vec2 gm, vec2 dx, vec2 dy, float height_m, float above_sea, float rise, float km,
		float rain, float warm, float growth, float trees, float far_trees, float farm, float ice, float wet_bank, float gully, GroundMix kinds) {
	LandPaint o;
	float px = max(length(dx), length(dy));
	float lod_base = log2(max(px, 1e-4) * 256.0);
	vec3 n2k = paint_noise_lod(gm, 2048.0, lod_base - 11.0);
	vec3 n512 = paint_noise_lod(gm + 91.0, 512.0, lod_base - 9.0);
	// From high over open country the ground's 2 km pattern would show as a weave. Broader ones take over.
	float high_up = smoothstep(14.0, 60.0, px);
	if (high_up > 0.0) {
		n2k = mix(n2k, 0.5 + 0.50 * (ground_noise_open(lp + 5.1, 31.0) - 0.5), high_up);
		n512 = mix(n512, 0.5 + 0.35 * (ground_noise_open(lp + 1.7, 11.0) - 0.5), high_up);
	}
	vec3 n128 = px < 52.0 ? paint_noise_lod(gm, 128.0, lod_base - 7.0) : vec3(0.5);
	vec3 n32 = px < 13.0 ? paint_noise_lod(gm + 17.0, 32.0, lod_base - 5.0) : vec3(0.5);
	vec3 n8 = px < 3.4 ? paint_noise_lod(gm, 8.0, lod_base - 3.0) : vec3(0.5);
	// Open country keeps its dapple to the horizon. The 128 m and 32 m tiles repeat side by side from a few
	// kilometres off and then blur to one flat colour, and the ground ended there in a ring; the canopy's pattern,
	// which keeps its size on the screen, takes the grass, the bare patches and the thickets on from them.
	Canopy wood = Canopy(vec3(0.5), vec2(0.0));
	if (km > 0.35) wood = canopy_at(lp, gm, dx, dy);
	float carry = smoothstep(2.0, 8.0, px);
	vec3 far_dapple = 0.5 + mix(1.0, 0.55, smoothstep(40.0, 160.0, px)) * (wood.crowns - 0.5);
	vec3 d128 = mix(n128, far_dapple.brg, carry);
	vec3 d32 = mix(n32, far_dapple.gbr, carry);
	float grade = length(cross(base_n, up));
	// The high country at its true height: a side of 25 to 30% already sheds its soil and its snow there. Lower down
	// only banks and sea cliffs stand as steep, and they keep their own measure.
	float high = smoothstep(600.0, 1500.0, above_sea);
	float stands = grade * mix(1.0, 1.45, high);
	vec3 downhill = base_n - up * dot(base_n, up);
	downhill /= max(length(downhill), 1e-4);

	// The countries without a forest, by the simulation's own limits (classify_biome), eased into one another.
	float mild = smoothstep(0.0, 5.0, warm) * (1.0 - smoothstep(16.0, 20.0, warm));
	float tropic = smoothstep(16.0, 20.0, warm);
	float tundra = (1.0 - smoothstep(-3.0, 0.0, warm)) * smoothstep(-13.0, -9.0, warm);
	float polar = 1.0 - smoothstep(-13.0, -9.0, warm);
	float steppe = mild * smoothstep(210.0, 330.0, rain) * (1.0 - smoothstep(600.0, 860.0, rain));
	float sage = smoothstep(-2.0, 3.0, warm) * (1.0 - tropic) * (1.0 - smoothstep(210.0, 330.0, rain));
	float scrub = tropic * smoothstep(260.0, 370.0, rain) * (1.0 - smoothstep(620.0, 820.0, rain));
	float savanna = tropic * smoothstep(620.0, 820.0, rain) * (1.0 - smoothstep(1300.0, 1700.0, rain));
	float wild = 1.0 - farm;

	// Grass, from straw to deep green by the rain, sunlit and shaded meadows within it.
	float lush = smoothstep(260.0, 1000.0, rain + (n2k.r - 0.5) * 420.0 + (d128.r - 0.5) * 160.0);
	lush *= mix(0.55, 1.0, smoothstep(-6.0, 6.0, warm));
	float patchy = clamp(0.34 * n512.r + 0.30 * d128.r + 0.22 * d32.r + 0.14 * n8.r, 0.0, 1.0);
	float tone = smoothstep(0.33, 0.67, patchy);
	vec3 green = mix(vec3(0.022, 0.050, 0.012), vec3(0.092, 0.128, 0.028), tone);
	green = mix(green, green * vec3(0.72, 0.98, 0.80), smoothstep(16.0, 25.0, warm) * smoothstep(900.0, 1800.0, rain));
	vec3 straw = mix(vec3(0.120, 0.088, 0.042), vec3(0.250, 0.182, 0.088), tone);
	straw = mix(straw, straw * vec3(0.92, 0.80, 0.78), 1.0 - smoothstep(150.0, 420.0, rain));   // bleached stalks, not hay
	vec3 grass = mix(straw, green, clamp(lush + (d32.g - 0.5) * 0.35, 0.0, 1.0));
	vec3 heath = mix(vec3(0.070, 0.066, 0.036), vec3(0.145, 0.112, 0.062), tone);
	grass = mix(heath, grass, smoothstep(-9.0, 1.0, warm));
	vec3 combed = vec3(0.5);
	if ((savanna > 0.01 && wild > 0.001) || (steppe > 0.01 && wild > 0.001) || ice > 0.01 || rise > 150.0) {
		float lod_comb = log2(max(max(length(dx * vec2(1.0, 0.5)), length(dy * vec2(1.0, 0.5))), 1e-4) * 256.0);
		vec3 c128 = px < 85.0 ? paint_noise_lod(vec2(gm.x, gm.y * 0.5) + 40.0, 128.0, lod_comb - 7.0) : vec3(0.5);
		vec3 c32 = px < 20.0 ? paint_noise_lod(vec2(gm.x, gm.y * 0.5) + 9.0, 32.0, lod_comb - 5.0) : vec3(0.5);
		combed = mix(0.55 * c128 + 0.45 * c32, far_dapple, carry);   // laid over by the wind
	}
	if (savanna > 0.01) {
		// Tall grass gone to gold, green still where the ground dips and holds water, and the fresh growth of old burns.
		vec3 gold = mix(vec3(0.120, 0.078, 0.024), vec3(0.330, 0.222, 0.076), clamp(tone * 0.7 + 0.5 * (combed.g - 0.3), 0.0, 1.0));
		gold = mix(gold, vec3(0.205, 0.098, 0.044), 0.55 * smoothstep(0.55, 0.68, n512.g));   // red oat grass
		float damp = smoothstep(0.50, 0.64, 0.5 * n2k.b + 0.3 * n512.b + 0.2 * d128.b);
		grass = mix(grass, mix(gold, grass * vec3(1.05, 1.12, 0.85), damp), 0.88 * savanna * wild);
	}
	if (steppe > 0.01) {
		// Feather grass in silver waves, green swales between them, whole slopes of flowers.
		vec3 plume = mix(vec3(0.120, 0.104, 0.042), vec3(0.325, 0.275, 0.140), smoothstep(0.32, 0.68, combed.g * 0.65 + n8.r * 0.35));
		vec3 swale = mix(vec3(0.034, 0.062, 0.016), vec3(0.125, 0.158, 0.042), tone);
		vec3 sward = mix(swale, plume, 0.85 * smoothstep(0.42, 0.64, 0.45 * n2k.r + 0.35 * n512.r + 0.20 * d128.g));
		float bloom = smoothstep(0.55, 0.66, 0.5 * n512.b + 0.5 * n128.b) * smoothstep(0.34, 0.60, 0.5 * n8.g + 0.5 * n32.g);
		float which = n2k.g + 0.5 * (n512.g - 0.5);
		vec3 petals = which < 0.46 ? vec3(0.225, 0.120, 0.330) : (which < 0.56 ? vec3(0.420, 0.300, 0.050) : vec3(0.400, 0.075, 0.035));
		sward = mix(sward, petals, 0.62 * bloom);
		grass = mix(grass, sward, 0.90 * steppe * wild);
	}
	if (tundra > 0.01) {
		// Dwarf birch and bilberry turned red, ochre sedge, moss, and pale lichen on what stands dry.
		vec3 russet = mix(vec3(0.105, 0.034, 0.018), vec3(0.310, 0.098, 0.034), tone);
		vec3 sedge = mix(vec3(0.150, 0.094, 0.030), vec3(0.330, 0.220, 0.074), n8.r);
		vec3 moss = mix(vec3(0.040, 0.050, 0.018), vec3(0.115, 0.125, 0.044), n32.g);
		vec3 lichen = mix(vec3(0.205, 0.205, 0.158), vec3(0.420, 0.420, 0.340), n8.g);
		vec3 quilt = mix(moss, sedge, smoothstep(0.44, 0.56, 0.5 * n128.r + 0.5 * n32.r));
		quilt = mix(quilt, russet, smoothstep(0.52, 0.62, 0.6 * n512.g + 0.4 * n32.b));
		quilt = mix(quilt, lichen, 0.8 * smoothstep(0.57, 0.68, 0.5 * n128.b + 0.5 * n8.b));
		grass = mix(grass, quilt, tundra);
	}
	vec3 turf = grass;
	grass *= 0.70 + 0.62 * n8.b;
#ifndef NO_ULTRA_CLOSE
	float near = 1.0 - smoothstep(0.12, 0.70, px);
	if (near > 0.0) {
		// Tussocks: a lit crown and a dark root to each, taller where the ground is damp; and the
		// meadow's flowers, in drifts.
		vec3 n2 = paint_noise_lod(gm + 3.0, 2.0, lod_base - 1.0);
		vec3 n4 = paint_noise_lod(gm + 29.0, 4.0, lod_base - 2.0);
		float tuss = smoothstep(0.30, 0.72, 0.55 * n4.r + 0.45 * n2.b);
		grass *= mix(1.0, 0.42 + 1.10 * tuss, near);
		grass = mix(grass, grass * vec3(1.45, 1.18, 0.70), near * 0.55 * smoothstep(0.52, 0.72, n4.g));
		float drift_f = smoothstep(0.52, 0.66, n32.b * 0.6 + n128.b * 0.4) * lush * smoothstep(4.0, 10.0, warm);
		vec2 q = gm / 0.8;
		vec2 id = floor(q);
		float h = fract(sin(dot(mod(id, 5120.0), vec2(12.9898, 78.233))) * 43758.5453);
		float dot_f = smoothstep(0.30, 0.12, length(fract(q) - 0.3 - 0.4 * vec2(h, fract(h * 57.0)))) * step(0.72, h) * (1.0 - smoothstep(0.10, 0.45, px));
		vec3 petal = fract(h * 91.0) < 0.55 ? vec3(0.62, 0.60, 0.52) : (fract(h * 91.0) < 0.85 ? vec3(0.66, 0.44, 0.05) : vec3(0.32, 0.12, 0.42));
		grass = mix(grass, petal, dot_f * drift_f * 0.85);
	}
#endif

	// Soil and what lies on it where little grows.
	vec3 soil = mix(vec3(0.120, 0.070, 0.036), vec3(0.205, 0.128, 0.070), n32.r);
	soil = mix(soil, vec3(0.060, 0.044, 0.030), kinds.k0.y);
	soil = mix(soil, vec3(0.175, 0.130, 0.085), kinds.k2.y * 0.6);
	float dry = 1.0 - smoothstep(130.0, 430.0, rain);
	float hot = smoothstep(4.0, 16.0, warm);
	float pebbly = 0.0;
	float salt = 0.0;
	if (dry > 0.001) {
		vec3 sand = mix(vec3(0.104, 0.072, 0.052), vec3(0.200, 0.140, 0.101), 0.55 * n512.r + 0.45 * n32.r);
		sand = mix(sand, mix(vec3(0.105, 0.086, 0.068), vec3(0.200, 0.166, 0.132), 0.55 * n512.r + 0.45 * n32.r), 1.0 - hot);
		pebbly = smoothstep(0.50, 0.70, 0.55 * n128.g + 0.45 * n512.b);
		if (dry > 0.005 && pebbly > 0.005) {
			float n2g = px < 1.2 ? paint_noise_lod(gm + 7.0, 2.0, lod_base - 1.0).r : 0.5;
			vec3 gravel = mix(vec3(0.080, 0.052, 0.036), vec3(0.250, 0.170, 0.115), n8.b * 0.6 + 0.4 * n2g);
			sand = mix(sand, gravel, pebbly * 0.75);
		}
#ifndef NO_ULTRA_CLOSE
		// Pans where the last water dried: the mud has shrunk into plates. Stones lie about on the rest.
		float close = 1.0 - smoothstep(0.16, 0.60, px);
		if (dry * close > 0.01) {
			float pan = smoothstep(0.55, 0.66, 0.6 * n512.g + 0.4 * n128.b);
			if (pan > 0.01) {
				vec2 plate = mud_plates((gm + 0.9 * n8.rg) / 4.0);
				vec3 mud = mix(vec3(0.150, 0.098, 0.066), vec3(0.250, 0.172, 0.118), plate.y * 0.5 + 0.5 * n32.g);
				mud *= mix(0.30, 1.0, smoothstep(0.015, 0.05 + 0.25 * px, plate.x));
				sand = mix(sand, mud, pan * close);
			}
			vec2 stone_at = mud_plates(gm / 2.0 + 17.0);
			float stony = smoothstep(0.40, 0.62, pebbly * 0.6 + n128.g * 0.5) * step(0.45, stone_at.y);
			sand = mix(sand, mix(vec3(0.060, 0.044, 0.036), vec3(0.330, 0.255, 0.190), fract(stone_at.y * 17.0)), stony * close * smoothstep(0.42, 0.62, stone_at.x));
		}
#endif
		// The hills of the cool deserts are striped: lilac ash, rust, cream, each an old lake's floor.
		float striped = sage * smoothstep(0.46, 0.58, 0.6 * n2k.g + 0.4 * n512.r) * smoothstep(0.02, 0.09, grade);
		if (striped > 0.01) {
			float band = height_m / 13.0 + 1.6 * (n512.g - 0.5) + 0.3 * (n128.r - 0.5);
			float at_band = fract(band);
			float no = floor(band);
			vec3 lower = 0.5 + 0.5 * cos(6.2831853 * (fract(sin(no * 12.9898) * 43758.5453) + vec3(0.02, 0.10, 0.22)));
			vec3 upper = 0.5 + 0.5 * cos(6.2831853 * (fract(sin((no + 1.0) * 12.9898) * 43758.5453) + vec3(0.02, 0.10, 0.22)));
			vec3 clay = mix(vec3(0.150, 0.092, 0.082), vec3(0.390, 0.300, 0.245), mix(lower, upper, smoothstep(0.55, 1.0, at_band)));
			sand = mix(sand, clay * (0.8 + 0.4 * n8.b), 0.85 * striped
				* (1.0 - smoothstep(0.35, 0.9, max(fwidth(band), px * grade / 13.0))) * (1.0 - smoothstep(16.0, 50.0, px)));  // finer than a pixel they are no band, on level triangles either
		}
		// Salt, where a cool desert's floor lies level.
		salt = sage * smoothstep(0.62, 0.70, 0.7 * n2k.b + 0.3 * n512.g) * (1.0 - smoothstep(0.02, 0.06, grade));
		sand = mix(sand, mix(vec3(0.225, 0.220, 0.215), vec3(0.330, 0.325, 0.320), n8.b), 0.85 * salt);
		soil = mix(soil, sand, dry);
	}
	soil = mix(soil, mix(vec3(0.150, 0.058, 0.028), vec3(0.290, 0.128, 0.062), n32.r), 0.85 * savanna);   // laterite
	soil = mix(soil, mix(vec3(0.215, 0.148, 0.092), vec3(0.415, 0.315, 0.215), 0.5 * n32.r + 0.5 * n8.b), 0.85 * scrub);   // pale stony earth

	soil = mix(soil, turf * (0.75 + 0.4 * n8.b), 0.80 * tundra);   // little of the far north is wholly bare
	// The strand, up to the storm line (coast_profile_m lays its sand about 1 m high). Pale coral sand in
	// warm seas, tan in mild ones, grey shingle where the ground is stony, black below volcanoes.
	float beach = (1.0 - smoothstep(0.80, 1.30, above_sea + 0.5 * (n128.r - 0.5) + 0.35 * (n32.b - 0.5))) * (1.0 - smoothstep(0.38, 0.60, grade));
	if (beach > 0.002) {
		vec3 strand = mix(vec3(0.270, 0.200, 0.128), vec3(0.400, 0.318, 0.218), 0.6 * n32.r + 0.4 * n8.b);
		strand = mix(strand, mix(vec3(0.420, 0.350, 0.245), vec3(0.560, 0.490, 0.365), 0.6 * n32.r + 0.4 * n8.b), tropic);
		float shingle = clamp(kinds.k2.z + kinds.k2.x + 0.5 * tundra, 0.0, 1.0);
		strand = mix(strand, mix(vec3(0.105, 0.100, 0.094), vec3(0.300, 0.285, 0.262), n8.g), 0.85 * shingle);
		strand = mix(strand, mix(vec3(0.022, 0.022, 0.025), vec3(0.070, 0.066, 0.066), n32.r), clamp(1.4 * (kinds.volcanic + kinds.k1.w), 0.0, 0.92));
		strand = mix(strand, strand * vec3(0.52, 0.50, 0.44), 0.7 * kinds.k2.y);   // mud where a river lays it
		// Lines of weed and shell the last tides left, and the damp below them.
		float tide = above_sea + 0.12 * (n128.g - 0.5) + 0.06 * (n32.g - 0.5);
		float wrack = (1.0 - smoothstep(0.010, 0.035 + 0.02 * px, abs(tide - 0.42))) + 0.7 * (1.0 - smoothstep(0.010, 0.030 + 0.02 * px, abs(tide - 0.78)));
		strand = mix(strand, vec3(0.060, 0.048, 0.030), 0.62 * wrack * smoothstep(0.42, 0.60, n8.r + 0.3 * (n32.b - 0.5)) * (1.0 - smoothstep(2.0, 9.0, px)));
		float damp = 1.0 - smoothstep(0.16, 0.36, tide);
		strand *= mix(vec3(1.0), vec3(0.50, 0.52, 0.56), damp);
		soil = mix(soil, strand, beach);
	}

	float cover = growth * mix(0.55, 1.0, smoothstep(120.0, 380.0, rain)) * (1.0 - 0.97 * beach) * (1.0 - 0.85 * kinds.k0.w) * (1.0 - 0.35 * kinds.k2.z);
	cover *= 1.0 - 0.45 * scrub * wild * smoothstep(0.30, 0.60, d128.g);
	cover *= 1.0 - 0.30 * savanna * wild * smoothstep(0.52, 0.64, 0.5 * n512.r + 0.5 * d32.g);
	float bare = smoothstep(0.62, 0.36, cover + 0.55 * (d32.b * 0.5 + d128.r * 0.5 - 0.5) + 0.12 * (n8.g - 0.5));
	grass = mix(grass, dot(grass, vec3(0.3, 0.6, 0.1)) * vec3(0.86, 0.56, 0.37), dry * hot);   // dust on every blade
	vec3 col = mix(grass, soil, bare);
	o.grass = 1.0 - bare;
	vec2 domes = vec2(0.0);
	float pool = 0.0;
	// Low round bushes, too many to stand as models: sage in the cool deserts, rosemary, broom and
	// lavender on the dry hills, thorn in the savanna.
	float bushy = max(max(1.25 * scrub, 0.75 * sage * (1.0 - salt)), 0.38 * savanna) * wild * (1.0 - beach);
	float thicket = smoothstep(mix(0.40, 0.33, scrub), mix(0.62, 0.55, scrub), 0.45 * d128.r + 0.35 * d32.g + 0.20 * n512.b);
#ifdef NO_ULTRA_CLOSE
	col = mix(col, mix(vec3(0.062, 0.072, 0.034), vec3(0.118, 0.122, 0.088), sage), clamp(0.55 * bushy, 0.0, 0.75) * thicket);
#else
	float seen = 1.0 - smoothstep(0.6, 2.2, px);
	// From farther off they are a bloom of grey-green on the slope.
	col = mix(col, mix(vec3(0.062, 0.072, 0.034), vec3(0.118, 0.122, 0.088), sage), clamp(0.55 * bushy, 0.0, 0.75) * thicket * (1.0 - seen));
	if (bushy * seen > 0.01) {
		vec4 b = near_bush((gm + 7.0 * n32.rg) / 4.0 + 3.0);
		float stand = step(b.w, 0.9 * bushy * thicket);
		float in_bush = stand * (1.0 - smoothstep(0.40 - 0.25 * px, 0.46 + 0.25 * px, b.z + 0.25 * (n8.g - 0.5))) * seen;
		vec3 leafy = mix(vec3(0.040, 0.052, 0.022), vec3(0.092, 0.100, 0.044), fract(b.w * 53.0));
		leafy = mix(leafy, vec3(0.128, 0.132, 0.098), max(sage, 0.4 * step(0.6, fract(b.w * 31.0))));
		vec3 flower = fract(b.w * 97.0) < 0.5 ? vec3(0.215, 0.120, 0.330) : vec3(0.420, 0.290, 0.040);
		leafy = mix(leafy, flower, 0.75 * scrub * step(0.52, fract(b.w * 211.0)) * smoothstep(0.42, 0.58, n128.b));
		col = mix(col, leafy * (0.65 + 0.7 * n8.b), in_bush);
		domes = b.xy * in_bush * 1.1;
	}
	if (tundra * seen > 0.01) {
		// Frost heaves the level ground into polygons; meltwater lies in their middles.
		vec2 frost = mud_plates((gm + 5.0 * n32.rg) / 16.0);
		float level = (1.0 - smoothstep(0.03, 0.10, grade)) * smoothstep(0.42, 0.58, 0.6 * n512.b + 0.4 * n2k.r);
		float rim = 1.0 - smoothstep(0.03, 0.16, frost.x);
		col = mix(col, col * vec3(0.42, 0.44, 0.46), tundra * level * seen * (1.0 - smoothstep(0.0, 0.05 + 0.05 * px, frost.x)));
		col *= 1.0 + 0.35 * tundra * level * seen * (rim - 0.4);
		pool = tundra * level * seen * step(frost.y, 0.42) * smoothstep(0.30, 0.38, frost.x + 0.2 * (n8.g - 0.5));
	}
#endif

	// Beds of rock. The eye reads a cliff by its ledges: each bed has a riser of bare stone and a
	// tread where soil gathers, and the slope's normal is stepped to match.
	float warp = 2.4 * (n2k.r - 0.5) + 0.42 * (n512.r - 0.5) + 0.10 * (n128.r - 0.5);
	float count = height_m / 38.0 + warp;
	float aa = fwidth(count);
	float bed = floor(count);
	float at = fract(count);
	float tread = 0.24 + 0.34 * fract(sin(bed * 37.7) * 951.13);
	float riser = smoothstep(tread - 0.07 - aa, tread + 0.05 + aa, at) * (1.0 - smoothstep(0.93 - aa, 1.0, at));
	riser = mix(riser, 0.62, smoothstep(0.35, 0.9, aa));
	float crag = stands + 0.34 * (n2k.g - 0.5) + 0.26 * (n512.g - 0.5) + 0.12 * (n128.g - 0.5) + 0.05 * (n32.g - 0.5);
	// Here and there the hills wear through to their rock.
	float worn = smoothstep(0.40, 0.54, 0.7 * n2k.b + 0.3 * n512.r) * smoothstep(0.06, 0.16, grade);
	crag = mix(crag, 1.35 * stands + 0.30 * (n512.g - 0.5) + 0.05 * (n128.g - 0.5) + 0.10, worn);
	float steep = smoothstep(0.42, 0.53, crag);
	float ledge_grass = growth * (1.0 - riser) * smoothstep(0.30, 0.62, n128.r + 0.2);
	float rock = steep * (1.0 - 0.85 * ledge_grass * (1.0 - 0.8 * worn) * (1.0 - smoothstep(0.50, 0.75, crag)));
	rock = max(rock, smoothstep(0.60, 0.74, n128.g * 0.5 + n512.g * 0.5) * (1.0 - cover) * smoothstep(0.05, 0.2, grade));
	float alpine = smoothstep(1500.0, 2700.0, above_sea + 900.0 * (n2k.r - 0.5));
	riser = mix(riser, 0.55, max(alpine * 0.8, smoothstep(0.15, 0.6, aa)));
	float apron = smoothstep(0.35, 0.44, crag) * (1.0 - rock) * (1.0 - cover * 0.80);
	if (rock > 0.002 || apron > 0.002) {
		float thin = fract(count * 5.0 + n128.r * 0.8);
		// Beds go in thick groups of one colour, each bed a shade of its group: a face reads as a few
		// broad courses, not as stripes.
		float sets = count / 5.0 + 1.1 * (n2k.b - 0.5) + 0.5 * (n512.b - 0.5);
		float aa_sets = fwidth(sets);
		float fsets = fract(sets);
		float s_blend = smoothstep(0.0, 0.10 + aa_sets, fsets);
		vec3 course = rock_bed(kinds, floor(sets));
		if (s_blend < 0.999) course = mix(rock_bed(kinds, floor(sets) - 1.0), course, s_blend);
		vec3 stone = course;
		float bed_w = 0.52 * (1.0 - smoothstep(0.10, 0.60, aa));
		if (bed_w > 0.001) {
			float b_blend = smoothstep(0.0, 0.09 + aa, at);
			vec3 own_bed = rock_bed(kinds, bed);
			if (b_blend < 0.999) own_bed = mix(rock_bed(kinds, bed - 1.0), own_bed, b_blend);
			stone = mix(course, own_bed, bed_w);
		}
		// The high country is older rock: cold grey, veined with paler stone, its beds folded away.
		vec3 granite = mix(vec3(0.090, 0.092, 0.102), vec3(0.265, 0.250, 0.240), clamp(0.5 * n128.b + 0.5 * n512.r + 0.9 * (n32.r - 0.5), 0.0, 1.0));
		granite = mix(granite, vec3(0.200, 0.130, 0.095), 0.45 * smoothstep(0.52, 0.70, n2k.g * 0.5 + n512.b * 0.5));
		stone = mix(stone, granite, alpine * 0.90);
		stone *= mix(1.0, 0.72 + 0.45 * smoothstep(0.1, 0.5, thin) * (1.0 - smoothstep(0.8, 1.0, thin)), (1.0 - 0.8 * alpine) * (1.0 - smoothstep(0.05, 0.22, aa)));
		stone *= 0.50 + 0.62 * n32.g + 0.38 * n128.g;       // cracks
		// Gullies: water has cut the face into buttresses, dark between them.
		float cut = 1.0 - smoothstep(0.0, 0.11, abs(n128.r * 0.62 + n512.b * 0.38 - 0.5));
		stone *= 1.0 - 0.52 * cut * (1.0 - 0.85 * high);
		// (on a mountain by the streams that shaped it: dark wet clefts, and crests the weather has bared)
		stone *= mix(1.0, 0.66 * (1.0 + 0.42 * gully) * (0.80 + 0.40 * n512.r), high);
		// Bleached by the weather; but from afar a worn hill is half turf, and pale stone alone would burn
		// white under a low sun among dark woods.
		float afar = smoothstep(4.0, 26.0, km);
		stone *= 1.0 + mix(0.45, -0.20, afar) * worn * (1.0 - alpine);
		stone = mix(stone, mix(dot(stone, vec3(0.3, 0.59, 0.11)) * vec3(1.02, 0.98, 0.86), grass, 0.40 * growth), 0.75 * afar * (1.0 - alpine));
		float bright = dot(stone, vec3(0.3, 0.59, 0.11));
		stone *= mix(1.0, 0.150 / max(bright, 0.150) + 0.20 * max(bright - 0.150, 0.0) / max(bright, 0.150), afar * (1.0 - alpine));
		stone *= mix(1.12, 0.62, smoothstep(0.80, 1.0, at) * riser);   // the overhang's own shade
		vec3 scree = mix(stone, soil, 0.45 * (1.0 - 0.8 * alpine)) * (0.72 + 0.55 * n8.b);
		col = mix(col, scree, apron * 0.8);
		col = mix(col, stone, rock);
	}
	// The sea keeps the foot of a cliff black with weed.
	col *= mix(vec3(1.0), vec3(0.34, 0.37, 0.34), max(rock, apron) * (1.0 - smoothstep(0.25, 1.1, above_sea + 0.5 * (n32.r - 0.5))));
	o.rock = rock;
	o.grass *= 1.0 - max(rock, apron);

	// Hoist shared 512 m and 128 m normal samples so woodland canopy and ground relief never sample them twice.
	vec2 s512 = px < 220.0 ? paint_slope_lod(gm + 91.0, 512.0, lod_base - 9.0) : vec2(0.0);
	vec2 s128 = px < 55.0 ? paint_slope_lod(gm, 128.0, lod_base - 7.0) : vec2(0.0);

	// Bushes and stands of trees too far off to stand up on their own, lit from the sun's side.
	vec2 lean = vec2(0.0);
	float woods = 0.0;
	if (km > 0.35) {
		float near_gone = smoothstep(0.35, 1.1, km);
		float open = (1.0 - farm) * (1.0 - rock) * (1.0 - beach) * smoothstep(0.08, 0.5, growth);
		float clump = mix(0.46 * n128.r + 0.30 * n32.r + 0.24 * n512.r, 0.5 + 0.8 * (wood.crowns.r - 0.5), smoothstep(4.0, 16.0, px));
		float need = mix(0.70, 0.27, clamp(1.6 * trees * far_trees + 0.16 * lush + 0.34 * lush * smoothstep(0.10, 0.30, grade) + 0.95 * wet_bank * lush, 0.0, 1.0));   // woods follow the rivers
		// From some 200 km a single wood is a pixel or two, and hard-edged ones would read as camouflage: the
		// woods thin and thicken there, and the country's own shapes carry the picture.
		float soft = smoothstep(12.0, 110.0, px);
		woods = smoothstep(need - 0.12 * soft, need + 0.10 + 0.20 * soft, clump) * open * near_gone;
		// Glades: a few in every wood, grass with a hard edge of trees, which from afar is only a paler, thinner place.
		float thin = smoothstep(6.0, 45.0, px);
		float glade = smoothstep(0.60 - 0.07 * thin, 0.66 + 0.10 * thin, 0.55 * wood.crowns.r + 0.45 * n2k.r) * smoothstep(1.5, 5.0, px) * (1.0 - wet_bank);
		woods *= 1.0 - mix(0.70, 0.42, thin) * glade * (1.0 - 0.8 * soft);
		if (woods > 0.002) {
			// Crowns catch the light over dark between them; whole stands are darker (spruce) or paler
			// (broadleaves) than the next; and a line of shade runs where the ground folds under them.
			// The crowns are finest and lose their contrast first: far off the stands and folds are the wood.
			float grain = mix(1.0, 0.42, smoothstep(3.0, 40.0, px));
			float light = 0.5 + 0.9 * grain * (wood.crowns.b - 0.5) + 1.1 * (wood.crowns.r - 0.5) + 0.7 * (n2k.r - 0.5);
			light = mix(smoothstep(0.18, 0.82, light), 0.5, 0.45 * soft);
			vec3 leaf = mix(vec3(0.013, 0.027, 0.008), vec3(0.054, 0.077, 0.017), light);
			leaf *= mix(1.75, 1.0, smoothstep(5.0, 26.0, km));   // near enough to tell a tree, its sunlit side is what shows
			float spruce = smoothstep(0.42, 0.62, 0.65 * n2k.g + 0.35 * n512.g);
			leaf *= mix(vec3(1.12, 1.03, 0.88), vec3(0.60, 0.78, 0.82), spruce);
			leaf *= 1.0 - 0.38 * smoothstep(0.58, 0.82, wood.crowns.g);
			// From high up a deep layer of blue air lies over the wood, and yellow-green under blue is grey: there the leaf is a truer green.
			leaf *= mix(vec3(1.0), vec3(0.60, 1.12, 0.52), smoothstep(0.002, 0.013, u_camera_altitude));
			leaf = mix(leaf, leaf * vec3(0.62, 0.92, 1.05), 1.0 - smoothstep(2.0, 9.0, warm));
			leaf = mix(leaf, leaf * vec3(1.9, 1.35, 0.95), dry);
			col = mix(col, leaf, woods * 0.94);
			lean = wood.slope * mix(0.85, 0.50, smoothstep(3.0, 40.0, px)) * woods;
		}
	}

	// Snow lies on what is flat and blows off what is not.
	// Summits standing well above the country round them (`rise`, metres) are capped where it is cold enough so high up:
	// by the rule paint_far_land has for them, or their snow would go as the view draws back.
	float cap_t = warm - 6.5e-3 * (rise + 420.0 * (n512.r - 0.5) + 260.0 * (n2k.b - 0.5));
	float capped = smoothstep(-1.0, -9.0, cap_t) * smoothstep(-0.5, 0.7, rise / 1500.0) * alpine;
	// A dry cold wind leaves little of it: it lies in the lee, in streaks, and the ground shows between.
	float swept = max(0.62 * tundra, mix(1.0 - polar, 0.55, high) * (1.0 - smoothstep(240.0, 420.0, rain))) * smoothstep(0.38, 0.54, 0.30 * n2k.g + 0.32 * n512.b + 0.22 * combed.r + 0.16 * n32.g);
	float snow = smoothstep(0.10, 0.55, max(ice, capped) * (1.0 - swept) + 0.22 * (n128.r - 0.5) - mix(0.62, 0.98, high) * smoothstep(0.38, 0.80, crag + 0.5 * (n128.g - 0.5)) * (0.45 + 0.55 * riser) + 0.10 * (n32.r - 0.5) - 0.30 * gully);
	float glassy = 0.0;
	if (snow > 0.001) {
		// Held back, or a low sun would burn it white: what shows is the light on it, gold on blue.
		vec3 drift = mix(vec3(0.135, 0.265, 0.640), vec3(0.235, 0.385, 0.800), smoothstep(0.32, 0.66, combed.g * 0.6 + n128.b * 0.4));
		drift = mix(drift, drift * vec3(0.66, 0.82, 1.0), smoothstep(0.55, 0.30, n512.g * 0.6 + n32.g * 0.4));
		if (polar > 0.01) {
			// The ice sheet: bare blue ice where the wind polishes it, and crevasses across its slopes.
			glassy = polar * smoothstep(0.46, 0.74, 0.6 * n2k.b + 0.3 * n512.b + 0.1 * n128.b);
			drift = mix(drift, mix(vec3(0.030, 0.190, 0.520), vec3(0.085, 0.300, 0.700), n32.r), 0.72 * glassy);
			float lines = (29.0 * gm.x - 13.0 * gm.y) / 4096.0 * 2.0 + 2.6 * textureLod(terrain_noise_tex, gm / 4096.0, 5.0).r + 0.10 * n128.g + 0.03 * n32.r;
			float arc = abs(fract(lines) - 0.5);   // long, side by side, no two alike
			float gape = fract(sin(floor(lines) * 12.9898) * 43758.5453);
			float torn = polar * smoothstep(0.05, 0.12, grade + 0.10 * (n2k.g - 0.5)) * smoothstep(0.46, 0.58, 0.6 * n512.g + 0.4 * n128.b) * smoothstep(0.35, 0.75, gape) * (1.0 - smoothstep(0.10, 0.20, grade));
			float gash = torn * (1.0 - smoothstep(0.05 * torn, 0.05 * torn + 0.012 + 0.015 * px, arc + 0.03 * n8.r)) * (1.0 - smoothstep(3.0, 9.0, px));
			drift = mix(drift, vec3(0.012, 0.130, 0.330), 0.9 * gash);
		}
		col = mix(col, drift, snow * (1.0 - 0.72 * woods));
	}
	o.grass *= 1.0 - snow;
	o.snow = snow;
	pool *= 1.0 - snow * 0.6;
	col = mix(col, mix(vec3(0.030, 0.050, 0.070), vec3(0.150, 0.205, 0.270), polar + (1.0 - polar) * 0.5), pool);

	// Relief too small for the mesh.
	float hard = max(rock, 0.8 * apron) * (1.0 - snow);
	float hill = smoothstep(0.08, 0.32, grade) * (1.0 - 0.6 * snow);
	vec2 slope = s512 * mix(mix(0.16, 0.70, hill), mix(1.35, 0.85, worn), hard)
		+ s128 * mix(mix(0.17, 0.42, hill), mix(1.15, 0.45, worn), hard);
	if (hill > 0.005 && px < 480.0) slope += paint_slope_lod(gm, 1024.0, lod_base - 10.0) * (0.75 * hill);
	if (px < 14.0) slope += paint_slope_lod(gm + 17.0, 32.0, lod_base - 5.0) * mix(0.16, 0.62, hard);
#ifndef NO_ULTRA_CLOSE
	if (px < 3.5) slope += paint_slope_lod(gm, 8.0, lod_base - 3.0) * mix(0.20, 0.40, hard);
	if (px < 0.85) slope += paint_slope_lod(gm + 3.0, 2.0, lod_base - 1.0) * 0.42;
#endif
	float snow_carve = snow * (1.0 - 0.7 * glassy);
	if (snow_carve > 0.005) {
		float lod_carve = log2(max(max(length(dx * vec2(1.0, 0.25)), length(dy * vec2(1.0, 0.25))), 1e-4) * 256.0);
		vec2 carve = vec2(0.0);
		if (px < 20.0) carve += paint_slope_lod(vec2(gm.x, gm.y * 0.25), 32.0, lod_carve - 5.0) * 0.85;
		if (px < 85.0) carve += paint_slope_lod(vec2(gm.x, gm.y * 0.25), 128.0, lod_carve - 7.0) * 0.80;
		slope = mix(slope, slope * 0.35 + carve * vec2(1.0, 0.35), snow_carve);   // the wind's own carving
	}
	o.bump = slope * mix(1.0, 0.85, snow) * (1.0 - mix(0.50, 0.78, hot) * dry * (1.0 - hard)) * (1.0 - pool) + lean + domes * (1.0 - snow);
	float stepped = steep * (1.0 - snow) * (1.0 - smoothstep(0.25, 0.8, aa));
	if (stepped > 0.001) {
		vec3 face = normalize(mix(up, downhill, 0.94));
		vec3 ledge = normalize(mix(base_n, up, 0.55));
		o.normal_ws = normalize(mix(base_n, mix(ledge, face, riser), stepped * mix(0.55, 0.22, worn)));
	} else {
		o.normal_ws = base_n;
	}
	// A sea of sand: long dunes, a slow windward side and a steep lee, their crests wandering.
	float sea = dry * hot * wild * smoothstep(0.47, 0.60, 0.65 * n2k.r + 0.35 * n512.b + 0.35 * (kinds.k0.z + kinds.k0.w)) * (1.0 - rock) * (1.0 - beach) * (1.0 - smoothstep(0.10, 0.30, grade));
	if (sea > 0.01) {
		float march = (13.0 * gm.x + 29.0 * gm.y) / 4096.0 + 3.0 * textureLod(terrain_noise_tex, gm / 4096.0, 5.0).g + 1.1 * textureLod(terrain_noise_tex, gm / 2048.0 + 0.37, 5.0).r + 0.06 * n128.r;
		float wide = max(fwidth(march), px / 280.0);
		float at_dune = fract(march);
		float lee = smoothstep(0.66 - wide, 0.70 + wide, at_dune) * (1.0 - smoothstep(0.94 - wide, 1.0, at_dune));
		// Each crest rises and dies away along its length: no dune runs on for ever.
		float along = textureLod(terrain_noise_tex, gm / 2048.0 + 0.71, 4.0).b;
		float high = smoothstep(0.40, 0.60, along) * (0.45 + 0.8 * n512.g) * sea * (1.0 - smoothstep(0.15, 0.5, wide));
		o.bump = mix(o.bump, o.bump * 0.35, sea);
		o.bump += vec2(0.41, 0.91) * mix(-0.10, 0.27, lee) * high;
		col = mix(col, mix(vec3(0.225, 0.146, 0.086), vec3(0.355, 0.240, 0.145), mix(smoothstep(0.1, 0.66, at_dune), 0.5, smoothstep(0.12, 0.45, wide))) * (0.92 + 0.16 * n32.r), 0.8 * sea);
		col *= 1.0 - 0.14 * lee * high;
	}
#ifndef NO_ULTRA_CLOSE
	// Wind draws ripples on open sand.
	float loose = dry * hot * (1.0 - pebbly) * (1.0 - rock) * bare * (1.0 - smoothstep(0.10, 0.50, px));
	if (loose > 0.01) {
		float wave = cos((gm.x * 0.42 + gm.y * 0.91) * 6.2831853 / 1.8 + 13.0 * n128.r + 6.0 * n32.r + 1.4 * n8.r);
		loose *= smoothstep(0.36, 0.56, n128.b * 0.5 + n512.g * 0.5);   // some of it lies smooth
		o.bump += vec2(0.42, 0.91) * wave * 0.26 * loose;
		col *= 1.0 + 0.15 * wave * loose;
	}
	// And drifts it into low ridges, seen from higher up.
	float drifted = dry * hot * (1.0 - rock) * bare * (1.0 - smoothstep(0.6, 2.4, px)) * (1.0 - pebbly);
	if (drifted > 0.01) {
		float swell = (gm.x * 0.42 + gm.y * 0.91) * 6.2831853 / 9.0 + 7.0 * n128.r + 6.0 * n32.g + 2.5 * n8.r;
		float ridge = cos(swell);
		o.bump += vec2(0.42, 0.91) * ridge * 0.16 * drifted;
		col *= 1.0 + 0.13 * ridge * drifted;
	}
#endif
	// Through kilometres of air the greens lose their brightness.
	float off = smoothstep(9.0, 60.0, km) * (1.0 - snow);
	col = mix(col, dot(col, vec3(0.3, 0.59, 0.11)) * vec3(1.02, 0.99, 0.74), 0.46 * off) * (1.0 + 0.12 * off);
	o.colour = col;
	o.rough = mix(mix(mix(0.92, 0.80, rock), 0.62, snow), 0.16, max(pool, glassy * snow * 0.8));
	return o;
}
