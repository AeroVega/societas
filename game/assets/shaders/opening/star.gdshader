// The young star: a granular disc in its own bright haze, drawn on a quad that faces the camera.
// Its last look is the main scene's sun (sun.gdshader), whose size and colour it takes on when the
// film ends (settle).
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;
#include "res://assets/shaders/opening/primordial.gdshaderinc"
uniform float disc = 1.3;       // the disc's radius, in world units
uniform float amount = 1.0;
uniform float boil = 0.0;
const float REACH = 14.0;       // the quad's half-width, in discs
varying vec2 v_at;

void vertex() {
	v_at = VERTEX.xy * 2.0 * REACH;
	VERTEX = (VIEW_MATRIX * vec4(star_pos, 1.0)).xyz + vec3(VERTEX.xy * 2.0 * REACH * disc, 0.0);
}

void fragment() {
	float r = length(v_at);
	float a = atan(v_at.y, v_at.x);
	float inside = 1.0 - smoothstep(0.94, 1.03, r);
	float mu = sqrt(max(1.0 - r * r, 0.0));
	vec2 ball = v_at * (1.0 + 0.35 * (1.0 - mu)) * 0.21;
	float cells = texture(cosmic, ball + vec2(boil * 0.0022, 0.0)).g * 0.6 + texture(cosmic, ball * 2.3 - vec2(0.0, boil * 0.0031)).g * 0.4;
	vec3 face = mix(vec3(1.0, 0.36, 0.07), vec3(1.0, 0.72, 0.36), 0.25 + 0.75 * mu) * (1.1 + 1.5 * mu) * (0.45 + 0.95 * cells);
	float ray = texture(cosmic, vec2(a / TAU * 2.0, 0.13 + boil * 0.0009)).r * 0.55 + texture(cosmic, vec2(a / TAU * 7.0, 0.61 - boil * 0.0013)).r * 0.45;
	float out_r = max(r - 0.9, 0.0);
	float corona = 0.95 * exp(-out_r * 2.1) + (0.10 + 0.30 * ray * ray) * exp(-out_r * 0.62) + 0.050 * exp(-out_r * 0.24);
	corona *= 1.0 - smoothstep(REACH * 0.55, REACH * 0.98, r);
	vec3 haze = mix(vec3(1.0, 0.36, 0.09), vec3(1.0, 0.74, 0.40), exp(-out_r * 1.1));
	ALBEDO = (face * inside + haze * corona * (1.0 - inside * 0.7)) * amount;
}
