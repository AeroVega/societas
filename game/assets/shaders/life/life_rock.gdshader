// Mounds, vents and stones of the close views (assets/art/src/early_life.py: colour painted square-rooted,
// alpha how much living film lies there).
shader_type spatial;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform sampler2D detail : filter_linear_mipmap_anisotropic, repeat_enable;   // asteroid_detail.png: normal in rg, height in b
uniform float detail_m = 0.45;
uniform vec3 film_colour : source_color = vec3(0.12, 0.24, 0.12);
uniform vec3 film_other : source_color = vec3(0.24, 0.20, 0.07);
uniform float film = 0.0;
uniform float wet = 0.0;
uniform float snow = 0.0;
uniform float heat = 0.0;            // the vents: what glows in the cracks under their mouths
instance uniform float mouth = 2.4;  // how high a vent's mouth is, metres
uniform vec3 tint : source_color = vec3(1.0);

varying vec3 v_at;
varying vec3 v_own;
varying vec3 v_n;

void vertex() {
	v_own = (MODEL_MATRIX * vec4(VERTEX, 0.0)).xyz;
	v_at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	v_n = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	vec3 n = normalize(v_n);
	vec3 w = pow(abs(n), vec3(4.0));
	w /= w.x + w.y + w.z;
	vec3 q = v_at / detail_m;
	vec4 dx = texture(detail, q.zy), dy = texture(detail, q.xz), dz = texture(detail, q.xy);
	vec3 bump = vec3(0.0, dx.g - 0.5, dx.r - 0.5) * w.x + vec3(dy.r - 0.5, 0.0, dy.g - 0.5) * w.y + vec3(dz.r - 0.5, dz.g - 0.5, 0.0) * w.z;
	float high = dx.b * w.x + dy.b * w.y + dz.b * w.z;
	vec3 grain = texture(cosmic, v_at.xz * 0.9 + v_at.y * 0.7).rgb;
	vec3 col = COLOR.rgb * COLOR.rgb * tint * mix(0.70, 1.25, high);
	n = normalize(n + bump * 0.9);
	float rough = 0.86;
	float lies = smoothstep(1.0 - film - 0.12, 1.0 - film + 0.12, COLOR.a * 0.75 + (grain.r - 0.5) * 0.5 + (high - 0.5) * 0.4);
	if (film <= 0.0) lies = 0.0;
	col = mix(col, mix(film_colour, film_other, smoothstep(0.45, 0.75, grain.b)) * mix(0.6, 1.5, high), lies * 0.9);
	rough = mix(rough, 0.5, lies);
	col *= 1.0 - 0.45 * wet;
	rough = mix(rough, 0.22, wet * 0.8);
	if (snow > 0.0) {
		float s = smoothstep(1.0 - snow, 1.25 - snow, n.y + 0.3 * (grain.r - 0.5));
		col = mix(col, vec3(0.80, 0.85, 0.92), s);
		rough = mix(rough, 0.75, s);
	}
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = under_sea(col, v_at, n);
	ROUGHNESS = rough;
	SPECULAR = 0.4;
	if (heat > 0.0) {
		float hot = smoothstep(mouth - 0.75, mouth, v_own.y);
		float crack = smoothstep(0.20 + 0.16 * hot, 0.05, abs(grain.g - 0.5) * 2.0 + 0.5 * high) * hot;
		float breath = 0.8 + 0.2 * sin(u_planet_time * 1.7 + v_at.x * 3.0);
		EMISSION = vec3(1.0, 0.24, 0.035) * heat * (3.0 * crack + 0.55 * pow(hot, 7.0) + 0.05 * hot) * breath;
	}
	FOG = veil(length(VERTEX), v_at, (INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz);
}
