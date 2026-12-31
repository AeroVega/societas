// Compact, subdued abandoned-settlement / ruin marker shader for SocietyView (_marks_mm):
// Screen-sized view-space billboard (like settlement_cluster.gdshader) so ruin markers never
// balloon into oversized rings at regional zoom. Renders a distinct broken-diamond weathered
// stone mark (~8-10 px across: compact, recognizable, selectable, and strictly quieter than
// active settlements; fades at orbital scale and hands off to PlacesView 3D ruins at 22-42 km).
// Elevates to an antique-gold highlight only when hovered, selected, or historically relevant.
shader_type spatial;
render_mode unshaded, cull_disabled, depth_draw_never, skip_vertex_transform, shadows_disabled;

global uniform vec3 u_world_origin;

uniform float places_on = 0.0;
uniform float planet_km = 6371.0;
uniform vec2 mark_handoff_km = vec2(22.0, 42.0);
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float night_level = 0.03;
uniform vec3 focus_ruin_dir = vec3(0.0, 1.0, 0.0);
uniform float focus_ruin_on = 0.0;

varying vec2 v_uv;
varying vec4 v_col;
varying float v_wear;
varying float v_vis;
varying float v_hl;
varying float v_night;

const vec3 INK = vec3(0.075, 0.055, 0.042);
const vec3 GOLD_HL = vec3(0.98, 0.84, 0.48);

void vertex() {
	vec3 pos = MODEL_MATRIX[3].xyz;
	vec3 vp = (VIEW_MATRIX * vec4(pos, 1.0)).xyz;
	float dist = length(vp);
	vec3 planet_dir = normalize(pos + u_world_origin);

	float wear = clamp(INSTANCE_CUSTOM.x, 0.0, 1.0);
	float size_mul = max(INSTANCE_CUSTOM.y, 0.78);
	float hl = INSTANCE_CUSTOM.w;
	if (focus_ruin_on > 0.5 && length(planet_dir - focus_ruin_dir) < 0.00035) {
		hl = 1.0;
	}

	float near_fade = places_on >= 0.5
		? smoothstep(mark_handoff_km.x, mark_handoff_km.y, dist * planet_km)
		: 1.0;
	float far_fade = hl > 0.5
		? (1.0 - smoothstep(2.2, 3.0, dist))
		: (1.0 - smoothstep(0.32, 0.50, dist));
	v_vis = near_fade * far_fade;

	// Compact screen-space size: ~12-13 px quad (~8-10 px diamond, smaller than every living
	// settlement symbol); lifts cleanly to ~19 px only when hovered or selected.
	float frac = mix(0.0118 * size_mul, 0.0178, hl);
	float depth = max(-vp.z, 1e-6);
	float half_size = frac * depth / abs(PROJECTION_MATRIX[1][1]);
	vec2 corner = VERTEX.xz;
	v_uv = corner;

	// Sit behind active settlement symbols (which advance by 0.9+ * half_size).
	vp.z += half_size * mix(0.30, 0.90, hl);
	vp.xy += corner * half_size;
	VERTEX = vp;

	float day = mix(1.0, smoothstep(-0.10, 0.16, dot(planet_dir, normalize(sun_dir))), day_night);
	v_night = mix(0.58 + night_level, 1.0, day);
	v_col = COLOR;
	v_wear = wear;
	v_hl = hl;
}

void fragment() {
	if (v_vis <= 0.005) discard;
	vec2 p = v_uv;
	float d_dia = abs(p.x) + abs(p.y);

	// Broken weathered-stone diamond: crisp inked stone ring with subtle masonry notches on
	// the mid-edges so it reads immediately as an old site without relying on colour alone.
	float ring_dist = abs(d_dia - 0.60);
	float notch_gap = mix(0.38, 1.0, smoothstep(0.04, 0.12, abs(abs(p.x) - abs(p.y))));
	float stone_ring = (1.0 - smoothstep(0.11, 0.19, ring_dist)) * mix(notch_gap, 1.0, v_hl * 0.75);
	float ink_ring = (1.0 - smoothstep(0.20, 0.30, ring_dist)) * mix(notch_gap, 1.0, v_hl * 0.75);

	// Subtle center hearth pip on fresher ruins (softens into an open hollow mark as it ages).
	float core_r = length(p);
	float core_vis = mix(1.0 - smoothstep(0.35, 0.85, v_wear), 1.0, v_hl);
	float stone_core = (1.0 - smoothstep(0.14, 0.23, core_r)) * core_vis * 0.90;
	float ink_core = (1.0 - smoothstep(0.22, 0.33, core_r)) * core_vis * 0.75;

	// Outer antique-gold focus ring only when hovered/selected.
	float hl_ring = v_hl * (1.0 - smoothstep(0.06, 0.16, abs(d_dia - 0.88))) * 0.88;

	float shape_stone = max(stone_ring, stone_core);
	float shape_ink = max(ink_ring, ink_core);
	float mask = max(max(shape_stone, shape_ink * 0.88), hl_ring);
	if (mask <= 0.01) discard;

	vec3 base_col = mix(v_col.rgb, GOLD_HL, v_hl);
	vec3 col = mix(INK, base_col, clamp(shape_stone / max(mask, 0.001) + hl_ring, 0.0, 1.0));

	float base_alpha = mix(v_col.a, 0.98, v_hl);
	float alpha = mask * base_alpha * v_vis;
	if (alpha <= 0.008) discard;

	ALBEDO = pow(col, vec3(2.2)) * v_night;
	ALPHA = alpha;
}
