// A comet coming in: a bright head and a tail streaming behind it, drawn on
// one strip from `tail` to `head` that turns to face the camera about its
// length. scripts/event_view.gd moves the ends.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;

uniform vec3 head = vec3(0.0, 0.0, 2.0);
uniform vec3 tail = vec3(0.0, 0.0, 3.0);
global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
uniform float width = 0.03;
uniform float brightness = 1.0;
uniform vec3 colour : source_color = vec3(0.78, 0.9, 1.0);

varying float v_t;
varying float v_across;

void vertex() {
	float across = VERTEX.x * 2.0;  // x in [-0.5, 0.5], y in [0, 1] from head to tail
	float t = VERTEX.y;
	vec3 along = tail - head;
	vec3 centre = head - u_world_origin + along * t;
	vec3 cam = INV_VIEW_MATRIX[3].xyz;
	vec3 side = normalize(cross(normalize(along + vec3(1e-6)), normalize(cam - centre)) + vec3(1e-6));
	float w = width * mix(1.0, 0.25, t);
	centre -= normalize(along) * width * 0.6 * max(0.0, 1.0 - t * 40.0);
	VERTEX = (VIEW_MATRIX * vec4(centre + side * across * w, 1.0)).xyz;
	v_t = t;
	v_across = across;
}

void fragment() {
	float blunt = smoothstep(0.0, 1.0, v_t / 0.045);  // a rounded head
	float core = exp(-v_across * v_across * mix(60.0, 9.0 + 14.0 * v_t, blunt)) * smoothstep(0.0, 0.012, v_t + 0.004);
	float tail_fade = pow(1.0 - v_t, 2.4) * 0.8;
	float head_glow = exp(-v_t * 30.0) * 3.0;
	vec3 c = mix(colour, vec3(1.0), clamp(head_glow * 0.5, 0.0, 1.0));
	ALBEDO = c * core * (tail_fade + head_glow) * brightness;
}
