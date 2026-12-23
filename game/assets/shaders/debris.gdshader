// The rock a giant impact throws into orbit (moon_view.gd): glowing pieces
// that leave the strike, spread into a disc turning faster the nearer it is
// to the planet, and gather into the moon. Each instance's CUSTOM holds four
// numbers of its own; the rest is worked out here from the time since contact.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;

global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
uniform float since = 0.0;       // seconds after contact
uniform float spread_s = 3.4;    // the disc forms over this long
uniform float gather_s = 5.5;    // and starts to gather after this
uniform float gathered_s = 11.0;
uniform float orbit = 2.4;       // the moon's drawn orbit (planet radii)
uniform float slant = 0.314;     // and its tilt (radians)
uniform vec3 strike = vec3(1.0, 0.0, 0.0);
uniform vec3 moon = vec3(2.4, 0.0, 0.0);
uniform float strength = 1.0;

varying vec3 tone;

vec3 tilted(vec3 p) {
	return vec3(p.x, p.y * cos(slant) - p.z * sin(slant), p.y * sin(slant) + p.z * cos(slant));
}

void vertex() {
	vec4 own = INSTANCE_CUSTOM;
	float far = orbit * (0.48 + 0.62 * own.x * own.x + 0.10 * own.w);
	float turn = own.y * TAU + since * 1.15 * pow(orbit / far, 1.5);
	vec3 disc = tilted(vec3(cos(turn) * far, (own.z - 0.5) * 0.10 * (1.0 + 2.0 * exp(-since * 0.5)), sin(turn) * far));
	float out_k = clamp((since - own.w * 0.9) / spread_s, 0.0, 1.0);
	out_k = 1.0 - pow(1.0 - out_k, 2.6);
	// Out from the strike, round the planet and not through it.
	vec3 from = strike * 1.02;
	vec3 way = normalize(mix(from, normalize(disc) + strike * 0.35 * (1.0 - out_k), out_k));
	vec3 p = way * mix(1.02, length(disc), out_k);
	float g = clamp((since - gather_s - own.x * 2.2) / (gathered_s - gather_s - 2.2), 0.0, 1.0);
	g = g * g * (3.0 - 2.0 * g);
	vec3 round_way = normalize(mix(normalize(p), normalize(moon), g) + vec3(0.0, 1e-4, 0.0));
	p = round_way * mix(length(p), length(moon), g);
	float heat = exp(-since * (0.16 + 0.3 * own.z));
	tone = mix(vec3(0.20, 0.15, 0.13), mix(vec3(1.0, 0.30, 0.07), vec3(1.6, 1.05, 0.6), heat), clamp(heat * 1.4, 0.0, 1.0));
	tone *= strength * smoothstep(0.0, 0.08, since - own.w * 0.9) * (1.0 - smoothstep(0.86, 1.0, g));
	float size = mix(0.006, 0.026, pow(own.z, 6.0)) * (1.0 + 1.2 * heat);
	vec3 v = (VIEW_MATRIX * vec4(p - u_world_origin, 1.0)).xyz;
	VERTEX = v + vec3(VERTEX.xy * size, 0.0);
}

void fragment() {
	float r = length(UV - 0.5) * 2.0;
	ALBEDO = tone * (exp(-r * r * 7.0) * 1.3 + exp(-r * r * 40.0)) * (1.0 - smoothstep(0.8, 1.0, r));
}
