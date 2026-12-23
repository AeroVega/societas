// The curtain of broken rock an impact throws up (event_view.gd): a ring that
// races out from the strike and leans over it, incandescent at first and then
// grey with dust, in ragged spokes. The mesh is a strip round the ring:
// UV.x once around, UV.y from its foot (0) to its lip (1).
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;

global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
uniform vec3 centre = vec3(0.0, 1.0, 0.0);
uniform float foot = 0.01;      // radians from the strike
uniform float lip = 0.02;
uniform float height = 0.01;    // globe radii
uniform float heat = 1.0;
uniform float shown = 1.0;
uniform float day = 1.0;
uniform vec4 rock : source_color = vec4(0.52, 0.46, 0.40, 1.0);
uniform vec2 downrange = vec2(0.0);  // a shallow strike throws most of it ahead (east, north)

varying float lift;

float hash21(vec2 p) {
	vec3 q = fract(vec3(p.xyx) * 0.1031);
	q += dot(q, q.yzx + 33.33);
	return fract((q.x + q.y) * q.z);
}
float ring_noise(vec2 p, float around) {
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	float a = mod(i.x, around), b = mod(i.x + 1.0, around);
	return mix(mix(hash21(vec2(a, i.y)), hash21(vec2(b, i.y)), f.x), mix(hash21(vec2(a, i.y + 1.0)), hash21(vec2(b, i.y + 1.0)), f.x), f.y);
}

void vertex() {
	float turn = UV.x * TAU;
	vec3 east = cross(vec3(0.0, 1.0, 0.0), centre);
	east = length(east) < 1e-4 ? vec3(1.0, 0.0, 0.0) : normalize(east);
	vec3 north = cross(centre, east);
	vec2 way = vec2(cos(turn), sin(turn));
	float ahead = 1.0 + 0.55 * dot(way, downrange);
	float spokes = 0.82 + 0.36 * ring_noise(vec2(UV.x * 23.0, 1.0), 23.0);
	float out_a = mix(foot, lip * spokes, UV.y) * ahead;
	vec3 p = centre * cos(out_a) + (east * way.x + north * way.y) * sin(out_a);
	lift = UV.y;
	p *= 1.003 + height * spokes * sin(UV.y * 1.9) * ahead;
	VERTEX = (VIEW_MATRIX * vec4(p - u_world_origin, 1.0)).xyz;
}

void fragment() {
	float streaks = ring_noise(vec2(UV.x * 96.0, UV.y * 2.0), 96.0) * 0.6 + ring_noise(vec2(UV.x * 240.0, UV.y * 5.0), 240.0) * 0.4;
	float body = smoothstep(0.24, 0.72, streaks + 0.34 * (1.0 - UV.y)) * smoothstep(1.0, 0.72, UV.y) * smoothstep(0.0, 0.08, UV.y);
	float hot = clamp(heat * (1.35 - UV.y) * (0.5 + streaks), 0.0, 1.6);
	vec3 glow = mix(vec3(0.85, 0.16, 0.03), vec3(1.5, 0.95, 0.5), clamp(hot, 0.0, 1.0));
	ALBEDO = mix(rock.rgb * (0.55 + 0.7 * streaks) * mix(0.10, 1.0, day), glow, clamp(hot, 0.0, 1.0));
	ALPHA = clamp(body * shown * mix(0.72, 0.95, clamp(hot, 0.0, 1.0)), 0.0, 1.0);
}
