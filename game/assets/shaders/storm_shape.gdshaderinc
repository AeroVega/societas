// The inside of a storm: how its cloud, rain, height and lightning lie about its middle. ONE source for both
// sides of the game: the cloud shaders include it, and so does the simulation (sim/core/src/climate/
// storm_shape.h), so what is drawn from orbit is what falls on the ground. Keep to what both languages read:
// float, vec2, vec4, .x .y .z .w one at a time, plain functions, no swizzles, no textures, no uniforms.
//
// `p` is the place in the storm's own frame, in its radii: y toward the pole, x so that the storm turns
// anticlockwise in the frame (a front's cold side trails toward -x, its warm front reaches toward +x).
// storm_frame() makes it from east and north. `turned`: how far the bands have come round. `shape`: 0 to 1,
// what makes one storm unlike the next. `strength`: 0 to 1.
// Returns cloud (for Kind::Dust the dust), rain, height of the top, lightning, each 0 to 1.

vec2 storm_frame(float east, float north, float spin, float pole) {
	return vec2(east * (spin * pole < 0.0 ? -1.0 : 1.0), north * pole);
}

float storm_hash(float n) {
	return fract(sin(n * 12.9898 + 4.137) * 43758.5453);
}

// A warm-core storm: a clear eye once it is strong, the wall, a lopsided shield of high cloud, one long feeder
// band and shorter ones between, broken along their length.
vec4 storm_cyclone(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float th = atan(p.y, p.x);
	float rim = 1.0 - smoothstep(0.66, 1.0, r);
	float eye_r = 0.050 + 0.026 * shape;
	float eye = smoothstep(0.48, 0.68, strength) * (1.0 - smoothstep(eye_r * 0.7, eye_r * 1.3, r));
	float heavy = shape * 17.0 - turned * 0.2;          // the side the storm leans to
	float lop = 0.5 + 0.5 * cos(th - heavy);
	// Bands wind inward the way the storm turns.
	float wind = th + (1.7 + 1.0 * shape) * log(max(r, 0.02)) - turned;
	float dx = p.x - 0.07 * cos(heavy);
	float dy = p.y - 0.07 * sin(heavy);
	float off = sqrt(dx * dx + dy * dy) + 0.055 * sin(wind * 2.0 + shape * 6.28) + 0.03 * sin(wind * 5.0 + 2.0);
	float shield = 1.0 - smoothstep(0.12 + 0.11 * strength, 0.30 + 0.16 * strength, off);
	float feeder = 0.5 + 0.5 * cos(wind + shape * 6.28);
	float fine = 0.5 + 0.5 * cos(3.0 * wind + 1.7 + 3.0 * shape);
	float torn = 0.5 + 0.5 * sin(13.0 * r + 2.0 * th + shape * 41.0);
	float bands = smoothstep(0.44, 0.84, 0.58 * feeder + 0.30 * fine + 0.12 * torn + 0.10 * lop)
			* smoothstep(0.09, 0.26, r) * rim;
	float wall = smoothstep(eye_r * 0.8, eye_r * 1.3, r) * (1.0 - smoothstep(0.13, 0.22, r));
	float core = max(shield, wall * smoothstep(0.3, 0.7, strength));
	float cloud = max(core, bands * (0.50 + 0.45 * strength)) * (1.0 - eye);
	float rain = max(wall, max(0.45 * shield, 0.70 * bands)) * (1.0 - eye);
	float top = max(core * (0.85 + 0.15 * wall), 0.55 * bands) * (1.0 - eye);
	float bolts = max(0.55 * wall, bands * smoothstep(0.25, 0.6, r));
	return vec4(cloud, rain, top, bolts);
}

// A low of the middle latitudes, the comma seen from above: a head hooked round the low's middle, a broad
// shield ahead of the warm front, a long cold front that trails toward the equator, and a slot of dry air
// drawn in behind it.
vec4 storm_front(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float rim = 1.0 - smoothstep(0.66, 1.0, r);
	float bend = 0.50 + 0.32 * shape;
	float line = p.x - (0.28 - bend * p.y * p.y);          // ahead of the cold front above 0
	float along = 1.0 - smoothstep(-0.02, 0.18, p.y);
	float wide = 0.075 + 0.05 * clamp(1.0 + p.y * 1.6, 0.0, 1.0) * smoothstep(-0.9, -0.1, p.y);
	float cold = exp(-(line * line) / (wide * wide)) * along;
	float ahead = (1.0 - smoothstep(0.05, 0.34, line)) * smoothstep(0.0, 0.08, line) * along * 0.35;
	float warm_y = p.y - (0.07 - 0.28 * (p.x - 0.28));     // poleward of the warm front above 0
	float warm = smoothstep(-0.07, 0.07, warm_y) * (1.0 - smoothstep(0.20, 0.55, warm_y)) * smoothstep(-0.05, 0.28, p.x);
	// The head: a band that leaves the warm front, goes over the low and curls down behind it.
	float hy = p.y - 0.07;
	float hr = sqrt(p.x * p.x + hy * hy);
	float u = atan(hy, p.x) - 0.1;
	if (u < -1.2) u += 6.2832;
	float ring = 0.34 - 0.050 * u;
	float thick = 0.17 - 0.022 * u;
	float head = exp(-((hr - ring) * (hr - ring)) / max(thick * thick, 0.001)) * smoothstep(-0.4, 0.5, u)
			* (1.0 - smoothstep(3.3, 4.6, u));
	float sx = (p.x + 0.04) / 0.24;
	float sy = (p.y + 0.22) / 0.24;
	float dry = exp(-(sx * sx + sy * sy)) * (1.0 - smoothstep(-wide * 1.2, -wide * 0.2, line));
	float open = (1.0 - 0.92 * dry) * rim;
	float cloud = max(max(cold, ahead), max(warm * 0.9, head)) * open;
	float rain = max(max(cold, 0.45 * ahead), max(warm * 0.50, head * 0.55)) * open;
	float top = max(cold * 0.95, max(warm * 0.65, head * 0.8)) * open;
	return vec4(cloud, rain, top, cold * open * smoothstep(0.55, 0.9, strength));
}

// Thunderstorms standing together: a few towers under one spreading anvil.
vec4 storm_thunder(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float towers = 0.0;
	for (int i = 0; i < 5; i++) {
		float k = float(i) + shape * 37.0;
		float a = storm_hash(k) * 6.2832;
		float far = 0.12 + 0.44 * storm_hash(k + 11.0);
		float wide = 0.11 + 0.15 * storm_hash(k + 23.0);
		float dx = p.x - far * cos(a) * 1.25;
		float dy = p.y - far * sin(a) * 0.80;
		towers = max(towers, exp(-(dx * dx + dy * dy) / (wide * wide)));
	}
	float th = atan(p.y, p.x);
	float anvil = 1.0 - smoothstep(0.30, 0.92, r + 0.13 * sin(th * 3.0 + shape * 20.0) + 0.07 * sin(th * 5.0 + shape * 51.0));
	float cloud = max(0.80 * anvil, towers);
	return vec4(cloud, max(smoothstep(0.35, 0.85, towers), 0.15 * anvil), max(towers, 0.70 * anvil), smoothstep(0.40, 0.90, towers));
}

// A broad rain low: thick cloud in great patches.
vec4 storm_monsoon(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float th = atan(p.y, p.x);
	float rim = 1.0 - smoothstep(0.40, 1.0, r + 0.14 * sin(th * 2.0 + shape * 6.28) + 0.08 * sin(th * 5.0 + shape * 17.0));
	float patch_ = 0.5 + 0.5 * sin(p.x * 7.0 + shape * 9.0 + 1.6 * sin(p.y * 5.0 - turned)) * sin(p.y * 8.0 - shape * 5.0 + 1.3 * sin(p.x * 4.0));
	float cloud = rim * (0.62 + 0.38 * patch_);
	return vec4(cloud, rim * (0.25 + 0.75 * patch_ * patch_), cloud * 0.8, rim * smoothstep(0.75, 0.98, patch_) * 0.6);
}

// A wall of dust: a bowed front, thickest at its leading edge (+x, the way it moves).
vec4 storm_dust(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float line = p.x - (0.45 - 0.55 * p.y * p.y);
	float wall = (1.0 - smoothstep(-0.02, 0.05, line)) * smoothstep(-1.1, -0.05, line);
	return vec4(wall * (1.0 - smoothstep(0.65, 1.0, r)), 0.0, 0.25 * wall, 0.0);
}

vec4 storm_shape(int kind, vec2 p, float turned, float shape, float strength) {
	if (kind == 0) return storm_cyclone(p, turned, shape, strength);
	if (kind == 1) return storm_front(p, turned, shape, strength);
	if (kind == 2) return storm_thunder(p, turned, shape, strength);
	if (kind == 3 || kind == 5) return storm_monsoon(p, turned, shape, strength);   // 5: rain a player called for
	if (kind == 6) return vec4(0.0, 0.0, 0.0, 0.0);                                  // 6: a sky a player cleared
	return storm_dust(p, turned, shape, strength);
}

// How far the storm keeps the ordinary sky's own cloud away, so that an eye and a dry slot are clear and
// the storm's own shape is what is read there. Toward its edge the ordinary cloud comes back.
float storm_clears(int kind, vec2 p, float strength) {
	float r = length(p);
	if (kind == 0) return (1.0 - smoothstep(0.30, 1.05, r)) * strength;
	if (kind == 1) {
		float sx = (p.x + 0.04) / 0.30;
		float sy = (p.y + 0.22) / 0.30;
		return max(exp(-(sx * sx + sy * sy)), 0.6 * (1.0 - smoothstep(0.35, 0.95, r))) * strength;
	}
	if (kind == 5) return (1.0 - smoothstep(0.60, 1.0, r)) * strength * 0.5;
	if (kind == 6) return (1.0 - smoothstep(0.70, 1.0, r)) * strength;
	return 0.0;
}
