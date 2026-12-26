// What grows in the close views: each plant comes up in its own time (INSTANCE_CUSTOM.r how late, .g its
// own chance), its later parts after the first (painted in alpha), and moves in the air.
shader_type spatial;
render_mode cull_disabled, diffuse_lambert_wrap;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform float grown = 1.0;           // 0 nothing stands, 1 everything does
uniform float wind = 1.0;
uniform vec3 tint : source_color = vec3(1.0);
uniform vec3 dry : source_color = vec3(0.42, 0.32, 0.15);
uniform float dried = 0.0;
uniform float snow = 0.0;
uniform float size = 1.0;            // metres a full-grown plant's sway is measured against

varying vec3 v_at;
varying float v_own;

void vertex() {
	float late = INSTANCE_CUSTOM.r;
	v_own = INSTANCE_CUSTOM.g;
	float g = clamp((grown * 1.55 - late * 0.55 - COLOR.a * 0.45) / 0.45, 0.0, 1.0);
	g = g * g * (3.0 - 2.0 * g);
	float whole = clamp((grown * 1.55 - late * 0.55) / 0.5, 0.0, 1.0);
	whole = 1.0 - pow(1.0 - whole, 3.0);
	VERTEX *= vec3(mix(0.35, 1.0, g), 1.0, mix(0.35, 1.0, g)) * whole * mix(0.72, 1.0, g);
	vec3 at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	float t = u_planet_time;
	float bend = COLOR.a * COLOR.a * wind * size;
	vec2 blow = vec2(sin(t * 1.3 + at.x * 2.1 / max(size, 0.05) * 0.3 + v_own * 6.0) + 0.5 * sin(t * 2.9 + v_own * 40.0), cos(t * 1.1 + at.z * 0.7 + v_own * 9.0));
	at.xz += blow * bend * 0.055;
	v_at = at;
	VERTEX = (inverse(MODEL_MATRIX) * vec4(at, 1.0)).xyz;
}

void fragment() {
	vec3 col = COLOR.rgb * COLOR.rgb * tint * mix(0.75, 1.25, v_own);
	float lum = dot(col, vec3(0.3, 0.6, 0.1));
	col = mix(col, dry * lum * 5.5, dried * mix(0.7, 1.0, v_own));
	vec3 n = normalize((INV_VIEW_MATRIX * vec4(FRONT_FACING ? NORMAL : -NORMAL, 0.0)).xyz);
	if (snow > 0.0) col = mix(col, vec3(0.80, 0.85, 0.92), smoothstep(1.0 - snow, 1.3 - snow, abs(n.y)) * 0.8);
	n = normalize(n + vec3(0.0, 0.45, 0.0));
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = under_sea(col, v_at, n);
	BACKLIGHT = col * vec3(1.1, 1.2, 0.5);
	ROUGHNESS = 0.55;
	SPECULAR = 0.35;
	FOG = veil(length(VERTEX), v_at, (INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz);
}
