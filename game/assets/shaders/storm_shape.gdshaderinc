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

// A warm-core storm: a small ragged eye once it is strong, the wall, a lopsided shield of high cloud, a long
// feeder band and shorter ones, broken along their length. `shape` sets how tightly it winds, how wide its
// shield is and which side it leans to.
// (Without its eye: the sky draws the eye itself, at its true width, which these radii do not tell it.)
vec4 storm_cyclone_body(vec2 p, float turned, float shape, float strength, float eye_r) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float th = atan(p.y, p.x);
	float rim = 1.0 - smoothstep(0.66, 1.0, r);
	float h1 = storm_hash(shape * 31.0 + 1.0);
	float h2 = storm_hash(shape * 53.0 + 2.0);
	float h3 = storm_hash(shape * 71.0 + 3.0);
	float heavy = shape * 17.0 - turned * 0.2;          // the side the storm leans to
	float lop = 0.5 + 0.5 * cos(th - heavy);
	// Bands wind inward the way the storm turns.
	float wind = th + (1.4 + 1.5 * h1) * log(max(r, 0.02)) - turned;
	float lean = 0.05 + 0.13 * h3 * (1.25 - strength);
	float dx = p.x - lean * cos(heavy);
	float dy = p.y - lean * sin(heavy);
	// (The wobble dies out in the middle, where the spiral winds too tight to carry it.)
	float off = sqrt(dx * dx + dy * dy)
			+ (0.055 * sin(wind * 2.0 + shape * 6.28) + 0.03 * sin(wind * 5.0 + 2.0)) * smoothstep(0.04, 0.22, r);
	float broad = 0.70 + 0.65 * h2;
	float shield = 1.0 - smoothstep((0.11 + 0.11 * strength) * broad, (0.28 + 0.17 * strength) * broad, off);
	float feeder = 0.5 + 0.5 * cos(wind + shape * 6.28);
	float second = 0.5 + 0.5 * cos(2.0 * wind + 9.0 * h3);
	float fine = 0.5 + 0.5 * cos(3.0 * wind + 1.7 + 3.0 * shape);
	float torn = 0.5 + 0.5 * sin(13.0 * r + 2.0 * th + shape * 41.0);
	float bands = smoothstep(0.42, 0.86, mix(0.62 * feeder, 0.55 * second, h2 * 0.8) + 0.26 * fine + 0.12 * torn + 0.10 * lop)
			* smoothstep(0.08, 0.24, r) * rim;
	// One side of a storm is always the poorer: its arms are never a pair.
	bands *= 1.0 - (0.45 + 0.40 * h3) * (0.5 + 0.5 * cos(th + 2.5 * r - shape * 29.0 + turned * 0.15));
	float wall = smoothstep(eye_r * 0.8, eye_r * 1.4, r) * (1.0 - smoothstep(0.11, 0.21, r));
	float core = max(shield, wall * smoothstep(0.3, 0.7, strength));
	float cloud = max(core, bands * (0.45 + 0.50 * strength));
	float rain = max(wall, max(0.45 * shield, 0.70 * bands));
	float top = max(core * (0.85 + 0.15 * wall), 0.55 * bands);
	float bolts = max(0.55 * wall, bands * smoothstep(0.25, 0.6, r));
	return vec4(cloud, rain, top, bolts);
}

vec4 storm_cyclone(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	float th = atan(p.y, p.x);
	float eye_r = 0.022 + 0.012 * shape;
	float ragged_r = r * (1.0 + 0.08 * sin(th * 2.0 + shape * 19.0 - turned) + 0.05 * sin(th * 5.0 + shape * 43.0));
	float eye = smoothstep(0.48, 0.68, strength) * (1.0 - smoothstep(eye_r * 0.72, eye_r * 1.28, ragged_r));
	vec4 f = storm_cyclone_body(p, turned, shape, strength, eye_r);
	return vec4(f.x * (1.0 - eye), f.y * (1.0 - eye), f.z * (1.0 - eye), f.w);
}

// The dry air drawn in behind a middle-latitude low: a tongue reaching in from behind the cold front toward the
// low's middle, wide open at its far end so that it never reads as a hole.
float storm_dry_slot(vec2 p, float shape) {
	float h1 = storm_hash(shape * 31.0 + 1.0);
	float h2 = storm_hash(shape * 53.0 + 2.0);
	float line = p.x - (0.20 + 0.12 * h2 - (0.35 + 0.50 * h1) * p.y * p.y);
	float ux = p.x + 0.02;
	float uy = p.y + 0.04;
	float out_ = -0.62 * ux - 0.78 * uy;                 // back along the tongue, away from the low
	float side = 0.78 * ux - 0.62 * uy;
	float width = 0.07 + 0.05 * h2 + 0.34 * clamp(out_, 0.0, 1.0);
	float tongue = (1.0 - smoothstep(0.45, 1.20, abs(side) / width)) * smoothstep(0.02, 0.26, out_)
			* (1.0 - smoothstep(0.95, 1.40, out_));
	return tongue * (1.0 - smoothstep(-0.10, -0.01, line));
}

// A low of the middle latitudes, the comma seen from above: a thick head curled round the low's middle, a broad
// layered shield ahead of the warm front, a cold front band trailing toward the equator with a sharp rear edge
// and a loose leading one, and the dry slot behind it.
vec4 storm_front(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float rim = 1.0 - smoothstep(0.72, 1.0, r);
	float h1 = storm_hash(shape * 31.0 + 1.0);
	float h2 = storm_hash(shape * 53.0 + 2.0);
	float h3 = storm_hash(shape * 71.0 + 3.0);
	float line = p.x - (0.20 + 0.12 * h2 - (0.35 + 0.50 * h1) * p.y * p.y);      // ahead of the cold front above 0
	float along = 1.0 - smoothstep(-0.02, 0.22, p.y);
	float wide = (0.115 + 0.065 * h2) * (0.28 + 0.87 * smoothstep(-0.95, -0.15, p.y));
	float cold = smoothstep(-wide * 0.75, -wide * 0.35, line) * (1.0 - smoothstep(wide * 0.3, wide * 1.8, line))
			* along * smoothstep(-0.99, -0.52 + 0.20 * h3, p.y);
	// The shield: the warm air sliding up ahead of the low, thinning toward the east.
	float wx = (p.x - 0.24) / (0.46 + 0.16 * h1);
	float wy = (p.y - 0.17 - 0.08 * h3 + 0.20 * (p.x - 0.24)) / (0.30 + 0.14 * h2);
	float behind = (1.0 - smoothstep(-wide, 0.0, line)) * (1.0 - smoothstep(0.02, 0.22, p.y));
	float shield = (1.0 - smoothstep(0.55, 1.35, wx * wx + wy * wy)) * (1.0 - behind);
	// The head: leaves the shield, goes over the low and curls down behind it.
	float hy = p.y - 0.08;
	float hr = sqrt(p.x * p.x + hy * hy);
	float u = atan(hy, p.x) - 0.1;
	if (u < -1.2) u += 6.2832;
	float ring = 0.27 + 0.10 * h3 - 0.042 * u;
	float thick = 0.19 + 0.08 * h1 - 0.024 * u;
	float head = exp(-((hr - ring) * (hr - ring)) / max(thick * thick, 0.001)) * smoothstep(-0.4, 0.4, u)
			* (1.0 - smoothstep(2.2 + 0.9 * strength, 3.2 + 0.9 * strength, u));
	// (Cloud over the low itself: a bare ring would leave a round hole there.)
	head = max(head, 0.80 * (1.0 - smoothstep(0.10, 0.36, hr)));
	float open = (1.0 - 0.97 * storm_dry_slot(p, shape)) * rim;
	float cloud = max(max(cold, shield * 0.92), head) * open;
	float rain = max(cold, max(shield * 0.50, head * 0.55)) * open;
	float top = max(cold * 0.92, max(shield * 0.66, head * 0.88)) * open;
	return vec4(cloud, rain, top, cold * open * smoothstep(0.55, 0.9, strength));
}

// Thunderstorms standing together: round towers of different sizes, their anvils run into one another.
vec4 storm_thunder(vec2 p, float turned, float shape, float strength) {
	float r = length(p);
	if (r >= 1.0) return vec4(0.0, 0.0, 0.0, 0.0);
	float towers = 0.0;
	float anvil = 0.0;
	for (int i = 0; i < 5; i++) {
		float k = float(i) + shape * 37.0;
		float a = storm_hash(k) * 6.2832;
		float far = 0.06 + 0.38 * storm_hash(k + 11.0);
		float size = storm_hash(k + 23.0);
		float wide = 0.13 + 0.22 * size * size;
		float dx = p.x - far * cos(a);
		float dy = p.y - far * sin(a);
		float d = sqrt(dx * dx + dy * dy) / wide;
		towers = max(towers, (1.0 - smoothstep(0.45, 1.05, d)) * (0.75 + 0.25 * size));
		anvil = max(anvil, 1.0 - smoothstep(0.95, 1.75, d));
	}
	anvil = anvil * (1.0 - smoothstep(0.75, 1.0, r));
	float cloud = max(0.78 * anvil, towers);
	return vec4(cloud, max(smoothstep(0.35, 0.85, towers), 0.15 * anvil), max(towers, 0.68 * anvil), smoothstep(0.40, 0.90, towers));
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
	if (kind == 1) return storm_dry_slot(p, 0.5) * strength;    // (the sky shader draws each storm's own slot)
	if (kind == 5) return (1.0 - smoothstep(0.60, 1.0, r)) * strength * 0.5;
	if (kind == 6) return (1.0 - smoothstep(0.70, 1.0, r)) * strength;
	return 0.0;
}
