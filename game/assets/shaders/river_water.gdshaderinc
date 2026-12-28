// The regional surface and RiverMask query the same reach capsules.
uniform bool rivers_on = false;
uniform sampler2D river_grid : filter_nearest, repeat_disable;
uniform sampler2D river_segments : filter_nearest, repeat_disable;
uniform sampler2D river_reach_data : filter_nearest, repeat_disable;
uniform ivec2 river_grid_origin;
uniform vec3 river_up;
uniform vec3 river_east;
uniform vec3 river_north;
uniform float river_cell_km = 12.0;
uniform float river_flow_time;

ivec2 river_texel(int index) {
	return ivec2(index % 512, index / 512);
}

vec2 river_local(vec3 up) {
	vec2 tangent = vec2(dot(up, river_east), dot(up, river_north));
	float horizontal = length(tangent);
	return tangent * (atan(horizontal, dot(up, river_up)) * radius_m / (1000.0 * max(horizontal, 1e-8)));
}

struct RiverSurface {
	float coverage;
	float wet;
	vec3 colour;
	float bank;      // A Richer Landscape: 0 to 1 on the wet, stony band along both banks
	float reflection; // rippled margin of the channel under the trees
	vec2 margin_m;   // signed distance to bank (negative in water), half-width
	float fringe;    // aerial tree cover, including crowns overhanging the channel
	float churn;     // white water above and below a waterfall
	// Where it runs into standing water, the painter of that water colours the river's last stretch too, and
	// the water it sends out: one surface, with no line where the two meet.
	float meet;      // how far its water has become the sea's or the lake's, 0 to 1
	float open;      // how much of its channel, or past the mouth of what it sends out, is here
	float channel;   // the same, of the channel alone and not what lies past it
	bool to_lake;
	float depth_m;
	float silt;
};

// Rivers are drawn at their true width (a few metres to a kilometre). `aa` is
// the ground's half-pixel footprint in km. A river narrower than a pixel or two
// is widened to a cartographic line about 2 px across, so the map still reads
// from far out; the quadrature sum hands over to the true width as the camera
// descends, with no step.
const float RIVER_LINE_KM = 0.9;   // the grid lists a reach in the cells this far round it (kShaderPadKm), with its banks
float river_drawn_half(float widest, float radius_change, float t, float aa) {
	// The bounds use the larger endpoint. The signed change runs downstream.
	float true_half = widest - max(radius_change, 0.0) + t * radius_change;
	// The line weighs more for a bigger river (about 1 px for a stream, 5 px for a great river), so
	// a river seen from high up grows from its springs to its mouth as it does on the ground.
	float line = min(aa * (0.55 + 0.80 * clamp(log2(true_half / 0.022), 0.0, 3.0)), RIVER_LINE_KM);
	return sqrt(true_half * true_half + line * line);
}

// From hundreds of kilometres up only the great ones show, and the rest fade: thinned instead, they broke into dashes.
float river_seen(float drawn_half, float aa) {
	return mix(1.0, smoothstep(0.75, 1.7, drawn_half / aa), smoothstep(0.08, 0.34, aa));
}

// The wet, stony band either side of the water: a few metres on a stream, a
// third of the channel on a big river.
float river_bank_width(float drawn_half) {
	return 0.003 + 0.45 * drawn_half;
}

// Distance (km) along the reach and the reach's length, from a segment's data.
vec2 river_stream_km(vec4 bounds, vec4 style, float t) {
	float seg_km = length(bounds.zw - bounds.xy);
	float reach_km = seg_km / max(style.w, 1e-6);
	return vec2((style.z + t * style.w) * reach_km, reach_km);
}

RiverSurface dry_ground() {
	RiverSurface river;
	river.coverage = 0.0;
	river.wet = 0.0;
	river.colour = vec3(0.0);
	river.bank = 0.0;
	river.fringe = 0.0;
	river.churn = 0.0;
	river.reflection = 0.0;
	river.margin_m = vec2(0.0);
	river.meet = 0.0;
	river.open = 0.0;
	river.channel = 0.0;
	river.to_lake = false;
	river.depth_m = 0.0;
	river.silt = 0.0;
	return river;
}

// The river's last stretch and the way out past its mouth. `best` and `width` as the search below found them.
void river_meeting(vec4 style, float t, vec2 km, float best, float width, float aa, inout RiverSurface river) {
	if (style.x == 0.0) return;
	vec4 ends = texelFetch(river_segments, river_texel(int(abs(style.x) + 0.5)), 0);
	float meet = mix(ends.x, ends.y, t);
	float beyond = mix(ends.z, ends.w, t);
	float n = texture(terrain_noise_tex, km * 0.61).r * 0.6 + texture(terrain_noise_tex, km * 2.7).b * 0.4 - 0.5;
	// The two waters mix in tongues, not along a line.
	river.meet = smoothstep(0.0, 1.0, meet + 5.0 * n * meet * (1.0 - meet));
	float r = max(1.0 + best / width, 0.0);
	river.open = beyond <= 0.0 ? 1.0 - smoothstep(-aa, aa, best)
		: (1.0 - smoothstep(mix(0.85, 0.0, sqrt(min(1.6 * beyond, 1.0))), 1.0, r + 1.6 * n * beyond)) * (1.0 - smoothstep(0.0, 1.0, beyond + 0.9 * n * beyond));
	river.channel = (1.0 - smoothstep(-aa, aa, best)) * (1.0 - smoothstep(0.32, 0.45, beyond));
	river.to_lake = style.x < 0.0;
	river.margin_m = vec2(best, width) * 1000.0;
	river.depth_m = clamp(1.4 + 13.0 * width, 1.6, 6.0) * (1.0 - 0.72 * r * r * r * r);
	river.silt = 0.12 + 0.52 * smoothstep(0.015, 0.12, width);
}

#ifdef PLAIN_GROUND
// The Low preset (region_plain.gdshader): the river as it was drawn before A
// Richer Landscape, with no banks, churn or fringe.
RiverSurface river_surface(vec2 km, float aa, float above_sea, float land, float slope, float valley_w) {
	RiverSurface river = dry_ground();
	ivec2 cell = ivec2(floor(km / river_cell_km)) - river_grid_origin;
	if (any(lessThan(cell, ivec2(0))) || any(greaterThanEqual(cell, textureSize(river_grid, 0)))) {
		return river;
	}
	vec3 range = texelFetch(river_grid, cell, 0).rgb;
	int count = int(range.y);
	if (count <= 0) {
		return river;
	}
	int list_base = int(range.x);
	float cell_max_r = range.z + 6.2 * aa + 0.002;
	float best = 1e9;
	float width = 1.0;
	int best_seg = -1;
	vec4 best_bounds = vec4(0.0);
	float best_t = 0.0;
	vec2 state = vec2(0.0);
	for (int i = 0; i < count; i++) {
		int ebase = list_base + i * 2;
		vec4 bounds = texelFetch(river_segments, river_texel(ebase), 0);
		vec2 seg_lo = min(bounds.xy, bounds.zw) - cell_max_r;
		vec2 seg_hi = max(bounds.xy, bounds.zw) + cell_max_r;
		if (km.x < seg_lo.x || km.x > seg_hi.x || km.y < seg_lo.y || km.y > seg_hi.y) continue;
		vec2 axis = bounds.zw - bounds.xy;
		float t = clamp(dot(km - bounds.xy, axis) / max(dot(axis, axis), 1e-6), 0.0, 1.0);
		vec2 delta = km - (bounds.xy + t * axis);
		float d2 = dot(delta, delta);
		if (d2 > cell_max_r * cell_max_r) continue;
		vec4 meta = texelFetch(river_segments, river_texel(ebase + 1), 0);
		float max_r = meta.x + 6.2 * aa + 0.002;
		if (d2 > max_r * max_r) continue;
		float drawn = river_drawn_half(meta.x, meta.y, t, aa);
		float lim = min(best, aa) + drawn;
		if (lim <= 0.0 || d2 > lim * lim) continue;
		float d = sqrt(d2) - drawn;
		if (d < best && d <= aa) {
			vec2 reach = texelFetch(river_reach_data, river_texel(int(meta.z)), 0).rg;
			if (reach.y > 0.0) {
				best = d;
				width = drawn;
				state = reach;
				best_seg = int(meta.w);
				best_bounds = bounds;
				best_t = t;
			}
		}
	}
	if (best_seg < 0 || best > aa) {
		return river;
	}
	vec4 win_style = texelFetch(river_segments, river_texel(best_seg), 0);
	float along = win_style.y + best_t * win_style.z;
	float stream = river_stream_km(best_bounds, vec4(0.0, win_style.x, win_style.y, win_style.z), best_t).x;
	float kind = state.y;
	float coast = smoothstep(-6.0, -1.0, above_sea);   // a river runs on into the shallows at its mouth
	river.coverage = (1.0 - smoothstep(-aa, aa, best)) * coast * river_seen(width, aa);
	river_meeting(win_style, best_t, km, best, width, aa, river);
	float bank = clamp(1.0 + best / width, 0.0, 1.0);
	river.coverage *= mix(1.0 - smoothstep(0.26, 1.0, bank), 1.0, land);
	if (river.meet > 0.0) river.coverage = min(river.coverage, river.channel);
	vec3 silt = vec3(0.29, 0.28, 0.17);
	river.wet = 1.0;
	// Reach colours and cross-channel ripples soften at shared endpoints.
	// A common position-based ripple still runs through the join.
	float interior = smoothstep(0.0, 0.19, min(along, 1.0 - along));
	vec3 water = vec3(0.045, 0.155, 0.24);
	vec3 reach_water = water;
	if (kind == 1.0) {
		reach_water = vec3(0.16, 0.33, 0.275);
	} else if (kind == 2.0) {
		reach_water = vec3(0.12, 0.30, 0.36);
	} else if (kind == 4.0) {
		reach_water = vec3(0.057, 0.18, 0.22);
	}
	if (kind != 4.0) {
		reach_water = mix(reach_water, vec3(0.48, 0.39, 0.27), clamp((state.x - 1.35) * 0.55, 0.0, 0.7));
	}
	water = mix(water, reach_water, interior);
	water *= mix(1.12, 0.72, smoothstep(0.32, 0.98, bank));
	water = mix(water, silt, smoothstep(0.76, 1.0, bank) * 0.66 * land);
	float downstream = stream * 5.2 - river_flow_time * (kind == 2.0 ? 0.25 : 0.08);
	float whitewater = sin(downstream * 48.0 + sin(bank * 6.5) * 0.75);
	float flash = smoothstep(0.65, 0.95, sin(downstream * 36.0 + bank * 11.0));
	float lane = 1.0 - smoothstep(0.015, 0.075, abs(bank - 0.29 - sin(stream * 52.0) * 0.06));
	float foam = flash * lane * (kind == 4.0 ? 0.035 : 0.22);
	if (kind == 2.0) {
		foam = smoothstep(0.80, 1.0, whitewater) * (1.0 - smoothstep(0.42, 0.82, bank)) * 0.78;
	}
	float wave_ripple = sin(dot(km, vec2(110.0, 58.0)) + sin(km.y * 70.0) * 0.7 - river_flow_time * 4.8);
	float ripple_detail = 1.0 - smoothstep(0.03, 0.15, aa / max(width, 1e-4));
	river.colour = mix(water * (1.0 + wave_ripple * 0.07 * ripple_detail), vec3(0.74, 0.85, 0.80), foam * interior * ripple_detail);
	return river;
}
#else
// `slope` is the ground's slope (m per km): where it is steep the water runs
// white. Saturated turquoise at the margins, deeper blue in the channel.
RiverSurface river_surface(vec2 km, float aa, float above_sea, float land, float slope, float valley_w) {
	RiverSurface river = dry_ground();
	float belt = (aerial_detail && valley_w > 0.001) ? 0.22 : 0.0;
	ivec2 cell = ivec2(floor(km / river_cell_km)) - river_grid_origin;
	if (any(lessThan(cell, ivec2(0))) || any(greaterThanEqual(cell, textureSize(river_grid, 0)))) {
		return river;
	}
	vec3 range = texelFetch(river_grid, cell, 0).rgb;
	int count = int(range.y);
	if (count <= 0) {
		return river;
	}
	int list_base = int(range.x);
	float cell_belt = min(belt, (range.z + 2.0 * aa) * 4.2);
	float cell_max_r = 1.45 * range.z + 8.4 * aa + 0.005 + cell_belt;
	float best = 1e9;
	float width = 1.0;
	int best_seg = -1;
	vec4 best_bounds = vec4(0.0);
	float best_t = 0.0;
	vec2 state = vec2(0.0);
	for (int i = 0; i < count; i++) {
		int ebase = list_base + i * 2;
		vec4 bounds = texelFetch(river_segments, river_texel(ebase), 0);
		vec2 seg_lo = min(bounds.xy, bounds.zw) - cell_max_r;
		vec2 seg_hi = max(bounds.xy, bounds.zw) + cell_max_r;
		if (km.x < seg_lo.x || km.x > seg_hi.x || km.y < seg_lo.y || km.y > seg_hi.y) continue;
		vec2 axis = bounds.zw - bounds.xy;
		float t = clamp(dot(km - bounds.xy, axis) / max(dot(axis, axis), 1e-6), 0.0, 1.0);
		vec2 delta = km - (bounds.xy + t * axis);
		float d2 = dot(delta, delta);
		if (d2 > cell_max_r * cell_max_r) continue;
		vec4 meta = texelFetch(river_segments, river_texel(ebase + 1), 0);
		float seg_belt = min(belt, (meta.x + 2.0 * aa) * 4.2);
		float max_r = 1.45 * meta.x + 8.4 * aa + 0.005 + seg_belt;
		if (d2 > max_r * max_r) continue;
		float drawn = river_drawn_half(meta.x, meta.y, t, aa);
		float max_d = aa + river_bank_width(drawn) + min(belt, drawn * 4.2) + 3.6 * smoothstep(0.004, 0.02, aa) * aa;
		float lim = min(best, max_d) + drawn;
		if (lim <= 0.0 || d2 > lim * lim) continue;
		float d = sqrt(d2) - drawn;
		if (d < best && d <= max_d) {
			vec2 reach = texelFetch(river_reach_data, river_texel(int(meta.z)), 0).rg;
			if (reach.y > 0.0) {
				best = d;
				width = drawn;
				state = reach;
				best_seg = int(meta.w);
				best_bounds = bounds;
				best_t = t;
			}
		}
	}
	if (best_seg < 0) {
		return river;
	}
	vec4 win_style = texelFetch(river_segments, river_texel(best_seg), 0);
	float along = win_style.y + best_t * win_style.z;
	vec2 sk = river_stream_km(best_bounds, vec4(0.0, win_style.x, win_style.y, win_style.z), best_t);
	float stream = sk.x;
	float reach_km = sk.y;
	// The bank: a band of wet ground and stones either side, a little more
	// than half the river's half width.
	float coast = smoothstep(-6.0, -1.0, above_sea);   // a river runs on into the shallows at its mouth
	river.margin_m = vec2(best, width) * 1000.0;
	float bank_w = river_bank_width(width);
	river.bank = (1.0 - smoothstep(bank_w * 0.6, bank_w, best)) * coast * land * river_seen(width, aa);
	if (belt > 0.0) {
		// The channel and the strip of wet ground stay at their true widths.
		// A broken gallery of trees can spread farther out onto the floodplain.
		vec3 grove = texture(terrain_noise_tex, km * 0.68).rgb;
		float spread = min(belt, width * 4.2) * smoothstep(0.32, 0.72, grove.r);
		// At close range resolve individual crowns instead of projecting a
		// whole clump out over the water. Never cover a narrow channel.
		float crown = mix(0.004, 0.016, smoothstep(0.001, 0.005, aa));
		float overhang = min(width * 0.32, crown) * smoothstep(0.32, 0.65, grove.b);
		river.fringe = (1.0 - smoothstep(0.25 * spread, bank_w + spread, best))
			* smoothstep(-overhang - aa, aa - overhang, best) * coast * land;
	}
	if (best > aa) {
		return river;
	}
	float kind = state.y;
	// Patterns that run in metres fade out before they alias: waves about 60 m long, streaks
	// and bands 20 to 30 m, and all of them on a river only a few pixels across.
	float narrow = 1.0 - smoothstep(0.03, 0.15, aa / max(width, 1e-4));
	float wave_detail = (1.0 - smoothstep(0.004, 0.012, aa)) * narrow;
	float fine_detail = (1.0 - smoothstep(0.0015, 0.005, aa)) * narrow;
	river.coverage = (1.0 - smoothstep(-aa, aa, best)) * coast * river_seen(width, aa);
	river_meeting(win_style, best_t, km, best, width, aa, river);
	float bank = clamp(1.0 + best / width, 0.0, 1.0);
	river.coverage *= mix(1.0 - smoothstep(0.26, 1.0, bank), 1.0, land);
	if (river.meet > 0.0) river.coverage = min(river.coverage, river.channel);
	vec3 silt = vec3(0.29, 0.28, 0.17);
	river.wet = 1.0;
	// Reach colours and cross-channel ripples soften at shared endpoints.
	// A common position-based ripple still runs through the join.
	float interior = smoothstep(0.0, 1.0, min(stream, reach_km - stream) / min(0.19 * reach_km, 40.0 * width));
	vec3 water = mix(vec3(0.025, 0.16, 0.29), vec3(0.072, 0.36, 0.37), smoothstep(0.40, 0.96, bank));
	vec3 reach_water = water;
	if (kind == 1.0) {
		reach_water = mix(water, vec3(0.10, 0.46, 0.44), 0.6);
	} else if (kind == 2.0) {
		reach_water = water * vec3(1.15, 1.12, 1.05);
	} else if (kind == 4.0) {
		reach_water = vec3(0.025, 0.16, 0.34);
	}
	if (kind != 4.0) {
		reach_water = mix(reach_water, vec3(0.48, 0.39, 0.27), clamp((state.x - 1.35) * 0.55, 0.0, 0.7));
	}
	water = mix(water, reach_water, interior);
	water = mix(water, silt, smoothstep(0.90, 1.0, bank) * 0.20 * land);
	// Streaks and bands run in metres along the channel (not in fractions of a
	// reach, which would stretch them across tens of kilometres).
	float downstream = stream * 5.2 - river_flow_time * (kind == 2.0 ? 0.25 : 0.08);
	float along_s = stream * 5.2;
	// White water where the reach runs fast: the sim's rapids, or steep ground.
	float fast = max(float(kind == 2.0), smoothstep(8.0, 18.0, slope) * float(kind != 4.0));
	float flash = smoothstep(0.65, 0.95, sin(downstream * 36.0 + bank * 11.0)) * fine_detail;
	float lane = 1.0 - smoothstep(0.015, 0.075, abs(bank - 0.29 - sin(along_s * 10.0) * 0.06));
	float foam = flash * lane * (kind == 4.0 ? 0.035 : 0.22);
	// Broken white water on fast reaches: churning streaks drawn out along
	// the flow (along the reach, across the channel), drifting downstream.
	// Streaks about 50 m long and 25 m across, on any size of river.
	vec2 churn = vec2(downstream * 4.8, bank * width * 40.0 + along_s * 0.37);
	float n = texture(terrain_noise_tex, churn).b * 0.6 + texture(terrain_noise_tex, churn * vec2(2.3, 3.1) + 0.37).b * 0.4;  // planet_surface.gdshaderinc
	if (kind == 2.0) {
		// The rapids' bands, broken into streaks by the churn and faint where
		// the ground is flat.
		float whitewater = sin(downstream * 48.0 + sin(bank * 6.5) * 0.75);
		foam = smoothstep(0.80, 1.0, whitewater) * mix(0.35, 1.0, fine_detail) * (1.0 - smoothstep(0.42, 0.82, bank)) * 0.6
			* smoothstep(0.40, 0.62, n) * mix(0.25, 1.0, smoothstep(4.0, 12.0, slope));
	}
	float white = smoothstep(0.66 - 0.16 * fast, 0.80 - 0.08 * fast, n) * (1.0 - smoothstep(0.70, 1.0, bank) * 0.5);
	foam = max(foam, white * fast);
	// A broken white fringe where the water meets the stones of its banks.
	float fringe = smoothstep(0.80, 0.97, bank) * smoothstep(0.30, 0.62, n) * float(kind != 4.0);
	foam = max(foam, fringe * mix(0.55, 0.85, fast));
	float wave_ripple = sin(dot(km, vec2(110.0, 58.0)) + sin(km.y * 70.0) * 0.7 - river_flow_time * 4.8);
	float ripple_detail = wave_detail;
	// Broken lines of light along the current. World-space shoals stay put as water passes.
	float shoal = texture(terrain_noise_tex, km * 2.6).b;
	float eddy = sin(downstream * 68.0 + bank * 18.0 + n * 9.0 + shoal * 7.0);
	float thread = smoothstep(0.78, 0.99, eddy) * smoothstep(0.42, 0.68, n);
	water *= mix(0.89, 1.14, smoothstep(0.29, 0.74, shoal));
	water += vec3(0.02, 0.063, 0.06) * smoothstep(0.38, 0.65, n) * interior;
	foam = max(foam, thread * (kind == 4.0 ? 0.06 : 0.54) * fine_detail);
	// It races to the lip of a waterfall, and the pool at its foot boils and carries the foam away.
	if (win_style.w >= 0.0) {
		float past = stream - win_style.w;
		float boil = past < 0.0 ? 0.55 * smoothstep(-0.10, 0.0, past) : max(exp(-past / 0.34), 0.0);
		// Foam that rides down with the water, drawn out along it: two sets, each let go again as it has gone its way.
		vec2 way = (best_bounds.zw - best_bounds.xy) / max(length(best_bounds.zw - best_bounds.xy), 1e-6);
		float torn = 0.0;
		for (int j = 0; j < 2; j++) {
			float beat = river_flow_time * 0.28 + 0.5 * float(j);
			vec2 at = km - way * 0.075 * fract(beat) + vec2(0.137, 0.271) * floor(beat);
			float strands = 0.0;
			for (int k = 0; k < 5 && boil > 0.02; k++) {
				vec2 q = at + way * (float(k) - 2.0) * 0.0085;
				strands += 0.14 * texture(terrain_noise_tex, q * 13.0).b + 0.06 * texture(terrain_noise_tex, q * 41.0).g;
			}
			torn += (0.5 + 2.1 * (strands - 0.5) + 0.7 * (texture(terrain_noise_tex, at * 3.1).r - 0.5)) * (1.0 - abs(2.0 * fract(beat) - 1.0));
		}
		river.churn = smoothstep(0.02, 0.3, boil) * smoothstep(0.52 - 0.50 * boil, 0.92 - 0.42 * boil, torn);
		foam = max(foam, 1.6 * boil * smoothstep(0.52 - 0.34 * boil, 0.72 - 0.20 * boil, n));
		fast = max(fast, boil);
	}
	float edge = smoothstep(0.74, 0.97, bank) * smoothstep(0.34, 0.73, shoal);
	foam = max(foam * interior, edge * 0.78);
	river.reflection = smoothstep(0.40, 0.98, bank + 0.21 * (n - 0.5) + 0.08 * wave_ripple);
	float sand = smoothstep(0.65 + 0.19 * n, 1.0, bank);
	water = mix(water * vec3(0.78, 0.86, 0.90), vec3(0.21, 0.30, 0.22), sand * 0.74);
	foam *= mix(0.24, 0.89, fast) * (0.28 + 0.72 * n);
	river.colour = mix(water * (1.0 + wave_ripple * 0.12 * ripple_detail), vec3(0.78, 0.92, 0.93), foam * mix(0.4, 1.0, ripple_detail));
	return river;
}
#endif
