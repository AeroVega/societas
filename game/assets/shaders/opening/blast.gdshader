// An impact's flash and the cloud it raises: one card facing the camera. A white-hot heart that
// dies in a moment, then a torn, glowing shell of dust that swells and cools to brown.
shader_type spatial;
render_mode unshaded, blend_premul_alpha, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;
#include "res://assets/shaders/opening/primordial.gdshaderinc"
uniform sampler2D depth_tex : hint_depth_texture, filter_nearest, repeat_disable;
uniform float age = -1.0;
uniform float life = 6.0;
uniform float reach = 1.0;
uniform float flash_gain = 1.0;
uniform float cloud_gain = 1.0;
uniform float seed = 0.0;
varying vec2 v_uv;
varying vec3 v_mid;

void vertex() {
	vec4 mid = VIEW_MATRIX * MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0);
	v_mid = (MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	v_uv = VERTEX.xy * 2.0;
	mid.xy += VERTEX.xy * 2.0 * reach * 2.6;
	mid.z += reach * 0.25;
	VERTEX = mid.xyz;
}

void fragment() {
	if (age < 0.0 || age > life) discard;
	float r = length(v_uv) * 2.6;             // in reaches
	float a = atan(v_uv.y, v_uv.x);
	float share = age / life;
	float flash = exp(-age * 5.5);
	float heart = exp(-r * r * 9.0 / (0.15 + age * 1.4)) * flash * 5.0 + exp(-r * 2.4) * flash * 1.1;
	float ray = texture(cosmic, vec2(a / TAU * 5.0, seed)).g;
	heart += pow(ray, 3.0) * exp(-r * 1.5) * flash * 1.8;
	float front = 0.25 + 1.75 * (1.0 - exp(-age * 0.75));
	vec2 dir = v_uv / max(length(v_uv), 1e-4);
	vec2 uv = v_uv * 0.55 / (0.55 + 0.45 * front) + seed;
	float n = texture(cosmic, uv * 0.6 - dir * age * 0.012).r * 0.65 + texture(cosmic, uv * 1.5 + dir * 0.02 * age).r * 0.25 + texture(cosmic, uv * 2.2).g * 0.10;
	float shell = smoothstep(front, front * 0.15, r + (n - 0.5) * 0.9 * front);
	float cloud = shell * (0.25 + 0.75 * smoothstep(0.15, 1.0, n)) * (1.0 - smoothstep(0.25, 1.0, share)) * smoothstep(0.0, 0.12, age);
	cloud *= 1.0 - smoothstep(2.0, 2.6, r);
	float z = texture(depth_tex, SCREEN_UV).r;
	vec4 back = INV_PROJECTION_MATRIX * vec4(SCREEN_UV * 2.0 - 1.0, z, 1.0);
	cloud *= smoothstep(0.0, reach * 0.7, VERTEX.z - back.z / back.w);
	float hot = exp(-age * 1.5) * (0.35 + 1.1 * n * n) * (1.25 - 0.5 * r / front);
	vec3 dir_w = normalize(v_mid - CAMERA_POSITION_WORLD);
	vec3 smoke = dust_glow(dir_w, CAMERA_POSITION_WORLD) * 1.6 + DUST_LIGHT * 0.045 * star_gain;
	vec3 c = (heat_colour(hot * 1.15) + smoke) * cloud * cloud_gain;
	ALBEDO = c + mix(HEAT_LIGHT, vec3(1.0, 0.86, 0.62), clamp(heart * 0.5, 0.0, 1.0)) * heart * flash_gain;
	ALPHA = clamp(cloud * cloud_gain * 0.55, 0.0, 1.0);
}
