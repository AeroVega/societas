// The lights of the settlements at night, from where their lamps are too small to see (scenery.gdshader lights
// the windows close by) out to where the globe's own field of lights takes over (globe_common's night_lights).
// Drawn on the settlements' own multimesh (society_view.gd): each a scatter of hearths over the ground its
// people live on, more of them and whiter the more people there are.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, skip_vertex_transform, shadows_disabled;

global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float planet_km = 6371.0;

const float NEARER = 0.02;           // drawn a little nearer the eye than it lies, over the rises in the ground

varying vec2 at;                     // -1..1 across the settlement
varying float people;                // 0..1, log population
varying float shown;
varying flat float seed;

float hash(vec2 p) {
	p = fract(p * vec2(0.1031, 0.1137) + seed * 0.37);
	p += dot(p, p.yx + 33.33);
	return fract((p.x + p.y) * p.x * 17.0);
}

void vertex() {
	vec3 pos = MODEL_MATRIX[3].xyz;
	vec3 vp = (VIEW_MATRIX * vec4(pos, 1.0)).xyz;
	float km = length(vp) * planet_km;
	vec3 up = normalize(pos + u_world_origin);
	people = INSTANCE_CUSTOM.x;
	seed = fract(float(INSTANCE_ID) * 0.6180339);
	float night = (1.0 - smoothstep(-0.12, 0.02, dot(up, sun_dir))) * day_night;
	shown = night * smoothstep(2.5, 9.0, km) * (1.0 - smoothstep(620.0, 1500.0, km));
	// Its own size on the ground, and never less than a few pixels.
	float px_km = km * 2.0 / (abs(PROJECTION_MATRIX[1][1]) * VIEWPORT_SIZE.y);
	float half_km = shown > 0.002 ? max(mix(0.3, 2.0, people * people), 2.8 * px_km) : 0.0;
	vec3 east = normalize(cross(vec3(0.0, 1.0, 0.0), up));
	at = VERTEX.xz;
	vec3 side = (east * at.x + cross(up, east) * at.y) * half_km / planet_km;
	VERTEX = (vp + (VIEW_MATRIX * vec4(side, 0.0)).xyz) * (1.0 - NEARER);
}

void fragment() {
	float r = length(at);
	if (r > 1.0 || shown < 0.002) discard;
	// Hearths, thinning outward. Where one would be smaller than a pixel they run together into a glow.
	float cells = mix(5.0, 13.0, people);
	vec2 g = at * cells;
	vec2 cell = floor(g);
	vec2 jitter = vec2(hash(cell), hash(cell + 17.0)) * 0.6 + 0.2;
	float wide = max(length(fwidth(g)), 1e-4);
	float d = length(g - cell - jitter);
	float lit = step(hash(cell + 41.0), mix(0.95, 0.15, r));
	float hearth = (1.0 - smoothstep(0.10, 0.10 + max(wide, 0.12), d)) * lit;
	float glow = exp(-5.0 * r * r) * (1.0 - r);
	float together = smoothstep(0.35, 1.1, wide);
	vec3 tint = mix(vec3(1.0, 0.44, 0.12), vec3(1.1, 0.74, 0.38), smoothstep(0.6, 1.0, people));
	ALBEDO = tint * (mix(hearth * 0.95, glow * 0.95, together) + glow * 0.10) * shown * mix(0.55, 1.0, people);
}
