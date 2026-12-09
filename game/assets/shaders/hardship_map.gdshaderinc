// Shared palette for the globe and the nine small maps. The warm end also
// darkens, and contour lines give the stronger bands an extra visual cue.
vec3 hardship_land(float value) {
	vec3 col = mix(vec3(0.13, 0.33, 0.36), vec3(0.93, 0.63, 0.20), smoothstep(0.04, 0.65, value));
	col = mix(col, vec3(0.55, 0.095, 0.055), smoothstep(0.60, 1.0, value));
	float contour = 1.0 - smoothstep(0.025, 0.10, abs(fract(value * 5.0) - 0.5));
	return col * (1.0 - 0.13 * contour);
}

vec3 hardship_sea() { return vec3(0.024, 0.062, 0.105); }
