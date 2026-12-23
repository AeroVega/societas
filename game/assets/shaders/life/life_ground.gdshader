// The ground of a close view: two of the game's own surfaces laid over each other by noise, wet where it
// lies low, with a living film where microbes hold it, or snow.
shader_type spatial;
render_mode diffuse_burley;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform sampler2DArray surface_albedo : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2DArray surface_normal : filter_linear_mipmap_anisotropic, repeat_enable;
uniform int layer_a = 3;
uniform int layer_b = 5;
uniform vec3 ground_a : source_color = vec3(0.62, 0.55, 0.42);
uniform vec3 ground_b : source_color = vec3(0.40, 0.36, 0.31);
uniform float tile_m = 1.6;
uniform float patch_m = 2.4;
uniform float mixed = 0.5;                  // how much of the second there is
uniform float wet_below = -9.0;             // ground lower than this is wet
uniform float ripples = 0.0;                // ribs the swell leaves in sand
uniform vec3 film_colour : source_color = vec3(0.10, 0.20, 0.10);
uniform float film = 0.0;                   // the share of the ground a living film holds
uniform float snow = 0.0;

varying vec3 v_at;
varying vec3 v_n;

void vertex() {
	v_at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	v_n = NORMAL;
}

void fragment() {
	vec2 p = v_at.xz;
	vec3 far = texture(cosmic, p / (patch_m * 6.0)).rgb;
	vec3 near = texture(cosmic, p / (patch_m * 1.3) + 0.37).rgb;
	vec2 uv = p / tile_m;
	vec4 a = texture(surface_albedo, vec3(uv, float(layer_a)));
	vec4 b = texture(surface_albedo, vec3(uv * 1.37 + 0.21, float(layer_b)));
	vec4 na = texture(surface_normal, vec3(uv, float(layer_a)));
	vec4 nb = texture(surface_normal, vec3(uv * 1.37 + 0.21, float(layer_b)));
	float t = smoothstep(0.42, 0.58, 0.55 * far.r + 0.45 * near.r + (mixed - 0.5) + 0.25 * (b.a - a.a));
	vec3 col = mix(ground_a * a.rgb * 2.0, ground_b * b.rgb * 2.0, t);
	vec2 slope = mix(na.rg, nb.rg, t) * 2.0 - 1.0;
	float ao = mix(na.b, nb.b, t) * 2.0;
	float rough = mix(na.a, nb.a, t);
	col *= mix(0.78, 1.18, far.g);
	if (ripples > 0.0) {
		float ph = p.y * 34.0 + 5.0 * sin(p.x * 1.3 + far.r * 6.0) + 7.0 * far.r;
		float rib = ripples * (1.0 - t) * smoothstep(0.25, 0.6, far.b);
		slope.y += cos(ph) * 0.55 * rib;
		col *= 1.0 - 0.18 * rib * (0.5 + 0.5 * sin(ph));
	}
	if (film > 0.0) {
		float lies = smoothstep(1.0 - film - 0.13, 1.0 - film + 0.13, 0.45 * near.r + 0.35 * far.b + 0.20 * near.g);
		vec3 mat = film_colour * mix(0.5, 1.5, near.b) * (0.8 + 0.4 * a.a);
		col = mix(col, mat, lies * 0.92);
		slope = mix(slope, slope * 0.35 + (near.rg - 0.5) * 0.8, lies);
		rough = mix(rough, 0.55, lies);
	}
	float wet = 1.0 - smoothstep(wet_below - 0.02, wet_below + 0.05, v_at.y + 0.05 * (near.r - 0.5));
	col *= mix(1.0, 0.42, wet);
	rough = mix(rough, 0.16, wet * 0.85);
	slope *= 1.0 - 0.6 * wet;
	if (snow > 0.0) {
		float lies = smoothstep(1.02 - snow, 1.18 - snow, 0.5 * far.r + 0.35 * near.r + 0.35 * v_n.y - 0.2 * a.a);
		col = mix(col, vec3(0.80, 0.85, 0.92), lies);
		slope *= 1.0 - 0.7 * lies;
		rough = mix(rough, 0.75, lies);
	}
	vec3 n = normalize(v_n + vec3(slope.x, 0.0, slope.y) * 0.75);
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = under_sea(col, v_at, n);
	AO = clamp(ao, 0.0, 1.0);
	ROUGHNESS = clamp(rough, 0.05, 1.0);
	SPECULAR = mix(0.3, 0.6, wet);
	FOG = sea_fog(length(VERTEX), v_at.y);
}
