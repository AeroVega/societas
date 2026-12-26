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

// A warm-core storm: a clear eye once it is strong, the wall, a shield of high cloud, and trailing bands.
vec4 storm_cyclone(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float th = atan(p.y, p.x);
	float rim = 1.0 - smoothstep(0.72, 1.0, r);
	float eye_r = 0.035 + 0.02 * shape;
	float eye = smoothstep(0.55, 0.85, strength) * (1.0 - smoothstep(eye_r * 0.75, eye_r * 1.35, r));
	float shield = 1.0 - smoothstep(0.16 + 0.10 * strength, 0.42 + 0.10 * strength, r + 0.05 * sin(th * 2.0 + shape * 6.28 - turned * 0.5));
	// Bands wind inward the way the storm turns: 2 arms, and a finer pair between them.
	float wind = th + (3.1 + 1.4 * shape) * log(max(r, 0.02)) - turned;
	float arms = 0.5 + 0.5 * cos(2.0 * wind + shape * 6.28);
	float fine = 0.5 + 0.5 * cos(5.0 * wind + 1.7 + 3.0 * shape);
	float bands = smoothstep(0.42, 0.86, 0.72 * arms + 0.28 * fine) * smoothstep(0.10, 0.30, r) * rim;
	float wall = smoothstep(eye_r * 0.9, eye_r * 1.6, r) * (1.0 - smoothstep(0.10, 0.17, r));
	float cloud = max(shield, bands * (0.55 + 0.45 * strength)) * (1.0 - eye);
	float rain = max(wall, max(0.45 * shield, 0.70 * bands)) * (1.0 - eye);
	float top = max(shield, 0.55 * bands) * (1.0 - eye);
	float bolts = max(0.55 * wall, bands * smoothstep(0.25, 0.6, r));
	return vec4(cloud, rain, top, bolts);
}

// A low of the middle latitudes: a hooked head, a warm front's broad shield ahead and a narrow cold front
// that trails toward the equator, with dry air drawn in behind it.
vec4 storm_front(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float rim = 1.0 - smoothstep(0.70, 1.0, r);
	float bend = 0.62 + 0.30 * shape;
	float line = p.x - (0.30 - bend * p.y * p.y);          // ahead of the cold front above 0
	float along = 1.0 - smoothstep(0.02, 0.16, p.y);
	float cold = exp(-(line * line) / 0.0050) * along;
	float ahead = (1.0 - smoothstep(0.0, 0.30, line)) * smoothstep(-0.05, 0.03, line) * along * 0.55;
	float warm_y = p.y - (0.06 - 0.32 * (p.x - 0.28));     // poleward of the warm front above 0
	float warm = smoothstep(-0.03, 0.05, warm_y) * (1.0 - smoothstep(0.18, 0.50, warm_y)) * smoothstep(0.05, 0.28, p.x);
	float th = atan(p.y, p.x);
	float hook = th + 1.9 * log(max(r, 0.03)) + 0.9;
	float head = smoothstep(0.10, 0.75, cos(hook)) * (1.0 - smoothstep(0.34, 0.52, r)) * strength;
	float cloud = max(max(cold, ahead), max(warm * 0.85, head)) * rim;
	float rain = max(max(cold, 0.45 * ahead), max(warm * 0.50, head * 0.55)) * rim;
	float top = max(cold, max(warm * 0.6, head * 0.7)) * rim;
	return vec4(cloud, rain, top, cold * rim * smoothstep(0.55, 0.9, strength));
}

// Thunderstorms standing together: a few towers under one spreading anvil.
vec4 storm_thunder(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float towers = 0.0;
	for (int i = 0; i < 5; i++) {
		float k = float(i) + shape * 37.0;
		float a = storm_hash(k) * 6.2832;
		float far = 0.12 + 0.42 * storm_hash(k + 11.0);
		float wide = 0.13 + 0.12 * storm_hash(k + 23.0);
		float dx = p.x - far * cos(a);
		float dy = p.y - far * sin(a);
		towers = max(towers, exp(-(dx * dx + dy * dy) / (wide * wide)));
	}
	float anvil = 1.0 - smoothstep(0.38, 0.95, r + 0.10 * sin(atan(p.y, p.x) * 3.0 + shape * 20.0));
	float cloud = max(0.80 * anvil, towers);
	return vec4(cloud, max(smoothstep(0.35, 0.85, towers), 0.15 * anvil), max(towers, 0.75 * anvil), smoothstep(0.40, 0.90, towers));
}

// A broad rain low: thick cloud in great patches.
vec4 storm_monsoon(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float th = atan(p.y, p.x);
	float rim = 1.0 - smoothstep(0.45, 1.0, r + 0.12 * sin(th * 2.0 + shape * 6.28) + 0.06 * sin(th * 5.0 + shape * 17.0));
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

// How far the storm keeps the ordinary sky's own cloud away, so that an eye and a dry slot are clear.
float storm_clears(int kind, vec2 p, float strength) {
	float r = length(p);
	if (kind == 0) return (1.0 - smoothstep(0.80, 1.12, r)) * strength;
	if (kind == 1) return (1.0 - smoothstep(0.70, 1.05, r)) * strength * 0.85;
	if (kind == 5) return (1.0 - smoothstep(0.60, 1.0, r)) * strength * 0.5;
	if (kind == 6) return (1.0 - smoothstep(0.70, 1.0, r)) * strength;
	return 0.0;
}
