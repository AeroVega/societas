// What the close views of the age of life share (scripts/life/life_stage.gd): how far down the sea a
// scene lies, what its water does to light, and the noise their surfaces are made of. World space of the
// stage is metres, y up, with the ground at 0.
global uniform float u_planet_time;
uniform float sea = 0.0;                                       // metres of water over the ground; 0 in the air
uniform vec3 water : source_color = vec3(0.05, 0.22, 0.27);    // the colour the water fades to
uniform float murk = 0.09;                                     // how fast, per metre
uniform float beams = 1.0;                                     // how much daylight comes down through it
uniform sampler2D cosmic : filter_linear_mipmap_anisotropic, repeat_enable;

// The net of light a rippled surface casts on what lies under it.
float net_of_light(vec2 p) {
	float t = u_planet_time * 0.55;
	vec2 q = p * 1.15 + vec2(sin(p.y * 0.9 + t), cos(p.x * 0.8 - t * 0.9)) * 0.35;
	float bright = 0.0;
	for (int i = 0; i < 3; i++) {
		q = mat2(vec2(0.80, 0.60), vec2(-0.60, 0.80)) * q * 1.23 + vec2(t * 0.24, -t * 0.19);
		vec2 w = vec2(sin(q.x * 2.2 + sin(q.y * 1.9 + t * 1.3)), sin(q.y * 2.4 + sin(q.x * 1.7 - t * 1.1)));
		bright += 0.035 / (0.035 + dot(w, w) * 0.22);
	}
	return bright * 0.42;
}

// Daylight on a point under water: dimmer with depth, gathered into the net.
vec3 under_sea(vec3 colour, vec3 at, vec3 normal) {
	if (sea <= 0.0) return colour;
	float down = max(sea - at.y, 0.0);
	vec3 left = exp(-vec3(0.20, 0.050, 0.036) * down);
	float net = net_of_light(at.xz + normal.xz * 0.2) * smoothstep(-0.1, 0.7, normal.y) * beams;
	return colour * left * (0.55 + 1.5 * net);
}

// What lies between the eye and it. Written to FOG.
vec4 sea_fog(float away, float height) {
	if (sea <= 0.0) return vec4(0.0);
	float lift = smoothstep(-1.0, sea, height);
	return vec4(water * mix(0.60, 1.7, lift * beams), 1.0 - exp(-away * murk));
}
