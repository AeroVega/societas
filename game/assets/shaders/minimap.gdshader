// One mini map: the whole planet flat (longitude across, latitude down),
// coloured by one layer. Each pixel blends the three cells of the smooth
// globe's triangle that holds it (the core's map lookup), and the colour
// comes from the same overlay_colour as the globe, so a map and the globe
// never disagree. Lit by a fixed light from the north-west, with a marker
// where the pointer is.
shader_type canvas_item;

#include "res://assets/shaders/globe_common.gdshaderinc"

uniform sampler2D lookup_cells : filter_nearest, repeat_disable;    // three cell ids per pixel
uniform sampler2D lookup_weights : filter_nearest, repeat_disable;  // and their weights
uniform vec2 lookup_size = vec2(512.0, 256.0);
uniform vec2 marker_uv = vec2(-1.0);   // where the pointer is on the planet; negative hides it
uniform float hover = 0.0;             // 0 to 1 while the pointer is over this map
uniform float active = 0.0;            // 1 when this layer is on the globe

vec3 dir_of(vec2 uv) {
	float lon = (uv.x * 2.0 - 1.0) * PI;
	float lat = (0.5 - uv.y) * PI;
	return vec3(cos(lat) * cos(lon), sin(lat), -cos(lat) * sin(lon));
}

void fragment() {
	vec2 uv = UV;
	ivec2 px = clamp(ivec2(uv * lookup_size), ivec2(0), ivec2(lookup_size) - 1);
	vec3 ids = texelFetch(lookup_cells, px, 0).rgb;
	vec3 wts = texelFetch(lookup_weights, px, 0).rgb;
	vec4 a = vec4(0.0), b = vec4(0.0), c = vec4(0.0), d = vec4(0.0), e = vec4(0.0);
	vec3 biome = vec3(0.0), life = vec3(0.0);
	for (int i = 0; i < 3; i++) {
		int id = int(ids[i] + 0.5);
		float w = wts[i];
		vec4 bi = fetch_b(id);
		a += w * fetch_a(id);
		b += w * bi;
		c += w * fetch_c(id);
		d += w * fetch_d(id);
		e += w * fetch_e(id);
		life += w * fetch_f(id);
		biome += w * biome_colour(bi.r);
	}
	vec3 up = dir_of(uv);
	float above = a.r - ocean_level;
	float land = clamp(above / max(fwidth(above), 1e-3) + 0.5, 0.0, 1.0);
	float ice = season_ice(a.a, d.a, up);
	vec3 col = overlay_colour(land, a.r, a.g, a.b, ice, b.g, c.b, biome, up, d.gb, e);
	if (overlay == 0) col = with_life(col, land, vec3(life.xy, 0.0), b.a, c.b, ice);
	// Relief from the slope, lit from the north-west of the map.
	vec3 east = east_at(up);
	vec3 north = cross(up, east);
	vec3 nw = normalize(up - exaggeration * 1e-3 * (c.r * east + c.g * north));
	vec3 light = normalize(up * 0.7 + north * 0.5 - east * 0.5);
	col *= clamp(1.0 + 2.2 * (dot(nw, light) - dot(up, light)), 0.6, 1.3);
	// Winds: streaks drifting along the flow, as the clouds do on the globe.
	if (overlay == 4) {
		vec2 wind = b.gb;
		float speed = length(wind);
		if (speed > 0.3) {
			vec3 dir = normalize(east * wind.x + north * wind.y);
			vec2 ph = flow_phases(8.0);
			float blend = abs(1.0 - 2.0 * ph.x);
			vec3 p = up * 26.0;
			p -= dir * dot(p, dir) * 0.85;
			float shift = clamp(speed / 10.0, 0.0, 1.5) * 1.2 * current_shimmer;
			float s0 = value_noise(p - dir * shift * ph.x * 8.0);
			float s1 = value_noise(p - dir * shift * ph.y * 8.0 + vec3(4.1, 2.7, 9.3));
			float streak = smoothstep(0.62, 0.92, mix(s0, s1, blend));
			col = mix(col, vec3(1.0), streak * 0.35 * smoothstep(0.3, 4.0, speed));
		}
	}
	// The marker: hairlines through the place, and a ring around it.
	if (marker_uv.x >= 0.0) {
		vec2 delta = uv - marker_uv;
		delta.x -= round(delta.x);  // the map wraps east to west
		vec2 dpx = delta / max(fwidth(uv), vec2(1e-5));
		float r = length(dpx);
		float ring = 1.0 - smoothstep(0.6, 1.6, abs(r - 6.0));
		float hair = (1.0 - smoothstep(0.3, 1.0, abs(dpx.x))) + (1.0 - smoothstep(0.3, 1.0, abs(dpx.y)));
		hair *= step(9.0, r) * 0.35;
		col = mix(col, vec3(1.0, 0.95, 0.80), clamp(max(ring, hair), 0.0, 1.0));
	}
	col *= mix(0.9, 1.0, max(hover, active));
	COLOR = vec4(col, 1.0);
}
