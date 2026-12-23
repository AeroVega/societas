// Grit and sparks of ice between the rocks: points that glint as they tumble. In the film they
// stream in with everything else, and glow as they strike.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;
#include "res://assets/shaders/opening/primordial.gdshaderinc"
#include "res://assets/shaders/opening/motion.gdshaderinc"
uniform float amount = 1.0;
uniform float pixel = 0.0012;    // half a pixel, as a tangent: nothing is drawn smaller
varying vec2 v_uv;
varying vec3 v_colour;

void vertex() {
	vec3 home = instance_home(MODEL_MATRIX);
	vec4 c = INSTANCE_CUSTOM;
	float show, fall, show_later, fall_later;
	vec3 at = place(home, c.x, 0.0, show, fall);
	vec3 later = place(home, c.x, 0.06, show_later, fall_later);  // which way it goes
	vec4 mid = VIEW_MATRIX * vec4(field_basis * at, 1.0);
	vec3 way = (VIEW_MATRIX * vec4(field_basis * later, 1.0)).xyz - mid.xyz;
	float size = c.y * mix(1.0, 0.7, fall);
	float least = pixel * max(-mid.z, 0.1);
	float shown = max(size, least);
	float len = length(way.xy);
	vec2 along = len > 1e-5 ? way.xy / len : vec2(1.0, 0.0);
	float long = shown + min(len * 0.45, 0.13) * step(0.001, fall);
	mid.xy += along * VERTEX.x * 2.0 * long + vec2(-along.y, along.x) * VERTEX.y * 2.0 * shown;
	v_uv = VERTEX.xy * 2.0;
	float glint = 0.35 + 1.6 * pow(0.5 + 0.5 * sin(drift_time * (0.5 + 1.7 * fract(c.x * 3.3)) + c.x * 251.0), 6.0);
	vec3 world = field_basis * at;
	vec3 dir = normalize(world - CAMERA_POSITION_WORLD);
	float mu = max(dot(dir, normalize(star_pos - CAMERA_POSITION_WORLD)), 0.0);
	v_colour = mix(vec3(1.0, 0.55, 0.24), vec3(1.0, 0.80, 0.55), fract(c.x * 9.1)) * glint * (0.16 + 0.9 * mu * mu) * star_gain;
	float near_body = smoothstep(3.5 * body_radius + 0.2, body_radius, length(at)) * step(0.001, fall);
	v_colour = mix(v_colour, HEAT_LIGHT * 2.6, max(near_body, 0.55 * smoothstep(0.15, 0.7, fall)));
	v_colour *= show * min(size * size / (shown * shown) * 2.5, 1.0) * smoothstep(0.6, 2.5, -mid.z);
	if (fall >= 1.0 || (fall > 0.0 && length(at) < body_radius)) v_colour = vec3(0.0);
	VERTEX = mid.xyz;
}

void fragment() {
	float r = length(v_uv);
	ALBEDO = v_colour * pow(max(1.0 - r, 0.0), 1.6) * amount;
}
