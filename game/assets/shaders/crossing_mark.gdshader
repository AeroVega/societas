// Where a route crosses a river, on the map: a dot of the crossing's colour in an inked ring, lying on the ground
// (crossing_view.gd). It fades out 30 to 70 km from the camera, where the road going over the river says as much, and
// darkens at night with the map's
// other marks.
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, shadows_disabled;

global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
varying vec2 at;
varying vec3 dot_colour;
varying float shown;

const vec3 INK = vec3(0.105, 0.068, 0.040);

void vertex() {
	at = VERTEX.xz * 2.0;
	dot_colour = COLOR.rgb;
	vec3 pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	shown = 1.0 - smoothstep(0.005, 0.011, length((VIEW_MATRIX * vec4(pos, 1.0)).xyz));
	dot_colour *= mix(1.0, mix(0.34, 1.0, smoothstep(-0.1, 0.16, dot(normalize(pos + u_world_origin), sun_dir))), day_night);
}

void fragment() {
	float r = length(at);
	float aa = max(fwidth(r), 1e-4);
	float ring = smoothstep(0.62 - aa, 0.62 + aa, r);
	ALBEDO = pow(mix(dot_colour, INK, ring), vec3(2.2));   // the inks are written in display colour
	ALPHA = (1.0 - smoothstep(0.96 - aa, 0.96, r)) * shown * 0.92;
}
