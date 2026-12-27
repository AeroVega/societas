// The air shell: a layer a little above the surface, built on the smooth
// globe mesh, so each vertex is one cell. It draws what the simulation says
// the air holds, bottom to top:
// - steam over warm seas (texture E), low white wisps;
// - the ordinary cloud from the simulation's cloud cover (texture D), in
//   streaks and fields along the wind, with cells over cold seas;
// - the storms alive now (sky_storms.gdshaderinc): cyclones, fronts,
//   thunderstorm clusters, rain lows and dust, lit from the sun's side, with
//   their shadows and their lightning;
// - ash from erupting provinces and comet strikes (texture E), grey-brown
//   and torn into drifting shreds, above the weather as eruption columns are;
// - sulfate haze (texture E), a milky veil, thickest toward the limb.
// The shapes are noise carried along the cell's wind, so they drift with the
// trade winds and the westerlies and swirl where the winds turn.
shader_type spatial;
render_mode unshaded, blend_mix, cull_back, depth_draw_never, shadows_disabled;

#include "res://assets/shaders/globe_common.gdshaderinc"

uniform sampler2D terrain_noise_tex : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform sampler3D cloud_volume : repeat_enable, filter_linear;
uniform float shell = 1.016;       // radius of the shell (globe radii)
uniform float opacity = 1.0;       // fades the shell out of the data overlays
uniform float drift = 1.0;         // 0 holds the shapes still (reduced motion)
uniform float cloud_amount = 1.0;  // 0 hides the clouds (the ash, haze and steam stay)
uniform float cover_shown = 1.0;   // how far the sky has gone from the last season's cover to this one's (SimCore.clouds_shown)
uniform float sky_detail = 1.0;    // the graphics preset's cloud detail: below 1 the finer grain is left out
// The homeland's close-up view (sprint 5): the weather thins so the land
// reads (a cast's own weather is drawn low down, by the air pass), and fine detail breaks up the cloud edges
// a camera close to the ground would otherwise see as soft blobs.
// Below THIN_FULL (globe radii, about 500 km: the height a flight comes down to the land at) the cloud is
// as thin as the close view wants it; from THIN_NONE (1,000 km) up it is as solid as it is.
uniform float near_thin = 1.0;     // cloud opacity close up
uniform float held_thin = 1.0;     // and thinner still while a forecast is held, so both ends show their land
const float THIN_FULL = 0.078;
const float THIN_NONE = 0.160;
uniform float near_detail = 0.0;   // 0 from orbit, 1 close up
uniform float calm_glow = 0.0;     // Reduce flashes: a steady faint light deep in the strong storms at night, in place of strokes
global uniform float u_camera_altitude;

// The shell is the sky from above all the way down: as the camera descends it sinks toward the clouds'
// own height (`shell`) and then gives way to the air pass, which draws the same storms over the land
// (air_view.gd, Globe.set_shell_handover).
uniform float shell_share = 1.0;
uniform float shell_fair = 1.0;   // how much of the ordinary cloud the shell draws: the air pass has it close down
// Close down, the shell opens round what the player looks at, as the air pass's clouds do
// (AirView._open_up): ways from the camera in the world, the reach of each, and how far it has opened.
uniform vec4 shell_ways[3];
uniform vec3 shell_opened = vec3(0.0);

#include "res://assets/shaders/sky_storms.gdshaderinc"

varying float v_cloud;
varying vec2 v_wind;
varying vec4 v_air;
varying float v_cold_sea;
varying vec3 sphere_dir;

void vertex() {
	int id = int(CUSTOM0.x + 0.5);
	sphere_dir = normalize(VERTEX);
	// Relief is drawn many times too high and would stick out through the shell: it is lifted over what comes
	// near it (a smoothed height: this vertex and a few round it, through the mesh's own spacing). Close down it
	// clears the ground by less, and is never lifted to the camera, which would hide it from above.
	vec4 ground = fetch_a(id);
	float stands = max(ground.r - ocean_level, 0.0) * exaggeration / radius_m;
	float margin = mix(0.0025, 0.006, smoothstep(0.075, 0.22, u_camera_altitude));
	float raised = min(max(stands + margin - (shell - 1.0), 0.0), max(u_camera_altitude * 0.8 - (shell - 1.0), 0.0));
	VERTEX = sphere_dir * (shell + raised);
	float two = fetch_d(id).r;   // two covers in one number (SimCore::ease_seasons)
	float from = floor(two / 45.0);
	v_cloud = mix(from, two - 45.0 * from, cover_shown) / 44.0;
	v_wind = fetch_b(id).gb;
	v_air = fetch_e(id);
	// Where the cold sea turns the sky into cells.
	v_cold_sea = step(ground.r, ocean_level) * smoothstep(21.0, 11.0, ground.g) * smoothstep(-6.0, 3.0, ground.g);
}

vec3 cloud_tri_w(vec3 dir) {
	vec3 a = dir * dir;
	vec3 b = a * a;
	vec3 w = b * b;
	w /= max(w.x + w.y + w.z, 1e-5);
	w = max(w - vec3(0.04), vec3(0.0));
	return w / max(w.x + w.y + w.z, 1e-5);
}

// Hardware-mipmapped 5-octave FBM noise sampled from terrain_noise_tex instead of 3D lattice loops.
float cloud_tex(vec3 p, vec3 tw) {
	vec3 q = p * 0.18;
	float r = 0.0;
	if (tw.x > 0.0) r += texture(terrain_noise_tex, q.yz).r * tw.x;
	if (tw.y > 0.0) r += texture(terrain_noise_tex, q.xz).r * tw.y;
	if (tw.z > 0.0) r += texture(terrain_noise_tex, q.xy).r * tw.z;
	return r * 0.875;
}

float cloud_fine_tex(vec3 p, vec3 tw) {
	vec3 q = p * 0.18;
	float r = 0.0;
	if (tw.x > 0.0) r += texture(terrain_noise_tex, q.yz).b * tw.x;
	if (tw.y > 0.0) r += texture(terrain_noise_tex, q.xz).b * tw.y;
	if (tw.z > 0.0) r += texture(terrain_noise_tex, q.xy).b * tw.z;
	return r * 0.875;
}

// How much cloud stands at a place (its drifting twin `pb` mixed in by `w`), and how high it billows.
// Weather systems come from the flat noise, drawn out east and west into streaks and fields; the billows
// and their torn edges from the volume the clouds near the ground are made of. Over cold seas the billows
// gather into cells (`cells`: 0 none, up to 1; `closed`: 1 full cells with dark lanes, 0 rings round clear
// middles). Exact bounds let clear sky and solid interiors skip fine taps.
// `fine`: how much the smallest lumps count in the height that is lit (close up).
float cloud_at(vec3 pa, vec3 pb, vec3 tw, float w, float cover, float cells, float closed, bool want_torn, float fine, out float height) {
	float edge = 0.775 - cover * 0.42;
	float lo_e = edge - 0.05;
	float hi_e = edge + 0.15;
	// (Drawn out east and west, but never so far that the lumps turn to hair.)
	const vec3 STREAKED = vec3(1.0, 1.6, 1.0);
	float streaks = mix(cloud_tex(pa * STREAKED * 3.3, tw), cloud_tex(pb * STREAKED * 3.3, tw), w);
	float clumps = mix(cloud_tex(pa * 8.0, tw), cloud_tex(pb * 8.0, tw), w);
	// The long fields count for most, so fair-weather cloud comes in lines and banks with clear sea between.
	height = (streaks - 0.44) * 0.62 + 0.255 + clumps * 0.17;
	if (height + 0.36 <= lo_e) return 0.0;
	float billow = mix(textureLod(cloud_volume, pa * 3.1, 0.0).r, textureLod(cloud_volume, pb * 3.1, 0.0).r, w);
	height += billow * 0.19;
	if (height + 0.19 <= lo_e) return 0.0;
	// (Slantwise through the volume, so its repeating cube does not show close up.)
	vec2 puff = mix(textureLod(cloud_volume, (pa + pa.yzx * 0.21) * 9.1 + 0.4, 0.0).rg, textureLod(cloud_volume, (pb + pb.yzx * 0.21) * 9.1 + 0.4, 0.0).rg, w);
	height += puff.r * 0.10 + 0.04;
	if (cells > 0.01) {
		// (Bent by the billows and the puffs, so the cells never stand in rows.)
		vec3 bend_c = vec3(billow - 0.4, puff.r - 0.5, puff.g - 0.5) * vec3(0.10, 0.07, 0.07);
		float cell = mix(textureLod(cloud_volume, (pa + pa.zxy * 0.17 + bend_c) * 6.1 + 0.21, 0.0).g,
				textureLod(cloud_volume, (pb + pb.zxy * 0.17 + bend_c) * 6.1 + 0.21, 0.0).g, w);
		float full = smoothstep(0.30, 0.68, cell);
		float ring = 1.0 - smoothstep(0.34, 0.62, cell);
		height += (mix(ring, full, closed) - 0.45) * 0.12 * cells;
	}
	float base_h = height + (puff.g - 0.5) * 0.10;
	if (fine <= 0.0 && (!want_torn || base_h + 0.035 <= lo_e || base_h - 0.035 >= hi_e)) {
		return smoothstep(lo_e, hi_e, base_h);
	}
	float torn = mix(textureLod(cloud_volume, pa * 23.0, 0.0).g, textureLod(cloud_volume, pb * 23.0, 0.0).g, w);
	height += (torn - 0.5) * 0.09 * fine;
	return smoothstep(lo_e, hi_e, base_h + (torn - 0.5) * 0.07);
}

// Over (premultiplied): a layer of colour `c` and coverage `a` on top of `acc`.
vec4 over(vec4 acc, vec3 c, float a) {
	return vec4(acc.rgb * (1.0 - a) + c * a, acc.a + a * (1.0 - acc.a));
}

void fragment() {
	vec3 up = normalize(sphere_dir);
	vec3 east = east_at(up);
	vec3 north = cross(up, east);
	vec3 wind = east * v_wind.x + north * v_wind.y;
	// About 0.004 radians a second at 10 m/s: weather you can watch move.
	vec3 travel = wind * 0.0004 * drift;
	vec2 ph = flow_phases(18.0);
	float w = abs(1.0 - 2.0 * ph.x);

	float steam = v_air.z;
	float ash = v_air.x;
	float haze = v_air.y;
	float far_view = 1.0 - near_detail;
	float sun_h = dot(up, sun_dir);

	// A short step along the surface toward the sun: longer when it is low, so shadows lengthen.
	vec3 toward = sun_dir - up * sun_h;
	toward /= max(length(toward), 0.25);
	float low_sun = 1.0 / clamp(sun_h + 0.10, 0.10, 1.0);

	Sky storm = Sky(0.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.0, 0.0, 0.0, 0.0, 0.0, vec3(0.0), 0.0, 0.5, 0.0, 0.0, 0.0);
	if (cloud_amount > 0.0) {
		vec2 sph = flow_phases(34.0);
		float sw = abs(1.0 - 2.0 * sph.x);
		storm = storms_at(up, toward * clamp(length(fwidth(up)) * 6.0, 0.0006, 0.0017) * min(low_sun, 3.5), sph * drift,
				mix(0.0, sw, drift), length(fwidth(up)), sky_detail);
	}

	// Compute cloud density first with exact hierarchical bounds so clear sky
	// and solid cloud interiors skip finer noise taps cleanly.
	float cover = clamp(v_cloud, 0.0, 1.0);
	float density = 0.0;
	float height = 0.0;
	float relief = 0.0;     // -1 the far side of a billow from the sun, 1 the side turned to it
	float px = length(fwidth(up));
	float cast_on = 0.0;    // the shadow the cloud beside this place throws on the surface here
	vec3 tw = cloud_tri_w(up);
	// Weather's own shapes: the pattern is bent by slow eddies, gathered into fields and drawn apart by
	// clear lanes, so that no part of it reads as even cotton.
	vec2 eddy_a = textureLod(cloud_volume, up * 1.13 + vec3(0.19, 0.47, 0.71), 0.0).rg;
	vec2 eddy_b = textureLod(cloud_volume, up * 1.13 + vec3(0.63, 0.29, 0.11), 0.0).rg;
	vec3 bend = vec3(eddy_a.r - 0.4, eddy_b.r - 0.4, eddy_a.r - eddy_b.r);
	float gathered = smoothstep(0.18, 0.62, eddy_a.r);
	cover *= (0.55 + 0.75 * gathered) * (1.0 - 0.3 * (1.0 - smoothstep(0.08, 0.30, cover)));
	// The belts of the sky, on top of what the climate holds: clusters of towers along the warm middle, clearer
	// subtropics and a busy track of weather beyond them.
	float away = abs(up.y);
	cover = pow(cover, 0.52) * (1.0 - 0.30 * smoothstep(0.20, 0.32, away) * (1.0 - smoothstep(0.45, 0.60, away)));
	cover += 0.34 * (1.0 - smoothstep(0.08, 0.24, away)) * smoothstep(0.40, 0.60, eddy_b.g) * smoothstep(0.02, 0.15, cover);
	cover += 0.14 * smoothstep(0.55, 0.70, away) * smoothstep(0.04, 0.20, cover);
	// A front draws the cloud round it into itself.
	cover = mix(cover, max(cover, 0.52), storm.feed * 0.6);
	// (The cold air behind a front is the poorer for cloud: the dry slot opens into it.)
	cover = clamp(cover * (1.0 - storm.clear) * (1.0 - 0.30 * storm.cells), 0.0, 1.0) * shell_fair;
	if (cloud_amount > 0.0 && cover > 0.005) {
		vec3 base = normalize(up + storm.twist) + bend * 0.045;
		vec3 pa = base - travel * ph.x * 18.0;
		vec3 pb = base - travel * ph.y * 18.0 + vec3(0.37, 0.11, 0.53);
		float cells = v_cold_sea * far_view * step(0.7, sky_detail) * smoothstep(0.38, 0.62, eddy_b.r) * smoothstep(0.40, 0.62, eddy_a.g);
		float closed = smoothstep(0.35, 0.65, eddy_b.r);
		// Behind a cold front the sky breaks into cells.
		cells = max(cells, storm.cells * far_view * step(0.7, sky_detail));
		float fine_lit = (1.0 - smoothstep(0.00015, 0.00045, px)) * step(0.6, sky_detail);
		density = cloud_at(pa, pb, tw, w, cover, cells, closed, sky_detail > 0.6, fine_lit, height);
		if (density > 0.0 || day_night > 0.01) {
			float beside;
			// (The step toward the sun follows the pixel, so that finer lumps are lit close up.)
			float reach = clamp(px * 6.0, 0.0005, 0.0022);
			float step_on = reach * min(low_sun, 3.0);
			float shadow = cloud_at(pa + toward * step_on, pb + toward * step_on, tw, w, cover, cells, closed, false, fine_lit, beside);
			relief = (height - beside) * 36.0 * pow(0.0022 / reach, 0.6);
			relief *= inversesqrt(1.0 + relief * relief) * day_night * (1.0 - 0.7 * min(cells, 1.0));  // (lit hard, cells read as squiggles)
			cast_on = shadow * (1.0 - density) * 0.32;
		}
	}

	// The storms stand over the ordinary cloud: their tops shade it and the sea.
	float storm_cloud = storm.cloud;
	float tall = storm.top;
	float cast_storm = storm.shade * smoothstep(0.02, 0.35, storm.shade_top - tall * storm_cloud) * (1.0 - storm.dust);
	cast_on = max(cast_on * (1.0 - storm_cloud), cast_storm * 0.34 * (1.0 - storm_cloud * 0.7));
	cast_on *= far_view * day_night * smoothstep(-0.04, 0.16, sun_h) * cloud_amount;

	bool nothing = density <= 0.0 && storm_cloud <= 0.0 && storm.thin <= 0.002 && storm.dust <= 0.0 && cast_on <= 0.002
			&& steam <= 0.002 && ash <= 0.002 && haze <= 0.002;
	float glow = 0.0;
	if (stroke_count > 0 && cloud_amount > 0.0) {
		float g = strokes_at(up, textureLod(cloud_volume, up * 61.0, 0.0).r, length(fwidth(up)));
		glow = g * (0.08 + 0.92 * smoothstep(0.0, 0.6, max(storm.bolt, storm_cloud * 0.6 + storm.thin * 0.3)));
	}

	if (nothing && glow <= 0.002) {
		ALBEDO = vec3(0.0);
		ALPHA = 0.0;
	} else {
		// Lit by the sun, through the local air; the night side keeps a faint grey.
		// High tops catch the sun a little past the terminator.
		float lift = max(tall * storm_cloud, 0.25 * density);
		float day = mix(1.0, smoothstep(-0.17 - lift * 0.06, 0.13, sun_h), day_night);
		vec3 light = sunlight(mix(1.0, max(sun_h + lift * 0.05, 0.0), day_night), v_air.x * 0.5, v_air.y * 0.5);
		// Low sun turns the cloud warm.
		float evening = smoothstep(0.34, 0.02, abs(sun_h - 0.02)) * day_night;
		light *= mix(vec3(1.0), vec3(1.16, 0.86, 0.66), evening);
		vec3 lit_c = mix(vec3(0.012, 0.016, 0.03), light, day);
		float night = 1.0 - day;
		float limb = clamp(dot(NORMAL, VIEW), 0.0, 1.0);
		// How solid the cloud is from this height, and how much more of it lies along a slanting look: cover
		// rises toward the limb, and only the last sliver of the rim fades, so that no hard edge shows.
		float thin_by = mix(near_thin, 1.0, smoothstep(THIN_FULL, THIN_NONE, u_camera_altitude)) * held_thin;
		float slant_path = 1.0 / max(limb, 0.35);
		float rim_fade = smoothstep(0.0, 0.14, limb);

		vec4 acc = vec4(0.0, 0.0, 0.0, cast_on * thin_by);
		// Steam: low, quick wisps over warm seas.
		if (steam > 0.002) {
			vec3 pa = up - travel * ph.x * 18.0;
			vec3 pb = up - travel * ph.y * 18.0 + vec3(0.37, 0.11, 0.53);
			float ns = mix(cloud_tex(pa * 48.0 + vec3(1.3), tw), cloud_tex(pb * 48.0 + vec3(4.1), tw), w);
			float a = smoothstep(0.62 - 0.3 * steam, 0.9, ns) * steam * 0.85;
			acc = over(acc, vec3(0.93, 0.95, 0.97) * lit_c, a);
		}
		// Clouds: cover sets how much of the noise becomes cloud.
		if (density > 0.0) {
			// Thicker cloud stands brighter; its height keeps on varying where its cover is already whole.
			float stands = smoothstep(-0.02, 0.38, height - (0.775 - cover * 0.42));
			vec3 c = mix(vec3(0.62, 0.68, 0.79), vec3(0.99, 0.99, 0.99), stands) * lit_c;
			// Billows are bright toward the sun and blue-grey behind: the storms' own light.
			vec3 shaded = mix(vec3(0.56, 0.63, 0.77), vec3(1.04, 1.01, 0.97), smoothstep(-0.9, 0.6, relief));
			c *= mix(vec3(1.0), shaded, day_night);
			c += vec3(0.017, 0.024, 0.042) * night * density * day_night;
			// Under a storm's shadow.
			c *= 1.0 - 0.25 * cast_storm * day;
			float a = min(density * 0.93 + 0.07 * smoothstep(0.75, 0.97, density), 1.0);
			a = 1.0 - pow(1.0 - a, slant_path);
			acc = over(acc, c, a * cloud_amount * thin_by * rim_fade);
		}
		if (cloud_amount > 0.0) {
			// The storms stay plainer than the fair-weather cloud when it thins close up, so that they read.
			float storm_near = mix(1.0, thin_by, 0.4);
			// Dust: a tan wall low over the ground.
			if (storm.dust > 0.0) {
				vec3 tan_c = mix(vec3(0.34, 0.18, 0.08), vec3(0.80, 0.57, 0.33), storm.dust_tone);
				acc = over(acc, tan_c * mix(vec3(0.012, 0.014, 0.022), light, day), storm.dust * 0.96 * cloud_amount * storm_near);
			}
			// The storms' thick cloud: whiter the higher it stands, shaded on the side away from the sun.
			if (storm_cloud > 0.0) {
				float slope = clamp((tall - storm.shade_top) * 5.0, -1.0, 1.0) * day_night;
				float hollow = smoothstep(0.55, 0.05, tall);
				vec3 c = mix(vec3(0.80, 0.83, 0.90), vec3(0.97, 0.968, 0.962), smoothstep(0.15, 0.95, tall));
				c *= 1.0 - 0.08 * hollow;
				c *= mix(vec3(0.62, 0.69, 0.83), vec3(1.05, 1.025, 0.99), smoothstep(-0.9, 0.55, slope));
				// The lumps, bright toward the sun and blue-grey behind, darker in the troughs between.
				// (From far off the small lumps would only speckle: their light comes up as the eye comes down.)
				float near_lumps = 1.0 - smoothstep(0.00022, 0.00060, px);
				float bumps = storm.bump * mix(0.75, 1.20, near_lumps);
				bumps *= day_night / sqrt(1.0 + bumps * bumps);  // (A hard limit leaves flat patches that look like holes.)
				c *= mix(vec3(1.0), bumps > 0.0 ? vec3(1.10, 1.08, 1.05) : mix(vec3(0.62, 0.66, 0.74), vec3(0.50, 0.55, 0.65), near_lumps), abs(bumps));
				c *= clamp(mix(0.88, 0.83, near_lumps) + (storm.lump - 0.52) * mix(0.60, 1.30, near_lumps), 0.58, 1.05);
				c *= lit_c;
				// By night thick cloud is a dim blue-grey, and the eye a dark hole in it.
				c += vec3(0.045, 0.062, 0.104) * night * day_night * (0.25 + 0.75 * tall) * (0.45 + 0.55 * storm.deep) * (0.75 + 0.5 * storm.lump);
				float a = min(storm_cloud * mix(mix(0.86, 0.99, storm.deep), 1.02, smoothstep(0.80, 0.97, storm_cloud)), 1.0);
				a = 1.0 - pow(1.0 - a, slant_path);
				acc = over(acc, c, a * cloud_amount * storm_near * rim_fade);
			}
			// High cirrus: thin, the sea shows through.
			if (storm.thin > 0.002) {
				vec3 c = vec3(0.90, 0.93, 0.99) * lit_c + vec3(0.018, 0.026, 0.046) * night * day_night;
				acc = over(acc, c, storm.thin * 0.60 * cloud_amount * storm_near);
			}
		}
		// Ash: shreds drifting downwind, dense over the vent. Eruption columns
		// punch through the weather, so the ash lies over the clouds.
		if (ash > 0.002) {
			vec3 pa = up - travel * ph.x * 18.0;
			vec3 pb = up - travel * ph.y * 18.0 + vec3(0.37, 0.11, 0.53);
			float na = mix(cloud_tex(pa * 15.0 + vec3(7.7), tw), cloud_tex(pb * 15.0 + vec3(2.2), tw), w);
			float fine = mix(cloud_fine_tex(pa * 70.0, tw), cloud_fine_tex(pb * 70.0 + vec3(3.3), tw), w);
			// Like the clouds: more ash turns more of the noise into plume, with
			// ragged edges; thick ash near the vent is nearly opaque.
			float thick = 1.0 - exp(-ash * 1.4);
			float edge = 0.78 - 0.5 * thick;
			float a = smoothstep(edge - 0.05, edge + 0.12, na + 0.08 * fine) * (0.55 + 0.42 * thick);
			vec3 c = mix(vec3(0.08, 0.065, 0.055), vec3(0.24, 0.20, 0.16), smoothstep(0.35, 0.8, na + 0.2 * fine)) * lit_c;
			// Over an erupting province the lava lights the ash from below,
			// plainest by night.
			if (lava_count > 0) {
				vec4 lava = lava_at(up);
				c += vec3(1.0, 0.38, 0.1) * lava.w * (0.25 + 0.55 * (1.0 - day)) * (0.6 + 0.4 * fine);
			}
			acc = over(acc, c, a);
		}
		// Haze: a milky veil, faintly streaked along the wind, thicker toward
		// the limb where the eye looks through more of it.
		if (haze > 0.002) {
			vec3 pa = up - travel * ph.x * 18.0;
			vec3 pb = up - travel * ph.y * 18.0 + vec3(0.37, 0.11, 0.53);
			float nh = mix(cloud_tex(pa * 9.0, tw), cloud_tex(pb * 9.0, tw), w);
			float edge_on = (1.0 - limb) * (1.0 - limb);
			float path = 0.35 + 3.5 * edge_on;
			float a = (1.0 - exp(-haze * path * 0.6)) * (0.85 + 0.15 * nh) * 0.5;
			// A dull sulfur haze: it dims more than it whitens.
			acc = over(acc, vec3(0.46, 0.43, 0.35) * lit_c, a);
		}
		// Lightning lights the cloud from within: the billows in the way show as darker shapes.
		float shine = mix(1.0, 0.30, day);
		if (glow > 0.002) {
			vec3 bolt_c = mix(vec3(0.30, 0.42, 0.95), vec3(0.85, 0.90, 1.0), clamp(glow - 0.15, 0.0, 1.0));
			float billows = 0.55 + 0.9 * textureLod(cloud_volume, up * 37.0, 0.0).r;
			float add_a = (1.0 - exp(-1.15 * glow * billows * shine)) * 0.92 * cloud_amount;
			acc = over(acc, bolt_c * (0.8 + 0.3 * glow), add_a);
		}
		if (calm_glow > 0.0 && storm.charge > 0.0 && night > 0.0) {
			// It follows the cloud's own cover, so it has no edges of its own.
			float g = storm.charge * smoothstep(0.15, 1.0, storm_cloud) * (0.45 + 0.55 * tall) * night * calm_glow;
			acc = over(acc, vec3(0.34, 0.44, 0.74) * (0.75 + 0.5 * clamp(storm.lump, 0.0, 1.0)), g * 0.36);
		}
		float alpha = clamp(acc.a, 0.0, 1.0);
		// The sea's glint is far brighter than white: where it lies, what cloud there is counts for more, so
		// that thin cloud lets it through dimmed and no white ball stands on top of the clouds.
		if (alpha > 0.0) {
			vec3 eye_at = (inverse(MODEL_MATRIX) * INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz;
			float glint = pow(max(dot(up, normalize(sun_dir + normalize(eye_at))), 0.0), 40.0) * day * thin_by;
			alpha = 1.0 - pow(max(1.0 - alpha, 0.0), 1.0 + 3.0 * glint);
		}
		alpha *= opacity;
		alpha *= shell_share;
		if (shell_opened.x + shell_opened.y + shell_opened.z > 0.0) {
			vec3 way = normalize((INV_VIEW_MATRIX * vec4(VERTEX, 1.0)).xyz - CAMERA_POSITION_WORLD);
			float opened = 0.0;
			for (int i = 0; i < 3; i++) {
				opened = max(opened, shell_opened[i] * (1.0 - smoothstep(0.05, 1.15, length(way - shell_ways[i].xyz) / max(shell_ways[i].w, 1e-3))));
			}
			alpha *= 1.0 - 0.75 * opened;
		}
		ALBEDO = acc.a > 1e-4 ? acc.rgb / acc.a : vec3(0.0);
		ALPHA = alpha;
	}
}
