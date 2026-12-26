// Where water stands over the ground of a close view, for the water itself and for the ground it wets.
uniform sampler2D ground_high : filter_linear, repeat_disable;   // metres, over a square
uniform vec4 ground_over = vec4(0.0, 0.0, 1.0, 0.0);             // its middle (x, z), its width, and the height past its edge
uniform float level = -100.0;          // where the water stands
uniform float wash_high = 0.0;         // how high a wave lifts it at the edge (metres)
uniform float wash_s = 6.5;            // from one wave to the next
uniform float wash_clock = 0.0;        // the scene's own clock, so that what walks there knows it
uniform vec2 wash_from = vec2(0.0, -1.0);  // the way to the open sea
uniform float wash_edge = 0.0;         // how far along it the water's edge lies when it is still
uniform float swell = 0.0;             // how high the waves stand that come in (metres)
uniform float swell_m = 3.0;           // from one crest to the next

float ground_at(vec2 p) {
	vec2 uv = (p - ground_over.xy) / ground_over.z + 0.5;
	if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0) return ground_over.w;
	return textureLod(ground_high, uv, 0.0).r;
}

// The wave's height at the edge, 0 to 1: it runs up fast and drains slowly (LifeScene.wash is the same).
float wash_of(float phase) {
	float u = fract(phase);
	return u < 0.30 ? smoothstep(0.0, 0.30, u) : pow(1.0 - (u - 0.30) / 0.70, 1.6);
}

float wash_phase(vec2 p) {
	vec2 along = vec2(-wash_from.y, wash_from.x);
	return wash_clock / wash_s + 0.035 * sin(dot(p, along) * 1.7) + 0.02 * sin(dot(p, along) * 4.1 + 1.0);
}

float wash_rush(vec2 p) {
	float u = fract(wash_phase(p));
	return smoothstep(0.0, 0.12, u) * (1.0 - smoothstep(0.35, 0.85, u));
}

// A crest on its way in, 0 to 1: it reaches the edge as the water there begins to climb.
float crest_at(vec2 p) {
	if (swell <= 0.0) return 0.0;
	float out_to = dot(p, wash_from) - wash_edge;
	float ph = out_to / swell_m + wash_phase(p) + 0.05 * sin(dot(p, vec2(-wash_from.y, wash_from.x)) * 0.9 + 2.0);
	return pow(0.5 + 0.5 * cos(6.2832 * ph), 5.0) * smoothstep(-0.05, 0.30, out_to / swell_m) * (1.0 - smoothstep(5.0, 14.0, out_to / swell_m));
}

float water_at(vec2 p) {
	return level + wash_high * (wash_of(wash_phase(p)) - 0.35) + swell * crest_at(p);
}

// The highest the water has stood within the last wave, sinking into the ground since.
float wet_to(vec2 p) {
	float u = fract(wash_phase(p));
	float since = u < 0.30 ? u + 0.70 : u - 0.30;
	return level + wash_high * (1.0 - 0.35) * (1.0 - 0.10 * since);
}
