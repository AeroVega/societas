// The sky over a close view of the land (scripts/life/life_scene.gd): the colour of this planet's air, a
// sun with its glare, and two sheets of cloud that drift. It lights the scene and is what water mirrors.
shader_type sky;

global uniform float u_planet_time;
uniform vec3 zenith : source_color = vec3(0.13, 0.32, 0.62);
uniform vec3 horizon : source_color = vec3(0.62, 0.76, 0.88);
uniform vec3 haze_sun : source_color = vec3(1.0, 0.86, 0.66);
uniform vec3 below : source_color = vec3(0.30, 0.28, 0.24);
uniform vec3 toward_sun = vec3(0.3, 0.8, -0.5);
uniform vec3 sun_colour : source_color = vec3(1.0, 0.94, 0.84);
uniform float sun_size = 0.0060;
uniform float sun_strength = 1.0;      // 0 behind cloud
uniform float thick = 0.0;             // haze: the horizon's colour reaches further up
uniform float cover = 0.45;            // how much of the sky the low cloud holds
uniform float high_cover = 0.40;       // and the thin high one
uniform vec3 cloud_lit : source_color = vec3(1.0, 0.98, 0.95);
uniform vec3 cloud_dark : source_color = vec3(0.52, 0.58, 0.66);
uniform float drift = 1.0;
uniform float race = 0.0;              // seconds of time-lapse laid on top
uniform sampler2D cosmic : filter_linear_mipmap, repeat_enable;

float heap(vec2 p) {
	float a = textureLod(cosmic, p, 1.0).r * 0.55 + textureLod(cosmic, p * 2.3 + 0.31, 1.5).g * 0.28 + textureLod(cosmic, p * 5.1 + 0.7, 1.5).b * 0.17;
	return a;
}

void sky() {
	vec3 d = EYEDIR;
	vec3 s = normalize(toward_sun);
	float up = max(d.y, 0.0);
	float near_sun = max(dot(d, s), 0.0);
	vec3 col = mix(horizon, zenith, pow(smoothstep(0.0, mix(0.62, 0.95, thick), up), 0.62));
	float low_sun = 1.0 - smoothstep(0.05, 0.55, s.y);
	col = mix(col, haze_sun, (0.55 * low_sun + 0.20) * pow(near_sun, 5.0) * (1.0 - 0.6 * smoothstep(0.0, 0.5, up)));
	col += sun_colour * sun_strength * (0.10 * pow(near_sun, 24.0) + 0.35 * pow(near_sun, 380.0));
	float t = (u_planet_time * 0.0016 + race) * drift;
	if (d.y > 0.004) {
		// Thin cloud, high up, drawn out by the wind.
		vec2 q = d.xz / (d.y + 0.16);
		float wisp = textureLod(cosmic, q * vec2(0.050, 0.15) + t * 0.5, 2.0).r * 0.6 + textureLod(cosmic, q * vec2(0.13, 0.42) - t * 0.3, 2.0).b * 0.4;
		float thin = smoothstep(1.0 - high_cover * 0.75, 1.30 - high_cover * 0.55, wisp + 0.18) * smoothstep(0.02, 0.22, d.y);
		col = mix(col, mix(cloud_lit, haze_sun, 0.4 * low_sun), thin * 0.55);
		// Heaped cloud below it, lit from the sun's side.
		vec2 p = d.xz / (d.y + 0.055) * 0.075 + vec2(t, t * 0.35);
		float dens = heap(p);
		float edge = 1.0 - cover;
		float body = smoothstep(edge * 0.62 + 0.16, edge * 0.62 + 0.34, dens);
		float toward = heap(p + s.xz * 0.022);
		float lit = clamp(0.62 + (dens - toward) * 5.0 - 0.45 * body * smoothstep(0.55, 0.95, dens), 0.0, 1.0);
		vec3 cloud = mix(cloud_dark, mix(cloud_lit, haze_sun * 1.15, 0.65 * low_sun), lit) + sun_colour * pow(near_sun, 14.0) * (1.0 - body) * 0.6 * sun_strength;
		float far = smoothstep(0.012, 0.16, d.y);
		col = mix(col, mix(horizon, cloud, 0.35 + 0.65 * far), body * mix(0.35, 0.94, far));
		col += sun_colour * sun_strength * 14.0 * smoothstep(1.0 - sun_size * sun_size * 0.62, 1.0 - sun_size * sun_size * 0.40, dot(d, s)) * (1.0 - body);
	} else {
		col = mix(horizon, below, smoothstep(0.0, -0.10, d.y));
	}
	COLOR = col;
}
