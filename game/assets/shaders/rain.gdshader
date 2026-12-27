// Drops falling through the scene (scripts/rain_view.gd). Each is a thin streak at its own place in a box
// of air that repeats over the land, so it stays behind a roof, passes behind a tree, and slides by as the
// camera moves. The box is as wide as the view is far, and the streaks in proportion: a shower seen from a
// kilometre is drawn with long falls, one seen from a doorway with drops.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled, fog_disabled;

uniform vec3 shift = vec3(0.0);    // the box's middle within the repeating air, 0..1
uniform vec3 ahead = vec3(0.0);    // and from the camera, in boxes: it stands before the eye, where the drops are seen
uniform float box_km = 1.0;
uniform float shown = 0.0;         // how much of this box shows
uniform float falls = 0.0;         // how far the drops have fallen, in boxes
uniform vec3 lean = vec3(0.0);     // the way the wind carries them for each unit they fall
uniform vec3 carried = vec3(0.0);  // and how far it has taken them, in boxes
uniform vec3 tint : source_color = vec3(0.6);
uniform float hard = 1.0;          // how hard it rains, 0..1: how many of the drops fall, and how long
uniform float gale = 0.0;          // how hard it blows, 0..1

varying float v_a;

float hash(float n) { return fract(sin(n * 127.1) * 43758.5453); }

void vertex() {
	float id = float(INSTANCE_ID);
	vec3 seed = vec3(hash(id + 0.3), hash(id + 71.7), hash(id + 193.1));
	float quick = 0.85 + 0.3 * hash(id + 311.9);
	vec3 at = fract(seed - shift + (vec3(0.0, -falls, 0.0) + carried) * quick) - 0.5;
	vec3 dir = normalize(vec3(-lean.x, 1.0, -lean.z));
	vec3 rim = smoothstep(vec3(0.5), vec3(0.40), abs(at));
	// Gusts: thick and thin bands that run before the wind.
	vec2 way = lean.xz / max(length(lean.xz), 1e-4);
	float along = dot(at.xz, way);
	float across = dot(at.xz, vec2(-way.y, way.x));
	float gust = smoothstep(-0.5, 0.7, sin(6.2832 * (along * 2.0 - falls * 1.3) + 2.5 * sin(6.2832 * (across * 1.5 + falls * 0.2))));
	at += ahead;
	vec3 p = at * box_km;
	// Faded where the box ends, and right before the eye.
	v_a = shown * rim.x * rim.y * rim.z * smoothstep(0.07, 0.24, length(at)) * (0.45 + 0.55 * hash(id + 5.5));
	v_a *= mix(1.0, 0.15 + 1.7 * gust, gale);
	if (hash(id + 401.3) > 0.12 + 0.88 * hard * hard) v_a = 0.0;   // light rain is few drops, not faint ones
	vec3 view_p = (MODELVIEW_MATRIX * vec4(p, 1.0)).xyz;
	vec3 view_d = normalize(mat3(MODELVIEW_MATRIX) * dir);
	vec3 side = cross(view_d, normalize(view_p));
	side /= max(length(side), 1e-3);
	float unit = length(MODELVIEW_MATRIX[1].xyz);   // a km in the scene's units
	float pixel = -view_p.z * 2.0 / (PROJECTION_MATRIX[1][1] * VIEWPORT_SIZE.y);
	float wide = clamp(0.00022 * box_km * unit, 0.9 * pixel, 1.7 * pixel);   // never a bar, however near
	float tall = 0.021 * box_km * unit * (0.7 + 0.6 * hash(id + 9.1)) * mix(0.65, 1.25, hard) * (1.0 + 1.1 * gale);
	vec3 v = view_p + side * VERTEX.x * wide + view_d * VERTEX.y * tall;
	POSITION = PROJECTION_MATRIX * vec4(v, 1.0);
	if (v_a <= 0.004 || view_p.z >= 0.0) POSITION = vec4(0.0, 0.0, -10.0, 1.0);
}

void fragment() {
	float along = UV.y;
	ALBEDO = tint;
	ALPHA = v_a * smoothstep(0.0, 0.25, along) * smoothstep(1.0, 0.6, along) * (1.0 - abs(UV.x - 0.5) * 1.2);
}
