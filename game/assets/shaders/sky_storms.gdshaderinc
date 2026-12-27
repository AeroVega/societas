// The planet's storms on the cloud shell (clouds.gdshader). `weather_view.gd` hands them over as plain
// fields, so that a volumetric renderer can read the same:
// - storm_rows: one storm a row, the 20 floats of SimCore.weather_frame as five RGBA texels;
// - storm_index: for each patch of the planet (equirectangular, INDEX_W x INDEX_H) up to 8 rows that may
//   reach it (8 bits each, row + 1; two texels side by side), so a place reads only the storms over it;
// - stroke_at / stroke_size: the lightning strokes alight now.
// storm_shape.gdshaderinc says how cloud, height and lightning lie inside a storm; the noise here gives it
// its grain: spiral streaks, torn edges, outflow and bubbling towers, carried round without winding up.

#include "res://assets/shaders/storm_shape.gdshaderinc"

uniform sampler2D storm_rows : filter_nearest, repeat_disable;
uniform sampler2D storm_index : filter_nearest, repeat_disable;
uniform int storm_count = 0;
const int INDEX_W = 128;
const int INDEX_H = 64;

const int STROKES = 24;
uniform vec4 stroke_at[STROKES];    // xyz the place (unit), w how bright now
uniform vec4 stroke_size[STROKES];  // x the glow's radius (radians), y what makes its shape
uniform int stroke_count = 0;

struct Sky {
	float cloud;      // how much thick cloud stands here, 0 to 1
	float top;        // and how high, 0 to 1
	float deep;       // how thick it is (greyer underneath, brighter by day)
	float thin;       // high cirrus, seen through
	float dust;
	float dust_tone;
	float clear;      // how far the ordinary cloud is kept away
	float shade_top;  // the height of the cloud toward the sun
	float shade;      // and how much of it there is
	float bolt;       // how much lightning this part of a storm can show
	float power;      // and how much its storm has of it now
	vec3 twist;       // how the air here is turned about a cyclone, for the ordinary cloud's grain
	float bump;       // the convective grain's slope toward the sun: -1 away, 1 turned to it
	float lump;       // and its height, 0 to 1
};

// Smooth billows (r) and cells (g) from the clouds' volume.
vec2 sky_noise(vec3 p) {
	return textureLod(cloud_volume, p, 0.0).rg;
}

// A flat place in a storm, laid slantwise through the volume so that its repeating cube never shows as a lattice.
vec3 slant(vec2 q, float z) {
	return vec3(q.x + q.y * 0.19, q.y - q.x * 0.23, z + q.x * 0.41 + q.y * 0.31);
}

// What the noise of a storm reads at a place in it: `streak` (long filaments), `lump` (billows) and `grain`
// (cells), each about 0 to 1 round a mean of a half. Cyclones and fronts have theirs in spiral or along-front
// coordinates so that the filaments follow the bands. `drift_on` is the phase (0 to 1) of one of the two copies
// that are blended, so nothing winds up.
vec3 storm_grain(int kind, vec2 p, float turned, float shape, float radius, vec2 heading, float phase, float fine) {
	float r = length(p);
	float seed = shape * 7.31;
	if (kind == 0) {
		float th = atan(p.y, p.x);
		float spin = (phase - 0.5) * 1.2 / (0.22 + r);
		float u = th + 1.9 * log(max(r, 0.035)) - turned - spin;
		vec3 q = vec3(cos(u) * 0.55, sin(u) * 0.55, r * 1.7 + seed);
		vec2 a = sky_noise(q);
		vec2 b = fine > 0.0 ? sky_noise(q * 2.9 + vec3(0.31, 0.67, 0.13)) : vec2(0.5);
		float v = th - turned - (phase - 0.5) * 2.2 / (0.2 + r);
		float lump = sky_noise(vec3(cos(v) * r, sin(v) * r, 0.2) * 2.4 + vec3(seed)).r;
		// (The spiral coordinates crowd to a point in the middle: the billows take over there.)
		return vec3(mix(lump, a.r + (b.r - 0.5) * 0.6 * fine, smoothstep(0.03, 0.17, r)), lump, mix(0.5, b.g, fine));
	}
	if (kind == 1) {
		float bend = 0.50 + 0.32 * shape;
		float line = p.x - (0.28 - bend * p.y * p.y);
		float hy = p.y - 0.07;
		float hr = length(vec2(p.x, hy));
		float a = atan(hy, p.x) + 1.8 * log(max(hr, 0.04)) - (phase - 0.5) * 0.7;
		// Behind and ahead of the low the grain lies along the cold front, round its middle it curls.
		float curl = (1.0 - smoothstep(0.25, 0.55, hr)) * smoothstep(-0.2, 0.05, hy + 0.1);
		vec2 alongline = sky_noise(vec3(line * 2.6, p.y * 0.62 + (phase - 0.5) * 0.16, seed));
		vec2 round_low = sky_noise(vec3(cos(a) * 0.45, sin(a) * 0.45, hr * 2.2 + seed));
		vec2 base = mix(alongline, round_low, curl);
		vec2 b = sky_noise(vec3((p + heading * phase * 0.1) * 3.4, seed + 0.37));
		return vec3(base.r + (b.r - 0.5) * 0.45, b.r, mix(0.5, b.g, fine));
	}
	// The others: bubbling cells and broad masses in the storm's own plane, carried the way it goes, stretched
	// along the anvil's or the dust's outflow.
	vec2 side = vec2(-heading.y, heading.x);
	vec2 q = vec2(dot(p, heading) * 0.55 - (phase - 0.5) * 0.25, dot(p, side)) * (0.8 + radius * 14.0);
	if (kind == 4) {
		q = vec2(p.x * 2.4 - (phase - 0.5) * 0.7, p.y * 0.9) * (0.8 + radius * 14.0);
	}
	float boil = flow_time * drift * (kind == 2 ? 0.004 : 0.0016);
	vec2 a = sky_noise(vec3(q * 0.62, seed + boil));
	vec2 bent = p * (0.45 + radius * 9.0) + vec2(a.r - 0.4, a.g - 0.5) * 0.7 + vec2(phase * 0.05);
	vec2 b = sky_noise(slant(bent, seed + 0.5 + boil * 2.0));
	return vec3(a.r, b.r, mix(0.5, b.g, fine));
}

// Every storm that reaches `up`. `toward`: a short step toward the sun along the surface (radians, a tangent
// vector), for heights and shadows. `ph`, `w`: the two drifting copies and their blend. `px`: a pixel's size
// (radians), so that grain finer than it is left out.
Sky storms_at(vec3 up, vec3 toward, vec2 ph, float w, float px, float detail) {
	Sky s = Sky(0.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.0, 0.0, 0.0, 0.0, 0.0, vec3(0.0), 0.0, 0.5);
	if (storm_count == 0) return s;
	float lon = atan(-up.z, up.x);
	float lat = asin(clamp(up.y, -1.0, 1.0));
	ivec2 cell = ivec2(int((lon / 6.2831853 + 0.5) * float(INDEX_W)) % INDEX_W,
			clamp(int((lat / 3.14159265 + 0.5) * float(INDEX_H)), 0, INDEX_H - 1));
	for (int slot = 0; slot < 8; slot++) {
		vec4 four = texelFetch(storm_index, ivec2(cell.x * 2 + slot / 4, cell.y), 0);
		int row = int(four[slot % 4] * 255.0 + 0.5) - 1;
		if (row < 0) break;
		vec4 place = texelFetch(storm_rows, ivec2(0, row), 0);    // the middle, and the radius (radians)
		vec4 turn = texelFetch(storm_rows, ivec2(1, row), 0);     // kind, spin, the pole's side, turned
		vec3 at = place.xyz;
		float radius = place.w;
		float cosd = dot(up, at);
		vec3 off = up - at * cosd;
		float l = length(off);
		float far = atan(l, cosd);
		int kind = int(turn.x + 0.5);
		float r = far / radius;
		if (r >= 1.65) continue;
		vec4 force = texelFetch(storm_rows, ivec2(2, row), 0);    // strength, top, lightning, rain
		vec4 way = texelFetch(storm_rows, ivec2(3, row), 0);      // the way it goes, its shape
		float strength = force.x;
		float present = smoothstep(0.0, 0.45, strength);
		if (present <= 0.0) continue;
		vec3 east = normalize(vec3(at.z, 0.0, -at.x) + vec3(1e-6, 0.0, 0.0));
		vec3 north = cross(at, east);
		vec2 flat_at = l > 1e-6 ? vec2(dot(off, east), dot(off, north)) * (r / l) : vec2(0.0);
		vec2 head = vec2(dot(way.xyz, east), dot(way.xyz, north));
		vec2 sunward = vec2(dot(toward, east), dot(toward, north)) / radius;
		if (kind == 4) {  // the dust's frame faces the way it goes
			flat_at = vec2(dot(flat_at, head), -flat_at.x * head.y + flat_at.y * head.x);
			sunward = vec2(dot(sunward, head), -sunward.x * head.y + sunward.y * head.x);
			head = vec2(1.0, 0.0);
		}
		float pole = kind == 4 ? 1.0 : turn.z;
		vec2 p = storm_frame(flat_at.x, flat_at.y, turn.y, pole);
		sunward = storm_frame(sunward.x, sunward.y, turn.y, pole);
		head = storm_frame(head.x, head.y, turn.y, pole);
		float cleared = storm_clears(kind, p, strength);
		s.clear = max(s.clear, cleared);
		if (kind == 6) continue;
		if (kind == 0) {
			// The ordinary cloud round a cyclone is drawn into its turning.
			float swirl = 1.0 - smoothstep(0.1, 1.55, r);
			float angle = swirl * swirl * 1.3 * present * (turn.y * turn.z < 0.0 ? 1.0 : -1.0) * turn.z;
			vec3 across = cross(at, off);
			s.twist += off * (cos(angle) - 1.0) + across * sin(angle);
		}

		// The grain is left out where it is finer than a few pixels.
		float fine = detail * (1.0 - smoothstep(0.012, 0.04, px / radius));
		vec3 g0 = storm_grain(kind, p, turn.w, way.w, radius, head, ph.x, fine);
		vec3 g1 = storm_grain(kind, p, turn.w, way.w, radius, head, ph.y, fine);
		vec3 g = mix(g0, g1, w);
		// Blending two copies flattens the noise: stretch it back.
		g = (g - 0.5) * (1.0 + 0.55 * (1.0 - abs(2.0 * w - 1.0))) + 0.5;
		float streak = g.x;
		float lump = g.y;
		float grain = g.z;

		// Convective grain: cells carried round with the storm, boiling slowly, lit on the side toward the sun.
		// Coarse cells from orbit, a finer set joining them close in.
		float cells_wide = detail * (1.0 - smoothstep(0.0009, 0.0028, px));
		float lumpy = 0.5;
		float bumpy = 0.0;
		if (cells_wide > 0.0) {
			// (The volume holds about eight cells across its side.)
			float turn_by = kind == 0 ? (turn.w * 0.6 + (mix(ph.x, ph.y, w) - 0.5) * 0.0) : 0.0;
			vec2 q2 = vec2(p.x * cos(turn_by) + p.y * sin(turn_by), p.y * cos(turn_by) - p.x * sin(turn_by)) * radius;
			vec2 s2 = vec2(sunward.x * cos(turn_by) + sunward.y * sin(turn_by), sunward.y * cos(turn_by) - sunward.x * sin(turn_by)) * radius;
			float z = way.w * 5.0 + flow_time * drift * (kind == 2 ? 0.006 : 0.002);
			// (Pushed about by the billows, so no two cells are alike.)
			float big = sky_noise(slant(q2 * 6.3 + 0.4, z * 0.7)).r;
			float big2 = sky_noise(slant(q2.yx * 9.7 + 0.8, z * 0.5)).r;
			vec2 crook = q2 + vec2(big - 0.4, big2 - 0.4) * 0.045;
			float c0 = sky_noise(slant(crook * 15.0, z)).g;
			float c1 = sky_noise(slant((crook + s2 * 0.45) * 15.0, z)).g;
			lumpy = c0 * 0.65 + big * 0.55 - 0.1;
			bumpy = (c0 - c1) * 2.6;
			float close_in = 1.0 - smoothstep(0.00008, 0.00022, px);
			if (close_in > 0.0) {
				vec2 finer = crook + (vec2(c0, big) - 0.5) * 0.02;
				float f0 = sky_noise(slant(finer * 41.0, z * 2.0)).g;
				float f1 = sky_noise(slant((finer + s2 * 0.12) * 41.0, z * 2.0)).g;
				lumpy += (f0 - 0.52) * 0.55 * close_in;
				bumpy += (f0 - f1) * 2.0 * close_in;
			}
			// Closer still (the climb through the shell), a finer set again.
			float nearest = 1.0 - smoothstep(0.000025, 0.00007, px);
			if (nearest > 0.0) {
				vec2 finest = crook + (vec2(c0, big2) - 0.5) * 0.008;
				float n0 = sky_noise(slant(finest * 137.0, z * 3.0)).g;
				float n1 = sky_noise(slant((finest + s2 * 0.04) * 137.0, z * 3.0)).g;
				lumpy += (n0 - 0.52) * 0.45 * nearest;
				bumpy += (n0 - n1) * 1.6 * nearest;
			}
			lumpy = mix(0.5, lumpy, cells_wide);
			bumpy *= cells_wide;
		}

		// Torn edges: the place is pushed about before the shape is read.
		float ragged = kind == 0 ? 0.16 + 0.84 * smoothstep(0.08, 0.45, r) : 1.0;
		vec2 push = vec2(streak - 0.5, lump - 0.5) * (kind == 2 ? 0.22 : kind == 4 ? 0.07 : 0.17) * ragged;
		push += vec2(grain - 0.5, 0.5 - grain) * 0.05 * ragged;
		vec2 pw = p + push;
		vec4 f = storm_shape(kind, pw, turn.w, way.w, strength);

		if (kind == 4) {
			// A wall of dust: thick along its leading edge, rolling, with a shadow behind it from the sun.
			float body = smoothstep(0.02, 0.75, f.x * (0.75 + 0.8 * streak + 0.35 * (lumpy - 0.5))) * present;
			if (body > s.dust) {
				s.dust = body;
				s.dust_tone = clamp(0.70 + 0.28 * bumpy + (lumpy - 0.5) * 0.22 - 0.40 * smoothstep(0.35, 0.95, f.x) + (lump - 0.5) * 0.25, 0.0, 1.0);
			}
			float thrown = storm_shape(kind, pw + sunward * 2.0, turn.w, way.w, strength).x * present * 0.75;
			if (thrown > s.shade) {
				s.shade = thrown;
				s.shade_top = 0.35;
			}
			continue;
		}

		float d;
		float high;
		float thin = 0.0;
		if (kind == 0) {
			float core = smoothstep(0.50, 0.90, f.z) * (1.0 - smoothstep(0.20, 0.42, r));
			d = f.x * (0.66 + 0.95 * (streak - 0.30) + 0.75 * (lumpy - 0.45)) + (lump - 0.5) * 0.45 * smoothstep(0.02, 0.3, f.x);
			d = mix(smoothstep(0.08, 0.80, d), clamp(0.97 + (streak - 0.5) * 0.22 + (lumpy - 0.5) * 0.2, 0.0, 1.0), core);
			d *= smoothstep(0.01, 0.16, f.x);
			high = f.z * (0.74 + 0.34 * streak + 0.22 * lumpy) + (grain - 0.5) * 0.12 * f.x;
			// The wall stands above the rest, and the eye drops away inside it.
			high += 0.30 * smoothstep(0.03, 0.07, r) * (1.0 - smoothstep(0.08, 0.17, r)) * smoothstep(0.55, 0.85, strength);
			float in_eye = smoothstep(0.55, 0.75, strength) * (1.0 - smoothstep(0.035, 0.085, length(p + push * 0.12)));
			d = max(d, in_eye * smoothstep(0.42, 0.75, lumpy + 0.3 * (lump - 0.5)) * 0.55);
			// Streaming outflow at the top, turning the other way.
			float th = atan(p.y, p.x);
			float u = th - 1.1 * log(max(r, 0.05)) + turn.w * 0.3;
			float out_of = smoothstep(0.28, 0.55, r) * (1.0 - smoothstep(0.75, 1.35, r));
			if (out_of > 0.0 && detail > 0.6) {
				float wisp = sky_noise(vec3(cos(u) * 1.15, sin(u) * 1.15, r * 0.9 - flow_time * drift * 0.002 + way.w * 3.0)).r;
				float side = 0.55 + 0.45 * cos(th - way.w * 23.0);
				thin = smoothstep(0.36, 0.84, wisp + 0.35 * (lumpy - 0.5)) * out_of * side * strength * (0.2 + 1.0 * smoothstep(0.3, 0.7, lump)) * 0.45;
			}
		} else if (kind == 1) {
			d = f.x * (0.62 + 1.1 * (streak - 0.28) + 0.55 * (lumpy - 0.45)) + (lump - 0.5) * 0.35 * smoothstep(0.03, 0.3, f.x);
			d = smoothstep(0.05, 0.82, d) * smoothstep(0.01, 0.14, f.x);
			high = f.z * (0.75 + 0.5 * streak) + (grain - 0.5) * 0.14 * f.x;
			thin = smoothstep(0.35, 0.75, streak) * f.x * (1.0 - d) * 0.7;
			// Beyond the shield the cold front's moisture trails on toward the equator, thinning.
			if (p.y < -0.55) {
				float bend = 0.50 + 0.32 * way.w;
				float line = p.x + push.x - (0.28 - bend * p.y * p.y);
				float tail = exp(-line * line / (0.012 + 0.03 * lump)) * (1.0 - smoothstep(0.95, 1.5, r)) * smoothstep(-0.55, -0.85, p.y);
				thin = max(thin, tail * smoothstep(0.34, 0.80, streak + 0.6 * (lumpy - 0.5)) * present * 0.55);
			}
		} else if (kind == 2) {
			// Bubbling towers, solid and white, and a smoother anvil streaming off them.
			float tower = smoothstep(0.55, 0.92, f.z);
			d = f.x * (0.80 + 0.7 * (lump - 0.45)) + tower * (lumpy - 0.35) * 0.9 + (streak - 0.5) * 0.65 * (1.0 - tower);
			d = smoothstep(0.14, 0.70, d + 0.25 * tower) * smoothstep(0.01, 0.14, f.x);
			high = f.z * (0.55 + 0.20 * lump) + tower * (lumpy - 0.3) * 0.7 + (streak - 0.5) * 0.10;
			thin = smoothstep(0.35, 0.75, streak) * (1.0 - smoothstep(0.55, 1.2, r)) * 0.7 * present * (1.0 - d);
		} else {
			// Monsoon lows and called rain: broad ragged masses with bright knots.
			d = f.x * (0.45 + 1.4 * (streak - 0.20)) + (lump - 0.5) * 0.8 * f.x;
			d = smoothstep(0.08, 0.90, d) * smoothstep(0.01, 0.14, f.x);
			high = f.z * (0.45 + 0.9 * lump) + smoothstep(0.55, 0.9, grain) * 0.25 * f.x;
			thin = smoothstep(0.35, 0.80, streak) * f.x * 0.45;
		}
		d *= present;
		thin *= present;
		// The grain shows most on the towers and the storm's core, least on the thin edges.
		if (d >= s.cloud) {
			s.lump = lumpy;
			s.bump = bumpy * d * (kind == 2 ? 1.45 : kind == 0 ? 0.6 : 0.45);
		}

		// The same shape a step toward the sun, for the light on its sides and the shadow it throws.
		vec4 beside = storm_shape(kind, pw + sunward, turn.w, way.w, strength);
		float side_high = beside.z * (high / max(f.z, 0.05));
		side_high = mix(beside.z, side_high, 0.35);

		s.top = max(s.top, high * present * smoothstep(0.0, 0.35, d));
		s.cloud = max(s.cloud, d);
		s.deep = max(s.deep, smoothstep(0.55, 1.0, d) * f.z * present);
		s.thin = max(s.thin, thin);
		if (beside.x * present > s.shade) {
			s.shade = beside.x * present;
			s.shade_top = side_high * present;
		}
		float here = f.w * smoothstep(0.05, 0.3, f.x);
		if (force.z * here > s.power * s.bolt) {
			s.bolt = here;
			s.power = force.z;
		}
	}
	return s;
}

// The strokes alight at `up`: a soft, ragged glow a few tens of km wide.
float strokes_at(vec3 up, float grain, float px) {
	float lit = 0.0;
	for (int i = 0; i < stroke_count; i++) {
		vec3 off = up - stroke_at[i].xyz;
		float size = max(stroke_size[i].x, px * 3.0);
		float d2 = dot(off, off) / (size * size);
		if (d2 >= 16.0) continue;
		// The glow reaches out unevenly, as the cloud in its way lets it.
		float ragged = sky_noise(off / size * 0.23 + vec3(stroke_size[i].y)).r;
		float bent = d2 * (0.55 + 2.0 * (1.0 - ragged) * (1.0 - ragged));
		lit += stroke_at[i].w * (0.42 * exp(-bent * 0.6) + 0.42 * exp(-d2 * 0.17));
	}
	return lit * (0.65 + 0.7 * grain);
}
