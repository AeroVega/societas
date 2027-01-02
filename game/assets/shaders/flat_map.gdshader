// Fullscreen 2D Equal Earth thematic cartography shader.
// Reuses every data texture, palette, ramp and thematic overlay function from
// globe_common.gdshaderinc (zero duplicated world state) and broad_ground from
// terrain_relief.gdshaderinc for crisp coastlines and gentle cartographic
// hillshading.
shader_type canvas_item;

#include "res://assets/shaders/globe_common.gdshaderinc"
#include "res://assets/shaders/equal_earth.gdshaderinc"

uniform vec2 vp_size = vec2(1280.0, 720.0);
uniform vec2 map_origin_px = vec2(640.0, 388.0);
uniform float ppm = 200.0;
uniform float center_lon = 0.0;
uniform float view_y = 0.0;
uniform float zoom_scale = 1.0;
uniform float graticule_on = 1.0;

uniform sampler2D lookup_cells : filter_nearest, repeat_disable;
uniform sampler2D lookup_weights : filter_nearest, repeat_disable;
uniform vec2 lookup_size = vec2(1024.0, 512.0);
uniform float lookup_ready = 0.0;

// Samples the 3-cell barycentric climate/surface tuple at one integer lookup pixel.
void sample_lookup_px(ivec2 px, out vec4 a, out vec4 b, out vec4 c, out vec4 d, out vec4 e, out vec3 biome, out float known_v) {
	int w = int(lookup_size.x);
	int h = int(lookup_size.y);
	ivec2 q = ivec2((px.x % w + w) % w, clamp(px.y, 0, h - 1));
	vec3 ids = texelFetch(lookup_cells, q, 0).rgb;
	vec3 wts = texelFetch(lookup_weights, q, 0).rgb;
	a = vec4(0.0);
	b = vec4(0.0);
	c = vec4(0.0);
	d = vec4(0.0);
	e = vec4(0.0);
	biome = vec3(0.0);
	known_v = 0.0;
	for (int i = 0; i < 3; i++) {
		int id = int(ids[i] + 0.5);
		float wt = wts[i];
		vec4 bi = fetch_b(id);
		a += wt * fetch_a(id);
		b += wt * bi;
		c += wt * fetch_c(id);
		d += wt * fetch_d(id);
		e += wt * fetch_e(id);
		biome += wt * biome_colour(bi.r);
		known_v += wt * fetch_known(id);
	}
}

float sample_known_fast(vec2 eq_uv) {
	if (known_on <= 0.0 || open_world > 0.0 || lookup_ready <= 0.0) return 1.0;
	vec2 f = eq_uv * lookup_size - 0.5;
	ivec2 b0 = ivec2(floor(f));
	vec2 fr = fract(f);
	int w = int(lookup_size.x);
	int h = int(lookup_size.y);
	float k00 = fetch_known(int(texelFetch(lookup_cells, ivec2(((b0.x) % w + w) % w, clamp(b0.y, 0, h - 1)), 0).r + 0.5));
	float k10 = fetch_known(int(texelFetch(lookup_cells, ivec2(((b0.x + 1) % w + w) % w, clamp(b0.y, 0, h - 1)), 0).r + 0.5));
	float k01 = fetch_known(int(texelFetch(lookup_cells, ivec2(((b0.x) % w + w) % w, clamp(b0.y + 1, 0, h - 1)), 0).r + 0.5));
	float k11 = fetch_known(int(texelFetch(lookup_cells, ivec2(((b0.x + 1) % w + w) % w, clamp(b0.y + 1, 0, h - 1)), 0).r + 0.5));
	return mix(mix(k00, k10, fr.x), mix(k01, k11, fr.x), fr.y);
}

// Exact linear -> sRGB transfer so linear-space colors from globe_common.gdshaderinc
// (including : source_color uniforms) match the 3D globe and UI legend swatches 1:1.
vec3 to_srgb(vec3 c) {
	c = max(c, vec3(0.0));
	vec3 lo = c * 12.92;
	vec3 hi = 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055;
	return mix(lo, hi, step(vec3(0.0031308), c));
}

// Restrained smoked-obsidian cartographic table backdrop outside the oval.
vec3 table_backdrop(vec2 uv) {
	vec2 d = (uv - 0.5) * vec2(1.15, 1.0);
	float vig = clamp(1.0 - dot(d, d) * 0.85, 0.0, 1.0);
	return mix(vec3(0.026, 0.029, 0.036), vec3(0.052, 0.050, 0.048), vig);
}

void fragment() {
	vec2 px = UV * vp_size;
	vec2 xy = vec2((px.x - map_origin_px.x) / ppm, (map_origin_px.y - px.y) / ppm + view_y);

	float lat, lon, dlon, ex_dist, ey_dist;
	bool inside = ee_inverse(xy, center_lon, lat, lon, dlon, ex_dist, ey_dist);
	float edge_px = min(ex_dist, ey_dist) * ppm;

	if (!inside) {
		vec3 bg = table_backdrop(UV);
		// Subtle drop shadow + antique-gold outer rim hugging the Equal Earth oval.
		float out_px = -edge_px;
		float shadow = exp(-out_px * 0.09) * 0.45;
		bg *= (1.0 - shadow);
		float outer_gold = (1.0 - smoothstep(1.2, 2.6, abs(out_px - 3.6))) * 0.36;
		float inner_gold = (1.0 - smoothstep(0.0, 1.6, out_px)) * 0.72;
		vec3 gold = vec3(0.76, 0.62, 0.34);
		bg = mix(bg, gold, max(outer_gold, inner_gold));
		COLOR = vec4(bg, 1.0);
	} else {
	vec3 up = ee_lat_lon_to_dir(lat, lon);
	vec2 eq_uv = vec2(0.5 + lon / TAU, clamp(0.5 - lat / PI, 0.0005, 0.9995));

	// Coastline, inland lakes and subtle hillshade from the shared relief_chart.
	float land = 0.0;
	float elev = ocean_level;
	float shore_km = 100.0;
	float lake_km = -14.0;
	vec3 nw = up;
	bool charted = relief_chart_on > 0.0;
	if (charted) {
		vec3 c_core = normalize(vec3(up.x, -up.z, up.y));
		vec4 g_broad;
		vec2 w_broad;
		vec3 slope_core;
		broad_ground(c_core, up, g_broad, w_broad, slope_core);
		shore_km = g_broad.g;
		lake_km = lake_on > 0.0 ? (w_broad.x - 0.5) * 28.0 : -14.0;
		float px_km = max(length(fwidth(up)) * radius_m * 0.001 * 0.7, 0.25);
		land = 1.0 - smoothstep(-px_km * 0.65, px_km * 0.65, shore_km);
		elev = ocean_level + (land > 0.5 ? g_broad.r : -g_broad.b);
		// Convert slope from core (x, -z, y) back to Godot frame (x, y, z).
		vec3 slope_g = vec3(slope_core.x, slope_core.z, -slope_core.y);
		nw = normalize(up - slope_g * 0.014);
	}

	// Fetch cell data only for overlays that read per-cell climate/surface fields
	// (Temperature=1, Rainfall=2, Biomes=3, Winds=4, Ice=5, Currents=6, or uncharted fallback).
	bool needs_cells = (overlay >= 1 && overlay <= 6) || !charted || (ripple > 0.0 && overlay != 7);
	vec4 a = vec4(elev, 0.0, 0.0, 0.0);
	vec4 b = vec4(0.0);
	vec4 c = vec4(0.0);
	vec4 d = vec4(0.0);
	vec4 e = vec4(0.0);
	vec3 biome = vec3(0.0);
	float known_v = 1.0;

	if (needs_cells && lookup_ready > 0.0) {
		vec2 f = eq_uv * lookup_size - 0.5;
		ivec2 b0 = ivec2(floor(f));
		if (zoom_scale > 2.2) {
			// Smooth 2x2 bilinear blend across lookup pixels when zoomed into continents/regions.
			vec2 fr = fract(f);
			vec4 a00, b00, c00, d00, e00, a10, b10, c10, d10, e10, a01, b01, c01, d01, e01, a11, b11, c11, d11, e11;
			vec3 bio00, bio10, bio01, bio11;
			float k00, k10, k01, k11;
			sample_lookup_px(b0, a00, b00, c00, d00, e00, bio00, k00);
			sample_lookup_px(b0 + ivec2(1, 0), a10, b10, c10, d10, e10, bio10, k10);
			sample_lookup_px(b0 + ivec2(0, 1), a01, b01, c01, d01, e01, bio01, k01);
			sample_lookup_px(b0 + ivec2(1, 1), a11, b11, c11, d11, e11, bio11, k11);
			a = mix(mix(a00, a10, fr.x), mix(a01, a11, fr.x), fr.y);
			b = mix(mix(b00, b10, fr.x), mix(b01, b11, fr.x), fr.y);
			c = mix(mix(c00, c10, fr.x), mix(c01, c11, fr.x), fr.y);
			d = mix(mix(d00, d10, fr.x), mix(d01, d11, fr.x), fr.y);
			e = mix(mix(e00, e10, fr.x), mix(e01, e11, fr.x), fr.y);
			biome = mix(mix(bio00, bio10, fr.x), mix(bio01, bio11, fr.x), fr.y);
			known_v = mix(mix(k00, k10, fr.x), mix(k01, k11, fr.x), fr.y);
		} else {
			sample_lookup_px(ivec2(floor(eq_uv * lookup_size)), a, b, c, d, e, biome, known_v);
		}
		if (!charted) {
			float above = a.r - ocean_level;
			land = clamp(above / max(fwidth(above), 1e-3) + 0.5, 0.0, 1.0);
			elev = a.r;
			vec3 east_f = east_at(up);
			vec3 north_f = cross(up, east_f);
			nw = normalize(up - 0.014 * (c.r * east_f + c.g * north_f));
		}
	} else {
		known_v = sample_known_fast(eq_uv);
	}

	float ice = season_ice(a.a, d.a, up);
	vec3 col = overlay_colour(land, elev, a.g, a.b, ice, b.g, c.b, biome, up, d.gb, e);
	col = region_haze(col, up, known_v, 0.0);

	// Rainfall shift ripple, hardship ripple, and weather forecast overlays.
	if (overlay != 7 && ripple > 0.0 && hardship_delta_amount <= 0.001 && lookup_ready > 0.0) {
		ivec2 q = ivec2(clamp(ivec2(eq_uv * lookup_size), ivec2(0), ivec2(lookup_size) - 1));
		int pid = int(texelFetch(lookup_cells, q, 0).r + 0.5);
		float rain_before = texelFetch(ripple_base, texel(pid), 0).b;
		col = mix(col, ripple_colour(col, c.b, rain_before), land);
	}
	col = hardship_ripple(col, land, up);
	col = forecast_paint(col, land, up);

	// Subtle cartographic NW hillshading on land so relief orientates without distorting ramps.
	vec3 east = east_at(up);
	vec3 north = cross(up, east);
	vec3 nw_light = normalize(up * 0.78 + north * 0.46 - east * 0.42);
	float shade = clamp(1.0 + 1.15 * (dot(nw, nw_light) - dot(up, nw_light)), 0.84, 1.14);
	col *= mix(1.0, shade, land * 0.75);

	// Subtle inland lakes & seas tint on land in thematic modes so major basins stay legible.
	if (charted && lake_on > 0.0 && land > 0.2 && lake_km > -1.0) {
		float px_km_l = max(length(fwidth(up)) * radius_m * 0.001 * 0.7, 0.25);
		float lk = smoothstep(-px_km_l * 0.7, px_km_l * 0.7, lake_km);
		vec3 lake_col = mix(hardship_sea(), vec3(0.10, 0.20, 0.30), 0.45);
		col = mix(col, lake_col, lk * 0.65);
	}

	// Convert linear globe_common colours to sRGB with restrained editorial atlas exposure.
	col = clamp(to_srgb(col * 0.88), vec3(0.0), vec3(1.0));

	// Crisp dark-ink cartographic shoreline stroke.
	if (charted) {
		float coast_band = 1.0 - smoothstep(0.0, max(fwidth(shore_km) * 1.15, 0.35), abs(shore_km));
		col = mix(col, vec3(0.07, 0.065, 0.06), coast_band * 0.52);
	}

	// Winds and Ocean currents animated flow streaks (respects reduce_motion via current_shimmer).
	if (overlay == 4 || overlay == 6) {
		vec2 flow = overlay == 4 ? b.gb : d.gb;
		float speed = length(flow);
		float min_sp = overlay == 4 ? 0.3 : 0.04;
		if (speed > min_sp && (overlay == 4 || land < 0.5)) {
			vec3 fdir = normalize(east * flow.x + north * flow.y);
			vec2 ph = flow_phases(overlay == 4 ? 8.0 : 10.0);
			float blend = abs(1.0 - 2.0 * ph.x);
			vec3 p = up * (overlay == 4 ? 32.0 : 48.0);
			p -= fdir * dot(p, fdir) * 0.86;
			float shift = clamp(speed / (overlay == 4 ? 10.0 : 0.6), 0.0, 1.5) * 1.2 * current_shimmer;
			float s0 = value_noise(p - fdir * shift * ph.x * 8.0);
			float s1 = value_noise(p - fdir * shift * ph.y * 8.0 + vec3(4.1, 2.7, 9.3));
			float streak = smoothstep(0.64, 0.92, mix(s0, s1, blend));
			col = mix(col, vec3(0.98, 0.95, 0.88), streak * 0.34 * smoothstep(min_sp, min_sp * 10.0, speed));
		}
	}

	// Adaptive lat/lon cartographic graticule (30 deg planet -> 15 deg continental -> 5 deg regional).
	if (graticule_on > 0.5) {
		float step_deg = zoom_scale >= 12.0 ? 5.0 : (zoom_scale >= 3.2 ? 15.0 : 30.0);
		float step_rad = radians(step_deg);
		float lat_cell = abs(fract(lat / step_rad + 0.5) - 0.5) * step_rad;
		float lon_cell = abs(fract(lon / step_rad + 0.5) - 0.5) * step_rad;
		float fw_lat = max(fwidth(lat), 1e-5);
		float fw_lon = max(fwidth(dlon), 1e-5);
		float lat_line = 1.0 - smoothstep(0.0, fw_lat * 1.15, lat_cell);
		float lon_line = 1.0 - smoothstep(0.0, fw_lon * 1.15, lon_cell);
		// Gently fade meridians near the polar line so they never bunch up.
		float pole_fade = 1.0 - smoothstep(radians(78.0), radians(88.5), abs(lat));
		float grat = max(lat_line, lon_line * pole_fade);
		float eq_line = 1.0 - smoothstep(0.0, fw_lat * 1.35, abs(lat));
		float pm_line = (1.0 - smoothstep(0.0, fw_lon * 1.35, abs(lon))) * pole_fade;
		float major = max(eq_line, pm_line);
		vec3 grat_col = vec3(0.90, 0.80, 0.56);
		col = mix(col, grat_col, clamp(grat * 0.11 + major * 0.08, 0.0, 0.22));
	}

	// Surface rings (tools, problem rings, minimap probe, first-life marker).
	if (cursor_angle > 0.0) {
		vec2 ring = cursor_ring(up);
		col = mix(col * (1.0 - 0.3 * ring.y), cursor_color, ring.x * 0.85);
	}
	for (int i = 0; i < mark_count; i++) {
		float focus = step(1.0, mark_colors[i].a);
		float strength = mark_colors[i].a - focus;
		float ang = acos(clamp(dot(up, marks[i].xyz), -1.0, 1.0));
		float width = max(clamp(marks[i].w * 0.012, 0.0006, 0.0016), fwidth(ang) * 1.5);
		float ring = 1.0 - smoothstep(0.0, width, abs(ang - marks[i].w));
		float inside_r = (1.0 - smoothstep(marks[i].w * 0.85, marks[i].w, ang)) * 0.10 * focus;
		col = mix(col, mark_colors[i].rgb, clamp(max(ring * strength, inside_r * strength), 0.0, 1.0));
	}
	if (probe_on > 0.0) {
		float ang = acos(clamp(dot(up, probe_dir), -1.0, 1.0));
		float ring = 1.0 - smoothstep(0.0, 0.004, abs(ang - 0.035));
		col = mix(col, vec3(1.0, 0.95, 0.80), ring * 0.9);
	}
	if (life_marker > 0.0) {
		float ang = acos(clamp(dot(up, life_dir), -1.0, 1.0));
		float r = life_marker * (0.6 + 0.4 * life_pulse);
		float ring = 1.0 - smoothstep(0.0, life_marker * 0.18, abs(ang - r));
		float core = 1.0 - smoothstep(0.0, life_marker * 0.3, ang);
		col = mix(col, life_ring.rgb, max(ring * (1.0 - 0.5 * life_pulse), core) * 0.9);
	}

	// Crisp dark-ink + subtle burnished-gold inner oval border.
	float inner_ink = 1.0 - smoothstep(0.0, 1.6, edge_px);
	col = mix(col, vec3(0.05, 0.045, 0.04), inner_ink * 0.85);

	COLOR = vec4(col, 1.0);
	}
}
