// The air: one pass over the finished picture that puts the land, the trees, the houses and the
// water in the same weather. Close to the ground it draws
//   - the sky and its clouds, marched as volumes and lit by the sun they hide;
//   - the clouds' shadows moving over everything below them;
//   - haze that deepens with distance, mist lying in the low ground, and the shafts of light and
//     shade the clouds cut through both;
//   - rain curtains under a storm and its lightning, and dust walls over the deserts.
// It is drawn before the other transparent things. Its colour is what the air adds; one less its
// alpha is what it lets through. The camera's distances are planet radii, the air's are kilometres.
shader_type spatial;
render_mode unshaded, blend_premul_alpha, fog_disabled, cull_disabled, depth_draw_never, depth_test_disabled, shadows_disabled;

#define AIR_FIELD
#include "res://assets/shaders/air.gdshaderinc"

global uniform float u_planet_time;
global uniform float u_weather_on;

uniform sampler2D scene_depth : hint_depth_texture, repeat_disable, filter_nearest;
uniform sampler3D cloud_volume : repeat_enable, filter_linear;
uniform float planet_km = 6371.0;
uniform vec3 sun_ws = vec3(0.0, 1.0, 0.0);
uniform vec3 tint = vec3(1.0);        // the planet's own sky against the Earth's
uniform float relief_km = 0.05;       // how deep mist lies: it grows with the height of the view
uniform int cloud_steps = 24;
uniform int air_steps = 10;
uniform vec4 flash = vec4(0.0);       // lightning: where (x, z over the cloud map, from the camera), and how bright
uniform vec2 dust_from = vec2(1.0, 0.0);  // the way the dust wall comes from
uniform float aurora = 0.0;           // how strongly the northern (or southern) lights burn here tonight

uniform float warm = 0.0;              // a cast that warms the land gilds the light, one that cools it pales it
uniform float clear = 0.0;             // air washed of its haze
uniform vec4 clearing[3];             // where the weather opens for the player: a way from the camera, and the angle it reaches
uniform vec3 clearing_on = vec3(0.0); // how far each has opened
uniform float field_rain = 0.0;       // the hardest rain of the storms round the view, 0..1
uniform float gale = 0.0;             // how hard it blows where the camera looks, 0..1
uniform vec2 gale_way = vec2(1.0, 0.0);   // and toward where, along the air frame's x and z
uniform vec2 rain_lean = vec2(0.62, 0.20);   // how far the wind carries the rain for each unit it falls

varying flat vec3 v_sun;

void vertex() {
	POSITION = vec4(VERTEX.xy, 1.0, 1.0);
	v_sun = air_dir(normalize(sun_ws));
}

float phase_hg(float mu, float g) {
	float g2 = g * g;
	return (1.0 - g2) / pow(max(1.0 + g2 - 2.0 * g * mu, 1e-3), 1.5);
}

// The distance along a ray (from height `h0`, climbing `dy` a km) to height `h`, over the planet's curve.
float to_height(float h0, float dy, float h, bool from_above) {
	float a = (1.0 - dy * dy) / (2.0 * planet_km);
	float c = h0 - h;
	float disc = dy * dy - 4.0 * a * c;
	if (disc <= 0.0) return 1e6;
	return from_above ? 2.0 * c / max(-dy + sqrt(disc), 1e-6) : -2.0 * c / max(dy + sqrt(disc), 1e-6);
}

// How far the weather opens along a ray: round the pointer, the place looked at and the place selected.
float opened(vec3 d) {
	float open = 0.0;
	for (int i = 0; i < 3; i++) {
		if (clearing_on[i] <= 0.0) continue;
		open = max(open, clearing_on[i] * (1.0 - smoothstep(0.35, 1.0, length(d - clearing[i].xyz) / clearing[i].w)));
	}
	return open;
}

// `coarse` 0..1 leaves out what is too small to see at a distance.
float cloud_density(vec3 p, float h01, bool fine, float coarse, float open) {
	float c = air_cover(p.xz, 1.6 + 1.6 * coarse);
	float need = 1.0 - air_amount(p.xz) * 0.78 + 0.42 * open;
	if (c + 0.565 - need - 0.10 * h01 <= 0.0) return 0.0;
	float top = mix(0.30, 1.0, smoothstep(need - 0.12, need + 0.40, c));
	float body = smoothstep(0.0, 0.10, h01) * (1.0 - smoothstep(top * 0.45, top, h01));
	if (body <= 0.0) return 0.0;
	vec3 q = vec3(p.x, p.y * 1.35, p.z);
	float shape = textureLod(cloud_volume, q / 7.4, 0.0).r;
	float d = c + 1.05 * (shape - 0.50) - need + 0.04 - 0.10 * h01;
	d = clamp(d * mix(4.2, 2.6, coarse) * (u_air_at.y > AIR_ABOVE_KM ? 0.55 : 1.0), 0.0, 1.0) * body;
	if (fine && d > 0.0) {
		float wisp = textureLod(cloud_volume, (q + vec3(0.0, -u_planet_time * 0.0012, 0.0)) / 1.05, 0.0).g;
		float billow = textureLod(cloud_volume, q / 2.7 + 0.3, 0.0).r;
		d = clamp(d - ((1.0 - wisp) * 0.34 + (1.0 - billow) * 0.42) * (1.0 - d * 0.7) * (1.0 - 0.75 * coarse), 0.0, 1.0);
	}
	return d;
}

// The clouds along a ray: their light (premultiplied) and, in w, their cover. `far` gets their mean distance.
vec4 clouds(vec3 d, float t_scene, float grain, float open, out float far) {
	far = 60.0;
	if ((u_air_mood.x <= 0.01 && u_air_area.w <= 0.0 && !air_has_storms()) || air_cloud_show() <= 0.003) return vec4(0.0);
	float h0 = u_air_at.y;
	float base = air_cloud_base();
	float depth = air_cloud_depth();
	float roof = base + depth;
	float t0, t1;
	if (h0 < base) {
		t0 = to_height(h0, d.y, base, false);
		t1 = to_height(h0, d.y, roof, false);
	} else if (h0 > roof) {
		t0 = to_height(h0, d.y, roof, true);
		t1 = to_height(h0, d.y, base, true);
	} else {
		t0 = 0.0;
		t1 = d.y > 0.0 ? to_height(h0, d.y, roof, false) : to_height(h0, d.y, base, true);
	}
	t1 = min(min(t1, t_scene), 110.0);
	if (t0 >= t1) return vec4(0.0);
	float span = min(t1 - t0, depth * 7.0);
	int steps = h0 > 10.0 ? cloud_steps * 3 / 4 : cloud_steps;
	float dt = span / float(steps);
	float mu = dot(d, v_sun);
	float phase = mix(phase_hg(mu, -0.18), min(phase_hg(mu, 0.55), 2.4), 0.5);
	// From above the cloud its tops stand in the sun, whatever falls from under it.
	float aloft = smoothstep(log(2.5), log(26.0), log(max(h0, 0.01)));
	float gloom = u_air_mood.y * (1.0 - aloft);
	vec3 sun = air_sun(v_sun.y) * mix(0.92, 0.30, gloom);
	float day = smoothstep(-0.14, 0.12, v_sun.y);
	vec3 ambient_low = mix(vec3(0.044, 0.056, 0.080), vec3(0.017, 0.022, 0.028), gloom) * day + vec3(0.003, 0.005, 0.010);
	vec3 ambient_top = mix(vec3(0.120, 0.160, 0.225), vec3(0.055, 0.065, 0.078), gloom) * day + vec3(0.006, 0.009, 0.018);
	if (h0 > AIR_ABOVE_KM) {   // the tops, seen from above, would otherwise burn out
		sun *= 0.95;
	}
	bool above_storm = h0 > AIR_ABOVE_KM && u_air_area.w * u_air_look.y > 0.01;
	vec3 light = vec3(0.0);
	float through = 1.0;
	float weigh = 0.0;
	float t_sum = 0.0;
	float dt_far = dt * 1.5;         // open air is crossed in long steps, cloud in short ones
	float dt_in = dt * 0.55;
	float t = t0 + dt_far * grain;
	bool inside = false;
	int empty = 0;
	for (int i = 0; i < steps && t < t0 + span; i++) {
		vec3 p = vec3(u_air_at.x + d.x * t, h0 + t * d.y + t * t * (1.0 - d.y * d.y) / (2.0 * planet_km), u_air_at.z + d.z * t);
		float h01 = clamp((p.y - base) / depth, 0.0, 1.0);
		float coarse = smoothstep(9.0, 38.0, t);
		float dens = cloud_density(p, h01, inside && t < 45.0, coarse, open);
		if (!inside) {
			if (dens > 0.0) {
				inside = true;
				empty = 0;
				t = max(t - dt_far + dt_in * grain, t0);
			} else {
				t += dt_far;
			}
			continue;
		}
		if (dens > 0.004) {
			empty = 0;
			float ext = min(mix(9.0, 13.0, u_air_mood.y), 0.9 / dt_in);
			float toward = 0.0;
			if (coarse < 0.65) {
				float reach = 0.12;
				for (int j = 0; j < 3; j++) {
					vec3 q = p + v_sun * reach;
					float qh = (q.y - base) / depth;
					if (qh > 1.0) break;
					toward += cloud_density(q, max(qh, 0.0), false, coarse, open) * (reach * 1.15);
					reach *= 2.4;
				}
			} else {
				float reach = 0.16;
				for (int j = 0; j < 2; j++) {
					vec3 q = p + v_sun * reach;
					float qh = (q.y - base) / depth;
					if (qh > 1.0) break;
					toward += cloud_density(q, max(qh, 0.0), false, coarse, open) * (reach * 1.65);
					reach *= 3.2;
				}
			}
			float tau = toward * mix(9.0, 13.0, u_air_mood.y);
			// Light that has bounced within the cloud goes deeper than the sun's own beam.
			float beam = exp(-tau) * phase + 0.34 * exp(-tau * 0.30) + 0.08 * exp(-tau * 0.09);
			beam *= 1.0 - 0.60 * exp(-dens * 4.0) * (1.0 - max(mu, 0.0));
			vec3 lit = sun * beam + mix(ambient_low, ambient_top, h01 * h01 * 0.7 + 0.3 * h01);
				lit += vec3(0.028, 0.042, 0.070) * ((1.0 - day) * u_air_mood.y * (0.15 + 1.7 * exp(-toward * 5.0)));
			if (above_storm) lit *= mix(vec3(1.0), vec3(0.40, 0.44, 0.51), clamp(air_raining(p.xz) / max(u_weather_on, 0.05), 0.0, 1.0) * (1.0 - 0.35 * h01) * (1.0 - 0.8 * aloft));   // slate where it rains, its tops still catching the sun
				if (flash.w > 0.0) {
				vec2 off = p.xz - u_air_at.xz - flash.xy;
				lit += vec3(0.75, 0.82, 1.0) * flash.w * exp(-dot(off, off) / 9.0) * 3.0;
			}
			float a = 1.0 - exp(-dens * ext * dt_in);
			light += through * a * lit;
			weigh += through * a;
			t_sum += through * a * t;
			through *= 1.0 - a;
			if (through < 0.015) break;
		} else if (++empty > 5) {
			inside = false;
			t += dt_far;
			continue;
		}
		t += dt_in * (1.0 + (1.0 - through) * 1.5);
	}
	if (weigh > 0.001) far = t_sum / weigh;
	return vec4(light, 1.0 - through) * air_cloud_show() * (1.0 - 0.7 * open);   // looked down on, thin enough to follow the land beneath
}

// A line that turns sharply at every whole `x`, -1..1.
float kinked(float x, float k) {
	float i = floor(x);
	return mix(fract(sin(i * 12.9898 + k * 78.233) * 43758.5453), fract(sin((i + 1.0) * 12.9898 + k * 78.233) * 43758.5453), x - i) * 2.0 - 1.0;
}

// The stroke itself: a jagged thread of light from the cloud to the ground, where the flash is.
vec3 lightning(vec3 d, float t_scene) {
	if (flash.w <= 0.02) return vec3(0.0);
	float level = length(d.xz);
	vec2 h = d.xz / max(level, 1e-4);
	float along = dot(flash.xy, h);
	float t = along / max(level, 1e-4);
	if (along < 0.4 || t > t_scene) return vec3(0.0);
	float y = u_air_at.y + d.y * t;
	if (y > air_cloud_base() + 0.5) return vec3(0.0);
	float lateral = flash.x * h.y - flash.y * h.x;
	float k = flash.z;
	float far = 0.004 + t * 0.00055;
	float glow = 0.0;
	for (int i = 0; i < 3; i++) {
		// One main stroke; the others fork from it part of the way down and die out.
		float s = k + float(i) * 0.317;
		float jag = kinked(y / 0.55, k) * 0.50 + kinked(y / 0.17, k + 3.0) * 0.17 + kinked(y / 0.05, k + 7.0) * 0.05;
		float fork = i == 0 ? 1.0 : smoothstep(0.0, 0.15, (0.45 + 0.6 * fract(s * 7.7)) * air_cloud_base() - y) * smoothstep(0.1, 0.7, y);
		if (i > 0) jag += (i == 1 ? 1.0 : -1.0) * ((0.45 + 0.6 * fract(s * 7.7)) * air_cloud_base() - y) * 0.75 + kinked(y / 0.21, s) * 0.22;
		float off = lateral - jag;
		float w = far * (i == 0 ? 1.0 : 0.55);
		glow += fork * (i == 0 ? 1.0 : 0.45) * (w * w / (off * off + w * w) + 0.05 * exp(-abs(off) * 3.0));
	}
	return vec3(0.74, 0.82, 1.0) * glow * flash.w * 5.0;
}

// A wall of dust standing on the horizon it comes from.
vec4 dust_wall(vec3 d, float t_scene, float grain) {
	float toward = dot(d.xz, dust_from);
	if (u_air_mood.z < 0.32 || toward <= 0.12) return vec4(0.0);
	float strength = smoothstep(0.3, 0.6, u_air_mood.z) * smoothstep(0.38, 0.80, toward);
	float t0 = 0.45 / toward;
	float t1 = min(9.0 / toward, t_scene);
	if (t0 >= t1 || t0 > 60.0) return vec4(0.0);
	float high = u_air_at.y + d.y * t0;
	if (high > 5.0) return vec4(0.0);
	const int N = 26;
	vec3 light = vec3(0.0);
	float through = 1.0;
	float mu = dot(d, v_sun);
	vec3 sun = air_sun(v_sun.y);
	vec2 side = vec2(-dust_from.y, dust_from.x);
	for (int i = 0; i < N; i++) {
		// Short steps at the near edge, where its billows show, longer ones within.
		float dt = (t1 - t0) * (2.0 * float(i) + 1.0) / float(N * N);
		float at = (float(i) + grain) / float(N);
		float t = t0 + (t1 - t0) * at * at;
		vec3 p = u_air_at + d * t;
		p.y += t * t / (2.0 * planet_km);
		vec2 off = d.xz * t;
		float s = dot(off, dust_from);
		float l = dot(off, side);
		vec3 q = vec3(p.x, p.y * 0.9 - u_planet_time * 0.006, p.z);
		float big = textureLod(cloud_volume, q / 6.5, 0.0).r;
		float small = textureLod(cloud_volume, q / 1.9, 0.0).g;
		float curl = textureLod(cloud_volume, vec3(p.x, p.y * 1.5 - u_planet_time * 0.004, p.z) / 0.62, 0.0).r;
		float swell = textureLod(u_air_map, p.xz / 23.0, 2.0).b;
		float ahead = smoothstep(4.6, 1.2, s);   // a low skirt of sand runs before the wall itself
		float top = mix(1.5 + 2.8 * swell, 0.02 + 0.30 * swell * swell + 0.10 * curl, ahead) * strength;
		float front = 0.45 + 2.0 * swell + 1.5 * (big - 0.5) + p.y * 0.5 + 1.1 * (0.5 - curl);
		float dens = smoothstep(0.0, 0.45, s - front + 1.3 * (big - 0.5) - 0.7 * (1.0 - small));
		dens *= 1.0 - smoothstep(top * 0.62, top, p.y + mix(1.0, 0.16, ahead) * (0.55 * (1.0 - small) + 0.7 * (0.5 - big)));
		if (dens > 0.005) {
			vec3 q2 = q + v_sun * 0.55;
			float shade = textureLod(cloud_volume, q2 / 6.5, 0.0).r * 0.6 + textureLod(cloud_volume, q2 / 1.9, 0.0).g * 0.4;
			shade += 0.55 * textureLod(cloud_volume, (vec3(p.x, p.y * 1.5 - u_planet_time * 0.004, p.z) + v_sun * 0.09) / 0.62, 0.0).r;
			float here = big * 0.6 + small * 0.4 + 0.55 * curl;
			float lit = clamp(0.34 + 3.4 * (here - shade), 0.0, 1.0) * mix(1.45, 0.13, smoothstep(0.02, 0.15, p.y - 0.10 * (curl - 0.5)));   // the sun gets in under the cloud and sets the foot of it alight
			vec3 c = vec3(0.43, 0.195, 0.082) * (sun * lit * (0.55 + 0.7 * max(mu, 0.0)) + vec3(0.120, 0.105, 0.110) * (0.35 + 0.65 * lit) * smoothstep(-0.1, 0.1, v_sun.y));
			float a = 1.0 - exp(-dens * dt * 6.5);
			light += through * a * c;
			through *= 1.0 - a;
			if (through < 0.02) break;
		}
	}
	return vec4(light, 1.0 - through);
}

// A rain cloud seen from above: a soft, lumpy deck lit by the sun, lying where the storms' picture has
// thick cloud. `d` looks down on it. Premultiplied light and cover.
vec4 storm_deck(vec3 d, float t_scene, float day, float open) {
	float over_it = air_overhead() * field_deck;
	if (over_it <= 0.0 || field_at.w <= 0.0 || d.y > -0.004) return vec4(0.0);
	float t = to_height(u_air_at.y, d.y, 2.6, true);
	if (t > t_scene) return vec4(0.0);
	vec3 p = u_air_at + d * t;
	// Three sizes of lump, each turned against the others and on a long wander, so no grid shows.
	const mat2 TURN = mat2(vec2(0.80, 0.60), vec2(-0.60, 0.80));
	float big = textureLod(cloud_volume, vec3(p.x / 71.0, 0.37, p.z / 71.0), 0.0).r;
	// The lumps stand at different heights: meet the ray again where this one does.
	t = min(to_height(u_air_at.y, d.y, 2.0 + 1.8 * big, true), t_scene);
	p = u_air_at + d * t;
	vec4 s = air_storm(p.xz);
	if (s.r <= 0.02) return vec4(0.0);
	// Lumps fade to their mean before they are too small to draw.
	float near = 1.0 - smoothstep(150.0, 450.0, t * t / max(u_air_at.y, 4.0));
	float middle = 1.0 - smoothstep(700.0, 2200.0, t * t / max(u_air_at.y, 4.0));
	vec2 wander = vec2(big - 0.5, textureLod(cloud_volume, vec3(p.z / 53.0, 0.83, p.x / 53.0), 0.0).r - 0.5) * 2.5;
	vec3 q = vec3((TURN * p.xz + wander) / 13.7, 0.61 + u_planet_time * 0.0004);
	q = q.xzy;
	float mid = mix(0.5, textureLod(cloud_volume, q, 0.0).r, middle);
	vec2 small = TURN * (TURN * p.xz + wander * 1.7) / 4.3;
	float fine = mix(0.5, textureLod(cloud_volume, vec3(small.x, 0.19, small.y), 0.0).r, near);
	float lumps = big * 0.35 + mid * 0.45 + fine * 0.20;
	vec2 way = TURN * v_sun.xz * 0.11;
	float there = mix(0.5, textureLod(cloud_volume, q + vec3(way.x, 0.0, way.y), 0.0).r, middle);
	float lit = clamp(0.55 + 2.0 * (mid - there) + 0.8 * (fine - 0.5), 0.0, 1.0);
	float cover = smoothstep(0.02, 0.60, s.r * 1.25 + (lumps - 0.5) * 1.6 - 0.18);
	vec3 c = air_sun(v_sun.y) * (0.16 + 0.42 * lit) + mix(vec3(0.055, 0.075, 0.110), vec3(0.150, 0.185, 0.250), lumps) * day + vec3(0.018, 0.025, 0.042) * (0.5 + 1.4 * lit) * (1.0 - day);
	// Slate where it rains hard; from well above, its sunlit tops, as bright as the cloud shell they take over from.
	float above = smoothstep(5.0, 17.0, u_air_at.y);
	c *= mix(vec3(1.0), vec3(0.36, 0.41, 0.50), smoothstep(0.10, 0.90, s.g) * (1.0 - 0.35 * lit) * (1.0 - 0.85 * above));
	c += air_sun(v_sun.y) * 0.20 * above;
	if (flash.w > 0.0) {
		vec2 off = d.xz * t - flash.xy;
		c += vec3(0.55, 0.62, 0.80) * flash.w * exp(-dot(off, off) / 30.0);
	}
	float ragged = smoothstep(0.0, 0.95, open + (mid - 0.5) * 1.6 * open + (fine - 0.5) * 0.6 * open);
	float a = cover * 0.95 * over_it * (1.0 - 0.93 * ragged);
	return vec4(c * a, a);
}

// Torn low cloud driven before a gale, and the spray it lifts off the land. Premultiplied.
vec4 driven(vec3 d, float t_scene, float day, float open) {
	float blows = gale * (1.0 - smoothstep(2.0, 4.0, u_air_at.y));
	if (blows <= 0.02) return vec4(0.0);
	vec3 light = vec3(0.0);
	float through = 1.0;
	// (along the wind, and across it)
	mat2 turn = mat2(vec2(gale_way.x, -gale_way.y), vec2(gale_way.y, gale_way.x));
	float high = 1.15;
	float under = 1.0 - smoothstep(0.65, 1.05, u_air_at.y);
	if (under > 0.0 && d.y > 0.0) {
		float t = to_height(u_air_at.y, d.y, high, false);
		if (t < min(t_scene, 40.0)) {
			vec2 q = turn * (u_air_at.xz + d.xz * t);
			q.x -= u_planet_time * 0.11;
			float lod = log2(1.0 + t * 0.25);
			float torn = textureLod(u_air_map, q / vec2(11.0, 3.2), lod + 0.4).b * 0.65 + textureLod(u_air_map, q / vec2(3.5, 1.3) + 0.4, lod + 1.0).b * 0.35;
			float a = smoothstep(0.50, 0.70, torn) * blows * under * 0.75 * exp(-t / 16.0) * smoothstep(0.02, 0.12, d.y);
			light += a * (vec3(0.130, 0.150, 0.176) * day + vec3(0.010, 0.016, 0.029));
			through *= 1.0 - a;
		}
	}
	float low = 1.0 - smoothstep(0.8, 2.0, u_air_at.y);
	if (low > 0.0 && t_scene < 30.0) {
		vec2 q = turn * (u_air_at.xz + d.xz * t_scene);
		float lod = log2(1.0 + t_scene * 1.3) * 0.6 + 0.4;
		float streak = textureLod(u_air_map, vec2(q.x / 9.0 - u_planet_time * 0.016, q.y / 0.55), lod).b * 0.6
			+ textureLod(u_air_map, vec2(q.x / 3.5 - u_planet_time * 0.03, q.y / 0.22), lod + 0.5).b * 0.4;
		float gust = smoothstep(0.45, 0.70, textureLod(u_air_map, vec2(q.x / 7.0 - u_planet_time * 0.02, q.y / 4.0), 1.0).b);
		float a = smoothstep(0.52, 0.78, streak) * gust * blows * low * 0.22 * smoothstep(0.1, 0.8, t_scene) * exp(-t_scene / 10.0) * (1.0 - 0.8 * open);
		light += through * a * (vec3(0.150, 0.170, 0.195) * day + vec3(0.008, 0.012, 0.020));
		through *= 1.0 - a;
	}
	return vec4(light, 1.0 - through);
}

// Rain let down from the storm's thickest cloud in separate shafts, slanting with the wind: dark
// against the pale edge of the sky, pale against the dark land. Each shaft is met on one of a few
// curtains round the camera, nearest first. They are for an eye under or beside the rain, looking
// along: from above, or down into it, the march would slice them into stripes.
vec4 rain_shafts(vec3 d, float t_scene, float day, float open, float grain) {
	vec3 light = vec3(0.0);
	float through = 1.0;
	float level = max(length(d.xz), 0.05);
	float base = air_cloud_base();
	float seen = (1.0 - smoothstep(2.0, 4.0, u_air_at.y)) * (1.0 - smoothstep(0.06, 0.26, -d.y));
	if (seen <= 0.0) return vec4(0.0);
	const float GROW = 1.31;
	float r = 1.9 * (1.0 + (grain - 0.5) * (GROW - 1.0));   // neighbours meet the curtains at different reaches, so no edge is sharp
	for (int i = 0; i < 12; i++) {
		float t = r / level;
		if (t > t_scene) break;
		float h = u_air_at.y + d.y * t + t * t / (2.0 * planet_km);
		if (h < base + 0.5) {
			vec2 at = u_air_at.xz + d.xz * t;
			float wet = air_raining(at);
			if (wet > 0.01) {
				vec2 q = at + rain_lean * h;
				// (the billows' own noise: the cloud map's coarse levels would show as blocks)
				float cell = textureLod(cloud_volume, vec3(q.x / 14.0, 0.23, q.y / 14.0), 0.0).r * 0.7 + textureLod(cloud_volume, vec3(q.x / 5.5, 0.71, q.y / 5.5), 0.0).r * 0.3;
				float body = smoothstep(0.40, 0.70, cell);
				if (body > 0.0) {
					// Broad falls within each shaft, and finer threads within those where they are near enough to see.
					float comb = textureLod(u_air_map, q / 9.0 + 0.2, 2.3 + 0.16 * float(i)).b;
					float thread = textureLod(u_air_map, q / 3.1 + 0.6, 1.7 + 0.24 * float(i)).b;
					float fall = smoothstep(0.30, 0.66, comb * 0.60 + thread * 0.40);
					float hang = 1.0 - smoothstep(base - 0.6, base + 0.5, h);
					float a = wet * body * hang * (0.30 + 0.85 * fall) * smoothstep(2.6, 8.0, r) * exp(-r / 34.0);
					a *= 0.66 * seen * smoothstep(0.0, 0.34 * t, t_scene - t) * (1.0 - 0.85 * open);
					vec3 c = mix(vec3(0.066, 0.077, 0.088), vec3(0.036, 0.043, 0.052), smoothstep(0.0, base * 0.45, h)) * (0.86 + 0.28 * fall) * day + vec3(0.009, 0.015, 0.028) * (0.4 + 1.2 * fall) * (1.0 - day);
					if (flash.w > 0.0) {
						vec2 off = d.xz * t - flash.xy;
						c += vec3(0.16, 0.18, 0.23) * flash.w * exp(-dot(off, off) / 14.0);
					}
					light += through * a * c;
					through *= 1.0 - a;
				}
			}
		}
		r *= GROW;
	}
	return vec4(light, 1.0 - through);
}

float star_hash(vec3 p) {
	p = fract(p * vec3(0.1031, 0.1030, 0.0973));
	p += dot(p, p.yxz + 33.33);
	return fract((p.x + p.y) * p.z);
}

// The night sky: stars that keep their places among one another, the river of light they thicken
// into, and in the cold countries curtains of green and rose. `ws` is the way in the planet's own
// frame, `d` in the air's.
vec3 night_sky(vec3 ws, vec3 d, float grain) {
	vec3 col = vec3(0.0);
	float px = length(fwidth(ws));
	for (int i = 0; i < 2; i++) {
		float fine = i == 0 ? 95.0 : 210.0;
		vec3 q = ws * fine;
		vec3 id = floor(q);
		float h = star_hash(id);
		if (h > (i == 0 ? 0.962 : 0.955)) {
			vec3 at = 0.25 + 0.5 * vec3(star_hash(id + 7.1), star_hash(id + 13.7), star_hash(id + 29.3));
			float off = length(fract(q) - at) / fine;
			float size = max(px * 0.75, 0.0004);
			float bright = pow(star_hash(id + 3.3), 5.0) * 2.6 + 0.16;
			float twinkle = 0.78 + 0.22 * sin(u_planet_time * (2.0 + 3.0 * h) + h * 900.0);
			col += mix(vec3(1.0, 0.80, 0.62), vec3(0.68, 0.82, 1.0), star_hash(id + 5.9)) * bright * twinkle * exp(-off * off / (size * size)) * (i == 0 ? 1.0 : 0.45);
		}
	}
	const vec3 POLE = vec3(0.4657, 0.7452, -0.4774);
	float off = dot(ws, POLE);
	float dusty = textureLod(cloud_volume, ws * 1.15, 0.0).r;
	float knots = textureLod(cloud_volume, ws * 3.7 + 0.2, 0.0).r;
	float band = exp(-off * off / 0.030) * (0.35 + 0.9 * knots);
	band *= 1.0 - 0.75 * exp(-pow((off + 0.10 * (dusty - 0.5)) / 0.045, 2.0)) * smoothstep(0.35, 0.65, dusty);
	col += mix(vec3(0.020, 0.028, 0.050), vec3(0.052, 0.040, 0.044), smoothstep(0.45, 0.75, knots)) * band;
	col *= smoothstep(0.0, 0.22, d.y);
	if (aurora > 0.01 && d.y > 0.02) {
		// Curtains hang from a hundred kilometres up; a ray crosses several of their folds.
		vec3 glow = vec3(0.0);
		for (int i = 0; i < 14; i++) {
			float up = 88.0 + 130.0 * (float(i) + grain) / 14.0;
			vec2 q = d.xz * to_height(u_air_at.y, d.y, up, false);
			float drift = u_planet_time * 0.0016;
			float bend = textureLod(u_air_map, q / 900.0 + vec2(drift, 0.0), 2.0).b + 0.5 * textureLod(u_air_map, q / 310.0 - vec2(0.0, drift * 1.7), 2.0).b;
			float fold = abs(fract(dot(q, vec2(0.0013, 0.0042)) + bend * 1.5) - 0.5);
			float curtain = exp(-fold * fold * 190.0);
			curtain *= 0.35 + 1.3 * textureLod(u_air_map, vec2(dot(q, vec2(0.0052, -0.0015)) + bend * 0.6, 0.31 + drift * 3.0), 3.0).b;
			float h = (up - 88.0) / 130.0;
			glow += mix(vec3(0.10, 0.95, 0.42), vec3(0.62, 0.16, 0.58), smoothstep(0.15, 0.85, h)) * curtain * smoothstep(0.0, 0.10, h) * exp(-h * 2.6);
		}
		col += glow * aurora * 0.26 * smoothstep(0.02, 0.12, d.y);
	}
	return col;
}

void fragment() {
	if (u_air_on <= 0.003) discard;
	float raw = textureLod(scene_depth, SCREEN_UV, 0.0).r;
	vec2 ndc = SCREEN_UV * 2.0 - 1.0;
	vec3 ray = vec3(ndc.x / PROJECTION_MATRIX[0][0], ndc.y / PROJECTION_MATRIX[1][1], -1.0);
	float ray_len = length(ray);
	vec3 d = normalize(air_dir(mat3(INV_VIEW_MATRIX) * ray));
	float z = 1.0 / max(raw * INV_PROJECTION_MATRIX[2][3] + INV_PROJECTION_MATRIX[3][3], 1e-9);
	float t = z * ray_len * planet_km;
	bool open_sky = raw <= 0.0 || t > planet_km * 1.5;   // the stars and the moon stand behind the air
	if (open_sky) t = 1e6;
	// Four neighbours start their marches a quarter of a step apart and share what they find (below).
	ivec2 cell = ivec2(FRAGCOORD.xy) % 2;
	float grain = (float((cell.x ^ cell.y) * 2 + cell.y) + 0.5) * 0.25;
	float mu = dot(d, v_sun);
	float side = mu * 0.5 + 0.5;
	float day = smoothstep(-0.14, 0.12, v_sun.y);
	vec4 mood = u_air_mood;

	float cloud_t;
	float open = opened(d);
	vec4 cloud = clouds(d, t, grain, open, cloud_t);
	vec4 wall = dust_wall(d, t, grain);
	if (wall.a > 0.0) {
		cloud = vec4(wall.rgb + cloud.rgb * (1.0 - wall.a), 1.0 - (1.0 - cloud.a) * (1.0 - wall.a));
		cloud_t = mix(cloud_t, 2.5, wall.a);
	}

	// What stands behind the air: the open sky, or the picture under the clouds' shadow.
	vec3 behind = vec3(0.0);
	float kept = 1.0;
	if (open_sky) {
		behind = air_sky(d, v_sun, tint);
		// Most of the air lies under a camera that has climbed: the sky draws down to a bright rim along the
		// horizon, and overhead it goes to the deep blue at the edge of space.
		float climbed = smoothstep(5.0, 48.0, u_air_at.y);
		if (climbed > 0.0) {
			float above_rim = max(d.y + sqrt(2.0 * u_air_at.y / planet_km), 0.0);
			vec3 rim = air_sky(normalize(vec3(d.x, 0.015, d.z)), v_sun, tint) * 1.30;
			vec3 deep = mix(vec3(0.0050, 0.0150, 0.0480), vec3(0.0420, 0.0230, 0.0130), u_early_air) * tint * day + vec3(0.0015, 0.0030, 0.0070);
			behind = mix(behind, mix(deep, rim, exp(-above_rim / mix(0.34, 0.115, climbed))), climbed);
		}
		// Seen from above the hills, the haze along the horizon is pale: the sky meets the land in a light band.
		float hazy = smoothstep(1.5, 7.0, u_air_at.y);
		if (hazy > 0.0) {
			float low = max(d.y + sqrt(2.0 * u_air_at.y / planet_km), 0.0);
			behind += mix(vec3(0.105, 0.115, 0.110), vec3(0.150, 0.098, 0.050), u_early_air) * tint * (day * (1.0 - 0.8 * mood.y) * hazy * exp(-low / 0.050));
		}
		// High ice cloud, combed by the wind, catches the light above the weather.
		if (d.y > 0.01 && u_air_at.y < 8.4) {   // (seen from beneath only)
			float hi = to_height(u_air_at.y, d.y, 8.5, false);
			vec2 q = (u_air_at.xz + d.xz * hi) / vec2(150.0, 95.0);
			q += q.yx * vec2(0.45, -0.3);
			float lod = clamp(1.5 + log2(hi / 9.0) * 1.4, 0.0, 7.0);
			float streak = textureLod(u_air_map, q, lod).g * textureLod(u_air_map, q * 0.41 + 0.2, lod * 0.6).r;
			vec3 ice = air_sun(v_sun.y) * (0.62 + 1.2 * pow(max(mu, 0.0), 5.0)) + vec3(0.10, 0.13, 0.18) * day;
			behind = mix(behind, ice, smoothstep(0.34, 0.90, streak) * 0.32 * (1.0 - mood.y) * exp(-hi / 38.0) * day * smoothstep(8.4, 6.5, u_air_at.y));
		}
		if (day < 0.999) behind += night_sky(normalize(mat3(INV_VIEW_MATRIX) * ray), d, grain) * (1.0 - day) * (1.0 - 0.9 * mood.y);
		kept = 0.0;
	} else {
		vec3 p = u_air_at + d * t;
		// From up in the air the far shadows are too small and too many to tell apart: they are their mean there.
		float mean = smoothstep(1.0, 3.0, u_air_at.y) * smoothstep(3.0, 14.0, t);
		float sunlit = mean < 1.0 ? mix(air_sunlit(p, v_sun), 0.8, mean) : 0.8;
		float shade = (1.0 - sunlit) * mix(0.38, 0.30, mood.y) + mood.y * 0.04;
		kept = 1.0 - clamp(shade, 0.0, 0.8) * day * smoothstep(0.02, 0.20, v_sun.y);
		// From above, the wet country under the rain lies darker than the dry beside it.
		kept *= 1.0 - 0.42 * air_overhead() * air_raining(p.xz) * (1.0 - 0.3 * open);
		// The light is less under a storm's cloud wherever it stands, not only where it is looked at.
		float over_it = air_storm(p.xz).r;
		kept *= 1.0 - 0.30 * over_it * over_it * (1.0 - u_air_mood.y) * (1.0 - 0.5 * open) * day;
	}

	// March the haze and the mist to whatever comes first.
	float reach = min(min(t, mix(1e6, cloud_t, step(0.5, cloud.a))), 70.0);
	vec3 sun = air_sun(v_sun.y);
	vec3 glow = air_sky(normalize(vec3(d.x, 0.06, d.z)), v_sun, tint);
	vec3 cool = mix(vec3(0.165, 0.235, 0.345), vec3(0.075, 0.088, 0.100), mood.y) * day * (1.0 - mood.z * 0.8) + vec3(0.20, 0.130, 0.080) * mood.z * day + vec3(0.004, 0.007, 0.016);
	cool = mix(cool, vec3(0.300, 0.190, 0.095) * day, u_early_air * 0.85);
	vec3 cast_light = mix(vec3(1.0), warm > 0.0 ? vec3(1.16, 1.0, 0.78) : vec3(0.88, 0.99, 1.14), abs(warm));
	sun *= cast_light;
	glow *= cast_light;
	cool *= cast_light;
	float forward = 0.105 * min(phase_hg(mu, 0.74), 9.0) + 0.05;   // shafts of light between the clouds' shadows
	float haze_k = 0.014 + 0.020 * mood.w + 0.022 * mood.y + 0.035 * mood.z;   // a storm's air stays clear enough to see the next valley
	haze_k *= (1.0 - 0.65 * clear) * (1.0 + 0.3 * u_early_air);
	float steam = smoothstep(0.45, 0.85, mood.w);      // the wet woods breathe it out: it climbs their slopes in rags
	float mist_k = 0.62 * mood.w * (1.0 + 3.5 * steam);
	float deep = relief_km * (1.0 + 3.5 * steam);
	vec3 added = vec3(0.0);
	float through = 1.0;
	// When looking down from well above the haze layer, skip the empty upper air.
	float start_t = (u_air_at.y > 14.0 && d.y < -0.01) ? min(reach, max(0.0, to_height(u_air_at.y, d.y, 14.0, true))) : 0.0;
	float span_air = reach - start_t;
	float last = start_t;
	float mist_ceil = deep * 5.0;
	if (span_air > 0.001) {
		for (int i = 0; i < air_steps; i++) {
			float f = (float(i) + 1.0) / float(air_steps);
			float next = start_t + span_air * f * f;
			float dt = next - last;
			float at = last + dt * (0.15 + 0.7 * grain);
			last = next;
			vec3 p = u_air_at + d * at;
			float height = p.y + at * at / (2.0 * planet_km);
			// From high above, the few steps would draw the clouds' shadows through the haze as stripes.
			float open = u_air_at.y < 4.0 ? mix(air_sunlit(p, v_sun), 0.85, smoothstep(1.5, 4.0, u_air_at.y)) : 0.85;
			float haze = haze_k * exp(-max(height, 0.0) / 2.6);
			float mist = 0.0;
			if (mist_k > 0.0 && height < mist_ceil) {
				float bank = textureLod(cloud_volume, vec3(p.x + u_planet_time * 0.004, height * 1.6, p.z) / 1.7, 0.0).r;
				if (steam > 0.0) bank = mix(bank, bank * 0.45 + 0.55 * textureLod(cloud_volume, vec3(p.x + u_planet_time * 0.003, height * 2.2, p.z) / 0.46, 0.0).r, steam);
				// From above, its far banks are too small to tell apart (they would draw as a weave): a thin even veil.
				float banks = mix(smoothstep(mix(0.25, 0.42, steam), mix(0.80, 0.66, steam), bank), 0.10, smoothstep(0.8, 2.6, u_air_at.y));
				mist = mist_k * exp(-max(height, 0.0) / deep) * banks * smoothstep(0.05, 0.9, at / (relief_km * 8.0));
			}
			float k = haze + mist;
			float a = 1.0 - exp(-k * dt);
			vec3 lit = mix(glow, cool, 0.55) * (0.32 + 0.28 * open) * (1.0 - 0.45 * mood.y) + sun * forward * open * (1.0 - 0.8 * mood.y);
			added += through * a * lit;
			through *= 1.0 - a;
		}
	}

	if (max(max(u_air_look.z, u_air_look.y * u_air_area.w), field_rain) > 0.05 && u_air_at.y < 4.0) {
		vec4 rain = rain_shafts(d, min(t, mix(1e6, cloud_t, step(0.9, cloud.a))), day, open, grain);
		added = rain.rgb + added * (1.0 - rain.a);
		through *= 1.0 - rain.a;
	}

	vec4 deck = storm_deck(d, t, day, open);
	added = deck.rgb + added * (1.0 - deck.a);
	through *= 1.0 - deck.a;

	vec4 blown = driven(d, t, day, open);
	added = blown.rgb + added * (1.0 - blown.a);
	through *= 1.0 - blown.a;

	if (!open_sky && mood.z > 0.02) {
		// Sand blown along the ground in long snaking streaks.
		vec2 q = u_air_at.xz + d.xz * t;
		vec2 along = vec2(dot(q, dust_from), dot(q, vec2(-dust_from.y, dust_from.x)));
		along.y += 0.055 * textureLod(u_air_map, along / 6.0, 3.0).b;
		float mip = log2(1.0 + t * 1.3);
		float streak = textureLod(u_air_map, vec2(along.x / 1.9 + u_planet_time * 0.0082, along.y / 0.46), mip * 0.7 + 0.6).b * 0.6
			+ textureLod(u_air_map, vec2(along.x / 0.7 + u_planet_time * 0.0135, along.y / 0.15), mip + 0.6).b * 0.4;
		float gust = smoothstep(0.35, 0.65, textureLod(u_air_map, along / 5.0 + vec2(u_planet_time * 0.002, 0.0), 1.0).b);
		float veil = mood.z * smoothstep(0.42, 0.88, streak) * (0.10 + 0.90 * gust) * 0.60 * smoothstep(0.02, 0.10, t) * exp(-t / 14.0);
		added += through * veil * vec3(0.50, 0.265, 0.125) * (sun * (0.36 + 0.5 * max(mu, 0.0)) + vec3(0.13, 0.13, 0.14) * day);
		through *= 1.0 - veil;
	}

	// Beyond the clouds only the farther part of the haze remains: the cloud itself fades into it.
	float far_haze = 1.0 - exp(-max(cloud_t - reach, 0.0) * 0.02);
	vec3 shown = mix(behind, cloud.rgb / max(cloud.a, 1e-3), cloud.a);
	shown = cloud.a > 0.0 && far_haze > 0.0 ? mix(shown, mix(behind, glow, 0.75), far_haze * cloud.a) : shown;
	float pass_through = kept * (1.0 - cloud.a);
	vec3 lit_by = open_sky ? shown : cloud.rgb;
	float murk = 0.0;
	if (mood.y > 0.02) {
		// Under a storm the far land and the far cloud go into the same grey, so no edge is left between them.
		// The land keeps its shape through it: the nearest valleys are clear and the farthest never quite go.
		murk = mood.y * (open_sky ? 1.0 - exp(-max(min(cloud_t, 60.0) - 2.5, 0.0) / 11.0) : 0.72 * (1.0 - exp(-max(t - 4.0, 0.0) / 24.0)));
		murk *= 1.0 - 0.7 * open * (open_sky ? 0.0 : 1.0);
		murk *= 1.0 - smoothstep(log(2.0), log(8.0), log(max(u_air_at.y, 0.01)));
		vec3 grey = vec3(0.058, 0.069, 0.079) * day + vec3(0.003, 0.005, 0.008);
		if (open_sky) {
			murk *= 1.0 - 0.70 * (1.0 - day);          // the cloud's shapes stay readable at night
			grey += vec3(0.012, 0.018, 0.030) * (1.0 - day);
		}
		lit_by = mix(lit_by, grey, murk);
		pass_through *= 1.0 - murk;
	}
	vec3 col = added + through * lit_by;
	// Looked down on from high up, the whole depth of the air lies blue over the land.
	float column = open_sky ? 0.0 : 1.0 - exp(-0.060 * smoothstep(3.0, 45.0, u_air_at.y) / max(-d.y, 0.12));
	col = mix(col, (mix(vec3(0.105, 0.165, 0.260), vec3(0.230, 0.150, 0.080), u_early_air) * day + sun * 0.02) * (1.0 - 0.6 * mood.y), column);
	through *= 1.0 - column;
	// A stroke lights the rain and the land round it for an instant.
	// (Only the air and the land that way: a stroke never lights the whole picture.)
	vec3 struck = normalize(vec3(flash.x, air_cloud_base() * 0.5 - u_air_at.y, flash.y) + vec3(0.0, 1e-4, 0.0));
	col += lightning(d, t) + vec3(0.050, 0.058, 0.072) * flash.w * (open_sky ? 0.3 : mix(0.6, 0.3, murk)) * smoothstep(0.55, 0.97, dot(d, struck));
	// A storm sky at night is dim blue-grey, never black: the cloud's foot keeps its shapes.
	if (open_sky && mood.y > 0.02 && day < 1.0) {
		float belly = textureLod(cloud_volume, vec3(d.x, d.y * 3.5, d.z) * 0.85 + vec3(u_planet_time * 0.001, 0.0, 0.0), 0.0).r;
		col += vec3(0.004, 0.008, 0.017) * (0.25 + 1.9 * smoothstep(0.34, 0.70, belly)) * mood.y * (1.0 - day) * (1.0 - smoothstep(3.0, 6.0, u_air_at.y));
	}
	vec4 shared = vec4(col, through * pass_through);
	vec2 way = vec2(1.0) - 2.0 * vec2(cell);
	vec4 beside = shared + way.x * dFdxFine(shared);
	vec4 above = shared + way.y * dFdyFine(shared);
	vec4 across = beside + way.y * dFdyFine(beside);
	// What each of them looks at (as a depth): a skyline between them keeps the land's air out of the sky's.
	float raw_x = raw + way.x * dFdxFine(raw);
	vec3 depths = vec3(raw_x, raw + way.y * dFdyFine(raw), raw_x + way.y * dFdyFine(raw_x));
	vec3 with = step(abs(depths - raw), vec3(raw * 0.22));
	shared = (shared + beside * with.x + above * with.y + across * with.z) / (1.0 + with.x + with.y + with.z);
	ALBEDO = shared.rgb * u_air_on;
	ALPHA = 1.0 - mix(1.0, shared.a, u_air_on);
}
