// The land behind a close view: the planet's own relief round the place, out to the horizon
// (scripts/life/life_scene.gd). COLOR.rgb is the ground's colour by what grows there, COLOR.a how much of
// it is under trees, UV.x 1 where it is sea or lake, UV.y how much snow lies.
shader_type spatial;
render_mode diffuse_burley;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform vec3 rock : source_color = vec3(0.42, 0.38, 0.34);
uniform vec3 sea_colour : source_color = vec3(0.06, 0.20, 0.28);
uniform vec3 wood_colour : source_color = vec3(0.09, 0.16, 0.06);
uniform float crown_m = 11.0;
uniform float whiten = 0.0;            // snow over everything, as a hard winter lays it
uniform float parch = 0.0;             // the green gone from it

varying vec3 v_at;
varying vec3 v_n;

void vertex() {
	v_at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	v_n = NORMAL;
}

void fragment() {
	float away = length(VERTEX);
	vec3 ray = (INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz;
	vec2 p = v_at.xz;
	vec3 wide = texture(cosmic, p / 5200.0).rgb;
	vec3 mid = texture(cosmic, p / 610.0 + 0.3).rgb;
	vec3 near = texture(cosmic, p / 74.0 + 0.6).rgb;
	float fine = 1.0 - smoothstep(300.0, 3000.0, away);
	vec3 n = normalize(v_n + vec3(mid.r - 0.5, 0.0, mid.g - 0.5) * 0.55 + vec3(near.r - 0.5, 0.0, near.g - 0.5) * 0.7 * fine);
	vec3 col = COLOR.rgb * mix(0.72, 1.28, wide.g * 0.4 + mid.b * 0.6) * mix(1.0, mix(0.78, 1.22, near.b), fine);
	float steep = smoothstep(0.90, 0.68, n.y + 0.10 * (mid.r - 0.5));
	col = mix(col, rock * mix(0.7, 1.25, near.g), steep * (1.0 - 0.6 * COLOR.a));
	float rough = 0.95;
	// Trees: rounded crowns, light above and dark between.
	float wood = smoothstep(0.30, 0.62, COLOR.a + 0.55 * (wide.r - 0.5) + 0.40 * (mid.g - 0.5)) * (1.0 - 0.7 * steep);
	vec3 crowns = texture(cosmic, p / (crown_m * 9.0)).rgb;
	float shade = mix(0.75, smoothstep(0.25, 0.75, crowns.g), 1.0 - smoothstep(600.0, 5000.0, away));
	col = mix(col, wood_colour * mix(0.55, 1.65, shade) * mix(0.85, 1.2, wide.b), wood);
	float lum = dot(col, vec3(0.3, 0.6, 0.1));
	col = mix(col, vec3(0.52, 0.43, 0.28) * mix(0.5, 1.4, lum * 4.0), parch * mix(0.75, 1.0, mid.r));
	float snow = clamp(UV.y + whiten, 0.0, 1.0);
	float lies = smoothstep(1.02 - snow, 1.22 - snow, 0.45 * wide.r + 0.35 * mid.r + 0.38 * n.y - 0.45 * steep - 0.35 * wood * (1.0 - whiten * 0.5));
	col = mix(col, vec3(0.80, 0.85, 0.92), lies * step(0.001, snow));
	float wet = smoothstep(0.35, 0.65, UV.x);
	if (wet > 0.0) {
		float t = u_planet_time;
		vec3 w1 = texture(cosmic, p / 38.0 + vec2(t * 0.012, t * 0.009)).rgb;
		vec3 w2 = texture(cosmic, p / 210.0 - vec2(t * 0.003, t * 0.004)).rgb;
		vec3 wave = normalize(vec3((w1.r - 0.5) * 0.16 * fine + (w2.r - 0.5) * 0.12, 1.0, (w1.g - 0.5) * 0.16 * fine + (w2.g - 0.5) * 0.12));
		n = normalize(mix(n, wave, wet));
		col = mix(col, mix(sea_colour, vec3(0.80, 0.85, 0.92), step(0.6, whiten) * 0.8), wet);
		rough = mix(rough, 0.12 + 0.25 * smoothstep(500.0, 9000.0, away), wet);
	}
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = col;
	ROUGHNESS = rough;
	SPECULAR = mix(0.12, 0.5, wet);
	FOG = veil(away, v_at, ray);
	FOG.a = max(FOG.a, smoothstep(24000.0, 58000.0, away));      // (where the land that is drawn ends)
}
