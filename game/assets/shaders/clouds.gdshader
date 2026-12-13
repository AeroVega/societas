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

uniform float shell = 1.016;       // radius of the shell (globe radii)
uniform float opacity = 1.0;       // fades the shell out of the data overlays
uniform float drift = 1.0;         // 0 holds the shapes still (reduced motion)
uniform float cloud_amount = 1.0;  // 0 hides the clouds (the ash, haze and steam stay)
// The homeland's close-up view (sprint 5): the weather thins so the land
// reads, except under a paid rain, and fine detail breaks up the cloud edges
// a camera close to the ground would otherwise see as soft blobs.
uniform float near_thin = 1.0;     // cloud opacity outside paid rain, close up
uniform float near_detail = 0.0;   // 0 from orbit, 1 close up

varying float v_cloud;
varying vec2 v_wind;
varying vec4 v_air;
varying float v_rain;
varying vec3 sphere_dir;

void vertex() {
	int id = int(CUSTOM0.x + 0.5);
	sphere_dir = normalize(VERTEX);
	VERTEX = sphere_dir * shell;
	v_cloud = fetch_d(id).r;
	v_wind = fetch_b(id).gb;
	v_air = fetch_e(id);
	v_rain = fetch_f(id).z;
}

float clouds_at(vec3 p) {
	// Large weather systems, then the ragged detail inside them.
	float base = fbm(p * 7.0, 3);
	float detail = fbm(p * 26.0 + vec3(3.1, 7.4, 1.9), 3);
	float fine = near_detail > 0.0 ? (fbm(p * 140.0 + vec3(5.3, 1.1, 8.7), 3) - 0.5) * 0.35 * near_detail : 0.0;
	return base * 0.65 + detail * 0.4 + fine;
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

	float steam = v_air.z;
	float ash = v_air.x;
	float haze = v_air.y;

	// Compute cloud density first with exact hierarchical bounds so clear sky
	// and solid cloud interiors skip expensive fine 3D noise octaves (identical output).
	float cover = clamp(v_cloud, 0.0, 1.0);
	float density = 0.0;
	if (cloud_amount > 0.0) {
		float edge = 0.76 - cover * 0.4;
		float lo_e = edge - 0.1;
		float hi_e = edge + 0.2;
		float fine_hi = 0.13125 * near_detail + 0.03;
		float fine_lo = 0.175 * near_detail + 0.03;
		float base_n = mix(fbm(pa * 7.0, 3), fbm(pb * 7.0, 3), w) * 0.65;
		if (base_n + 0.35 + fine_hi > lo_e) {
			float mid_n = base_n + mix(fbm(pa * 26.0 + vec3(3.1, 7.4, 1.9), 3),
				fbm(pb * 26.0 + vec3(3.1, 7.4, 1.9), 3), w) * 0.4;
			if (mid_n - fine_lo >= hi_e) {
				density = 1.0;
			} else if (mid_n + fine_hi > lo_e) {
				float fine = near_detail > 0.0 ? (mix(
					fbm(pa * 140.0 + vec3(5.3, 1.1, 8.7), 3),
					fbm(pb * 140.0 + vec3(5.3, 1.1, 8.7), 3), w) - 0.5) * 0.35 * near_detail : 0.0;
				density = smoothstep(lo_e, hi_e, mid_n + fine + 0.06 * (value_noise(pa * 90.0) - 0.5));
			}
		}
	}

	if (density <= 0.0 && steam <= 0.002 && ash <= 0.002 && haze <= 0.002) {
		ALBEDO = vec3(0.0);
		ALPHA = 0.0;
	} else {
		// Lit by the sun, through the local air; the night side keeps a faint grey.
		float sun_h = dot(up, sun_dir);
		float day = mix(1.0, smoothstep(-0.18, 0.12, sun_h), day_night);
		vec3 light = sunlight(mix(1.0, max(sun_h, 0.0), day_night), v_air.x * 0.5, v_air.y * 0.5);
		vec3 lit_c = mix(vec3(0.012, 0.016, 0.03), light, day);
		float limb = clamp(dot(NORMAL, VIEW), 0.0, 1.0);

		vec4 acc = vec4(0.0);
		// Steam: low, quick wisps over warm seas.
		if (steam > 0.002) {
			float ns = mix(fbm(pa * 48.0 + vec3(1.3), 3), fbm(pb * 48.0 + vec3(4.1), 3), w);
			float a = smoothstep(0.62 - 0.3 * steam, 0.9, ns) * steam * 0.85;
			acc = over(acc, vec3(0.93, 0.95, 0.97) * lit_c, a);
		}
		// Clouds: cover sets how much of the noise becomes cloud.
		if (density > 0.0) {
			// Thicker cloud is a little greyer underneath.
			vec3 c = vec3(0.97, 0.98, 1.0) * mix(1.0, 0.82, smoothstep(0.6, 1.0, density) * cover) * lit_c;
			// Under a paid rain the cloud is dark and heavy with rain.
			c *= mix(1.0, 0.62, clamp(v_rain * 1.5, 0.0, 1.0));
			float thin = mix(near_thin, 1.0, clamp(v_rain * 2.0, 0.0, 1.0));
			acc = over(acc, c, density * 0.88 * cloud_amount * thin * mix(0.55, 1.0, limb));
		}
		// Ash: shreds drifting downwind, dense over the vent. Eruption columns
		// punch through the weather, so the ash lies over the clouds.
		if (ash > 0.002) {
			float na = mix(fbm(pa * 15.0 + vec3(7.7), 4), fbm(pb * 15.0 + vec3(2.2), 4), w);
			float fine = mix(value_noise(pa * 70.0), value_noise(pb * 70.0 + vec3(3.3)), w);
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
			float nh = mix(value_noise(pa * 9.0), value_noise(pb * 9.0), w);
			float edge_on = (1.0 - limb) * (1.0 - limb);
			float path = 0.35 + 3.5 * edge_on;
			float a = (1.0 - exp(-haze * path * 0.6)) * (0.85 + 0.15 * nh) * 0.5;
			// A dull sulfur haze: it dims more than it whitens.
			acc = over(acc, vec3(0.46, 0.43, 0.35) * lit_c, a);
		}
		float alpha = clamp(acc.a, 0.0, 1.0) * opacity;
		ALBEDO = acc.a > 1e-4 ? acc.rgb / acc.a : vec3(0.0);
		ALPHA = alpha;
	}
}
