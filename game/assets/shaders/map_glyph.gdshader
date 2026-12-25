// An engraved land glyph for the high views: a tree, a peak, a dune, a reed tuft, a wave.
// The atlas is game/assets/art/map/land_glyphs.png (tools/map_atlas.py): VARIANTS drawings of each of the
// twelve, one block under the other; each has its own three colours (the ink, the lit side and the shaded side). The glyphs are camera-facing
// billboards of a size in the world (map_glyphs.gd sizes them with the lattice they stand on), standing on
// the ground the terrain shader draws: the instance holds the point on the unit sphere, its up
// (COLOR.rgb) and its height above the sea (INSTANCE_CUSTOM.z), and the shader lifts it by the same
// exaggeration the terrain uses. They fade in with the layer's weight, away over the globe, and into
// the terrain's own trees and stones close in. No world-space terrain code is shared.
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, skip_vertex_transform, shadows_disabled;
const int VARIANTS = 3;   // as in tools/map_atlas.py
uniform sampler2D glyph_atlas : filter_linear_mipmap_anisotropic, repeat_disable;
uniform vec3 pal_ink[12];
uniform vec3 pal_lit[12];
uniform vec3 pal_shade[12];
uniform vec2 pal_opacity[12];   // x: the glyph's opacity; y: how much of its halo shows
uniform float exaggeration = 8.0;
uniform float radius_m = 6371000.0;
uniform float fade = 1.0;       // the layer's weight, and the globe taking over
uniform vec2 near_radii = vec2(0.005, 0.02);   // gone at x, whole at y (camera distance, planet radii)
uniform vec3 sun_dir;
uniform float day_night;
uniform float night_level;
varying vec2 uv;
varying float cell_id;
varying float vis;
varying float night_mul;

void vertex() {
	vec3 up = normalize(COLOR.rgb);
	float h = max(INSTANCE_CUSTOM.z, 0.0);
	vec3 pos = MODEL_MATRIX[3].xyz + up * (exaggeration * h / radius_m);
	vec3 vp = (VIEW_MATRIX * vec4(pos, 1.0)).xyz;
	float dist = length(vp);
	float size = INSTANCE_CUSTOM.x;                 // the glyph's height, in planet radii
	int cell = int(INSTANCE_CUSTOM.y + 0.5);
	cell_id = float(cell);
	vec2 corner = VERTEX.xz;
	int variant = int(INSTANCE_CUSTOM.w + 0.5);     // a wood is not one tree over and over; never mirrored, so the light stays on the left
	uv = (vec2(float(cell % 4), float(cell / 4 + 3 * variant)) + corner * 0.5 + 0.5) / vec2(4.0, 3.0 * float(VARIANTS));
	float half_size = 0.5 * size;
	// Its foot on the ground, a little toward the eye so the slope in front never cuts it.
	vp.z += half_size * 0.8;
	vp.xy += vec2(corner.x, -corner.y + 0.84) * half_size;
	VERTEX = vp;
	vis = fade * smoothstep(near_radii.x, near_radii.y, dist);
	float day = mix(1.0, smoothstep(-0.1, 0.16, dot(up, sun_dir)), day_night);
	night_mul = mix(0.45 + night_level, 1.0, day);
}

void fragment() {
	int cell = int(cell_id + 0.5);
	vec4 s = texture(glyph_atlas, uv);
	float a = s.a;
	float halo = max(a - (s.r + s.g + s.b) - 0.03, 0.0);
	vec3 col = (s.r * pal_ink[cell] + s.g * pal_lit[cell] + s.b * pal_shade[cell] + halo * vec3(0.96, 0.93, 0.82)) / max(max(a, s.r + s.g + s.b), 1e-4);
	float body = a - halo;
	ALBEDO = pow(col, vec3(2.2)) * night_mul;   // the palette is written in display colour
	ALPHA = (body + halo * pal_opacity[cell].y) * pal_opacity[cell].x * vis;
}
