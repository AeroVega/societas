// What the close views of the age of life share (scripts/life/life_scene.gd): how far down the sea a
// scene lies, what its water or its air does to light, and the noise their surfaces are made of. World
// space of a scene is metres, y up, with the ground at about 0.
global uniform float u_planet_time;
uniform float sea = 0.0;                                       // metres of water over the ground; 0 in the air
uniform vec3 water : source_color = vec3(0.05, 0.22, 0.27);    // the colour the water fades to
uniform float murk = 0.09;                                     // how fast, per metre
uniform float fade = 1.0;                                      // how much of the red the water over it takes: less by a lamp's light
uniform float beams = 1.0;                                     // how much daylight comes down through it
uniform vec3 haze : source_color = vec3(0.62, 0.72, 0.82);     // the colour the far land fades to in the air
uniform vec3 haze_sun : source_color = vec3(1.0, 0.86, 0.66);  // and toward the sun
uniform float haze_km = 34.0;                                  // how far one sees: what lies this far off is two thirds gone
uniform float mist = 0.0;                                      // what lies low over the ground, per metre
uniform float mist_high = 3.0;                                 // how high it stands (metres)
uniform vec3 toward_sun = vec3(0.3, 0.8, -0.5);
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
	vec3 left = exp(-vec3(0.20, 0.050, 0.036) * down * fade);
	float net = net_of_light(at.xz + normal.xz * 0.2) * smoothstep(-0.1, 0.7, normal.y) * beams;
	return colour * left * (0.55 + 1.5 * net);
}

// What lies between the eye and a point `away` metres off: water, or air. Written to FOG. `ray` is the
// way from the eye to it.
vec4 veil(float away, vec3 at, vec3 ray) {
	if (sea > 0.0) {
		float lift = smoothstep(-1.0, sea, at.y);
		return vec4(water * mix(0.60, 1.7, lift * beams), 1.0 - exp(-away * murk));
	}
	float to_sun = max(dot(normalize(ray + vec3(1e-5)), normalize(toward_sun)), 0.0);
	vec3 col = mix(haze, haze_sun, 0.75 * pow(to_sun, 6.0));
	float far = 1.0 - exp(-away / (haze_km * 1000.0));
	float low = 1.0 - exp(-away * mist * exp(-max(at.y, 0.0) / mist_high));
	return vec4(col, 1.0 - (1.0 - far) * (1.0 - low));
}
