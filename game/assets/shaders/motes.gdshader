// Fireflies: points of warm green light that rise and wander over warm, wet ground after dark
// (sky_life.gd). Drawn from the clock alone, after the air. Metres; y is up.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;

global uniform float u_planet_time;
uniform float shown = 0.0;
uniform float large = 1.0;
uniform float reach = 120.0;

varying float v_glow;

void vertex() {
	vec4 own = INSTANCE_CUSTOM;
	float t = u_planet_time * 0.11 + own.a * 50.0;
	float out_from = sqrt(own.r) * reach;
	vec3 at = vec3(cos(own.g * 6.2832), 0.0, sin(own.g * 6.2832)) * out_from;
	at.xz += vec2(sin(t * 2.3 + own.b * 9.0) + 0.5 * sin(t * 5.1), cos(t * 1.9 + own.r * 7.0) + 0.5 * cos(t * 4.3)) * 4.0;
	at.y = 1.2 + 5.0 * own.b * own.b + 1.2 * sin(t * 3.1 + own.g * 20.0);
	// Each lights, fades and waits in its own time.
	v_glow = shown * smoothstep(0.35, 1.0, sin(u_planet_time * (0.9 + own.b) + own.a * 90.0)) * (1.0 - 0.6 * own.r);
	vec4 view = MODELVIEW_MATRIX * vec4(at, 1.0);
	float scale = length(MODELVIEW_MATRIX[0].xyz) * large * (0.6 + 0.6 * own.b);
	view.xy += VERTEX.xy * scale * step(0.001, v_glow);
	POSITION = PROJECTION_MATRIX * view;
}

void fragment() {
	float d = length(UV - 0.5) * 2.0;
	float core = exp(-d * d * 26.0) + 0.16 * exp(-d * d * 4.0) * (1.0 - smoothstep(0.7, 1.0, d));
	ALBEDO = vec3(0.86, 1.0, 0.34) * core * v_glow * 3.4;
	ALPHA = 1.0;
}
