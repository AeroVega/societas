// Floodwater standing in a place's low streets, and the silt it leaves (street_life.gd). COLOR.r is the depth
// in metres (0.5 + depth / 4), so the edge follows the land. The water drifts only while time runs (u_planet_time).
shader_type spatial;
render_mode blend_mix, cull_back, depth_draw_never, specular_schlick_ggx;

global uniform float u_planet_time;
uniform float silt = 0.0;      // 1: the mud left behind
varying vec2 at;

float cell_noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	vec4 h = fract(sin(vec4(dot(i, vec2(127.1, 311.7)), dot(i + vec2(1.0, 0.0), vec2(127.1, 311.7)),
		dot(i + vec2(0.0, 1.0), vec2(127.1, 311.7)), dot(i + 1.0, vec2(127.1, 311.7)))) * 43758.5453);
	return mix(mix(h.x, h.y, f.x), mix(h.z, h.w, f.x), f.y);
}

void vertex() {
	at = UV;   // metres
}

void fragment() {
	float depth = (COLOR.r - 0.5) * 4.0;
	float broad = cell_noise(at * 0.11);
	if (silt > 0.5) {
		float fine = cell_noise(at * 0.9);
		float pool = smoothstep(0.62, 0.70, cell_noise(at * 0.23 + 7.0)) * smoothstep(0.1, 0.5, depth);
		ALBEDO = mix(vec3(0.085, 0.056, 0.034), vec3(0.165, 0.118, 0.075), 0.6 * broad + 0.4 * fine);
		ALBEDO = mix(ALBEDO, vec3(0.20, 0.23, 0.24), 0.75 * pool);   // what hasn't drained
		ROUGHNESS = mix(mix(0.7, 0.9, fine), 0.45, pool);
		SPECULAR = 0.2;
		ALPHA = 0.90 * smoothstep(0.0, 0.25, depth + 0.22 * (fine - 0.5));
	} else {
		vec2 drift = vec2(u_planet_time * 0.5, u_planet_time * 0.22);
		float a = cell_noise(at * 0.45 + drift);
		float b = cell_noise(at * vec2(1.1, 1.7) - drift * 1.4);
		float ripple = a * 0.6 + b * 0.4;
		vec3 murk = mix(vec3(0.120, 0.105, 0.075), vec3(0.175, 0.150, 0.108), broad);
		// The sky on it: more the flatter it is looked along, and broken by the ripples.
		float grazing = pow(1.0 - clamp(dot(normalize(VIEW), normalize(NORMAL)), 0.0, 1.0), 1.6);
		vec3 sky = vec3(0.27, 0.36, 0.43);
		ALBEDO = mix(murk, sky, clamp(0.18 + 0.75 * grazing + 0.55 * (ripple - 0.5), 0.0, 0.85));
		float line = smoothstep(0.66, 0.72, ripple) * smoothstep(0.80, 0.74, ripple);
		ALBEDO += 0.10 * line;
		float edge = smoothstep(0.16 + 0.10 * (b - 0.5), 0.02, depth);
		ALBEDO = mix(ALBEDO, vec3(0.55, 0.55, 0.50), 0.6 * edge);
		ROUGHNESS = 0.42;
		SPECULAR = 0.18;
		ALPHA = smoothstep(0.0, 0.05, depth) * mix(0.72, 0.94, smoothstep(0.05, 0.7, depth));
	}
}
