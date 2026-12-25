// The front of an ice sheet: old ice, blue where it is deep, split from top to bottom, with the years' dirt
// in it in bands and snow on whatever lies flat (scripts/life/life_scenes/life_ice.gd).
shader_type spatial;
render_mode diffuse_burley;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform vec3 pale : source_color = vec3(0.72, 0.84, 0.92);
uniform vec3 blue : source_color = vec3(0.10, 0.42, 0.68);
uniform vec3 grit : source_color = vec3(0.34, 0.32, 0.31);
uniform float tall = 30.0;

varying vec3 v_at;
varying vec3 v_n;

void vertex() {
	v_at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	v_n = NORMAL;
}

void fragment() {
	vec3 big = texture(cosmic, vec2(v_at.x * 0.013, v_at.y * 0.007)).rgb;
	vec3 mid = texture(cosmic, vec2(v_at.x * 0.061 + 0.3, v_at.y * 0.022)).rgb;
	vec3 fine = texture(cosmic, vec2(v_at.x * 0.27, v_at.y * 0.16 + 0.5)).rgb;
	float open_ = COLOR.r;                                   // how far out a face stands: 0 deep in a cleft
	float up = clamp(v_at.y / tall, 0.0, 1.0);
	float deep = clamp((1.0 - open_) * 1.15 + 0.55 * (big.g - 0.5) + 0.35 * (mid.r - 0.5) - 0.25 * up, 0.0, 1.0);
	vec3 col = mix(pale, blue, deep * 0.88);
	float crack = smoothstep(0.055, 0.0, abs(mid.b - 0.5)) * 0.6 + smoothstep(0.05, 0.0, abs(big.r - 0.5)) * 0.5;
	col = mix(col, blue * 0.45, clamp(crack, 0.0, 1.0) * 0.7);
	float bed = v_at.y + 2.2 * (big.b - 0.5) + v_at.x * 0.02;
	float band = smoothstep(0.80, 0.98, sin(bed * 1.9)) * smoothstep(0.42, 0.62, mid.g) + smoothstep(3.5, 0.0, v_at.y) * 0.55;
	col = mix(col, grit, clamp(band, 0.0, 1.0) * 0.45);
	col *= mix(0.80, 1.18, fine.g);
	vec3 n = normalize(v_n + vec3(fine.r - 0.5, 0.35 * (fine.b - 0.5), 0.0) * 0.8 + vec3(mid.r - 0.5, 0.0, 0.0) * 0.6);
	float snow = smoothstep(0.42, 0.70, n.y + 0.25 * (mid.g - 0.5));
	col = mix(col, vec3(0.86, 0.90, 0.95), snow);
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = col;
	EMISSION = blue * (0.10 + 0.22 * deep) * (1.0 - snow);          // light that has gone in and comes back
	ROUGHNESS = mix(0.32, 0.8, snow);
	SPECULAR = 0.5;
	FOG = veil(length(VERTEX), v_at, (INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz);
}
