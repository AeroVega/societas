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
};

#ifdef PLAIN_GROUND
// The Low preset (region_plain.gdshader): the river as it was drawn before A
// Richer Landscape, with no banks, churn or fringe.
RiverSurface river_surface(vec2 km, float aa, float above_sea, float land, float slope) {
	RiverSurface river;
	river.coverage = 0.0;
	river.wet = 0.0;
	river.colour = vec3(0.0);
	river.bank = 0.0;
	ivec2 cell = ivec2(floor(km / river_cell_km)) - river_grid_origin;
	if (any(lessThan(cell, ivec2(0))) || any(greaterThanEqual(cell, textureSize(river_grid, 0)))) {
		return river;
	}
	vec2 range = texelFetch(river_grid, cell, 0).rg;
	int count = int(range.y);
	if (count <= 0) {
		return river;
	}
	float best = 1e9;
	float width = 1.0;
	float along = 0.0;
	vec2 state = vec2(0.0);
	for (int i = 0; i < count; i++) {
		int index = int(texelFetch(river_segments, river_texel(int(range.x) + i), 0).r);
		vec4 bounds = texelFetch(river_segments, river_texel(index), 0);
		vec4 style = texelFetch(river_segments, river_texel(index + 1), 0);
		vec2 axis = bounds.zw - bounds.xy;
		float t = clamp(dot(km - bounds.xy, axis) / max(dot(axis, axis), 1e-6), 0.0, 1.0);
		float d = length(km - (bounds.xy + t * axis)) - style.x;
		if (d < best && d <= aa) {
			vec2 reach = texelFetch(river_reach_data, river_texel(int(style.y)), 0).rg;
			if (reach.y > 0.0) {
				best = d;
				width = style.x;
				state = reach;
				along = style.z + t * style.w;
			}
		}
	}
	if (best > aa) {
		return river;
	}
	float kind = state.y;
	float coast = smoothstep(-32.0, 25.0, above_sea);
	river.coverage = (1.0 - smoothstep(-aa, aa, best)) * coast;
	float bank = clamp(1.0 + best / width, 0.0, 1.0);
	river.coverage *= mix(1.0 - smoothstep(0.26, 1.0, bank), 1.0, land);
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
	float downstream = along - river_flow_time * (kind == 2.0 ? 0.25 : 0.08);
	float whitewater = sin(downstream * 48.0 + sin(bank * 6.5) * 0.75);
	float flash = smoothstep(0.65, 0.95, sin(downstream * 36.0 + bank * 11.0));
	float lane = 1.0 - smoothstep(0.015, 0.075, abs(bank - 0.29 - sin(along * 10.0) * 0.06));
	float foam = flash * lane * (kind == 4.0 ? 0.035 : 0.22);
	if (kind == 2.0) {
		foam = smoothstep(0.80, 1.0, whitewater) * (1.0 - smoothstep(0.42, 0.82, bank)) * 0.78;
	}
	float wave_ripple = sin(dot(km, vec2(4.4, 2.3)) + sin(km.y * 2.8) * 0.7 - river_flow_time * 4.8);
	float ripple_detail = 1.0 - smoothstep(0.06, 0.24, aa);
	river.colour = mix(water * (1.0 + wave_ripple * 0.07 * ripple_detail), vec3(0.74, 0.85, 0.80), foam * interior * ripple_detail);
	return river;
}
#else
// `slope` is the ground's slope (m per km): where it is steep the water runs
// white. Saturated turquoise at the margins, deeper blue in the channel.
RiverSurface river_surface(vec2 km, float aa, float above_sea, float land, float slope) {
	RiverSurface river;
	river.coverage = 0.0;
	river.wet = 0.0;
	river.colour = vec3(0.0);
	river.bank = 0.0;
	ivec2 cell = ivec2(floor(km / river_cell_km)) - river_grid_origin;
	if (any(lessThan(cell, ivec2(0))) || any(greaterThanEqual(cell, textureSize(river_grid, 0)))) {
		return river;
	}
	vec2 range = texelFetch(river_grid, cell, 0).rg;
	int count = int(range.y);
	if (count <= 0) {
		return river;
	}
	float best = 1e9;
	float width = 1.0;
	float along = 0.0;
	vec2 state = vec2(0.0);
	for (int i = 0; i < count; i++) {
		int index = int(texelFetch(river_segments, river_texel(int(range.x) + i), 0).r);
		vec4 bounds = texelFetch(river_segments, river_texel(index), 0);
		vec4 style = texelFetch(river_segments, river_texel(index + 1), 0);
		vec2 axis = bounds.zw - bounds.xy;
		float t = clamp(dot(km - bounds.xy, axis) / max(dot(axis, axis), 1e-6), 0.0, 1.0);
		float d = length(km - (bounds.xy + t * axis)) - style.x;
		if (d < best && d <= aa + 0.2 + 0.6 * style.x) {
			vec2 reach = texelFetch(river_reach_data, river_texel(int(style.y)), 0).rg;
			if (reach.y > 0.0) {
				best = d;
				width = style.x;
				state = reach;
				along = style.z + t * style.w;
			}
		}
	}
	if (best > 1e8) {
		return river;
	}
	// The bank: a band of wet ground and stones either side, a little more
	// than half the river's half width.
	float coast = smoothstep(-32.0, 25.0, above_sea);
	float bank_w = 0.2 + 0.6 * width;
	river.bank = (1.0 - smoothstep(bank_w * 0.6, bank_w, best)) * coast * land;
	if (best > aa) {
		return river;
	}
	float kind = state.y;
	river.coverage = (1.0 - smoothstep(-aa, aa, best)) * coast;
	float bank = clamp(1.0 + best / width, 0.0, 1.0);
	river.coverage *= mix(1.0 - smoothstep(0.26, 1.0, bank), 1.0, land);
	vec3 silt = vec3(0.29, 0.28, 0.17);
	river.wet = 1.0;
	// Reach colours and cross-channel ripples soften at shared endpoints.
	// A common position-based ripple still runs through the join.
	float interior = smoothstep(0.0, 0.19, min(along, 1.0 - along));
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
	float downstream = along - river_flow_time * (kind == 2.0 ? 0.25 : 0.08);
	// White water where the reach runs fast: the sim's rapids, or steep ground.
	float fast = max(float(kind == 2.0), smoothstep(8.0, 18.0, slope) * float(kind != 4.0));
	float flash = smoothstep(0.65, 0.95, sin(downstream * 36.0 + bank * 11.0));
	float lane = 1.0 - smoothstep(0.015, 0.075, abs(bank - 0.29 - sin(along * 10.0) * 0.06));
	float foam = flash * lane * (kind == 4.0 ? 0.035 : 0.22);
	// Broken white water on fast reaches: churning streaks drawn out along
	// the flow (along the reach, across the channel), drifting downstream.
	vec2 churn = vec2(downstream * 9.0, bank * 0.8 + along * 0.37);
	float n = texture(terrain_noise_tex, churn).b * 0.6 + texture(terrain_noise_tex, churn * vec2(2.3, 3.1) + 0.37).b * 0.4;  // planet_surface.gdshaderinc
	if (kind == 2.0) {
		// The rapids' bands, broken into streaks by the churn and faint where
		// the ground is flat.
		float whitewater = sin(downstream * 48.0 + sin(bank * 6.5) * 0.75);
		foam = smoothstep(0.80, 1.0, whitewater) * (1.0 - smoothstep(0.42, 0.82, bank)) * 0.6
			* smoothstep(0.40, 0.62, n) * mix(0.25, 1.0, smoothstep(4.0, 12.0, slope));
	}
	float white = smoothstep(0.66 - 0.16 * fast, 0.80 - 0.08 * fast, n) * (1.0 - smoothstep(0.70, 1.0, bank) * 0.5);
	foam = max(foam, white * fast);
	// A broken white fringe where the water meets the stones of its banks.
	float fringe = smoothstep(0.80, 0.97, bank) * smoothstep(0.30, 0.62, n) * float(kind != 4.0);
	foam = max(foam, fringe * mix(0.55, 0.85, fast));
	float wave_ripple = sin(dot(km, vec2(4.4, 2.3)) + sin(km.y * 2.8) * 0.7 - river_flow_time * 4.8);
	float ripple_detail = 1.0 - smoothstep(0.06, 0.24, aa);
	// Broken lines of light along the current. World-space shoals stay put as water passes.
	float shoal = texture(terrain_noise_tex, km * 0.074).b;
	float eddy = sin(downstream * 68.0 + bank * 18.0 + n * 9.0 + shoal * 7.0);
	float thread = smoothstep(0.78, 0.99, eddy) * smoothstep(0.42, 0.68, n);
	water *= mix(0.89, 1.14, smoothstep(0.29, 0.74, shoal));
	water += vec3(0.02, 0.063, 0.06) * smoothstep(0.38, 0.65, n) * interior;
	foam = max(foam, thread * (kind == 4.0 ? 0.06 : 0.54) * ripple_detail);
	float edge = smoothstep(0.74, 0.97, bank) * smoothstep(0.34, 0.73, shoal);
	foam = max(foam * interior, edge * 0.78);
	river.colour = mix(water * (1.0 + wave_ripple * 0.12 * ripple_detail), vec3(0.78, 0.92, 0.93), foam * mix(0.4, 1.0, ripple_detail));
	return river;
}
#endif
