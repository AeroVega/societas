// The land's shape as running water leaves it, worked out for every pixel. The planet's chart
// (SimCore::relief_chart) gives the broad ground; over it lies country worn by rain and rivers
// (WornLand, tools/worn_land.cpp), higher and rougher where the ground is high and steep.
// carve_land in the core (carved.cpp) shapes the streamed ground the same way: change the two together.
// Included by globe_common after ground_marks. Everything here is in the core's frame (x, -z, y).

struct Relief {
	float height_m;   // above the sea, with the valleys cut
	float broad_m;    // the same without them
	vec3 slope;       // m per km, up the slope, in the globe's own frame
	vec3 fine;        // the part of it too small for the streamed ground's triangles
	float wash;       // the same of the smallest shapes alone
	float rill;       // and of those only seen from close to
	float cliff;      // how far on the edge of a hard bed
	float tread;      // on the level between two: above 0 the upper side of a cliff, below 0 its foot
	float ridge;      // -1 on a valley's floor to 1 on a crest
	float steep;      // m per km
	float shore_km;   // above 0 in the sea
	float depth_m;
	float lake_km;    // above 0 in a lake
	float pan;
	float strength;   // how rough the ground was made (FineRelief)
	float px_km;
	float quiet;      // 1 where level ground lies smooth: blown sand, gravel and old lake floors, with no streams to see
};

uvec3 relief_mix(uvec3 v) {
	v = v * 1664525u + 1013904223u;
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	v ^= v >> 16u;
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	return v;
}

vec3 relief_hash(ivec3 c) {
	return vec3(relief_mix(uvec3(c)) >> 8u) / 16777215.0;
}

// Smooth noise (-1 to 1, about) and its slope.
vec4 relief_noise(vec3 p) {
	ivec3 i = ivec3(floor(p));
	vec3 f = fract(p);
	vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
	vec3 du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
	float v = 0.0;
	vec3 d = vec3(0.0);
	for (int k = 0; k < 8; ++k) {
		ivec3 o = ivec3(k & 1, (k >> 1) & 1, k >> 2);
		vec3 g = relief_hash(i + o) * 2.0 - 1.0;
		vec3 fo = vec3(o);
		vec3 w = mix(1.0 - u, u, fo);
		vec3 dw = mix(-du, du, fo);
		float at = dot(g, f - fo);
		float ww = w.x * w.y * w.z;
		v += ww * at;
		d += ww * g + at * vec3(dw.x * w.y * w.z, w.x * dw.y * w.z, w.x * w.y * dw.z);
	}
	return vec4(v, d) * 1.6;
}

uniform sampler3D paint_noise : filter_linear, repeat_enable;  // the same, 24 to a side, worked out beforehand (SimCore::paint_noise_slices)

// Smooth noise (-1 to 1, about) and its slope, joining itself every 24 cells: the same number the texture holds.
vec4 joined_noise(vec3 p) {
	ivec3 i = ivec3(floor(p));
	vec3 f = fract(p);
	vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
	vec3 du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
	float v = 0.0;
	vec3 d = vec3(0.0);
	for (int k = 0; k < 8; ++k) {
		ivec3 o = ivec3(k & 1, (k >> 1) & 1, k >> 2);
		ivec3 cell = i + o;
		cell -= ivec3(floor(vec3(cell) / 24.0)) * 24;
		vec3 g = relief_hash(cell) * 2.0 - 1.0;
		vec3 fo = vec3(o);
		vec3 w = mix(1.0 - u, u, fo);
		vec3 dw = mix(-du, du, fo);
		float at = dot(g, f - fo);
		float ww = w.x * w.y * w.z;
		v += ww * at;
		d += ww * g + at * vec3(dw.x * w.y * w.z, w.x * dw.y * w.z, w.x * w.y * dw.z);
	}
	return vec4(v, d) * 1.6;
}

// For what is only painted. What shapes the land is relief_noise, which the core works out to the same number.
// A texture is blended in 256 steps from texel to texel: where a step would be as wide as a pixel, it is worked out.
vec4 soft_noise(vec3 p) {
	vec3 step_px = fwidth(p);
	if (max(step_px.x, max(step_px.y, step_px.z)) < 0.0022) return joined_noise(p);
	return textureLod(paint_noise, p / 24.0, 0.0);
}

// Its value alone, for a tint or a share: there the texture's steps (under 0.001) are too small to see. Not for a slope
// or for moving a place about: those show them.
float soft_value(vec3 p) {
	return textureLod(paint_noise, p / 24.0, 0.0).x;
}

uniform sampler2D worn_land : filter_linear_mipmap_anisotropic, repeat_enable;  // height, its slope along x and y for each width, ridge
const float WORN_SIDE = 2048.0;

vec4 worn_at(vec2 p, vec2 px, vec2 py, float lod) {
	return lod < 0.0 ? textureGrad(worn_land, p, px, py) : textureLod(worn_land, p, lod);
}

// The sheet laid over the planet from three sides, `wide_km` to a width: its height (x), how near a crest
// (y) and its slope for each km. `pick` chooses which stretch lies where, so that no two regions look alike.
// `mesh_km` above 0: `fine` is the part of the slope whose shapes are smaller than that.
vec2 lay_sheet(vec3 c, vec3 q, vec3 qx, vec3 qy, float wide_km, float pick, float mesh_km, out vec3 slope, out vec3 fine) {
	vec3 a = abs(c);
	vec3 share = max(a - max(a.x, max(a.y, a.z)) + 0.12, 0.0);
	share *= share;
	share /= share.x + share.y + share.z;
	float k = floor(pick);
	float f = smoothstep(0.36, 0.64, pick - k);
	float lod = mesh_km > 0.0 ? max(log2(mesh_km * WORN_SIDE / wide_km), 0.0) : -1.0;
	vec2 sum = vec2(0.0);
	slope = vec3(0.0);
	fine = vec3(0.0);
	float power = 0.0;
	for (int i = 0; i < 3; ++i) {
		if (share[i] <= 0.0) continue;
		int u = (i + 1) % 3, v = (i + 2) % 3;
		vec2 p = vec2(q[u], q[v]) / wide_km, px = vec2(qx[u], qx[v]) / wide_km, py = vec2(qy[u], qy[v]) / wide_km;
		for (int n = 0; n < 2; ++n) {
			float part = share[i] * (n == 0 ? 1.0 - f : f);
			if (part <= 0.0) continue;
			vec2 o = relief_hash(ivec3(int(k) + n, i, 17)).xy;
			vec4 s = worn_at(p + o, px, py, -1.0);
			sum += part * s.xw;
			vec3 d = vec3(0.0);
			d[u] = s.y;
			d[v] = s.z;
			slope += d * part;
			if (lod > 0.0) {
				vec2 wide = worn_at(p + o, px, py, lod).yz;
				d[u] -= wide.x;
				d[v] -= wide.y;
				fine += d * part;
			}
			power += part * part;
		}
	}
	float lift = 1.0 / sqrt(max(power, 1e-6));
	slope *= lift / wide_km;
	fine *= lift / wide_km;
	return vec2(sum.x * lift, sum.y);
}

// What the streamed ground's triangles leave out of a mountain (mountains_m in carved.cpp, the same sheets lying the
// same way): the slope of the shapes smaller than `mesh_km`, m per km, in the globe's own frame. `lean` is how steep
// the triangles stand (m per km): where the core drew no mountain they lie nearly level, and nothing is added.
// w: how near a crest of its crags this is, 1, or the floor of a gully between them, -1.
vec4 mountain_grain(vec3 up, vec3 up_x, vec3 up_y, float height_m, float lean, float mesh_km) {
	float lift = smoothstep(700.0, 2700.0, height_m) * smoothstep(25.0, 140.0, lean);
	if (lift <= 0.0) return vec4(0.0);
	float r_km = radius_m * 0.001;
	vec3 c = vec3(up.x, -up.z, up.y);
	vec3 q = c * r_km, qx = vec3(up_x.x, -up_x.z, up_x.y) * r_km, qy = vec3(up_y.x, -up_y.z, up_y.y) * r_km;
	float pick = 31.0 + 4.5 * relief_noise(q / 170.0 + 61.7).x;
	vec3 more, tiny;
	vec3 s = vec3(0.0);
	if (mesh_km > 0.10) {
		vec3 bent = q + 2.2 * vec3(relief_noise(q / 31.0 + 4.4).x, relief_noise(q / 31.0 + 15.9).x, relief_noise(q / 31.0 + 27.3).x);
		lay_sheet(c, bent, qx, qy, 52.0, pick, mesh_km, more, tiny);
		s += 430.0 * tiny * smoothstep(0.10, 0.30, mesh_km);
	}
	float gully = 0.0;
	float spurs = smoothstep(70.0, 380.0, lean);
	if (spurs > 0.0) {
		lay_sheet(c, q, qx, qy, 13.7, 9.0 + pick, mesh_km, more, tiny);
		s += 72.0 * spurs * tiny;
		gully = lift * smoothstep(70.0, 200.0, lean) * lay_sheet(c, q, qx, qy, 3.1, 23.0 + 9.0 * relief_noise(q / 7.0 + 9.2).x, mesh_km, more, tiny).y;
		s += 11.0 * smoothstep(150.0, 480.0, lean) * tiny;
	}
	s *= lift;
	s -= c * dot(s, c);
	s /= 1.0 + length(s) / 900.0;
	return vec4(s.x, s.z, -s.y, gully);
}

vec4 spline_weights(float t) {
	float s = 1.0 - t;
	return vec4(s * s * s, 3.0 * t * t * t - 6.0 * t * t + 4.0, 3.0 * s * s * s - 6.0 * s * s + 4.0, t * t * t) / 6.0;
}

vec4 spline_slopes(float t) {
	float s = 1.0 - t;
	return vec4(-s * s, 3.0 * t * t - 4.0 * t, -3.0 * s * s + 4.0 * s, t * t) * 0.5;
}

void core_cube_axes(int face, out vec3 axis, out vec3 ex, out vec3 ey) {
	ey = vec3(0.0, 0.0, 1.0);
	if (face == 0) { axis = vec3(1.0, 0.0, 0.0); ex = vec3(0.0, 1.0, 0.0); }
	else if (face == 1) { axis = vec3(-1.0, 0.0, 0.0); ex = vec3(0.0, -1.0, 0.0); }
	else if (face == 2) { axis = vec3(0.0, 1.0, 0.0); ex = vec3(-1.0, 0.0, 0.0); }
	else if (face == 3) { axis = vec3(0.0, -1.0, 0.0); ex = vec3(1.0, 0.0, 0.0); }
	else if (face == 4) { axis = vec3(0.0, 0.0, 1.0); ex = vec3(1.0, 0.0, 0.0); ey = vec3(0.0, 1.0, 0.0); }
	else { axis = vec3(0.0, 0.0, -1.0); ex = vec3(1.0, 0.0, 0.0); ey = vec3(0.0, -1.0, 0.0); }
}

// The broad ground: smooth across the chart's texels, with the slope of its height.
void broad_ground(vec3 c, vec3 up_godot, out vec4 ground, out vec2 water, out vec3 slope) {
	int face;
	vec2 uv;
	dir_to_core_cube(up_godot, face, uv);
	const float inner = CHART_SIDE - 2.0 * CHART_RIM;
	vec2 at = (uv + 1.0) * 0.5 * inner + CHART_RIM - 0.5;
	vec2 base = floor(at);
	vec2 t = at - base;
	vec4 wx = spline_weights(t.x), wy = spline_weights(t.y);
	vec4 sx = spline_slopes(t.x), sy = spline_slopes(t.y);
	ground = vec4(0.0);
	water = vec2(0.0);
	vec2 d = vec2(0.0);
	ivec2 b = ivec2(base) - 1;
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 4; ++i) {
			ivec3 q = ivec3(clamp(b + ivec2(i, j), ivec2(0), ivec2(int(CHART_SIDE) - 1)), face);
			vec4 g = texelFetch(relief_chart, q, 0);
			ground += wx[i] * wy[j] * g;
			if (lake_on > 0.0) water += wx[i] * wy[j] * texelFetch(relief_waters, q, 0).rg;
			d += g.r * vec2(sx[i] * wy[j], wx[i] * sy[j]);
		}
	}
	d *= 0.5 * inner;   // a unit of uv
	vec3 axis, ex, ey;
	core_cube_axes(face, axis, ex, ey);
	vec2 e = tan(uv * 0.785398163);
	float len = length(vec3(1.0, e));
	vec2 stretch = (1.0 + e * e) * 0.785398163 / len;
	vec3 tu = (ex - c * dot(ex, c)) * stretch.x;
	vec3 tv = (ey - c * dot(ey, c)) * stretch.y;
	float uu = dot(tu, tu), uw = dot(tu, tv), ww = dot(tv, tv);
	slope = ((ww * d.x - uw * d.y) * tu + (uu * d.y - uw * d.x) * tv) / max(uu * ww - uw * uw, 1e-9);
	slope /= radius_m * 0.001;
}

// `mesh_km`: the smallest shapes the triangles here can carry (0 on the globe, which carries none).
Relief terrain_relief(vec3 up, float mesh_km, float tile_land) {
	Relief r;
	vec3 c = normalize(vec3(up.x, -up.z, up.y));
	float r_km = radius_m * 0.001;
	r.px_km = max(length(fwidth(up)) * r_km * 0.6, 1e-4);
	vec4 g;
	vec2 w;
	vec3 slope;
	broad_ground(c, up, g, w, slope);
	vec3 q = c * r_km;
	r.strength = g.a;
	r.broad_m = g.r;
	r.depth_m = max(g.b, 0.0);
	if (g.g > 0.0) {   // banks, shelves and channels of the sea's floor, broader than any cell's edge
		vec3 sway = q + 45.0 * vec3(soft_noise(q / 260.0 + 2.2).x, soft_noise(q / 260.0 + 12.9).x, soft_noise(q / 260.0 + 27.1).x);
		r.depth_m *= clamp(1.0 + 0.55 * soft_value(sway / 210.0 + 6.1) + 0.26 * soft_value(sway / 74.0 + 1.7) + 0.12 * soft_value(sway / 27.0 + 8.8) * smoothstep(9.0, 3.0, r.px_km), 0.30, 1.9);
	}
	r.lake_km = lake_on > 0.0 ? (w.x - 0.5) * 28.0 : -14.0;
	r.pan = w.y;

	vec3 qx = dFdx(q), qy = dFdy(q);
	// Beyond the shore fade, a pixel of open sea with no underlying land
	// has no carved slope or painted ground. Keep its full seabed detail.
	// A partly covered pixel or a tile still blending in land needs both.
	if (tile_land == 0.0 && g.g >= max(58.0, 0.5 * r.px_km) && g.r == 0.0 && dot(slope, slope) == 0.0) {
		r.shore_km = g.g;
		r.height_m = 0.0;
		r.slope = vec3(0.0);
		r.fine = vec3(0.0);
		r.steep = 0.0;
		r.wash = 0.0;
		r.rill = 0.0;
		r.cliff = 0.0;
		r.tread = 0.0;
		r.ridge = 0.0;
		r.quiet = 0.0;
		return r;
	}

	// The shore: its bays and heads go on down to the pixel.
	float shore = g.g;
	float wander = 0.0;
	if (abs(shore) < 40.0 || abs(r.lake_km) < 13.5) {
		float lam = 74.0;
		float torn = 0.45 + 1.15 * smoothstep(-0.30, 0.34, relief_noise(q / 430.0 + 18.5).x);
		for (int o = 0; o < 7; ++o) {
			float shown = smoothstep(1.3, 2.6, lam / r.px_km);
			if (shown <= 0.0) break;
			float here = o == 0 ? 0.18 : 0.10 + 0.46 * smoothstep(-0.26, 0.30, soft_value(q / (4.3 * lam) + 3.1 * float(o)));   // long smooth strands between the broken stretches
			wander += shown * here * torn * lam * relief_noise(q / lam + float(o) * 7.3).x;
			lam *= 0.46;
		}
	}

	float inland = smoothstep(-2.0, 34.0, max(-shore, g.r / 12.0));
	float raised = max(r.strength, 0.55) * smoothstep(0.0, 90.0, g.r);
	raised *= 1.0 - 0.94 * smoothstep(0.25, 0.70, r.pan);   // a pan's bed is level (lake_ground in lake_water.cpp)
	float tall = clamp(g.r, 0.0, 3400.0);
	// Broad swells, which no stream made.
	float swell = raised * inland * (20.0 + 0.060 * tall);
	vec4 roll = relief_noise(q / 170.0 + 3.1);
	float h = g.r + swell * roll.x;
	slope += swell * roll.yzw / 170.0;
	slope -= c * dot(slope, c);

	// Water's work.
	float calm = relief_noise(q / 1150.0 + 14.8).x;
	vec3 bent = q + 60.0 * vec3(relief_noise(q / 540.0 + 5.2).x, relief_noise(q / 540.0 + 21.7).x, relief_noise(q / 540.0 + 33.9).x);
	float pick = 2.6 * relief_noise(q / 1500.0 + 40.3).x;
	// (a face that is steep already is shape enough)
	float tops = raised * mix(1.0, 0.45, smoothstep(45.0, 130.0, length(slope))) * mix(0.60, 1.0, inland) * (62.0 + 0.140 * tall) * (0.27 + 0.83 * smoothstep(0.8, 15.0, length(slope)))
			* (0.34 + 1.10 * smoothstep(-0.36, 0.46, calm));
	vec3 more, tiny, small = vec3(0.0);
	vec2 wide = lay_sheet(c, bent, qx, qy, 640.0, pick, mesh_km, more, tiny);
	more *= 1.0 - 0.42 * smoothstep(0.30, 0.95, wide.y);   // crests are rounded
	h += tops * wide.x;
	slope += tops * more;
	small += tops * tiny;
	slope -= c * dot(slope, c);
	r.quiet = smoothstep(0.02, 0.34, 0.10 + soft_value(q / 190.0 + 83.0) + 0.55 * soft_value(q / 61.0 + 29.0)) * smoothstep(26.0, 9.0, length(slope));
	float spurs = tops * 0.125 * (0.60 + 0.60 * smoothstep(4.0, 45.0, length(slope))) + raised * min(0.24 * tall, 24.0) * smoothstep(1.0, 34.0, length(slope))
			* (0.35 + 0.95 * smoothstep(-0.38, 0.42, relief_noise(q / 210.0 + 27.4).x));
	vec2 close = lay_sheet(c, q, qx, qy, 96.0, 7.0 + pick, mesh_km, more, tiny);
	more *= 1.0 - 0.42 * smoothstep(0.30, 0.95, close.y);
	h += spurs * close.x;
	r.wash = close.y * (1.0 - 0.9 * r.quiet);
	slope += spurs * more;
	small += spurs * tiny;
	slope -= c * dot(slope, c);
	// Close to, the same country a third time: rills, knolls and hollows, even where the land is nearly level.
	r.rill = 0.0;
	float at_hand = smoothstep(0.42, 0.14, r.px_km);
	if (at_hand > 0.0) {
		float lively = 0.05 + 1.10 * smoothstep(-0.05, 0.50, soft_value(q / 53.0 + 61.0) + 0.5 * soft_value(q / 17.0 + 21.0));
		float rills = at_hand * raised * lively * (6.0 + 0.24 * spurs) * mix(1.0, 0.55, smoothstep(60.0, 150.0, length(slope)));
		vec2 grain = lay_sheet(c, q, qx, qy, 31.0, 19.0 + 7.0 * soft_noise(q / 34.0 + 5.9).x, mesh_km, more, tiny);   // (another stretch every few km, or its hills would stand in rows)
		more *= 1.0 / (1.0 + 0.9 * length(more));   // (no lone peaks)
		rills *= 1.0 - 0.85 * r.quiet;
		rills *= 0.30 + 0.70 * smoothstep(-0.75, 0.05, close.y);   // (the beds are filled and level)
		slope += rills * more;
		small += rills * more;   // (all of it is finer than the streamed ground)
		slope -= c * dot(slope, c);
		r.rill = at_hand * grain.y * min(lively, 1.0) * (1.0 - 0.85 * r.quiet);
	}
	small -= c * dot(small, c);
	// Tablelands: beds of hard rock hold the ground in steps, a cliff at the edge of each.
	const float bed_m = 230.0, cliff = 0.16;
	r.cliff = 0.0;
	r.tread = 0.0;
	float lean = length(slope);
	float mesas = 0.0;
	if (inland > 0.0 && h > 70.0 && lean > 5.0 && lean < 32.0) {
		mesas = 0.92 * inland * smoothstep(0.02, 0.24, relief_noise(q / 780.0 + 52.6).x + 0.5 * relief_noise(q / 260.0 + 9.9).x) * smoothstep(70.0, 190.0, h) * smoothstep(5.0, 15.0, lean) * (1.0 - smoothstep(16.0, 32.0, lean));
	}
	if (mesas > 0.0) {
		float at = (h + 150.0 * relief_noise(q / 105.0 + 71.3).x) / bed_m;
		float f = fract(at);
		mesas *= smoothstep(0.62, 0.90, relief_hash(ivec3(int(floor(at)), 5, 71)).x) * smoothstep(-0.12, 0.30, relief_noise(q / 44.0 + 13.7).x);   // not every bed is hard, nor all along
		float t = clamp((f - 0.5 + cliff) / (2.0 * cliff), 0.0, 1.0);
		float wide_km = 2.0 * cliff * bed_m / max(lean, 1.0);
		float seen = smoothstep(1.2, 4.0, wide_km / r.px_km);
		float gain = mesas * mix(0.0, 6.0 * t * (1.0 - t) / (2.0 * cliff) - 1.0, seen);
		h += mesas * bed_m * (t * t * (3.0 - 2.0 * t) - f);
		small = small * (1.0 + gain) + slope * gain * (1.0 - smoothstep(1.0, 4.0, wide_km / max(mesh_km, 1e-3)));
		slope *= 1.0 + gain;
		r.cliff = mesas * seen * 4.0 * t * (1.0 - t);
		r.tread = mesas * (1.0 - 4.0 * t * (1.0 - t)) * (f > 0.5 ? 1.0 : -1.0);
	}
	// (on level ground the streams are too shallow to shade, but what grows and what is laid down still follows them)
	float traced = 0.20 + 0.60 * smoothstep(-0.30, 0.30, soft_value(q / 330.0 + 63.0) + 0.5 * soft_value(q / 120.0 + 33.0));
	r.ridge = clamp(wide.y + 0.40 * close.y, -1.0, 1.0) * mix(traced * (1.0 - 0.8 * r.quiet), 1.0, smoothstep(10.0, 140.0, tops));
	// Low ground is not cut deeper than it stands, nor does it carry peaks.
	float add = h - g.r;
	float most = max(add > 0.0 ? 30.0 + 1.6 * g.r : 0.85 * g.r, 1.0);
	float kept = 1.0 / (1.0 + abs(add) / most);
	h = g.r + add * kept;
	slope *= mix(kept, 1.0, 0.35);
	small *= mix(kept, 1.0, 0.35);
	r.height_m = h;
	// Valleys the sea has drowned, and spurs that stand out into it.
	float carved = (h - g.r) * 0.030;
	r.shore_km = shore - (wander + clamp(carved, -7.0, 7.0)) * smoothstep(58.0, 30.0, abs(shore));
	r.lake_km += 0.70 * wander * step(abs(r.lake_km), 13.6) * smoothstep(13.6, 9.0, abs(r.lake_km)) - 0.6 * clamp(carved, -3.0, 3.0) * smoothstep(13.6, 9.0, abs(r.lake_km));
	r.steep = length(slope);
	r.slope = vec3(slope.x, slope.z, -slope.y);
	r.fine = vec3(small.x, small.z, -small.y);
	return r;
}

// Whether a pixel is land, its edge a pixel wide.
float relief_land(Relief r) {
	return clamp(0.5 - r.shore_km / r.px_km, 0.0, 1.0);
}

// Its height above the sea; in the sea its depth, below 0, shoaling toward the shore.
float relief_above(Relief r, float land) {
	return land >= 0.5 ? max(r.height_m, 1.0) : -max(1.0, r.depth_m * smoothstep(-6.0, 46.0, r.shore_km));
}

// The steepest slopes are eased, or raised thirtyfold they would all stand on end.
vec3 relief_normal(vec3 up, Relief r, float raised) {
	vec3 s = r.slope * max(raised, 18.0) * 1e-3;
	return normalize(up - s / (1.0 + 0.38 * length(s)));
}

float relief_smooth_rock(vec3 q, float lam, float shift) {
	return soft_value(q / lam + shift);
}

// Pools standing on level ground: how much of the pixel is water (x) and how near its brim (y).
vec3 still_pools(vec3 q, float px_km, float low) {
	vec3 bent = q + 3.2 * vec3(soft_noise(q / 9.0).x, soft_noise(q / 9.0 + 9.1).x, soft_noise(q / 9.0 + 17.7).x);
	float n = soft_value(bent / 7.6 + 3.3) + 0.50 * soft_value(q / 29.0 + 73.0) + 0.55 * soft_value(bent / 2.7 + 8.4) * smoothstep(1.4, 0.6, px_km) + 0.20 * soft_value(bent / 0.9 + 1.4) * smoothstep(0.4, 0.15, px_km) + low;
	float soft = 0.03 + 0.14 * smoothstep(0.15, 1.6, px_km);
	return vec3(smoothstep(0.40 - soft, 0.40 + soft, n), smoothstep(0.14, 0.42, n), n);
}

// Light and dark of wind-packed snow, in long broken tongues (-1 to 1).
float blown_tone(vec3 q, float px_km) {
	const vec3 along = vec3(0.62, 0.55, 0.56);
	vec3 p = q + 7.0 * vec3(soft_noise(q / 31.0).x, soft_noise(q / 31.0 + 9.1).x, soft_noise(q / 31.0 + 17.7).x);
	p -= along * dot(p, along) * 0.74;
	float v = 0.0, lam = 13.0, w = 0.55;
	for (int o = 0; o < 5; ++o) {
		float shown = smoothstep(1.8, 4.5, 0.6 * lam / px_km);
		if (shown <= 0.0) break;
		v += w * shown * (1.0 - 2.6 * abs(soft_noise(p / lam + 5.0 * float(o)).x));
		w *= 0.80;
		lam *= 0.42;
	}
	return clamp(v, -1.0, 1.0);
}

// Snow carved by the wind, close to: the worn sheet drawn out long down it, so that its spurs lie as drifts. Their slope in
// m per km (the core's frame) and, in a, how near the top of one.
vec4 carved_snow(vec3 q, float px_km) {
	vec3 along = normalize(vec3(0.62, 0.55, 0.56) + 0.5 * vec3(soft_noise(q / 700.0 + 2.0).x, soft_noise(q / 700.0 + 13.0).x, soft_noise(q / 700.0 + 23.0).x));
	vec3 c = normalize(q);
	vec3 a = abs(c);
	vec3 share = max(a - max(a.x, max(a.y, a.z)) + 0.12, 0.0);
	share *= share;
	share /= share.x + share.y + share.z;
	vec4 sum = vec4(0.0);
	for (int o = 0; o < 2; ++o) {
		float wide = o == 0 ? 118.0 : 37.0;
		float shown = smoothstep(0.55, 0.16, px_km * (o == 0 ? 0.35 : 0.8));
		if (shown <= 0.0) continue;
		vec3 p3 = q + 0.05 * wide * vec3(soft_noise(q / (0.4 * wide)).x, soft_noise(q / (0.4 * wide) + 9.1).x, soft_noise(q / (0.4 * wide) + 17.7).x);
		p3 -= along * dot(p3, along) * 0.45;
		float lod = max(log2(px_km * WORN_SIDE / wide) + 0.7, 0.0);
		for (int i = 0; i < 3; ++i) {
			if (share[i] <= 0.0) continue;
			int u = (i + 1) % 3, v = (i + 2) % 3;
			vec4 s = textureLod(worn_land, vec2(p3[u], p3[v]) / wide + 0.37 * float(o), lod);
			vec3 d = vec3(0.0);
			d[u] = s.y;
			d[v] = s.z;
			d -= along * dot(d, along) * 0.45;
			d /= wide;
			d /= 1.0 + 0.9 * length(d);
			sum += share[i] * shown * vec4(d * (o == 0 ? 8.0 : 3.5), s.w * (o == 0 ? 0.6 : 0.35));
		}
	}
	return sum;
}

// A frozen sea is a pavement of floes: how far to the nearest seam between two (x, in km) and a number for each floe (y).
vec2 floes(vec3 q, float wide_km) {
	vec3 p = q / wide_km;
	ivec3 i = ivec3(floor(p));
	float first = 9.0, second = 9.0, who = 0.0;
	for (int k = 0; k < 27; ++k) {
		ivec3 o = i + ivec3(k % 3, (k / 3) % 3, k / 9) - 1;
		vec3 h = relief_hash(o);
		float d = distance(p, vec3(o) + 0.12 + 0.76 * h);
		if (d < first) { second = first; first = d; who = h.x; }
		else second = min(second, d);
	}
	return vec2((second - first) * 0.5 * wide_km, who);
}

// The frozen sea and frozen lakes from high up: old ice and new in broad drifts, and at its margin loose
// floes. The share of it in a (`ice`: how far the sea is frozen).
vec4 pack_ice(vec3 q, float ice, float px_km, float annual_t) {
	vec3 bent = q + 34.0 * vec3(soft_noise(q / 140.0).x, soft_noise(q / 140.0 + 9.1).x, soft_noise(q / 140.0 + 17.7).x);
	float drift = 0.7 * soft_value(bent / 330.0 + 4.0) + 0.5 * soft_value(bent / 95.0 + 2.0);
	float lam = 34.0;
	float broken = 0.55 * soft_value(bent / 120.0 + 6.0);
	float weight = 0.52;
	for (int o = 0; o < 5; ++o) {
		float shown = smoothstep(1.6, 3.4, lam / px_km);
		if (shown <= 0.0) break;
		float n = soft_value(bent / lam + 11.0 + float(o)) * shown;
		drift += 0.55 * weight * n;
		broken += weight * n;
		weight *= 0.72;
		lam *= 0.40;
	}
	float orbit = smoothstep(1.5, 7.0, px_km);
	drift = mix(drift, 0.45 + 0.75 * soft_value(bent / 1100.0 + 9.0), orbit);   // (from orbit broad fields, no mottling)
	vec3 sheet = mix(vec3(0.200, 0.272, 0.345), vec3(0.320, 0.368, 0.418), smoothstep(-0.75, 0.50, drift));
	// Toward its margin the ice is young, thin and grey, and the sea shows through it.
	float young = clamp(1.1 - 0.9 * ice + 0.55 * broken, 0.0, 1.0) + 0.55 * smoothstep(-24.0, -8.0, annual_t + 9.0 * soft_value(bent / 520.0 + 27.0) + 4.0 * broken);
	young = mix(young, smoothstep(0.98, 0.70, ice + 0.10 * soft_value(bent / 260.0 + 27.0)), orbit);   // (from orbit only at the margin: patches all over it would be a cloud)
	sheet = mix(sheet, vec3(0.075, 0.135, 0.190), orbit * 0.80 * clamp(young, 0.0, 1.0));
	// Long leads, where the wind and the current pull the pack apart.
	if (orbit > 0.0) {
		// The pack turns slowly about the pole, and old ice and young are drawn out in it in long curving bands.
		vec3 shoved = q + 95.0 * vec3(soft_noise(q / 420.0 + 5.0).x, soft_noise(q / 420.0 + 16.0).x, soft_noise(q / 420.0 + 27.0).x) + 0.5 * (bent - q);
		const vec3 hub = vec3(0.157, 0.098, 0.983);
		vec3 s = normalize(shoved);
		float off_km = radius_m * 0.001 * acos(clamp(abs(dot(s, hub)), 0.0, 1.0));
		vec3 about = normalize(s - hub * dot(s, hub) + 1e-5);
		vec3 drawn = about * 0.24 * off_km + hub * off_km;   // (a cone: long round the hub, short across)
		float flow = 0.62 * soft_noise(drawn / 210.0 + 47.0).x + 0.50 * soft_noise(drawn / 88.0 + 67.0).x + 0.36 * soft_noise(drawn / 41.0 + 87.0).x * smoothstep(16.0, 8.0, px_km);
		flow *= 1.6;
		float loose = smoothstep(-0.15, 0.30, soft_value(q / 700.0 + 71.0));
		sheet *= 1.0 + orbit * 0.09 * flow;
		sheet = mix(sheet, vec3(0.130, 0.215, 0.290), 0.22 * orbit * smoothstep(0.25, 0.60, -flow) * loose);
		vec3 torn = bent + 60.0 * vec3(soft_noise(q / 330.0 + 3.0).x, soft_noise(q / 330.0 + 14.0).x, soft_noise(q / 330.0 + 25.0).x);
		float thin = 0.010 + 0.0016 * px_km;
		float a = (1.0 - smoothstep(0.0, thin, abs(soft_noise(torn / 640.0 + 2.0).x))) * smoothstep(-0.10, 0.25, soft_noise(q / 410.0 + 19.0).x);
		float b = (1.0 - smoothstep(0.0, 1.6 * thin, abs(soft_noise(torn / 270.0 + 8.0).x))) * smoothstep(0.05, 0.35, soft_noise(q / 360.0 + 37.0).x);
		sheet = mix(sheet, vec3(0.105, 0.190, 0.270), 0.42 * orbit * max(a, 0.5 * b));
	}
	if (px_km < 1.4) {
		float close = smoothstep(1.4, 0.5, px_km);
		vec3 warped = q + 2.6 * vec3(soft_noise(q / 8.0 + 2.0).x, soft_noise(q / 8.0 + 13.0).x, soft_noise(q / 8.0 + 23.0).x) + 0.5 * vec3(soft_noise(q / 1.7 + 2.0).x, soft_noise(q / 1.7 + 13.0).x, soft_noise(q / 1.7 + 23.0).x);
		vec2 big = floes(warped, 21.0);
		vec2 little = floes(warped + 300.0, 6.5);
		float cracked = smoothstep(-0.10, 0.30, soft_value(q / 52.0 + 44.0));   // whole sheets here, a jumble there
		float shows = smoothstep(0.05, 0.42, soft_value(q / 88.0 + 57.0) + 0.45 * soft_value(q / 19.0 + 3.0));   // elsewhere the snow has healed the seams
		float broke = shows * smoothstep(-0.25, 0.25, soft_value(q / 6.0 + 29.0));
		cracked *= shows;
		sheet *= 1.0 + close * (0.10 * shows * (big.y - 0.5) + 0.20 * cracked * (little.y - 0.5) + 0.16 * blown_tone(q, px_km) + 0.14 * carved_snow(q, px_km).a + 0.10 * soft_value(q / 11.0 + 7.0));
		float thin = max(1.2 * px_km, 0.06);
		float ridge = (1.0 - smoothstep(0.0, 3.0 * thin + 0.25, big.x)) * (0.4 + 0.6 * step(0.45, big.y));
		float lead = max((1.0 - smoothstep(0.4 * thin, 1.6 * thin + 0.10, big.x)) * step(big.y, 0.45), 0.7 * cracked * (1.0 - smoothstep(0.3 * thin, 1.4 * thin, little.x)));
		sheet = mix(sheet, vec3(0.395, 0.425, 0.455), 0.50 * close * ridge * shows);
		sheet = mix(sheet, vec3(0.060, 0.150, 0.225), 0.55 * close * lead * broke);
	}
	broken = mix(broken, 0.75 * soft_value(bent / 300.0 + 6.0) + 0.40 * soft_value(bent / 110.0 + 16.0) + 0.16 * soft_value(bent / 45.0 + 26.0), orbit);
	float edge = ice - mix(0.5, 0.58, orbit) + mix(mix(0.85, 0.50, smoothstep(0.06, 0.4, px_km)), 1.0, orbit) * broken * smoothstep(0.0, 0.25, ice) * smoothstep(1.0, 0.8, ice);
	// (thin ice and slush at the edge: the water shows through)
	float high = smoothstep(0.06, 0.4, px_km);
	// Toward open water the sheet comes apart into floes, fewer and smaller the farther out.
	float apart = high * smoothstep(5.0, 2.0, px_km) * smoothstep(0.98, 0.80, ice);
	float whole = smoothstep(-0.05 - 0.13 * high, 0.05 + 0.10 * high - 0.02 * orbit, edge);
	if (apart > 0.01 && ice > 0.01) {
		float close = clamp(1.7 * ice - 0.35 + 0.55 * soft_value(bent / 150.0 + 33.0) + 0.30 * soft_value(bent / 47.0 + 3.0), 0.0, 1.0);
		vec3 rag = q + 3.0 * vec3(soft_noise(q / 9.0 + 2.0).x, soft_noise(q / 9.0 + 12.0).x, soft_noise(q / 9.0 + 22.0).x);
		vec2 big = floes(rag, 30.0);
		vec2 little = floes(rag + 500.0, 11.0);
		float rim = 0.6 * px_km + 0.15;
		float there = step(big.y, 1.25 * close - 0.10) * smoothstep(-rim, rim, big.x - 5.5 * (1.0 - close));
		there = max(there, step(little.y, 1.05 * close) * smoothstep(-rim, rim, little.x - 2.2 * (1.0 - close)));
		whole = mix(whole, max(there, smoothstep(0.86, 0.98, close)), apart);
		sheet *= 1.0 + 0.10 * apart * (big.y - 0.5);
	}
	sheet = mix(sheet, vec3(0.120, 0.215, 0.285), 0.6 * high * (1.0 - orbit) * smoothstep(0.30, 0.0, edge) * (1.0 - apart));
	return vec4(sheet, whole);
}

// The slope of the wind's work on ice and old snow, close to: long low drifts, and ridges where the sheet was
// pushed together.
vec3 ice_bump(vec3 q, float px_km) {
	vec3 bump = vec3(0.0);
	vec3 bent = q + 26.0 * vec3(soft_noise(q / 120.0).x, soft_noise(q / 120.0 + 9.1).x, soft_noise(q / 120.0 + 17.7).x);
	const vec3 along = vec3(0.62, 0.55, 0.56);   // the wind's way: drifts lie long down it
	// From high up its broad domes and the troughs between them.
	float high = smoothstep(1.2, 6.0, px_km);
	if (high > 0.0) {
		for (int o = 0; o < 3; ++o) {
			float wide = o == 0 ? 900.0 : o == 1 ? 390.0 : 165.0;
			bump += high * (o == 0 ? 0.085 : 0.060) * soft_noise(bent / wide + 31.0 + 5.0 * float(o)).yzw;
		}
	}
	float blown = smoothstep(-0.35, 0.45, soft_value(q / 190.0 + 51.0));
	float lam = 70.0, tall = 0.042;
	for (int o = 0; o < 7; ++o) {
		float shown = smoothstep(1.6, 4.5, 0.6 * lam / px_km);
		if (shown <= 0.0) break;
		shown *= 1.0 - 0.85 * smoothstep(1.5, 6.0, px_km);   // (from orbit small swells are only mottling)
		const float lies = 0.16;
		vec3 p = bent - along * dot(bent, along) * lies;
		vec3 g = soft_noise(p / lam + 3.0 + float(o) * 7.0).yzw;
		bump += shown * mix(0.42, 0.22, smoothstep(0.2, 0.7, px_km)) * tall * (0.25 + 0.75 * blown) * (g - along * dot(g, along) * lies);
		lam *= 0.46;
		tall *= 0.96;
	}
	if (px_km < 1.0) bump -= -0.010 * carved_snow(q, px_km).xyz;
	return vec3(bump.x, bump.z, -bump.y);
}

// A sand sea: long dunes that run on, bend and break off, with small ones across them. Its slope (the globe's own
// frame, m per km) and, in a, how near a crest.
vec4 dune_sea(vec3 q, vec3 c, float px_km) {
	vec3 slope = vec3(0.0);
	float crest = 0.0;
	for (int o = 0; o < 2; ++o) {
		float lam = o == 0 ? 6.4 : 2.1;
		float shown = smoothstep(9.0, 26.0, lam / px_km);
		if (shown <= 0.0) break;
		vec3 way = o == 0 ? vec3(0.36, 0.48, 0.80) : vec3(0.70, -0.36, 0.62);
		float flat_on = smoothstep(0.97, 0.80, abs(dot(c, way)));
		vec4 bend = soft_noise(q / (lam * 6.5) + 4.0 * float(o));
		vec4 bend2 = soft_noise(q / (lam * 2.3) + 9.0 + 4.0 * float(o));
		float phase = 6.2831853 * (dot(q, way) / lam + 1.9 * bend.x + 0.80 * bend2.x);
		vec3 turn = way / lam + 1.9 * bend.yzw / (lam * 6.5) + 0.80 * bend2.yzw / (lam * 2.3);
		float strong = shown * flat_on * smoothstep(-0.30, 0.42, bend2.x + 0.9 * bend.x + 0.55 * soft_value(q / 88.0 + 13.0) + 0.12);
		// (the lee side is the steeper)
		slope += turn * strong * (o == 0 ? 210.0 : 62.0) * (cos(phase) + 0.42 * cos(2.0 * phase + 0.9));
		crest += strong * (o == 0 ? 0.70 : 0.30) * (sin(phase) + 0.21 * sin(2.0 * phase + 0.9));
	}
	slope -= c * dot(slope, c);
	return vec4(slope.x, slope.z, -slope.y, crest);
}

// The land from high up. `bare` is the ground's own colour as its kinds have it (ground_far), `share` how far
// it counts; `lie` the slope of the dunes and drifts that lie on it, for the normal; `plants` how much of it growth covers; `ice` the snow the simulation has lying here.
void paint_far_land(vec3 up, Relief r, float annual_t, float annual_rain, float ice, float plants, float forest,
		vec4 bare, out vec3 col, out float snow, out float rough, out vec3 lie) {
	lie = vec3(0.0);
	vec3 q = vec3(up.x, -up.z, up.y) * (radius_m * 0.001);
	float n_wide = relief_smooth_rock(q, 1500.0, 2.7);
	float n_mid = relief_smooth_rock(q, 420.0, 8.1);
	float n_near = relief_smooth_rock(q, 96.0, 4.4);
	float n_fine = r.px_km < 8.0 ? relief_smooth_rock(q, 21.0, 1.9) * smoothstep(8.0, 3.0, r.px_km) : 0.0;
	float n_tiny = r.px_km < 1.2 ? relief_smooth_rock(q, 4.3, 6.6) * smoothstep(1.2, 0.5, r.px_km) : 0.0;
	float n_grit = r.px_km < 0.25 ? relief_smooth_rock(q, 0.9, 3.3) * smoothstep(0.25, 0.10, r.px_km) : 0.0;
	n_fine += 0.7 * n_tiny + 0.5 * n_grit;
	float h = max(r.height_m, 0.0);
	float steep = smoothstep(5.0, 42.0, r.steep);
	float low = smoothstep(0.15, -0.75, r.ridge);
	float crest = smoothstep(0.10, 0.85, r.ridge);

	// Rock provinces: each stretch of country is of a rock of its own, and one passes into the next.
	float a = n_wide * 1.25 + 0.55 * n_mid + 0.20 * n_near;
	float b = relief_smooth_rock(q, 1100.0, 31.3) * 1.25 + 0.45 * n_mid - 0.2 * n_near;
	vec3 rock = vec3(0.180, 0.118, 0.074);                                          // brown sandstone
	rock = mix(rock, vec3(0.215, 0.092, 0.048), smoothstep(0.08, 0.50, a));          // red beds
	rock = mix(rock, vec3(0.125, 0.113, 0.108), smoothstep(-0.05, -0.50, a));        // grey granite
	rock = mix(rock, vec3(0.275, 0.212, 0.138), 0.85 * smoothstep(0.12, 0.55, b));   // pale limestone
	rock = mix(rock, vec3(0.062, 0.052, 0.050), 0.80 * smoothstep(-0.18, -0.58, b)); // dark basalt
	float cold = smoothstep(4.0, -14.0, annual_t);
	float wet = smoothstep(250.0, 1500.0, annual_rain);
	rock = mix(rock, vec3(dot(rock, vec3(0.33))) * vec3(0.98, 0.99, 1.04), 0.45 * cold);
	// Rain weathers rock to dark umber and rust; where none falls it stays pale.
	rock = mix(rock, dot(rock, vec3(0.33)) * vec3(1.10, 0.82, 0.62), 0.45 * wet);
	rock *= mix(1.08, 0.66, wet);
	// Its beds, by height, where the slopes cut across them.
	float bed = h / 210.0 + 1.6 * n_near + 0.8 * n_mid;
	// (unevenly thick, and each lost and found again along the slope: even ones would be contour lines)
	float beds = 1.7 * soft_value(vec3(bed * 0.83, 4.1, 9.7)) * smoothstep(-0.12, 0.30, soft_value(q / 27.0 + 15.0) + 0.5 * n_mid) * smoothstep(150.0, 60.0, r.steep);
	rock *= 1.0 + 0.10 * smoothstep(-0.1, 0.35, n_near + 0.6 * n_mid) * beds * steep * (1.0 - 0.6 * cold);
	// A wall close to is broken rock: buttresses, ledges and falls, as large up the face as along it.
	float close = smoothstep(0.50, 0.12, r.px_km) * smoothstep(26.0, 75.0, r.steep);
	float crags = 0.0;
	if (close > 0.0) {
		vec3 face = q + normalize(q) * (r.height_m * 0.012);
		face += 0.5 * vec3(soft_noise(face / 2.6 + 2.0).x, soft_noise(face / 2.6 + 13.0).x, soft_noise(face / 2.6 + 23.0).x);
		vec3 cut = vec3(0.0);
		float lam = 2.7, w = 0.50;
		for (int o = 0; o < 4; ++o) {
			float shown = smoothstep(1.6, 4.0, lam / r.px_km);
			if (shown <= 0.0) break;
			vec4 n = soft_noise(face / lam + 4.7 * float(o));
			crags += w * shown * (1.0 - 3.0 * abs(n.x));
			cut -= shown * sign(n.x) * n.yzw;
			w *= 0.78;
			lam *= 0.45;
		}
		crags = clamp(crags, -1.0, 1.0) * close;
		lie += close * 20.0 * vec3(cut.x, cut.z, -cut.y);
		rock *= 1.0 + 0.34 * crags;
	}

	// What the streams carried down lies pale on the valley floors and in the basins.
	vec3 silt = mix(vec3(0.285, 0.208, 0.126), rock * 1.45, 0.60);
	silt = mix(silt, vec3(0.128, 0.098, 0.066), 0.75 * wet);
	float laid = 0.7 * low * (1.0 - 0.75 * steep);
	float plain = (1.0 - smoothstep(2.0, 13.0, r.steep)) * smoothstep(1500.0, 200.0, h);
	col = mix(rock, silt, clamp(0.72 * laid * (1.0 - 0.6 * plain) + 0.38 * plain, 0.0, 0.85));
	col = mix(col, rock * vec3(0.72, 0.70, 0.72), 0.55 * crest * (0.4 + 0.6 * steep));
	// Its kind, as the simulation has it, keeps its say: sand, salt, lava, till.
	col = mix(col, bare.rgb * 0.62 * mix(0.86, 1.10, 0.5 + 0.5 * r.ridge), 0.30 * bare.a);
	// Bare ribs of rock stand out of the scree with a hard edge.
	float rib = smoothstep(0.30, 0.62, steep * (0.62 + 0.38 * crest) + 0.10 * n_fine);
	col = mix(col, mix(rock * vec3(0.62, 0.60, 0.62), rock * vec3(1.10, 1.02, 0.94), 0.5 + 0.5 * beds), 0.70 * rib * mix(1.0, 0.45, smoothstep(0.4, 1.6, r.px_km)));
	// The hard beds stand out dark and red over pale rubble; on the levels between lies the soft rock's own earth.
	col = mix(col, mix(vec3(0.150, 0.070, 0.040), rock * vec3(0.55, 0.48, 0.46), 0.45), 0.50 * smoothstep(0.25, 0.95, r.cliff));
	col = mix(col, mix(rock, silt, 0.25) * vec3(1.06, 0.88, 0.76), 0.45 * max(r.tread, 0.0));
	col = mix(col, silt * 1.10, 0.35 * max(-r.tread, 0.0));
	col *= 1.0 + 0.10 * n_near + 0.10 * n_fine;
	// Dry washes over the plains: pale sand in their beds, darker stone on the low swells between.
	float washed = plain * smoothstep(4.0, 0.8, r.px_km);
	washed *= smoothstep(-0.10, 0.34, n_near + 0.5 * n_mid);   // some country is laced with them, some has none
	col = mix(col, silt * 1.08, 0.30 * washed * smoothstep(-0.15, -0.75, r.wash));
	col *= 1.0 + washed * (0.16 * smoothstep(0.7, -0.3, r.wash) - 0.14);

	// Where no stream runs the wind has its way: long pale and dark streaks, and sheets of gravel.
	if (r.quiet > 0.01 && r.px_km < 3.0) {
		float blown = blown_tone(q / 2.4, r.px_km / 2.4) * smoothstep(3.0, 1.0, r.px_km);
		col *= 1.0 + r.quiet * (1.0 - plants) * (0.17 * blown + 0.16 * n_fine);
		col = mix(col, silt * 1.05, 0.22 * r.quiet * (1.0 - plants) * smoothstep(-0.05, 0.25, n_near + 0.5 * blown + 0.8 * n_fine));
		float gravel = smoothstep(-0.10, 0.34, 0.45 * n_near + 0.55 * n_fine + 0.45 * blown + 0.16 * r.wash);
		col = mix(col, rock * vec3(0.66, 0.60, 0.60), 0.40 * r.quiet * (1.0 - plants) * gravel);
	}

	// Close to, stones lie on the knolls and fine earth in the hollows.
	col *= 1.0 + 0.16 * r.rill * (1.0 - plants);
	col = mix(col, silt * 1.05, 0.12 * smoothstep(-0.2, -0.8, r.rill) * (1.0 - steep));

	// One field of patches, down to the smallest that can be seen, for the edges of woods and of snow.
	float broken = 0.0, seen = 0.0;
	if (plants > 0.002 || plain > 0.02 || annual_t < 4.0 || (ice > 0.01 && ice < 0.99)) {
		float lam = 38.0, weight = 0.34;
		for (int o = 0; o < 6; ++o) {
			float shown = smoothstep(1.8, 4.5, lam / r.px_km);
			if (shown <= 0.0) break;
			broken += weight * shown * soft_value(q / lam + 5.0 + 3.7 * float(o));
			seen = max(seen, shown * float(o + 1) / 6.0);
			weight *= 0.80;
			lam *= 0.42;
		}
	}

	// Level dry ground is a patchwork: dark stone pavement, pale silt, and rust where the rock is near.
	// Under it lie the old beds, folded and planed off level: bands of dark and pale and red that swing across the country.
	float laid_bare = (1.0 - 0.65 * steep) * smoothstep(1.5, 9.0, r.steep + 5.0 * n_near) * smoothstep(0.04, 0.34, n_mid - 0.35 * n_wide + 0.4 * broken) * (1.0 - 0.45 * wet);
	if (laid_bare > 0.01) {
		// (they run on across the country, one beside the next, and never close into rings)
		vec3 fold = q + 105.0 * vec3(soft_noise(q / 390.0 + 6.0).x, soft_noise(q / 390.0 + 16.0).x, soft_noise(q / 390.0 + 26.0).x);
		float lie_at = dot(fold, vec3(0.52, -0.61, 0.60)) / 76.0 + 0.45 * smoothstep(3.0, 1.0, r.px_km) * soft_value(fold / 31.0 + 74.0) + 0.16 * broken + h / 4200.0;
		float grey = soft_value(vec3(lie_at * 1.9, 3.3, 8.7)) + 0.55 * soft_value(vec3(lie_at * 5.3, 13.3, 2.7)) * smoothstep(9.0, 3.0, r.px_km);
		grey += 0.75 * smoothstep(1.2, 0.35, r.px_km) * soft_value(vec3(lie_at * 21.0, 23.3, 5.7));   // close to, bed by bed
		float red = soft_value(vec3(lie_at * 1.3 + 40.0, 9.1, 1.7));
		vec3 band = mix(rock * vec3(0.52, 0.47, 0.46), silt * vec3(1.16, 1.12, 1.06), smoothstep(-0.30, 0.34, grey));
		band = mix(band, vec3(0.200, 0.078, 0.038), 0.60 * smoothstep(0.10, 0.38, red));
		col = mix(col, band, 0.46 * laid_bare);
	}
	float bald = plain * smoothstep(14.0, 3.0, r.px_km) * (1.0 - 0.8 * laid_bare);
	col = mix(col, rock * vec3(0.84, 0.74, 0.70), 0.42 * bald * smoothstep(0.02, 0.40, 0.6 * broken + 0.5 * n_near + 0.6 * r.ridge));
	col = mix(col, silt * vec3(1.18, 1.14, 1.10), 0.42 * bald * smoothstep(-0.08, -0.50, 0.6 * broken + 0.5 * n_mid + 0.6 * r.ridge));

	// A lake in dry country has shrunk: pale mud and salt where it stood, wide on the flat side, gone on the steep.
	float shrunk = smoothstep(620.0, 260.0, annual_rain) * smoothstep(-11.0, -1.0, r.lake_km + 9.0 * broken + 5.0 * n_near) * step(r.lake_km, 0.5) * (1.0 - smoothstep(6.0, 26.0, r.steep)) * (1.0 - smoothstep(0.05, 0.3, ice));
	col = mix(col, mix(vec3(0.350, 0.300, 0.222), vec3(0.410, 0.385, 0.335), smoothstep(-5.0, 0.0, r.lake_km)), 0.62 * shrunk);

	// Sand seas, where it is dry and level: orange dunes over grey flats.
	float sandy = smoothstep(330.0, 130.0, annual_rain) * smoothstep(-6.0, 4.0, annual_t) * (1.0 - smoothstep(4.0, 15.0, r.steep)) * smoothstep(1900.0, 900.0, h)
			* smoothstep(-0.05, 0.32, soft_value(q / 620.0 + 23.4) + 0.35 * n_mid + 0.30 * n_near + 0.12 * n_fine + 0.24 * broken) * smoothstep(3.0, 14.0, -r.shore_km)
			* (1.0 - smoothstep(0.05, 0.3, ice));
	if (sandy > 0.01) {
		vec4 dunes = r.px_km < 3.0 ? dune_sea(q, normalize(q), r.px_km) : vec4(0.0);
		vec3 sand = mix(vec3(0.330, 0.215, 0.120), vec3(0.385, 0.212, 0.098), smoothstep(-0.3, 0.4, n_mid + 0.5 * n_wide));
		sand *= 1.0 + 0.10 * n_near;
		sand = mix(sand, mix(sand, vec3(0.300, 0.245, 0.178), 0.65), smoothstep(0.1, -0.7, dunes.a));
		sand *= 1.0 + 0.16 * dunes.a;
		sand = mix(sand, vec3(0.395, 0.290, 0.180), 0.28 * smoothstep(-0.1, 0.7, blown_tone(q / 4.0, r.px_km / 4.0)) * smoothstep(0.2, 0.8, r.px_km));   // from high up, long pale streaks
		col = mix(col, sand, 0.88 * sandy);
		lie += sandy * dunes.rgb;
	}

	// What grows: thickest in the damp valleys, thin on the crests and the heights, in stands and clearings.
	if (plants > 0.002) {
		float local_t = annual_t - 6.5e-3 * (h - max(r.broad_m, 0.0));
		float cover = plants * (1.0 + 0.25 * low - 0.45 * crest * steep) + 0.16 * (n_near + n_fine) * smoothstep(0.05, 0.4, plants);
		cover *= smoothstep(-13.0, -2.0, local_t) * (1.0 - 0.72 * smoothstep(20.0, 58.0, r.steep + 14.0 * n_near));
		vec3 green = vegetation_colour(local_t, annual_rain * (1.0 + 0.30 * low));
		green = mix(green, dot(green, vec3(0.3, 0.6, 0.1)) * vec3(1.02, 1.0, 0.62), 0.36) * 0.52;   // leaves seen from far off are dull and deep
		// Woods keep to the damp folds and the cooler sides, meadow and heath to the open backs between them; their
		// edges are drawn as finely as can be seen, with groves outside and clearings within.
		float patches = 0.34 * n_near + 0.42 * n_mid + 0.58 * broken;
		float bias = 0.62 * max(forest, 0.85 * smoothstep(650.0, 1500.0, annual_rain) * smoothstep(0.1, 0.7, plants)) - 0.26 + (0.36 * low - 0.40 * crest) * smoothstep(-0.55, 0.25, n_mid + 0.5 * n_wide) + 0.14 * clamp(-r.slope.y * sign(up.y) / 12.0, -1.0, 1.0) - 0.30 * r.wash * smoothstep(2.0, 0.6, r.px_km);
		float sharp = mix(0.30, 0.13, seen);
		float wooded = smoothstep(-sharp, sharp, bias + patches);
		float stand = smoothstep(-0.32, 0.36, patches + 0.16 * low - 0.10 * crest + 0.35 * n_wide);
		vec3 meadow = green * mix(vec3(1.06, 1.12, 0.95), vec3(1.58, 1.26, 0.98), smoothstep(-0.40, 0.45, 0.8 * n_wide + 0.6 * n_mid + 0.5 * n_near + 0.3 * n_fine));
		// Leaf woods in the warm wet lands, dark needles in the cold ones.
		vec3 wood = mix(mix(vec3(0.052, 0.066, 0.034), vec3(0.021, 0.034, 0.021), stand), mix(vec3(0.062, 0.104, 0.030), vec3(0.030, 0.062, 0.021), stand), smoothstep(3.0, 15.0, local_t));
		wood = mix(wood, green * mix(1.35, 0.8, stand), 0.25);
		meadow = mix(meadow, vec3(0.074, 0.112, 0.034), 0.65 * wet * smoothstep(3.0, 15.0, local_t));
		// Broad country is not all of one green: heath and dry grass on the open backs, deeper sward in the folds.
		meadow = mix(meadow, vec3(0.135, 0.118, 0.052), 0.55 * smoothstep(0.05, 0.45, 0.7 * n_mid + 0.5 * broken + 0.25 * crest) * (1.0 - 0.55 * wet));
		meadow = mix(meadow, vec3(0.050, 0.092, 0.036), 0.50 * smoothstep(0.0, 0.40, 0.8 * n_near - 0.5 * broken + 0.3 * low));
		green = mix(meadow, wood, wooded) * (1.0 + 0.10 * n_near + 0.14 * n_fine);
		// Close to, groves and hedges of trees along the rills, and the canopy's own rough grain.
		float near_green = smoothstep(0.55, 0.16, r.px_km);
		if (near_green > 0.0) {
			float grain = soft_value(q / 0.83 + 3.0) + 0.7 * soft_value(q / 0.31 + 9.0) * smoothstep(0.16, 0.07, r.px_km);
			float grove = 0.9 * soft_value(q / 2.9 + 41.0) + 0.45 * grain + 0.35 * soft_value(q / 9.0 + 47.0) - 0.16 * r.rill - 0.24 * r.wash - 0.5 * n_near;
			green = mix(green, wood, 0.88 * near_green * smoothstep(0.14, 0.34, grove + 0.25 * wooded) * smoothstep(300.0, 700.0, annual_rain));
			green = mix(green, meadow, 0.45 * near_green * smoothstep(0.38, 0.66, wooded - 0.45 - grove));
			green *= 1.0 + near_green * (0.26 * r.rill + 0.20 * r.wash + 0.24 * grain);
		}
		cover -= (1.0 - wooded) * 0.42 * (1.0 - 0.9 * smoothstep(450.0, 1300.0, annual_rain)) * smoothstep(0.05, 0.40, -patches - 0.12) * smoothstep(6.0, 1.0, r.px_km);   // bare earth and rock among the grass
		cover -= 0.55 * rib * (1.0 - 0.5 * wooded);
		green *= max(1.0, 0.042 / max(dot(green, vec3(0.3, 0.6, 0.1)), 1e-3));
		col = mix(col, green, clamp(cover * 1.08, 0.0, 0.96));
	}

	// Marsh and pools on the wettest flats.
	if (plants > 0.05 && plain > 0.05 && r.px_km < 0.42) {
		float wetland = plain * smoothstep(620.0, 1100.0, annual_rain) * (1.0 - smoothstep(0.05, 0.3, ice)) * smoothstep(0.02, 0.34, soft_value(q / 74.0 + 71.0) + 0.30 * n_fine) * smoothstep(0.42, 0.20, r.px_km);
		if (wetland > 0.01) {
			vec3 pool = still_pools(q, r.px_km, 0.0);
			col = mix(col, vec3(0.060, 0.082, 0.040), 0.35 * wetland);
			col = mix(col, vec3(0.092, 0.098, 0.045), 0.75 * wetland * pool.y);   // reeds and sedge round each
			col = mix(col, vec3(0.012, 0.040, 0.048), 0.72 * wetland * pool.x);
			lie = mix(lie, r.slope, wetland * pool.x);
		}
	}

	// A narrow strand.
	float off = -r.shore_km;
	float strand = (1.0 - smoothstep(0.0, max(2.6, 1.4 * r.px_km), off)) * (1.0 - steep) * (1.0 - smoothstep(0.1, 0.5, ice));
	col = mix(col, vec3(0.33, 0.27, 0.18), 0.24 * strand * smoothstep(-0.12, 0.30, soft_value(q / 41.0 + 17.0) + 0.5 * soft_value(q / 13.0 + 37.0)));

	// Snow lies where it is cold enough: first on the heights and in the high hollows, last in the valleys,
	// and slides off what is too steep to hold it.
	// (between a white coast and the open sea the cells' own values pass through half: that is no thaw)
	ice = clamp(ice / mix(0.20, 1.0, smoothstep(3.0, -34.0, r.shore_km + 16.0 * n_near)), 0.0, 1.0);
	ice = max(ice, max(smoothstep(-60.0, -16.0, r.shore_km), smoothstep(-13.0, -7.0, r.lake_km)) * smoothstep(0.01, 0.12, ice + 0.12 * smoothstep(-7.0, -13.0, annual_t)) * smoothstep(-2.0, -8.0, annual_t + 5.0 * broken));   // (snow lies down to the water's edge)
	// Little falls on the coldest deserts: the wind keeps their open ground bare, and the snow in its lee.
	ice *= 1.0 - 0.52 * smoothstep(420.0, 120.0, annual_rain + 260.0 * (n_mid + 0.7 * n_wide)) * smoothstep(0.30, -0.35, mix(1.0, 0.35, smoothstep(2.0, 6.0, r.px_km)) * (0.7 * broken + 0.5 * n_near) - 0.95 * r.ridge + 1.1 * smoothstep(2.0, 6.0, r.px_km) * (n_mid + 0.6 * n_wide));
	float relief_m = r.height_m - r.broad_m;
	float shade = clamp(-r.slope.y * sign(up.y) / 26.0, -1.0, 1.0);   // the side away from the sun keeps it longest
	float fall = ice + 0.42 * (4.0 * ice * (1.0 - ice)) * clamp(relief_m / 620.0 - 0.30 + 0.05 * r.ridge + 0.34 * shade + 0.36 * n_near + 0.75 * broken, -1.4, 1.4);
	float blur = smoothstep(0.05, 1.3, r.px_km);
	fall = max(fall, smoothstep(-1.0, -9.0, annual_t - 6.5e-3 * (mix(1.0, 0.28, blur) * relief_m + 420.0 * n_near + 260.0 * mix(1.0, 0.5, blur) * broken)) * smoothstep(900.0, 2600.0, mix(h, max(r.broad_m, 0.0) + 0.25 * relief_m + 500.0 * n_near, blur)) * smoothstep(-0.5, 0.7, relief_m / mix(1500.0, 4000.0, blur) + 0.30 * shade + 0.60 * n_near + mix(0.45, 0.25, blur) * broken));
	// (from far off a slope is a pixel or two, and hard-edged snow on it would be a pattern of worms)
	fall = mix(fall, ice + 0.42 * (4.0 * ice * (1.0 - ice)) * (clamp(relief_m / 650.0, -1.2, 1.2) + 0.55 * shade - 0.25 + 0.55 * n_near + 0.8 * n_mid + 1.1 * broken - 0.75 * r.ridge), 0.75 * blur);
	float far_off = smoothstep(0.7, 3.5, r.px_km);
	snow = smoothstep(0.38 - 0.10 * far_off, 0.62 + 0.12 * far_off, fall);
	float bare_rock = smoothstep(mix(34.0, 16.0, blur), mix(88.0, 52.0, blur), r.steep) * mix(0.45 + 0.55 * smoothstep(0.35, -0.2, r.ridge + 0.6 * n_fine), 0.80 + 0.35 * n_fine, blur);
	snow *= 1.0 - 0.88 * bare_rock;
	snow *= 1.0 - 0.60 * smoothstep(-0.05, 0.45, crags);   // it lies in the clefts
	float level = snow * (1.0 - smoothstep(6.0, 30.0, r.steep));
	if (level > 0.01) lie += level * ice_bump(q, r.px_km) * 55.0;
	lie -= snow * mix(0.25, mix(0.62, 0.20, smoothstep(0.2, 0.7, r.px_km)), level) * r.fine;   // it fills the small creases
	// Old snow and wind-polished ice are blue, new snow white; the hollows are the bluest.
	vec3 white = mix(vec3(0.150, 0.215, 0.315), vec3(0.350, 0.385, 0.425), smoothstep(-0.95, 0.85, mix(0.35, 0.70, smoothstep(0.3, 2.0, r.px_km)) * r.ridge + 0.44 * n_near + 0.42 * n_mid + 0.25 * n_wide + 0.08 * r.wash * smoothstep(0.2, 0.6, r.px_km)));
	white = mix(white, vec3(0.135, 0.250, 0.355), 0.55 * smoothstep(0.10, 0.45, b) * smoothstep(-6.0, -16.0, annual_t));
	// Where the wind sweeps the old ice clean it lies bare and blue.
	float swept = smoothstep(0.10, 0.10 + mix(0.60, 0.40, seen), broken + 0.55 * n_mid + 0.35 * n_near - 0.12) * smoothstep(-5.0, -13.0, annual_t);
	white = mix(white, vec3(0.170, 0.262, 0.350), 0.30 * swept);
	// The wind's long drifts, white on grey, and the melt of summer: pools of blue and the streams that join them.
	if (level > 0.01 && r.px_km < 2.4) {
		float near_ice = smoothstep(2.4, 0.9, r.px_km);
		float tone = blown_tone(q, r.px_km);
		vec4 drifts = carved_snow(q, r.px_km);
		white *= 1.0 + near_ice * level * (0.02 * tone + 0.10 * drifts.a + 0.06 * r.wash + 0.04 * r.rill);
		white = mix(white, vec3(0.150, 0.245, 0.335), 0.55 * near_ice * level * smoothstep(-0.25, -0.75, drifts.a) * smoothstep(0.0, 0.3, soft_value(q / 61.0 + 91.0) + 0.3 * n_near));   // old blue ice in the scoured troughs
		float thaw = near_ice * level * smoothstep(-24.0, -9.0, annual_t) * smoothstep(0.06, 0.36, soft_value(q / 105.0 + 81.0) + 0.45 * n_near);
		if (thaw > 0.01) {
			vec3 pool = still_pools(q + 911.0, r.px_km, -0.10 - 0.42 * r.wash - 0.55 * (1.0 - thaw / max(near_ice * level, 0.05)));
			pool.x *= smoothstep(0.75, 0.28, r.px_km);   // (from high up only the blue round them is seen)
			float rillets = smoothstep(-0.70, -0.98, r.wash) * smoothstep(0.7, 0.25, r.px_km) * smoothstep(0.0, 0.34, soft_value(q / 27.0 + 55.0));
			white = mix(white, vec3(0.150, 0.262, 0.345), 0.55 * thaw * smoothstep(0.75, 0.28, r.px_km) * max(pool.y, 0.8 * smoothstep(-0.25, -0.85, r.wash)));
			white = mix(white, mix(vec3(0.046, 0.215, 0.290), vec3(0.008, 0.078, 0.150), smoothstep(0.35, 0.95, pool.x) * smoothstep(0.42, 0.85, pool.z)), 0.88 * max(smoothstep(0.0, 0.10, thaw) * pool.x, thaw * rillets));
			lie = mix(lie, r.slope, 0.8 * thaw * pool.x);
		}
	}
	// In the low views the light is strong: bare ground is deeper there, and its gentle folds stand out, or it would be one pale sheet.
	float low_look = smoothstep(0.60, 0.16, r.px_km) * (1.0 - snow);
	vec3 deeper = col * mix(vec3(0.62, 0.57, 0.52), vec3(1.0), 0.75 * smoothstep(0.02, 0.4, plants));
	float traced = mix(0.30, 1.0, smoothstep(5.0, 24.0, r.steep));   // (on the flats the runnels are faint, or they would be cracks)
	col = mix(col, deeper * (1.0 + traced * (0.22 * r.wash + 0.14 * r.rill)), max(low_look, 0.42 * smoothstep(9.0, 2.5, r.px_km) * (1.0 - snow)));
	lie += low_look * mix(0.55, 0.95, traced) * (1.0 - smoothstep(20.0, 70.0, r.steep)) * r.fine;
	col = mix(col, white, snow);

	// The sky reaches a valley's floor less than a crest.
	col *= mix(mix(0.78, 1.0, smoothstep(-1.0, 0.15, r.ridge)), 1.0, clamp(0.65 * snow + 0.8 * plain, 0.0, 1.0));
	rough = mix(0.93, 0.62, snow);
}
