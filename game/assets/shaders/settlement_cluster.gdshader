// A settlement's map symbol: a hand-inked mark from the settlement atlas
// (game/assets/art/map/settlement_symbols.png, drawn by tools/map_atlas.py).
// One symbol for each rank, a camera-facing billboard of constant screen size
// that grows with rank and population, drawn in the paper of its hunger status
// and the colour of its people. It shows from orbit down to the last few
// kilometres, where it fades as the real roofs resolve. Sizes, ranges and fades
// come from map_symbols.gd (one table, shared with the click and label code).
// No proxy geometry: the quad lives in view space, so the symbol is steady
// whatever the world origin does.
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, skip_vertex_transform, shadows_disabled;
global uniform float u_planet_time;
global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)
uniform sampler2D cluster_look : source_color, filter_nearest, repeat_disable;
uniform sampler2D symbol_atlas : filter_linear_mipmap_anisotropic, repeat_disable;
uniform vec3 sun_dir;
uniform float day_night;
uniform float night_level;
// By symbol cell (0 farmstead .. 5 great city, 6 herders' camp, 7 band of foragers).
uniform float symbol_size[8];     // the symbol's height as a share of the screen's
uniform float symbol_range[8];    // the camera distance (planet radii) beyond which it fades away
uniform vec2 symbol_near[8];      // the distance (planet radii) over which it gives way to the models: gone at x, whole at y
varying vec2 uv;
varying vec4 tint;
varying vec3 accent;
varying float vis;
varying float night_mul;

const vec3 INK = vec3(0.105, 0.068, 0.040);
const vec3 PAPER = vec3(0.97, 0.93, 0.80);

void vertex() {
	vec3 pos = MODEL_MATRIX[3].xyz;
	vec3 vp = (VIEW_MATRIX * vec4(pos, 1.0)).xyz;
	float dist = length(vp);
	float way = INSTANCE_CUSTOM.y;
	float lvl = INSTANCE_CUSTOM.w;
	float alarm = INSTANCE_CUSTOM.z;
	int cell = lvl < -1.5 ? 6 : (lvl < -0.5 ? 7 : (way > 1.5 ? 6 : clamp(int(lvl + 0.5), 0, 5)));
	float far_fade = 1.0 - smoothstep(symbol_range[cell], symbol_range[cell] * 1.4, dist);
	float near_fade = smoothstep(symbol_near[cell].x, symbol_near[cell].y, dist);
	vis = far_fade * near_fade;
	// A fraction of the screen's height, a little more for a larger people (log population, 0 to 1).
	float frac = symbol_size[cell] * mix(0.9, 1.14, INSTANCE_CUSTOM.x);
	float depth = max(-vp.z, 1e-6);
	float half_size = frac * depth / abs(PROJECTION_MATRIX[1][1]);
	vec2 corner = VERTEX.xz;
	uv = (vec2(float(cell % 4), float(cell / 4)) + corner * 0.5 + 0.5) / vec2(4.0, 2.0);
	// The symbol stands on its place: its foot at the site, and toward the eye a little so a slope never cuts it.
	// The larger ranks sit in front of the smaller.
	vp.z += half_size * (0.9 + 0.06 * float(cell % 6));
	vp.xy += vec2(corner.x, -corner.y + 0.85) * half_size;
	VERTEX = vp;
	vec4 roof = texelFetch(cluster_look, ivec2(INSTANCE_ID % 256, (INSTANCE_ID / 256) * 2 + 1), 0);
	vec3 people = mix(vec3(0.74, 0.32, 0.20), roof.rgb, roof.a);
	// Pale or very dark roofs still read against the paper and the ink.
	float lum = dot(people, vec3(0.299, 0.587, 0.114));
	accent = clamp(people * mix(1.0, 1.35, smoothstep(0.30, 0.12, lum)) * mix(1.0, 0.82, smoothstep(0.62, 0.85, lum)), 0.0, 1.0);
	// The paper takes the hunger colour (cream when fed, orange when lean, red when hungry) and pulses with the alarm.
	float warn = smoothstep(0.1, 0.5, alarm);
	vec3 paper = mix(PAPER, COLOR.rgb, warn * 0.85) * (1.0 + alarm * 0.16 * sin(u_planet_time * 4.0));
	float day = mix(1.0, smoothstep(-0.1, 0.16, dot(normalize(pos + u_world_origin), sun_dir)), day_night);
	night_mul = mix(0.62 + night_level, 1.0, day);
	tint = vec4(paper, 1.0);
}

void fragment() {
	vec4 s = texture(symbol_atlas, uv);
	float a = s.a;
	float halo = max(a - (s.r + s.g + s.b) - 0.03, 0.0);
	vec3 col = (s.r * INK + s.g * tint.rgb + s.b * accent + halo * vec3(0.95, 0.92, 0.82)) / max(max(a, s.r + s.g + s.b), 1e-4);
	ALBEDO = pow(col, vec3(2.2)) * night_mul;   // the inks are written in display colour
	ALPHA = a * vis * mix(1.0, 0.86, halo / max(a, 1e-4));
}
