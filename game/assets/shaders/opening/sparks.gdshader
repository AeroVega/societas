// What an impact throws out glowing: streaks along their own flight, slowed by the dust they
// cross, cooling from white to red. Placed from the burst's age, so any moment can be shown.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;
#include "res://assets/shaders/opening/primordial.gdshaderinc"
#include "res://assets/shaders/opening/motion.gdshaderinc"
uniform float age = -1.0;
uniform float life = 2.6;
uniform float reach = 1.0;
uniform vec3 out_dir = vec3(0.0, 1.0, 0.0);  // in the field's axes
uniform float spread = 1.0;                  // 1 every way, 0 a jet along out_dir
uniform float pull = 0.0;                    // how strongly they fall back to the planet
uniform vec3 centre = vec3(0.0);
uniform float pixel = 0.0012;
varying vec2 v_uv;
varying vec3 v_colour;

vec3 flight(vec3 dir, float speed, float t) {
	vec3 p = centre + dir * speed * reach * (1.0 - exp(-t * 1.15));
	return p - normalize(p + vec3(1e-4)) * pull * t * t * 0.5;
}

void vertex() {
	vec3 ball = instance_home(MODEL_MATRIX);
	vec4 c = INSTANCE_CUSTOM;  // phase, size, speed, how long it burns
	float t = max(age - c.x * 0.10, 0.0);
	float share = t / (life * (0.35 + 0.65 * c.w));
	vec3 dir = normalize(mix(out_dir * 1.3, ball, spread) + ball * 0.30);
	vec3 p = flight(dir, c.z, t);
	vec3 q = flight(dir, c.z, max(t - 0.05 - 0.05 * share, 0.0));
	vec4 mid = VIEW_MATRIX * vec4(field_basis * p, 1.0);
	vec3 way = mid.xyz - (VIEW_MATRIX * vec4(field_basis * q, 1.0)).xyz;
	float size = max(c.y * reach * (1.0 - 0.6 * share), pixel * max(-mid.z, 0.1) * 1.2);
	float len = length(way.xy);
	vec2 along = len > 1e-6 ? way.xy / len : vec2(1.0, 0.0);
	mid.xy += along * (VERTEX.x - 0.5) * (len + size * 2.0) + along * size + vec2(-along.y, along.x) * VERTEX.y * 2.0 * size;
	VERTEX = mid.xyz;
	v_uv = UV * 2.0 - 1.0;
	float on = step(0.0, age) * (1.0 - smoothstep(0.55, 1.0, share));
	v_colour = heat_colour(2.5 * exp(-share * 2.0)) * on * 1.6 * (0.6 + 0.8 * c.w);
	if (length(p) < body_radius * 0.985) v_colour = vec3(0.0);
}

void fragment() {
	float across = 1.0 - abs(v_uv.y);
	float head = smoothstep(-1.0, 0.75, v_uv.x) * smoothstep(1.0, 0.8, v_uv.x);
	ALBEDO = v_colour * across * across * head;
}
