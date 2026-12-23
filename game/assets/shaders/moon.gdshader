// A barren moon (or the impactor): grey rock with darker maria and small
// craters from value noise, lit by the sun with a hard terminator.
shader_type spatial;
render_mode unshaded, cull_back;

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform vec3 tint : source_color = vec3(0.66, 0.65, 0.63);
uniform float heat = 0.0;  // 1: molten, crusting over as it falls to 0

varying vec3 local_dir;

float hash13(vec3 p) {
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}

float noise(vec3 p) {
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(hash13(i), hash13(i + vec3(1, 0, 0)), f.x), mix(hash13(i + vec3(0, 1, 0)), hash13(i + vec3(1, 1, 0)), f.x), f.y),
		mix(mix(hash13(i + vec3(0, 0, 1)), hash13(i + vec3(1, 0, 1)), f.x), mix(hash13(i + vec3(0, 1, 1)), hash13(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

void vertex() {
	local_dir = normalize(VERTEX);
}

void fragment() {
	vec3 n = normalize(local_dir);
	float maria = smoothstep(0.45, 0.62, noise(n * 2.3 + vec3(4.0, 1.0, 7.0)));
	float detail = noise(n * 14.0) * 0.5 + noise(n * 37.0) * 0.25;
	vec3 col = tint * mix(1.0, 0.62, maria) * (0.8 + 0.35 * detail);
	vec3 nw = normalize((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz);
	float light = clamp(dot(nw, normalize(sun_dir)), 0.0, 1.0);
	ALBEDO = col * (0.04 + 0.96 * smoothstep(0.0, 0.25, light) * (0.55 + 0.45 * light));
	if (heat > 0.0) {
		float broad = noise(n * 3.0 + 2.0);
		float crust = broad * 0.45 + noise(n * 8.0) * 0.33 + noise(n * 21.0) * 0.22;
		float seam = 1.0 - smoothstep(0.0, 0.16, abs(crust - 0.5));
		float hot = clamp(seam * mix(0.25, 1.0, heat) + 0.40 * smoothstep(0.3, 0.7, broad) * heat * heat, 0.0, 1.0);
		vec3 glow = mix(vec3(0.10, 0.008, 0.002), vec3(0.62, 0.085, 0.010), smoothstep(0.0, 0.45, hot));
		glow = mix(glow, vec3(1.25, 0.42, 0.075), smoothstep(0.40, 1.0, hot)) * mix(0.35, 1.0, clamp(dot(NORMAL, VIEW), 0.0, 1.0));
		ALBEDO = ALBEDO * (1.0 - 0.7 * heat) + glow * smoothstep(0.0, 0.5, heat);
	}
}
