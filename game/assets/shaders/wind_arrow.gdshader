// Wind arrows: one MultiMesh instance per arrow. INSTANCE_CUSTOM holds the
// display cell id (x) and the arrow's unit position on the globe (yzw); the
// wind comes from the data texture, so arrows follow every snapshot without
// any per-arrow work on the CPU.
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled;

global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
uniform sampler2D data_a : filter_nearest, repeat_disable;
uniform sampler2D data_b : filter_nearest, repeat_disable;
uniform int tex_width = 2048;
uniform float ocean_level = 0.0;
uniform float radius_m = 6371000.0;
uniform float exaggeration = 30.0;
uniform float arrow_scale = 0.035;

varying float speed;

void vertex() {
	int id = int(INSTANCE_CUSTOM.x + 0.5);
	vec3 up = normalize(INSTANCE_CUSTOM.yzw);
	vec3 east = cross(vec3(0.0, 1.0, 0.0), up);
	east = length(east) < 1e-4 ? vec3(1.0, 0.0, 0.0) : normalize(east);
	vec3 north = cross(up, east);
	ivec2 uv = ivec2(id % tex_width, id / tex_width);
	vec4 b = texelFetch(data_b, uv, 0);
	vec2 w = b.gb;
	speed = length(w);
	vec2 d = speed > 0.05 ? w / speed : vec2(1.0, 0.0);
	vec3 fwd = east * d.x + north * d.y;
	vec3 side = cross(up, fwd);
	float h = max(texelFetch(data_a, uv, 0).r, ocean_level);
	vec3 base = up * (1.0 + exaggeration * h / radius_m + 0.004);
	float len = arrow_scale * clamp(speed / 7.0, 0.2, 1.3);
	vec3 world = base + fwd * VERTEX.x * len + side * VERTEX.z * len;
	VERTEX = (VIEW_MATRIX * vec4(world - u_world_origin, 1.0)).xyz;
}

void fragment() {
	ALBEDO = mix(vec3(0.75, 0.80, 0.85), vec3(1.0), clamp(speed / 8.0, 0.0, 1.0));
}
