// The planet's storms on the cloud shell (clouds.gdshader). `weather_view.gd` hands them over as plain
// fields, so that a volumetric renderer can read the same:
// - storm_rows: one storm a row, the 20 floats of SimCore.weather_frame as five RGBA texels;
// - storm_index: for each patch of the planet (equirectangular, INDEX_W x INDEX_H) up to 8 rows that may
//   reach it (8 bits each, row + 1; two texels side by side), so a place reads only the storms over it;
// - stroke_at / stroke_size: the lightning strokes alight now.
// storm_shape.gdshaderinc says how cloud, height and lightning lie inside a storm. The noise here makes it of
// lumps: cells of one width in every direction, carried round with the storm, arranged by broader noise that is
// drawn out along the bands at most three to one. Only thin cirrus streams.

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
	float feed;       // where a system gathers the ordinary cloud to itself
	float cells;      // cold air behind a front: the ordinary cloud breaks into cells and streets
	vec4 origin;      // dominant storm's direction and eye radius in km
	float open_eye;   // how far the wall has opened
	float charge;     // a strong lightning storm's, smooth: the steady glow with Reduce flashes on
};

Sky empty_sky() {
	return Sky(0.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.0, 0.0, 0.0, 0.0, 0.0, vec3(0.0), 0.0, 0.5, 0.0, 0.0,
			vec4(0.0), 0.0, 0.0);
}

// Smooth billows (r) and cells (g) from the clouds' volume.
vec2 sky_noise(vec3 p) {
	return textureLod(cloud_volume, p, 0.0).rg;
}

// A flat place in a storm, laid slantwise through the volume so that its repeating cube never shows as a lattice.
vec3 slant(vec2 q, float z) {
	return vec3(q.x + q.y * 0.19, q.y - q.x * 0.23, z + q.x * 0.41 + q.y * 0.31);
}

// The broad arrangement of a storm's cloud, about 0 to 1 round a mean of a half: along a cyclone's spiral and a
// front's line, never drawn out more than about three to one, and no finer than some 60 km. `phase` (0 to 1) is
// one of two drifting copies, blended by the caller so that a cyclone's middle turns faster without winding up.
float storm_broad(int kind, vec2 p, float turned, float shape, float radius, float phase) {
	float r = length(p);
	float seed = shape * 7.31;
	if (kind == 0) {
		float th = atan(p.y, p.x);
		float u = th + 1.9 * log(max(r, 0.06)) - turned - (phase - 0.5) * 0.6 / (0.3 + r);
		float banded = sky_noise(vec3(cos(u) * 0.40, sin(u) * 0.40, r * 0.95 + seed)).r;
		float round_eye = sky_noise(slant(p * 1.5, seed)).r;    // (the spiral crowds to a point in the middle)
		return mix(round_eye, banded, smoothstep(0.08, 0.24, r));
	}
	if (kind == 1) {
		float line = p.x - (0.26 - 0.6 * p.y * p.y);
		float hy = p.y - 0.08;
		float hr = length(vec2(p.x, hy));
		float a = atan(hy, p.x) + 0.7 * log(max(hr, 0.15));
		float curl = (1.0 - smoothstep(0.25, 0.55, hr)) * smoothstep(-0.2, 0.05, hy + 0.1) * smoothstep(0.02, 0.16, hr);
		float alongline = sky_noise(vec3(line * 1.9 + phase * 0.03, p.y * 0.75, seed)).r;
		float round_low = sky_noise(vec3(cos(a) * 0.40, sin(a) * 0.40, hr * 1.2 + seed)).r;
		return mix(alongline, round_low, curl);
	}
	return sky_noise(slant(p * (0.35 + radius * 6.0) + vec2(phase * 0.05, 0.0), seed)).r;
}

// Every storm that reaches `up`. `toward`: a short step toward the sun along the surface (radians, a tangent
// vector), for heights and shadows. `ph`, `w`: the two drifting copies and their blend. `px`: a pixel's size
// (radians), so that grain finer than it is left out.
Sky storms_at(vec3 up, vec3 toward, vec2 ph, float w, float px, float detail, bool volume) {
	Sky s = empty_sky();
	float held = 0.0;         // a sky the player holds clear opens the storms over it too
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
		float present = smoothstep(0.0, kind == 0 ? 0.28 : 0.45, strength);
		if (present <= 0.0) continue;
		float age = texelFetch(storm_rows, ivec2(4, row), 0).y;   // 0 at its birth, 1 at its end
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
		if (kind == 6) {
			held = max(held, storm_clears(kind, p, strength));
			continue;
		}
		if (kind == 0) {
			// The ordinary cloud round a cyclone is drawn into its turning (gently, so that it is not folded).
			float swirl = 1.0 - smoothstep(0.1, 1.55, r);
			float angle = swirl * swirl * 0.55 * present * (turn.y * turn.z < 0.0 ? 1.0 : -1.0) * turn.z;
			vec3 across = cross(at, off);
			s.twist += off * (cos(angle) - 1.0) + across * sin(angle);
		}

		// The lumps: cells of one width every way, in the storm's own plane (a cyclone's turn with it), at
		// true widths on the ground: about 250, 50 and 19 km, and finer again in the climb through the shell.
		float turn_by = kind == 0 ? turn.w * 0.6 : 0.0;
		float co = cos(turn_by);
		float si = sin(turn_by);
		vec2 q = vec2(p.x * co + p.y * si, p.y * co - p.x * si) * radius;
		vec2 sq = vec2(sunward.x * co + sunward.y * si, sunward.y * co - sunward.x * si) * radius;
		float z = way.w * 5.0 + flow_time * drift * (kind == 2 ? 0.004 : 0.0012);
		vec2 mid = sky_noise(slant(q * 23.0 + 0.3, z)).rg;
		// (The broad ones bent by the finer: the noise is made on a lattice, whose straight sides showed in them.)
		vec2 bow = (mid - vec2(0.45, 0.5)) * 0.10;
		float big = sky_noise(slant(q * 9.0 + 0.4 + bow, z * 0.7)).r;
		float big2 = sky_noise(slant(q.yx * 9.0 + 0.8 - bow, z * 0.5)).r;
		vec2 crook = q + vec2(big - 0.45, big2 - 0.45) * 0.007;
		float cells_wide = detail * (1.0 - smoothstep(0.0009, 0.0028, px));
		float lumpy = 0.5;
		float bumpy = 0.0;
		float over_top = 0.0;
		if (cells_wide > 0.0) {
			float c0 = sky_noise(slant(crook * 15.0, z)).g;
			float c1 = sky_noise(slant((crook + sq * 1.6) * 15.0, z)).g;
			// Broad swells 40 km or so across, lit the same way.
			float m1 = sky_noise(slant((q + sq * 3.0) * 23.0 + 0.3, z)).g;
			lumpy = c0 * 0.60 + mid.g * 0.45 - 0.02;
			bumpy = (c0 - c1) * 2.6 + (mid.g - m1) * 1.8;
			float close_in = 1.0 - smoothstep(0.00018, 0.00055, px);
			if (close_in > 0.0) {
				vec2 finer = crook + (vec2(c0, big) - 0.5) * 0.006;
				float f0 = sky_noise(slant(finer * 41.0, z * 2.0)).g;
				float f1 = sky_noise(slant((finer + sq * 0.5) * 41.0, z * 2.0)).g;
				lumpy += (f0 - 0.52) * 0.40 * close_in;
				bumpy += (f0 - f1) * 2.4 * close_in;
				// Towers that overshoot, in clusters.
				float cluster = smoothstep(0.46, 0.66, big2) * close_in;
				over_top = smoothstep(0.55, 0.85, f0) * cluster;
				bumpy += (f0 - f1) * 3.0 * cluster;
			}
			// Closer still (the climb through the shell), a finer set again.
			float nearest = 1.0 - smoothstep(0.000025, 0.00007, px);
			if (nearest > 0.0) {
				vec2 finest = crook + (vec2(c0, big2) - 0.5) * 0.002;
				float n0 = sky_noise(slant(finest * 137.0, z * 3.0)).g;
				float n1 = sky_noise(slant((finest + sq * 0.2) * 137.0, z * 3.0)).g;
				lumpy += (n0 - 0.52) * 0.35 * nearest;
				bumpy += (n0 - n1) * 1.2 * nearest;
			}
			lumpy = mix(0.5, lumpy, cells_wide);
			bumpy *= cells_wide;
		}
		float fine = detail * (1.0 - smoothstep(0.012, 0.04, px / radius));
		float broad = mix(storm_broad(kind, p, turn.w, way.w, radius, ph.x), storm_broad(kind, p, turn.w, way.w, radius, ph.y), w);
		// Blending two copies flattens the noise: stretch it back.
		broad = (broad - 0.5) * (1.0 + 0.55 * (1.0 - abs(2.0 * w - 1.0))) + 0.5;

		// The shape's edge is pushed about by noise of one width every way, and never folded.
		float young = 1.0 - smoothstep(0.07, 0.30, age);
		float dying = smoothstep(0.62, 0.95, age);
		float ragged = 1.0 + 0.7 * (1.0 - strength) + 0.6 * dying;
		if (kind == 0) ragged *= 0.22 + 0.78 * smoothstep(0.04, 0.30, r);
		float reach = (kind == 2 ? 0.45 : kind == 4 ? 0.5 : 1.0) * ragged * min(1.0, 0.11 / radius);
		vec2 push = vec2(big - 0.45, big2 - 0.45) * 0.085 * reach + vec2(mid.r - 0.45, mid.g - 0.5) * 0.018 * reach * fine;
		vec2 pw = p + push;
		// The eye opens gradually around hurricane strength. Its reference diameter is 25 to 50 km.
		float wind = texelFetch(storm_rows, ivec2(4, row), 0).x;
		float eye_km = 12.5 + 12.5 * way.w;
		float eye_r = eye_km * 1000.0 / (radius_m * radius);
		float gate = smoothstep(31.0, 37.0, wind);
		vec4 f = kind == 0 ? storm_cyclone_body(pw, turn.w, way.w, strength, eye_r) : storm_shape(kind, pw, turn.w, way.w, strength);

		if (kind == 4) {
			// A wall of dust: thick along its leading edge, rolling, with a shadow behind it from the sun.
			float body = smoothstep(0.02, 0.75, f.x * (0.75 + 0.8 * broad + 0.45 * (lumpy - 0.5))) * present;
			if (body > s.dust) {
				s.dust = body;
				s.dust_tone = clamp(0.70 + 0.45 * bumpy + (lumpy - 0.5) * 0.3 - 0.40 * smoothstep(0.35, 0.95, f.x) + (big - 0.5) * 0.25, 0.0, 1.0);
			}
			float thrown = storm_shape(kind, pw + sunward * 3.0, turn.w, way.w, strength).x * present * 0.75;
			if (thrown > s.shade) {
				s.shade = thrown;
				s.shade_top = 0.35;
			}
			continue;
		}

		float d;
		float high;
		float thin = 0.0;
		float relief = bumpy;
		float lump = lumpy;
		float eye_open = 0.0;
		float solid = smoothstep(0.0, 0.25, f.x);
		if (kind == 0) {
			float core = smoothstep(0.50, 0.90, f.z) * (1.0 - smoothstep(0.22, 0.44, r)) * (1.0 - 0.7 * dying);
			d = f.x * (1.05 + 0.65 * (broad - 0.5)) + (lumpy - 0.55) * 0.60 * solid + (big - 0.45) * 0.35 * solid;
			// Young: a lopsided cluster of clumps with no arms yet. Dying: torn, and open on one side.
			float side_of = atan(p.y, p.x) - way.w * 41.0;
			d += young * ((mid.g - 0.5) * 1.1 + (mid.r - 0.45) * 0.7 + (big - 0.47) * 0.5 + (big2 - 0.47) * 0.5) * smoothstep(0.0, 0.1, f.x);
			d -= young * (0.9 * smoothstep(0.18, 0.46, r - 0.14 * cos(side_of)) + 0.2 * (0.5 - 0.5 * cos(side_of)));
			// (A cluster of towers off the middle, on the side it will grow from.)
			vec2 off_side = p - 0.13 * vec2(cos(way.w * 41.0), sin(way.w * 41.0));
			d += young * 0.75 * (1.0 - smoothstep(0.08, 0.32, length(off_side + vec2(big - 0.45, big2 - 0.45) * 0.5)));
			d -= dying * (0.55 * smoothstep(0.40, 0.62, big2) + 0.9 * smoothstep(0.10, 0.85, cos(side_of + 2.0 * r + 0.8 * (big - 0.5)))
					* smoothstep(0.01, 0.12, r));
			d = mix(smoothstep(0.14, 0.80, d), 1.0, core * (1.0 - 0.8 * young)) * smoothstep(0.01, 0.10, f.x);
			high = f.z * (0.74 + 0.28 * broad + 0.24 * lumpy) + over_top * 0.12 * core;
			// Broad spiral swells in the overcast, and the wall that stands round the eye. (Their own step toward
			// the sun, in the storm's radii: the shadow's step is too short to see them on a great storm.)
			vec2 sd = sunward / max(length(sunward), 1e-5);
			vec2 ps = p + sd * 0.035;
			float rs = length(ps);
			float tight = 1.4 + 1.5 * storm_hash(way.w * 31.0 + 1.0);
			float phase = 3.5 * big + 1.6 * (big2 - 0.45) + 0.9 * (mid.r - 0.45);
			float swell = sin(3.0 * (atan(p.y, p.x) + tight * log(max(r, 0.03)) - turn.w) + phase);
			float swell_on = sin(3.0 * (atan(ps.y, ps.x) + tight * log(max(rs, 0.03)) - turn.w) + phase);
			float swells = smoothstep(0.04, 0.12, r) * (1.0 - smoothstep(0.35, 0.65, r))
					* (1.0 - young) * (1.0 - dying) * strength;
			swells *= 0.50 + 0.50 * smoothstep(0.21, 0.57, broad + 0.30 * cos(side_of + r * 4.0));
			// Embedded convection rises in broken arcs along the rainbands.
			float trough = smoothstep(-0.55, 0.94, -swell + 1.2 * (0.5 - broad));
			high *= 1.0 - swells * (0.10 + 0.36 * trough);
			d *= 1.0 - swells * trough * (0.14 + 0.46 * smoothstep(0.16, 0.44, r));
			float here_r = length(p + push);
			float on_r = length(p + push + sd * 0.012);
			float wall_h = smoothstep(eye_r * 0.8, eye_r * 2.0, here_r) * (1.0 - 0.6 * smoothstep(0.07, 0.18, here_r));
			float wall_on = smoothstep(eye_r * 0.8, eye_r * 2.0, on_r) * (1.0 - 0.6 * smoothstep(0.07, 0.18, on_r));
			relief = bumpy * (1.15 - 0.20 * core) + (swell - swell_on) * 0.45 * swells + (wall_h - wall_on) * 1.3 * gate;
			high += 0.24 * wall_h * gate * (1.0 - smoothstep(0.07, 0.17, here_r));
			// The troughs between the bands lie darker.
			lump = mix(lumpy, 0.53 + 0.17 * swell + (lumpy - 0.5) * 0.75 + 0.25 * over_top, swells);
			// A smooth veil of high cloud under the lumps, so that the edge is not all dots.
			thin = smoothstep(0.02, 0.55, f.x) * 0.42 * strength * (1.0 - d) * (1.0 - 0.7 * dying) * (1.0 - 0.8 * young)
					* (0.25 + 0.95 * smoothstep(0.30, 0.68, mid.g * 0.55 + big * 0.45 + 0.4 * (lumpy - 0.5)));
			// Streaming outflow at the top, turning the other way.
			float th = atan(p.y, p.x);
			float u = th - 1.1 * log(max(r, 0.05)) + turn.w * 0.3;
			float out_of = smoothstep(0.28, 0.55, r) * (1.0 - smoothstep(0.75, 1.35, r));
			if (out_of > 0.0) {
				float wisp = sky_noise(vec3(cos(u) * 0.75, sin(u) * 0.75, r * 0.9 - flow_time * drift * 0.002 + way.w * 3.0)).r;
				float side = 0.55 + 0.45 * cos(th - way.w * 23.0);
				thin = max(thin, smoothstep(0.36, 0.84, wisp + 0.2 * (mid.r - 0.45)) * out_of * side * strength * (0.42 + smoothstep(0.3, 0.7, big)) * 0.70);
			}
			// The eye: a circle bent by two or three slow waves, the wall falling into it over a quarter of its
			// width, bright where it faces the sun and blue-grey where it faces away, and a faint low swirl on
			// the sea inside.
			float er = length(p);
			float eth = atan(p.y, p.x);
			float bent = er * (1.0 + 0.05 * sin(eth + way.w * 11.0) + 0.08 * sin(2.0 * eth + way.w * 19.0 - turn.w)
					+ 0.04 * sin(3.0 * eth + way.w * 29.0));
			float in_eye = gate * (1.0 - smoothstep(eye_r * 0.72, eye_r * 1.22, bent));
			float wall_face = gate * smoothstep(eye_r * 0.75, eye_r * 1.15, bent) * (1.0 - smoothstep(eye_r * 1.6, eye_r * 3.4, bent));
			float facing = -dot(p / max(er, 1e-5), sd);
			relief = mix(relief, facing * 1.1 - 0.1, wall_face);
			lump = mix(lump, 0.56, wall_face * 0.7);
			if (volume) {
				eye_open = gate * (1.0 - smoothstep(0.24, 0.40, r));
				thin *= 1.0 - in_eye;
			} else if (in_eye > 0.0) {
				float swirl = 0.5 + 0.5 * sin(2.0 * eth + 5.0 * bent / eye_r - turn.w * 2.0);
				d = mix(d, 0.22 + 0.12 * swirl * smoothstep(0.0, 0.6, bent / eye_r), in_eye);
				high = mix(high, 0.16, in_eye);
				lump = mix(lump, 0.45, in_eye);
				relief = mix(relief, 0.0, in_eye);
				thin *= 1.0 - in_eye;
			}
		} else if (kind == 1) {
			d = f.x * (1.02 + 0.75 * (broad - 0.5)) + (lumpy - 0.55) * 0.70 * solid + (big - 0.45) * 0.30 * solid;
			d = smoothstep(0.10, 0.76, d) * smoothstep(0.01, 0.12, f.x);
			// The cold front's tail comes apart into separate clouds.
			float tail = smoothstep(-0.30, -0.80, p.y);
			d *= 1.0 - tail * smoothstep(0.62, 0.42, lumpy * 0.6 + mid.g * 0.5 + (big - 0.45) * 0.6);
			high = f.z * (0.78 + 0.45 * broad) + over_top * 0.10 * f.x;
			relief = bumpy * 0.65 + (big - big2) * 0.5 * solid;
			lump = lumpy * 0.6 + broad * 0.4;
			// Cirrus streaming downstream, east of the shield.
			vec2 ahead = vec2((pw.x - 0.55) / 0.55, (pw.y - 0.22 + 0.30 * (pw.x - 0.55)) / 0.34);
			float env = 1.0 - smoothstep(0.3, 1.3, dot(ahead, ahead));
			if (env > 0.0) {
				float fibre = sky_noise(vec3(pw.x * 1.1 - flow_time * drift * 0.002, (pw.y + 0.3 * pw.x) * 3.0, way.w * 5.0)).r;
				thin = smoothstep(0.30, 0.75, fibre) * env * present * 0.75;
			}
			// (Dry aloft, with broken low cloud left in it: a clean cut would read as a hole.)
			float dry = storm_dry_slot(pw + (mid - 0.47) * 0.04 + (vec2(big, big2) - 0.45) * 0.08, way.w) * strength;
			// (A thin torn veil lies across its inner end, so that it is no hole; its far end is clear air.)
			float inner = 1.0 - smoothstep(0.18, 0.55, -0.62 * (pw.x + 0.02) - 0.78 * (pw.y + 0.04));
			dry *= 1.0 - smoothstep(1.05, 1.45, r);    // (inside what the patches' lists reach)
			s.clear = max(s.clear, dry * (0.62 + 0.16 * big2));
			thin = max(thin, dry * inner * (0.14 + 0.45 * smoothstep(0.35, 0.70, mid.g * 0.6 + big * 0.5)));
			s.cells = max(s.cells, dry);
			// Its far end widens out into the clear air behind the front, so that the ordinary sky never walls it in.
			float out_to = -0.62 * (pw.x + 0.02) - 0.78 * (pw.y + 0.04);
			float aside = abs(0.78 * (pw.x + 0.02) - 0.62 * (pw.y + 0.04)) / (0.14 + 0.55 * clamp(out_to, 0.0, 1.4));
			float mouth = (1.0 - smoothstep(0.55, 1.35, aside)) * smoothstep(0.30, 0.75, out_to) * (1.0 - smoothstep(1.20, 1.60, r));
			s.clear = max(s.clear, mouth * (0.55 + 0.6 * big2) * strength);
			float line = pw.x - (0.26 - 0.6 * pw.y * pw.y);
			float cold_air = smoothstep(0.10, 0.34, -line) * (1.0 - smoothstep(0.75, 1.15, r)) * smoothstep(0.05, -0.30, p.y);
			s.cells = max(s.cells, cold_air * present);
			s.feed = max(s.feed, (1.0 - smoothstep(0.55, 1.35, r)) * smoothstep(-0.30, 0.0, line) * smoothstep(-0.20, 0.10, p.y) * present);
			// (Clear air just ahead of the band, so that the comma reads against it.)
			float ahead_of = smoothstep(0.14, 0.26, line) * (1.0 - smoothstep(0.42, 0.62, line)) * smoothstep(0.05, -0.20, p.y)
					* (1.0 - smoothstep(0.70, 1.30, r + 0.5 * (big - 0.45)));
			s.clear = max(s.clear, ahead_of * (0.45 + 0.4 * big) * present);
		} else if (kind == 2) {
			// Round towers with crisp cauliflower tops on the side the weather comes from, and a smooth anvil
			// streaming off the other way.
			float tower = smoothstep(0.55, 0.92, f.z);
			float down = dot(p, head);
			float across = p.x * head.y - p.y * head.x;
			float crisp = 1.0 - smoothstep(-0.15, 0.45, down);
			d = f.x + (lumpy - 0.55) * (0.55 + 0.6 * crisp) * solid + (big - 0.45) * 0.3 * solid;
			d = smoothstep(0.22 + 0.06 * crisp, 0.72 - 0.20 * crisp, d) * smoothstep(0.01, 0.12, f.x);
			high = f.z * (0.62 + 0.20 * lumpy) + tower * over_top * 0.2;
			relief = bumpy * (0.5 + 1.1 * crisp);
			float ax = (down - 0.50) / 0.75;
			float ay = across / (0.24 + 0.34 * clamp(down, 0.0, 1.0));
			float veil = (1.0 - smoothstep(0.35, 1.25, ax * ax + ay * ay)) * present;
			if (veil > 0.0) {
				float fibre = sky_noise(vec3(down * 1.3 - flow_time * drift * 0.004, across * 3.6, way.w * 9.0)).r;
				thin = veil * (0.45 + 0.55 * fibre);
				d = max(d, veil * smoothstep(0.25, 0.75, fibre + 0.3 * veil) * 0.62);
				high = max(high, 0.62 * veil);
			}
		} else {
			// Monsoon lows and called rain: broad ragged masses with bright knots.
			d = f.x * (0.85 + 0.9 * (broad - 0.45)) + (lumpy - 0.55) * 0.75 * solid + (big - 0.45) * 0.35 * solid;
			d = smoothstep(0.12, 0.85, d) * smoothstep(0.01, 0.14, f.x);
			high = f.z * (0.55 + 0.5 * broad) + over_top * 0.25 * f.x;
			thin = smoothstep(0.45, 0.80, broad) * f.x * (1.0 - d) * 0.6;
		}
		if (kind != 1) s.clear = max(s.clear, storm_clears(kind, p, strength));
		d *= present;
		thin *= present;
		if (d >= s.cloud) {
			s.origin = vec4(at, eye_km);
			s.open_eye = eye_open;
			s.lump = lump;
			s.bump = relief * d;
		}

		// The same shape a step toward the sun, for the light on its sides and the shadow it throws.
		vec4 beside = kind == 0 ? storm_cyclone_body(pw + sunward, turn.w, way.w, strength, eye_r) : storm_shape(kind, pw + sunward, turn.w, way.w, strength);
		float side_high = beside.z * (high / max(f.z, 0.05));
		side_high = mix(beside.z, side_high, 0.35);

		s.top = max(s.top, high * force.y * present * smoothstep(0.0, 0.35, d));
		s.cloud = max(s.cloud, d);
		s.deep = max(s.deep, smoothstep(0.55, 1.0, d) * f.z * present);
		s.thin = max(s.thin, thin);
		float thrown = smoothstep(0.12, 0.85, beside.x + (lumpy - 0.5) * 0.3) * present;
		if (thrown > s.shade) {
			s.shade = thrown;
			s.shade_top = side_high * force.y * present;
		}
		float here = f.w * smoothstep(0.05, 0.3, f.x);
		if (force.z * here > s.power * s.bolt) {
			s.bolt = here;
			s.power = force.z;
		}
		s.charge = max(s.charge, smoothstep(0.3, 0.8, force.z) * present);
	}
	if (held > 0.0) {
		float left = 1.0 - held;
		s.clear = max(s.clear, held);
		s.cloud *= left;
		s.thin *= left;
		s.dust *= left;
		s.shade *= left;
		s.bolt *= left;
		s.charge *= left;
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
