// The sea seen from inside it, as far as light goes: the bright, moving window of the surface overhead,
// beams slanting down from it, and the dark below.
shader_type spatial;
render_mode unshaded, cull_front, shadows_disabled;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform vec3 sky : source_color = vec3(0.66, 0.90, 0.95);

varying vec3 v_dir;

void vertex() {
	v_dir = VERTEX;
}

void fragment() {
	vec3 d = normalize(v_dir);
	float up = d.y;
	vec3 col = water * mix(0.35, 1.75, smoothstep(-0.5, 0.75, up) * beams + 0.12);
	if (beams > 0.0) {
		// Beams lean away from the sun and flicker as the swell passes over.
		vec3 s = normalize(toward_sun);
		vec3 side = normalize(cross(s, vec3(0.0, 0.0, 1.0)));
		vec3 over = cross(side, s);
		vec2 round = vec2(dot(d, side), dot(d, over)) / max(dot(d, s) + 1.15, 0.05);
		vec2 w = round / max(length(round), 1e-4);         // (round the sun without a seam)
		float t = u_planet_time * 0.10;
		float shaft = textureLod(cosmic, w * 0.17 + vec2(t * 0.05, t * 0.11), 4.0).r * 0.6 + textureLod(cosmic, w * 0.39 + vec2(0.4 - t * 0.08, t * 0.09), 3.5).b * 0.4;
		float near_sun = pow(clamp(dot(d, s) * 0.5 + 0.5, 0.0, 1.0), 2.2);
		col += mix(water * 3.0, sky, 0.35) * smoothstep(0.46, 0.80, shaft) * near_sun * 0.42 * beams;
		// The surface from below: a rippled window to the sky.
		if (up > 0.02) {
			vec2 p = d.xz / up * max(sea, 1.0) * 0.55;
			float wave = textureLod(cosmic, p * 0.021 + t * 0.03, 3.0).r + textureLod(cosmic, p * 0.055 - t * 0.05, 3.0).r - 1.0;
			float window = smoothstep(0.56, 0.84, up + wave * 0.20);
			float glitter = smoothstep(0.35, 0.9, net_of_light(p * 0.8));
			col = mix(col, sky * (0.75 + 0.9 * glitter), window * 0.85 * beams);
			col += sky * pow(clamp(dot(d, s) + wave * 0.03, 0.0, 1.0), 60.0) * 2.0 * beams;
		}
	}
	ALBEDO = col;
	FOG = vec4(0.0);
}
