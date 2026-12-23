// What every part of the opening's asteroid field shares: the young star, the glow of the dust
// between things, and the light of the forming planet and of impacts. All of it is in world
// space; Primordial (scripts/opening/primordial.gd) sets these on every material at once.
uniform sampler2D cosmic : filter_linear_mipmap_anisotropic, repeat_enable, hint_default_white;
uniform vec3 star_pos = vec3(40.0, 0.0, 0.0);
uniform vec3 field_up = vec3(0.0, 1.0, 0.0);   // the normal of the plane everything drifts in
uniform float star_gain = 1.0;
uniform float dust_gain = 1.0;                 // the dust thins out as the planet clears its orbit
uniform vec4 flash_a = vec4(0.0);              // an impact's light: where, and how bright
uniform vec4 flash_b = vec4(0.0);
uniform vec2 body_light = vec2(0.0, 0.1);      // the molten planet at the origin: how bright, how large

const vec3 STAR_LIGHT = vec3(1.0, 0.60, 0.26);
const vec3 DUST_LIGHT = vec3(1.0, 0.41, 0.115);
const vec3 HEAT_LIGHT = vec3(1.0, 0.34, 0.08);

// The dust's glow along a sight line: it scatters the star's light mostly forward.
vec3 dust_glow(vec3 dir, vec3 eye) {
	vec3 to_star = normalize(star_pos - eye);
	float mu = max(dot(dir, to_star), 0.0);
	float plane = exp(-abs(dot(dir, field_up)) * 3.2);
	float g = 0.006 + 0.016 * plane + 0.11 * pow(mu, 9.0) * (0.5 + 0.5 * plane) + 0.30 * pow(mu, 70.0);
	return DUST_LIGHT * g * star_gain;
}

float dust_amount(float d) {
	return (1.0 - exp(-max(d - 2.0, 0.0) * 0.020)) * dust_gain;
}

// Glowing rock's colour from how hot it is: 0 dark, about 1 a bright orange, 2 and more near white.
vec3 heat_colour(float h) {
	h = max(h, 0.0);
	return vec3(1.0, 0.22, 0.035) * smoothstep(0.0, 0.7, h) * h * 1.6
			+ vec3(1.0, 0.55, 0.16) * pow(max(h - 0.55, 0.0), 1.5) * 2.4
			+ vec3(1.0, 0.85, 0.60) * pow(max(h - 1.3, 0.0), 2.0) * 2.2;
}

vec3 point_light(vec4 l, vec3 p, vec3 n) {
	if (l.w <= 0.0) return vec3(0.0);
	vec3 d = l.xyz - p;
	float r2 = dot(d, d);
	return HEAT_LIGHT * l.w * max(dot(n, d) / sqrt(max(r2, 1e-5)) * 0.8 + 0.2, 0.0) / (0.25 + r2);
}

// The light on a rock at p facing n; sky is how open it lies.
vec3 rock_light(vec3 p, vec3 n, vec3 v, float sky, float proud) {
	// The light is raised a little over the plane: with the star behind the rocks, it still
	// catches their crowns and shows what they are made of.
	vec3 l = normalize(normalize(star_pos - p) + field_up * 0.62);
	float ndl = dot(n, l);
	float sun = smoothstep(-0.12, 0.95, ndl) * smoothstep(0.05, 0.55, sky);
	vec3 c = STAR_LIGHT * sun * (3.4 + 3.0 * smoothstep(0.55, 0.95, proud)) * star_gain;
	// Dust below and around lights the dark side a little, warmer toward the star.
	float around = 0.5 + 0.5 * dot(n, l);
	c += DUST_LIGHT * (0.045 + 0.16 * around * around + 0.05 * (0.5 - 0.5 * dot(n, field_up))) * sky * dust_gain * star_gain;
	// Light that slips round the edge, seen against the star.
	float fres = pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 4.0);
	c += STAR_LIGHT * fres * pow(max(dot(-v, l), 0.0), 2.0) * smoothstep(-0.55, 0.25, ndl) * (0.6 + 1.3 * proud) * sky * 1.9 * star_gain;
	c += point_light(flash_a, p, n) + point_light(flash_b, p, n);
	if (body_light.x > 0.0) {
		float r = max(length(p), body_light.y);
		float face = max(dot(n, -p / r) * 0.75 + 0.25, 0.0);
		c += HEAT_LIGHT * body_light.x * face * body_light.y * body_light.y / (r * r) * 2.6;
	}
	return c;
}
