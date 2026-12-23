// The winds and the sea's currents as lines (flow_view.gd, SimCore.flow_lines):
// thin ribbons along the simulated flow, with brighter runs drifting the way
// it goes, faster where it is faster. UV.x: the distance along the line in
// line spacings, UV.y: -1 to 1 across; COLOR: speed, warmth (0.5 neutral), how
// far from the line's ends, the line's own phase.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, depth_test_disabled, shadows_disabled, skip_vertex_transform;

global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
uniform float flow_time = 0.0;
uniform float shown = 1.0;           // fades one set of lines into the next
uniform float drift = 1.0;           // 0: held still (reduced motion)
uniform bool sea = false;
uniform vec4 warm : source_color = vec4(1.0, 0.62, 0.42, 1.0);
uniform vec4 calm : source_color = vec4(0.88, 0.94, 0.98, 1.0);
uniform vec4 cold : source_color = vec4(0.55, 0.80, 1.0, 1.0);

varying float facing;

void vertex() {
	vec3 eye = INV_VIEW_MATRIX[3].xyz + u_world_origin;
	// Above the horizon as the globe hides it, fading in over the limb.
	facing = dot(normalize(eye - NORMAL), NORMAL);
	VERTEX = (VIEW_MATRIX * vec4(VERTEX - u_world_origin, 1.0)).xyz;
}

void fragment() {
	float across = abs(UV.y);
	float aa = max(fwidth(UV.y), 0.02);
	float body = 1.0 - smoothstep(1.0 - 1.6 * aa, 1.0, across);
	// Rounded in cross-section, so a wide ribbon reads as a stroke of ink and not a band.
	body *= 1.0 - 0.55 * across * across;
	// Runs of light: a sharp head and a long tail.
	float speed = COLOR.r;
	float at = UV.x * 0.42 - flow_time * drift * (0.10 + 0.42 * speed) + COLOR.a * 7.0;
	float run = fract(at);
	float light = pow(run, 2.6) * (1.0 - smoothstep(0.93, 1.0, run));
	float ends = smoothstep(0.0, 1.0, COLOR.b);
	vec3 tone = COLOR.g > 0.5 ? mix(calm.rgb, warm.rgb, smoothstep(0.5, 0.95, COLOR.g)) : mix(cold.rgb, calm.rgb, smoothstep(0.05, 0.5, COLOR.g));
	ALBEDO = mix(tone, vec3(1.0), 0.35 * light);
	ALPHA = body * ends * mix(0.26, 0.95, light) * mix(0.45, 1.0, smoothstep(0.03, 0.5, speed)) * shown * smoothstep(0.02, 0.22, facing);
}
