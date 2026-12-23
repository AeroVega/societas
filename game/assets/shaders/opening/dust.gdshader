// A bank of dust: a soft card that turns to the camera, torn by the shared noise, fading where it
// meets a rock or the lens. Drifts with the field; in the film it is drawn in to the planet.
shader_type spatial;
render_mode unshaded, blend_premul_alpha, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;
#include "res://assets/shaders/opening/primordial.gdshaderinc"
#include "res://assets/shaders/opening/motion.gdshaderinc"
uniform sampler2D depth_tex : hint_depth_texture, filter_nearest, repeat_disable;
uniform float amount = 1.0;
varying vec2 v_uv;
varying float v_show;
varying float v_seed;
varying vec3 v_world;
varying float v_turn;

void vertex() {
	vec3 home = instance_home(MODEL_MATRIX);
	vec4 c = INSTANCE_CUSTOM;  // phase, size
	float show, fall;
	vec3 at = place(home, c.x, 0.0, show, fall);
	vec3 world = field_basis * at;
	float size = c.y * mix(1.0, 0.22, fall);
	vec4 mid = VIEW_MATRIX * vec4(world, 1.0);
	float turn = c.x * 19.0 + drift_time * 0.012 * (fract(c.x * 7.1) - 0.5);
	mat2 m = mat2(vec2(cos(turn), sin(turn)), vec2(-sin(turn), cos(turn)));
	v_uv = VERTEX.xy * 2.0;
	mid.xy += m * VERTEX.xy * size * vec2(1.5, 1.0);
	VERTEX = mid.xyz;
	v_show = show * smoothstep(1.5, 6.0, -mid.z) * (1.0 - smoothstep(0.86, 1.0, fall));
	v_seed = c.x;
	v_world = world;
}

void fragment() {
	float r = length(v_uv);
	vec2 uv = v_uv * 0.16 + vec2(fract(v_seed * 3.17), fract(v_seed * 1.71));
	float n = texture(cosmic, uv + drift_time * 0.0004).r * 0.6 + texture(cosmic, uv * 2.7 - drift_time * 0.0007).g * 0.4;
	float a = smoothstep(1.0, 0.0, r) * smoothstep(0.34, 1.05, n + 0.30 * (1.0 - r)) * v_show;
	float z = texture(depth_tex, SCREEN_UV).r;
	vec4 back = INV_PROJECTION_MATRIX * vec4(SCREEN_UV * 2.0 - 1.0, z, 1.0);
	a *= smoothstep(0.0, 1.6, VERTEX.z - back.z / back.w);
	vec3 dir = normalize(v_world - CAMERA_POSITION_WORLD);
	vec3 c = dust_glow(dir, CAMERA_POSITION_WORLD) * 1.1 + DUST_LIGHT * 0.004 * star_gain;
	c += (point_light(flash_a, v_world, -dir) + point_light(flash_b, v_world, -dir)) * 0.10;
	float br = max(length(v_world), body_light.y);
	c += HEAT_LIGHT * body_light.x * body_light.y * body_light.y / (br * br) * 0.16;
	a *= amount * dust_gain;
	ALBEDO = c * a;
	ALPHA = a * 0.50;
}
