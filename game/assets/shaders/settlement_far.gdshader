// The settlements as they lie on the land from a height where a house is less than a pixel (their models stand
// closer by, scenery.gdshader): by day a patch of roofs and trodden ground, at night the hearths. Drawn on the
// settlements' own multimesh (society_view.gd), as large as the ground each has built on, so that a town is seen
// to grow. Past a thousand kilometres the globe's own field of lights takes over (globe_common's night_lights).
shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, skip_vertex_transform, shadows_disabled;

global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
uniform sampler2D cluster_look : source_color, filter_nearest, repeat_disable;  // as settlement_cluster.gdshader
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float planet_km = 6371.0;

const float NEARER = 0.02;           // drawn a little nearer the eye than it lies, over the rises in the ground
const vec2 ROOFS_KM = vec2(9.0, 32.0);
const vec2 LIGHTS_KM = vec2(2.5, 9.0);
const vec2 FAR_KM = vec2(620.0, 1500.0);

varying vec2 at;                     // -1..1 across the settlement
varying float people;                // 0..1, log population
varying float roofs_on;
varying float lights_on;
varying flat float seed;
varying flat vec3 roof;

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
	float far = 1.0 - smoothstep(FAR_KM.x, FAR_KM.y, km);
	lights_on = (1.0 - smoothstep(-0.12, 0.02, dot(up, sun_dir))) * day_night * smoothstep(LIGHTS_KM.x, LIGHTS_KM.y, km) * far;
	roofs_on = smoothstep(ROOFS_KM.x, ROOFS_KM.y, km) * far;
	// The ground its homes stand on (as SimCore::prepare_farm_layout keeps clear of fields), never less than a few
	// pixels, a larger people more of them.
	float px_km = km * 2.0 / (abs(PROJECTION_MATRIX[1][1]) * VIEWPORT_SIZE.y);
	float homes = 10.0 * pow(10.0, 4.0 * people) / 5.5;
	float half_km = max(1.15 * (0.030 + 0.0105 * sqrt(homes)), mix(1.2, 4.6, people) * px_km);
	if (max(lights_on, roofs_on) < 0.002) half_km = 0.0;
	vec3 east = normalize(cross(vec3(0.0, 1.0, 0.0), up));
	at = VERTEX.xz;
	vec3 side = (east * at.x + cross(up, east) * at.y) * half_km / planet_km;
	VERTEX = (vp + (VIEW_MATRIX * vec4(side, 0.0)).xyz) * (1.0 - NEARER);
	NORMAL = (VIEW_MATRIX * vec4(up, 0.0)).xyz;
	vec4 look = texelFetch(cluster_look, ivec2(INSTANCE_ID % 256, (INSTANCE_ID / 256) * 2 + 1), 0);
	roof = mix(vec3(0.36, 0.20, 0.12), look.rgb, 0.65 * look.a);
}

void fragment() {
	float r = length(at);
	if (r > 1.0 || max(lights_on, roofs_on) < 0.002) discard;
	// Homes and hearths, thinning outward. Where one would be smaller than a pixel they run together.
	vec2 g = at * mix(5.0, 13.0, people);
	vec2 cell = floor(g);
	vec2 jitter = vec2(hash(cell), hash(cell + 17.0)) * 0.6 + 0.2;
	float wide = max(length(fwidth(g)), 1e-4);
	float d = length(g - cell - jitter);
	float here = step(hash(cell + 41.0), mix(0.95, 0.15, r));
	float together = smoothstep(0.35, 1.1, wide);

	float home = (1.0 - smoothstep(0.24, 0.24 + max(wide, 0.10), d)) * here;
	float built = (1.0 - smoothstep(0.42, 0.98, r + 0.30 * (hash(cell + 5.0) - 0.5) * (1.0 - together))) * roofs_on;
	vec3 trodden = vec3(0.245, 0.185, 0.120);
	vec3 day_col = mix(trodden, roof * mix(0.8, 1.15, hash(cell + 29.0)), mix(home, 0.42 * (1.0 - 0.5 * r), together));

	float hearth = (1.0 - smoothstep(0.10, 0.10 + max(wide, 0.12), d)) * here;
	float glow = exp(-5.0 * r * r) * (1.0 - r);
	vec3 tint = mix(vec3(1.0, 0.44, 0.12), vec3(1.1, 0.74, 0.38), smoothstep(0.6, 1.0, people));
	vec3 light = tint * (mix(hearth * 0.95, glow * 1.25, together) + glow * 0.12) * lights_on * mix(0.6, 1.1, people);

	float light_a = clamp(max(light.r, max(light.g, light.b)), 0.0, 1.0);
	ALPHA = max(0.72 * built, light_a);
	ALBEDO = day_col * step(0.5, day_night);
	EMISSION = light / max(ALPHA, 1e-3) + day_col * (day_night < 0.5 ? 1.0 : 0.0);
	ROUGHNESS = 0.95;
	SPECULAR = 0.05;
}
