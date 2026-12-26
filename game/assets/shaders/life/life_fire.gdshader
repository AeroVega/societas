// A fire that people have lit (scripts/life/life_scenes/life_makers.gd): an upright sheet that turns to the
// eye, tongues of flame climbing through it. `own` sets one sheet of a fire apart from the next.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled;
#include "res://assets/shaders/life/life_light.gdshaderinc"
instance uniform float own = 0.0;

void vertex() {
	vec3 at = MODEL_MATRIX[3].xyz;
	vec3 to = CAMERA_POSITION_WORLD - at;
	vec3 side = normalize(vec3(to.z, 0.0, -to.x) + vec3(1e-4, 0.0, 0.0));
	float s = length(MODEL_MATRIX[0].xyz);
	POSITION = PROJECTION_MATRIX * VIEW_MATRIX * vec4(at + (side * VERTEX.x + vec3(0.0, VERTEX.y, 0.0)) * s, 1.0);
}

void fragment() {
	vec2 q = vec2(UV.x * 2.0 - 1.0, 1.0 - UV.y);
	float t = u_planet_time;
	vec3 a = texture(cosmic, vec2(q.x * 0.13 + own, q.y * 0.12 - t * 0.30)).rgb;
	vec3 b = texture(cosmic, vec2(q.x * 0.34 - own * 1.7, q.y * 0.22 - t * 0.62)).rgb;
	float lean = (a.r - 0.5) * 1.1 * q.y + 0.08 * sin(t * 1.9 + own * 9.0) * q.y;
	float wide = mix(0.66, 0.05, pow(q.y, 0.75)) * (0.8 + 0.5 * a.b);
	float heat = 1.0 - abs(q.x + lean) / wide + (b.g - 0.5) * 1.5 * (0.25 + q.y) - 0.35 * q.y;
	float shows = smoothstep(0.0, 0.45, heat) * smoothstep(0.0, 0.10, q.y) * smoothstep(1.0, 0.75, q.y) * smoothstep(1.0, 0.8, abs(q.x));
	vec3 col = mix(vec3(0.95, 0.13, 0.012), vec3(1.0, 0.46, 0.075), smoothstep(0.05, 0.55, heat));
	col = mix(col, vec3(1.0, 0.80, 0.42), smoothstep(0.55, 1.05, heat));
	ALBEDO = col * shows * 0.50;
	ALPHA = shows;
	FOG = vec4(0.0);
}
