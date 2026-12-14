// Developer mode: the raw hex cells. The mesh is one fan per cell on the unit
// sphere; every vertex carries up to three cell ids (CUSTOM0.xyz). The
// fragment reads the fan's cell id as a flat value, so each cell shows as one
// crisp colour, and relief comes from the facets.
shader_type spatial;
render_mode unshaded, cull_back, depth_draw_opaque;

#include "res://assets/shaders/globe_common.gdshaderinc"

varying flat int cell_id;
varying float v_known;
varying vec3 sphere_dir;

void vertex() {
	int i0 = int(CUSTOM0.x + 0.5);
	int i1 = int(CUSTOM0.y + 0.5);
	int i2 = int(CUSTOM0.z + 0.5);
	// Corners average their three cells, so the surface has no cracks.
	float h = (surface_m(i0) + surface_m(i1) + surface_m(i2)) / 3.0;
	cell_id = i0;  // flat: the fan's first vertex (its center) wins
	v_known = fetch_known(i0);
	sphere_dir = normalize(VERTEX);
	VERTEX = sphere_dir * (1.0 + exaggeration * h / radius_m);
}

void fragment() {
	vec3 up = normalize(sphere_dir);
	if (in_region_cut(up, v_known)) discard;
	vec3 col = cell_color(cell_id, up);
	// Relief: facet normal from screen derivatives.
	vec3 nv = normalize(cross(dFdx(VERTEX), dFdy(VERTEX)));
	if (dot(nv, VERTEX) > 0.0) nv = -nv;
	vec3 nw = normalize((INV_VIEW_MATRIX * vec4(nv, 0.0)).xyz);
	col = lit(col, nw, up, fetch_e(cell_id).xy);
	if (cell_id == selected_cell) col = mix(col, vec3(1.0, 0.95, 0.55), 0.55);
	ALBEDO = region_haze(col, up, v_known);
}
