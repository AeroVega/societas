// Eruption columns: ash and gas rising from an erupting province (or the
// dust and steam a comet throws up). Each column is a stack of puffs, each a
// disc that faces the camera, so the column reads from the side and its
// billowing top reads from above. It leans downwind as it rises. Where each
// stands, how strongly it shows and which way the wind blows come from the
// snapshot (scripts/event_view.gd); the billowing is noise rising through it.
//
// Instance transform: origin at the vent on the surface, Y the column's full
// height (globe radii; about 13 km of column at the globe's 30x relief
// exaggeration, doubled for readability), X the lean at the top.
// INSTANCE_CUSTOM: x how strongly it shows (0 to 1), y a seed, z the puff's
// place up the column (0 to 1), w the vent's glow. COLOR tints it, and its alpha
// sets the size of the puffs.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;

#include "res://assets/shaders/globe_common.gdshaderinc"

global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
global uniform float u_early_air;    // the air before oxygen (Globe.set_early_air): 0 in play
global uniform float u_air_on;
uniform float drift = 1.0;   // 0 holds the billows still (reduced motion)
uniform float width = 0.016; // a puff's radius at the vent (globe radii)

varying vec2 v_uv;
varying vec3 v_up_view;
varying vec3 v_sun_view;
varying vec4 v_custom;
varying vec3 v_tint;
varying float v_day;

void vertex() {
	vec3 base = (MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	vec3 column = MODEL_MATRIX[1].xyz;
	vec3 lean = MODEL_MATRIX[0].xyz;
	float t = INSTANCE_CUSTOM.z;
	float grow = 0.5 + 0.5 * INSTANCE_CUSTOM.x;
	vec3 centre = base + column * (t * grow) + lean * (t * t);
	// Puffs swell as the column rises, into an umbrella near the top.
	float r = width * (0.55 + 1.5 * t + 1.6 * smoothstep(0.65, 1.0, t)) * (0.55 + 0.45 * INSTANCE_CUSTOM.x) * COLOR.a;
	vec3 c_view = (VIEW_MATRIX * vec4(centre, 1.0)).xyz;
	VERTEX = c_view + vec3(VERTEX.xy * 2.0 * r, 0.0);
	v_uv = UV * 2.0 - 1.0;
	vec3 up = normalize(base + u_world_origin);
	v_up_view = normalize((VIEW_MATRIX * vec4(up, 0.0)).xyz);
	v_sun_view = normalize((VIEW_MATRIX * vec4(sun_dir, 0.0)).xyz);
	v_day = mix(1.0, smoothstep(-0.15, 0.18, dot(up, sun_dir)), day_night);
	v_custom = INSTANCE_CUSTOM;
	v_tint = COLOR.rgb;
}

void fragment() {
	vec2 q = v_uv;
	float r = length(q);
	if (r > 1.0) discard;
	float t = v_custom.z;
	float rise = flow_time * 0.18 * drift;
	vec3 p = vec3(q * 1.3, v_custom.y * 7.3 - rise + t * 2.0);
	float n = fbm(p * 1.9, 4);
	// Cauliflower lobes: a disc with a crisp, billowing edge.
	float lobes = fbm(vec3(q * 2.4, v_custom.y * 3.1 - rise * 1.4), 3);
	float shape = (1.0 - r * r) * 0.95 + (lobes - 0.5) * 1.1;
	// It thins as it spreads: ragged and seen through at the top.
	shape -= 0.55 * t * t * (1.0 - n) + 0.20 * t * r;
	float density = smoothstep(0.04, mix(0.42, 0.85, t), shape) * v_custom.x * mix(1.0, 0.62, t * t);
	// Light it as a ball of smoke: a normal from the disc and its lobes, lit
	// by the sun, so sunlit tops are bright and the far side dark.
	vec3 nrm = normalize(vec3(q + 0.6 * vec2(lobes - 0.5, n - 0.5), sqrt(max(1.0 - r * r, 0.0)) + 0.15));
	float shade = clamp(dot(nrm, v_sun_view) * 0.95 + 0.25, 0.12, 1.15);
	// Ash is dark and warm, lit on its sun-facing flank.
	vec3 col = v_tint * mix(0.65, 1.1, n) * mix(0.08, 1.0, v_day) * mix(1.0, shade, v_day);
	// Gas and steam pale the very top of the column.
	col = mix(col, vec3(0.42, 0.40, 0.37) * mix(0.08, 1.0, v_day) * shade, smoothstep(0.75, 1.0, t) * 0.35);
	// The vent glows under the column's foot: lava fountains, brightest at
	// night, and their light reddens the lower column.
	float glow = (1.0 - smoothstep(0.0, 0.25, t)) * (1.0 - r) * v_custom.w;
	col += vec3(1.0, 0.42, 0.12) * glow * mix(2.2, 0.8, v_day);
	col += vec3(0.9, 0.32, 0.08) * v_custom.w * pow(1.0 - t, 2.0) * (1.0 - v_day) * 0.55 * (0.6 + 0.4 * n);
	ALBEDO = col;
	// Seen from low down, a far column goes into the haze of the young air as the land under it does.
	ALPHA = clamp(density * 0.9 + glow * 0.4, 0.0, 1.0) * mix(1.0, exp(-length(VERTEX) * 60.0), u_early_air * u_air_on);
}
