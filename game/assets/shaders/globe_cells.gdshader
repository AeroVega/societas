// Developer mode: the raw hex cells. The mesh is one fan per cell on the unit
// sphere; every vertex carries up to three cell ids (CUSTOM0.xyz). The
// fragment reads the fan's cell id as a flat value, so each cell shows as one
// crisp colour, and relief comes from the facets.
shader_type spatial;
render_mode unshaded, cull_back, depth_draw_opaque;

#include "res://assets/shaders/globe_common.gdshaderinc"

varying flat int cell_id;
varying vec3 sphere_dir;

void vertex() {
	int i0 = int(CUSTOM0.x + 0.5);
	int i1 = int(CUSTOM0.y + 0.5);
	int i2 = int(CUSTOM0.z + 0.5);
	// Corners average their three cells, so the surface has no cracks.
	float h = (surface_m(i0) + surface_m(i1) + surface_m(i2)) / 3.0;
	cell_id = i0;  // flat: the fan's first vertex (its center) wins
	sphere_dir = normalize(VERTEX);
	VERTEX = sphere_dir * (1.0 + exaggeration * h / radius_m);
}

void fragment() {
	if (in_region_cut(normalize(sphere_dir))) discard;
	vec3 col = cell_color(cell_id, normalize(sphere_dir));
	// Relief: facet normal from screen derivatives.
	vec3 nv = normalize(cross(dFdx(VERTEX), dFdy(VERTEX)));
	if (dot(nv, VERTEX) > 0.0) nv = -nv;
	vec3 nw = normalize((INV_VIEW_MATRIX * vec4(nv, 0.0)).xyz);
	col = lit(col, nw, normalize(sphere_dir), fetch_e(cell_id).xy);
	if (cell_id == selected_cell) col = mix(col, vec3(1.0, 0.95, 0.55), 0.55);
	ALBEDO = region_haze(col, normalize(sphere_dir));
}
