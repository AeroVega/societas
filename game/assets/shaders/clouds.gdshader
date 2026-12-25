// The air shell: a layer a little above the surface, built on the smooth
// globe mesh, so each vertex is one cell. It draws what the simulation says
// the air holds, bottom to top:
// - steam over warm seas (texture E), low white wisps;
// - clouds from the simulation's cloud cover (texture D);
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
// The homeland's close-up view (sprint 5): the weather thins so the land
// reads (a cast's own weather is drawn low down, by the air pass), and fine detail breaks up the cloud edges
// a camera close to the ground would otherwise see as soft blobs.
uniform float near_thin = 1.0;     // cloud opacity close up
uniform float near_detail = 0.0;   // 0 from orbit, 1 close up
global uniform float u_camera_altitude;

// The camera climbs through this shell (1.016) on its way to orbit, and its near plane would cut the
// part right under it in a straight line across the picture (playtest R70). So the shell gathers from
// nothing over the heights where the clouds near the ground thin out (AirView.FULL to TOP), and what
// lies close in front of the camera stays clear until the camera is well above.
uniform vec2 passage = vec2(0.0155, 0.034);   // Globe.SHELL_INSIDE, SHELL_WHOLE
const vec2 PASSAGE_NEAR = vec2(0.004, 0.060);

varying float v_cloud;
varying vec2 v_wind;
varying vec4 v_air;
varying vec3 sphere_dir;

void vertex() {
	int id = int(CUSTOM0.x + 0.5);
	sphere_dir = normalize(VERTEX);
	VERTEX = sphere_dir * shell;
	float two = fetch_d(id).r;   // two covers in one number (SimCore::ease_seasons)
	float from = floor(two / 45.0);
	v_cloud = mix(from, two - 45.0 * from, cover_shown) / 44.0;
	v_wind = fetch_b(id).gb;
	v_air = fetch_e(id);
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
// Weather systems come from the flat noise; the billows and their torn edges from the volume the
// clouds near the ground are made of. Exact bounds let clear sky and solid interiors skip fine taps.
float cloud_at(vec3 pa, vec3 pb, vec3 tw, float w, float cover, bool want_torn, out float height) {
	float edge = 0.76 - cover * 0.4;
	float lo_e = edge - 0.1;
	float hi_e = edge + 0.2;
	height = mix(cloud_tex(pa * 7.0, tw), cloud_tex(pb * 7.0, tw), w) * 0.65;
	if (height + 0.46 <= lo_e) return 0.0;
	float billow = mix(textureLod(cloud_volume, pa * 3.1, 0.0).r, textureLod(cloud_volume, pb * 3.1, 0.0).r, w);
	height += billow * 0.24;
	if (height + 0.23 <= lo_e) return 0.0;
	vec2 puff = mix(textureLod(cloud_volume, pa * 9.5 + 0.4, 0.0).rg, textureLod(cloud_volume, pb * 9.5 + 0.4, 0.0).rg, w);
	height += puff.r * 0.15;
	float base_h = height + (puff.g - 0.5) * 0.09;
	if (!want_torn || base_h + 0.035 <= lo_e || base_h - 0.035 >= hi_e) {
		return smoothstep(lo_e, hi_e, base_h);
	}
	float torn = mix(textureLod(cloud_volume, pa * 23.0, 0.0).g, textureLod(cloud_volume, pb * 23.0, 0.0).g, w);
	return smoothstep(lo_e, hi_e, base_h + (torn - 0.5) * 0.06);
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
	vec3 pa = up - travel * ph.x * 18.0;
	vec3 pb = up - travel * ph.y * 18.0 + vec3(0.37, 0.11, 0.53);
	vec3 tw = cloud_tri_w(up);

	float steam = v_air.z;
	float ash = v_air.x;
	float haze = v_air.y;

	// Compute cloud density first with exact hierarchical bounds so clear sky
	// and solid cloud interiors skip finer noise taps cleanly.
	float cover = clamp(v_cloud, 0.0, 1.0);
	float density = 0.0;
	float relief = 0.0;     // -1 the far side of a billow from the sun, 1 the side turned to it
	float cast = 0.0;       // the shadow the cloud beside this place throws on the surface here
	if (cloud_amount > 0.0 && cover > 0.005) {
		float height;
		density = cloud_at(pa, pb, tw, w, cover, true, height);
		float far = 1.0 - near_detail;
		if (far > 0.0 && day_night > 0.01) {
			vec3 toward = sun_dir - up * dot(up, sun_dir);
			toward /= max(length(toward), 0.25);
			float beside;
			float shadow = cloud_at(pa + toward * 0.012, pb + toward * 0.012, tw, w, cover, false, beside);
			relief = clamp((height - beside) * 19.0, -1.0, 1.0) * far * day_night;
			cast = shadow * (1.0 - density) * 0.55 * far * day_night * smoothstep(-0.02, 0.15, dot(up, sun_dir));
		}
	}

	if (density <= 0.0 && cast <= 0.002 && steam <= 0.002 && ash <= 0.002 && haze <= 0.002) {
		ALBEDO = vec3(0.0);
		ALPHA = 0.0;
	} else {
		// Lit by the sun, through the local air; the night side keeps a faint grey.
		float sun_h = dot(up, sun_dir);
		float day = mix(1.0, smoothstep(-0.18, 0.12, sun_h), day_night);
		vec3 light = sunlight(mix(1.0, max(sun_h, 0.0), day_night), v_air.x * 0.5, v_air.y * 0.5);
		vec3 lit_c = mix(vec3(0.012, 0.016, 0.03), light, day);
		float limb = clamp(dot(NORMAL, VIEW), 0.0, 1.0);

		vec4 acc = vec4(0.0, 0.0, 0.0, cast * cloud_amount * near_thin);
		// Steam: low, quick wisps over warm seas.
		if (steam > 0.002) {
			float ns = mix(cloud_tex(pa * 48.0 + vec3(1.3), tw), cloud_tex(pb * 48.0 + vec3(4.1), tw), w);
			float a = smoothstep(0.62 - 0.3 * steam, 0.9, ns) * steam * 0.85;
			acc = over(acc, vec3(0.93, 0.95, 0.97) * lit_c, a);
		}
		// Clouds: cover sets how much of the noise becomes cloud.
		if (density > 0.0) {
			// Thicker cloud is a little greyer underneath.
			vec3 c = vec3(0.97, 0.98, 1.0) * mix(1.0, 0.82, smoothstep(0.6, 1.0, density) * cover) * lit_c;
			// Billows are bright toward the sun and blue-grey behind.
			vec3 shaded = mix(vec3(0.16, 0.19, 0.26), vec3(0.96, 0.92, 0.87), smoothstep(-0.80, 0.75, relief));
			c *= mix(vec3(1.0), shaded, (1.0 - near_detail) * day_night);
			acc = over(acc, c, density * 0.88 * cloud_amount * near_thin * mix(0.55, 1.0, limb));
		}
		// Ash: shreds drifting downwind, dense over the vent. Eruption columns
		// punch through the weather, so the ash lies over the clouds.
		if (ash > 0.002) {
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
			float nh = mix(cloud_tex(pa * 9.0, tw), cloud_tex(pb * 9.0, tw), w);
			float edge_on = (1.0 - limb) * (1.0 - limb);
			float path = 0.35 + 3.5 * edge_on;
			float a = (1.0 - exp(-haze * path * 0.6)) * (0.85 + 0.15 * nh) * 0.5;
			// A dull sulfur haze: it dims more than it whitens.
			acc = over(acc, vec3(0.46, 0.43, 0.35) * lit_c, a);
		}
		float alpha = clamp(acc.a, 0.0, 1.0) * opacity;
		float climbed = smoothstep(passage.x, passage.y, u_camera_altitude);
		alpha *= climbed * mix(smoothstep(PASSAGE_NEAR.x, PASSAGE_NEAR.y, length(VERTEX)), 1.0, climbed * climbed);
		ALBEDO = acc.a > 1e-4 ? acc.rgb / acc.a : vec3(0.0);
		ALPHA = alpha;
	}
}
