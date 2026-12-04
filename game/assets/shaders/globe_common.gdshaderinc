// Shared by the smooth globe (globe.gdshader) and the crisp developer-mode
// globe (globe_cells.gdshader): the data textures, the overlay colours and
// the lighting. Colours come from scripts/palette.gd as uniforms, the one
// palette the legends read too.

uniform sampler2D data_a : filter_nearest, repeat_disable;  // elevation m, temperature C, precipitation mm/yr, ice
uniform sampler2D data_b : filter_nearest, repeat_disable;  // biome id, wind east, wind north, annual temperature C
uniform sampler2D data_c : filter_nearest, repeat_disable;  // slope east, slope north (m/km), annual precipitation mm/yr, cradle
uniform sampler2D data_d : filter_nearest, repeat_disable;  // cloud cover, ocean current east, north (m/s), seasonal ice range
uniform int tex_width = 2048;
// The living planet (main.gd): flow_time runs while time does, in seconds
// of the view's animation; season_cos is +1 at the depth of the northern
// winter of the illustrative year (the ice range is zero when the real
// seasons show).
uniform float flow_time = 0.0;
uniform float season_cos = 0.0;
uniform float current_shimmer = 1.0;
uniform float steam = 0.0;
uniform sampler2D ripple_base : filter_nearest, repeat_disable;  // annual rainfall before the player's last change
uniform float ripple = 0.0;  // 1 while the ripple shows, fading to 0

// Where the rain shifted since the last change: teal wetter, amber drier.
vec3 ripple_colour(vec3 col, float rain_now, float rain_before) {
	if (ripple <= 0.0) return col;
	float r = (rain_now + 40.0) / (rain_before + 40.0);
	float wet = smoothstep(1.15, 1.6, r);
	float dry = smoothstep(0.87, 0.62, r);
	col = mix(col, vec3(0.25, 0.85, 0.80), wet * ripple * 0.65);
	return mix(col, vec3(0.98, 0.66, 0.25), dry * ripple * 0.65);
}  // 0 to 1: a hot planet's seas steam (the greenhouse dial; sim/fate.h)  // 0 turns the ocean streaks off (reduced motion)
uniform float ocean_level = 0.0;
uniform float radius_m = 6371000.0;
uniform float exaggeration = 30.0;
uniform int overlay = 0;            // 0 true colour, 1 temperature, 2 rainfall, 3 biomes, 4 winds, 5 ice, 6 cradles
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;      // 1: show the terminator, 0: even lighting
uniform float night_level = 0.2;
uniform vec3 map_light = vec3(0.4, 0.6, 0.7);
uniform vec3 cursor_dir = vec3(0.0, 1.0, 0.0);
uniform float cursor_angle = 0.0;   // radians; 0 hides the ring
uniform float cursor_width = 0.004;
uniform vec3 cursor_color : source_color = vec3(1.0);  // amber when gravity limits the stroke
uniform int selected_cell = -1;
uniform vec3 life_dir = vec3(0.0, 1.0, 0.0);  // where first life appeared
uniform float life_marker = 0.0;              // ring radius in radians; 0 hides it
uniform float life_pulse = 0.0;               // 0 to 1, animates the ring
uniform vec3 probe_dir = vec3(0.0, 1.0, 0.0);  // the place under the pointer on a mini map
uniform float probe_on = 0.0;

// The palette (scripts/palette.gd).
uniform float temp_stops[8];
uniform vec4 temp_colors[8];
uniform float rain_stops[8];
uniform vec4 rain_colors[8];
uniform vec4 biome_colors[15];
uniform vec4 tc_rock_dry;
uniform vec4 tc_rock_wet;
uniform vec4 tc_rock_high;
uniform vec4 tc_rock_peak;
uniform vec4 tc_snow;
uniform vec4 tc_sea_shallow;
uniform vec4 tc_sea_deep;
uniform vec4 tc_sea_ice;
uniform vec4 wind_sea;
uniform vec4 wind_land;
uniform vec4 wind_easterly;
uniform vec4 wind_westerly;
uniform vec4 ice_sea;
uniform vec4 ice_land;
uniform vec4 ice_ice;
uniform float cradle_stops[4];
uniform vec4 cradle_colors[4];
uniform vec4 cradle_base;
uniform vec4 life_ring;

ivec2 texel(int id) { return ivec2(id % tex_width, id / tex_width); }
vec4 fetch_a(int id) { return texelFetch(data_a, texel(id), 0); }
vec4 fetch_b(int id) { return texelFetch(data_b, texel(id), 0); }
vec4 fetch_c(int id) { return texelFetch(data_c, texel(id), 0); }
vec4 fetch_d(int id) { return texelFetch(data_d, texel(id), 0); }

// Ice and snow at this point of the illustrative year: the annual mean
// swept by the seasonal range, winter in one hemisphere and summer in the
// other.
float season_ice(float ice, float range, vec3 up) {
	return clamp(ice + range * season_cos * (up.y >= 0.0 ? 1.0 : -1.0), 0.0, 1.0);
}

// Value noise on the sphere's 3D position, for clouds and current streaks.
float hash13(vec3 p) {
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}

float value_noise(vec3 p) {
	vec3 i = floor(p);
	vec3 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(mix(hash13(i), hash13(i + vec3(1, 0, 0)), f.x),
			mix(hash13(i + vec3(0, 1, 0)), hash13(i + vec3(1, 1, 0)), f.x), f.y),
		mix(mix(hash13(i + vec3(0, 0, 1)), hash13(i + vec3(1, 0, 1)), f.x),
			mix(hash13(i + vec3(0, 1, 1)), hash13(i + vec3(1, 1, 1)), f.x), f.y), f.z);
}

float fbm(vec3 p, int octaves) {
	float sum = 0.0, amp = 0.5;
	for (int i = 0; i < octaves; i++) {
		sum += amp * value_noise(p);
		p = p * 2.03 + vec3(1.7, 9.2, 4.1);
		amp *= 0.5;
	}
	return sum;
}

// The east and north directions at a point of the unit sphere (Y is the spin axis).
vec3 east_at(vec3 up) {
	vec3 e = cross(vec3(0.0, 1.0, 0.0), up);
	return length(e) < 1e-4 ? vec3(1.0, 0.0, 0.0) : normalize(e);
}

// A field advected along a flow without stretching forever: two copies,
// half a cycle apart, each reset while the other is at full weight. Returns
// each copy's phase (0 to 1) in a cycle of cycle_time seconds; blend them
// with weight abs(1 - 2 x phase.x).
vec2 flow_phases(float cycle_time) {
	float t = flow_time / cycle_time;
	return vec2(fract(t), fract(t + 0.5));
}

// Ocean currents in True colour: slow streaks drawn along the flow, and a
// faint tint of warm water running poleward and cold water equatorward.
vec3 current_colour(vec3 sea, vec3 up, vec2 current) {
	float speed = length(current);
	if (speed < 0.005) return sea;
	vec3 east = east_at(up);
	vec3 north = cross(up, east);
	vec3 dir = normalize(east * current.x + north * current.y);
	float poleward = current.y * (up.y >= 0.0 ? 1.0 : -1.0);
	float warmth = clamp(poleward / 0.6, -1.0, 1.0);
	vec3 tint = warmth > 0.0 ? vec3(0.10, 0.55, 0.62) : vec3(0.06, 0.18, 0.42);
	vec3 col = mix(sea, mix(sea, tint, 0.85), abs(warmth) * 0.35);
	if (current_shimmer > 0.0) {
		vec2 ph = flow_phases(14.0);
		float w = abs(1.0 - 2.0 * ph.x);
		// Streaks: noise stretched along the flow, moving with it.
		vec3 p = up * 70.0;
		p -= dir * dot(p, dir) * 0.8;
		float shift = clamp(speed, 0.0, 1.2) * 0.6;  // noise cells per second at 1 m/s
		float a = value_noise(p - dir * shift * ph.x * 14.0);
		float b = value_noise(p - dir * shift * ph.y * 14.0 + vec3(5.2, 1.3, 7.7));
		float streak = mix(a, b, w);
		float strength = smoothstep(0.03, 0.5, speed) * current_shimmer;
		col += vec3(0.55, 0.75, 0.85) * smoothstep(0.55, 0.95, streak) * 0.10 * strength;
	}
	return col;
}

float surface_m(int id) { return max(fetch_a(id).r, ocean_level); }

vec3 temperature_color(float t) {
	if (t <= temp_stops[0]) return temp_colors[0].rgb;
	for (int i = 1; i < 8; i++) {
		if (t <= temp_stops[i]) {
			return mix(temp_colors[i - 1].rgb, temp_colors[i].rgb, (t - temp_stops[i - 1]) / (temp_stops[i] - temp_stops[i - 1]));
		}
	}
	return temp_colors[7].rgb;
}

vec3 rain_color(float p) {
	if (p <= rain_stops[0]) return rain_colors[0].rgb;
	for (int i = 1; i < 8; i++) {
		if (p <= rain_stops[i]) {
			return mix(rain_colors[i - 1].rgb, rain_colors[i].rgb, (p - rain_stops[i - 1]) / (rain_stops[i] - rain_stops[i - 1]));
		}
	}
	return rain_colors[7].rgb;
}

// Cradles: low coast glows by how good a cradle its region is (0.05 to 1);
// 0 is not low coast. Interpolated, the glow fades away from the coast.
vec3 cradle_color(float v) {
	if (v <= cradle_stops[0]) return cradle_colors[0].rgb;
	for (int i = 1; i < 4; i++) {
		if (v <= cradle_stops[i]) {
			return mix(cradle_colors[i - 1].rgb, cradle_colors[i].rgb, (v - cradle_stops[i - 1]) / (cradle_stops[i] - cradle_stops[i - 1]));
		}
	}
	return cradle_colors[3].rgb;
}

// True colour: what the surface is made of right now, from the simulation.
// Sea by depth, with sea ice; bare rock by wetness (annual rain) and height;
// snow and ice on top. No greens: there is no life yet.
vec3 sea_colour(float elev, float ice) {
	float d = clamp((ocean_level - elev) / 5000.0, 0.0, 1.0);
	vec3 sea = mix(tc_sea_shallow.rgb, tc_sea_deep.rgb, sqrt(d));
	return mix(sea, tc_sea_ice.rgb, clamp(ice, 0.0, 1.0));
}

vec3 land_colour(float elev, float annual_rain, float ice) {
	float h = max(elev - ocean_level, 0.0);
	float wet = smoothstep(150.0, 2500.0, annual_rain);
	vec3 rock = mix(tc_rock_dry.rgb, tc_rock_wet.rgb, wet);
	rock = mix(rock, tc_rock_high.rgb, smoothstep(300.0, 2500.0, h));
	rock = mix(rock, tc_rock_peak.rgb, smoothstep(2500.0, 5500.0, h));
	return mix(rock, tc_snow.rgb, clamp(ice, 0.0, 1.0));
}

// The overlay colour from a point's values. `land` is 1 on land, 0 at sea,
// and in between across an antialiased coastline. `biome` is the biome's
// colour (categories blend as colours, never as numbers).
vec3 overlay_colour(float land, float elev, float temp, float precip, float ice, float wind_u, float annual_rain,
		vec3 biome, float cradle, vec3 up, vec2 current) {
	vec3 col;
	if (overlay == 6) {
		// The land and sea dimmed, so the coasts that could hold life stand out.
		vec3 base = mix(sea_colour(elev, ice), land_colour(elev, annual_rain, ice), land);
		base = mix(cradle_base.rgb, base, 0.25);
		return mix(base, cradle_color(cradle), smoothstep(0.01, 0.12, cradle));
	} else if (overlay == 1) {
		col = temperature_color(temp);
	} else if (overlay == 2) {
		col = rain_color(precip);
	} else if (overlay == 3) {
		col = biome;
	} else if (overlay == 4) {
		vec3 base = mix(wind_sea.rgb, wind_land.rgb, land);
		vec3 hue = wind_u < 0.0 ? wind_easterly.rgb : wind_westerly.rgb;
		col = mix(base, hue, clamp(abs(wind_u) / 8.0, 0.0, 1.0));
	} else if (overlay == 5) {
		col = mix(mix(ice_sea.rgb, ice_land.rgb, land), ice_ice.rgb, clamp(ice, 0.0, 1.0));
	} else {
		vec3 sea = current_colour(sea_colour(elev, ice), up, current);
		// A steaming sea: a pale haze that thickens as the greenhouse runs away.
		sea = mix(sea, vec3(0.80, 0.82, 0.84), steam * 0.5 * (0.6 + 0.4 * value_noise(up * 30.0 + vec3(0.0, flow_time * 0.05, 0.0))));
		return mix(sea, land_colour(elev, annual_rain, ice), land);
	}
	// In data overlays, keep the coastline readable.
	return col * mix(0.88, 1.0, land);
}

vec3 biome_colour(float id) { return biome_colors[clamp(int(id + 0.5), 0, 14)].rgb; }

// The colour of one whole cell (developer mode's crisp cells).
vec3 cell_color(int id, vec3 up) {
	vec4 a = fetch_a(id);
	vec4 b = fetch_b(id);
	vec4 c = fetch_c(id);
	vec4 d = fetch_d(id);
	float land = a.r > ocean_level ? 1.0 : 0.0;
	return overlay_colour(land, a.r, a.g, a.b, season_ice(a.a, d.a, up), b.g, c.b, biome_colour(b.r), c.a, up, d.gb);
}

// Lighting shared by both globes: relief from the surface normal (world
// space), the day-night terminator, and the brush ring.
vec3 lit(vec3 col, vec3 nw, vec3 up) {
	vec3 light = normalize(mix(map_light, sun_dir, day_night));
	float relief = clamp(1.0 + 2.2 * (dot(nw, light) - dot(up, light)), 0.55, 1.35);
	float sun_h = dot(up, sun_dir);
	float day = mix(1.0, smoothstep(-0.12, 0.10, sun_h), day_night);
	col *= mix(night_level, 1.0, day) * relief;
	// A thin warm band of dusk along the terminator, in True colour.
	if (overlay == 0) col += vec3(0.32, 0.14, 0.02) * day_night * exp(-pow((sun_h + 0.02) / 0.045, 2.0)) * 0.16;
	// The night side keeps a faint blue, so its shapes still read.
	col += vec3(0.004, 0.007, 0.016) * (1.0 - day);
	if (cursor_angle > 0.0) {
		float ang = acos(clamp(dot(up, cursor_dir), -1.0, 1.0));
		float ring = 1.0 - smoothstep(0.0, cursor_width, abs(ang - cursor_angle));
		col = mix(col, cursor_color, ring * 0.85);
	}
	if (probe_on > 0.0) {
		float ang = acos(clamp(dot(up, probe_dir), -1.0, 1.0));
		float ring = 1.0 - smoothstep(0.0, 0.004, abs(ang - 0.035));
		col = mix(col, vec3(1.0, 0.95, 0.80), ring * 0.9);
	}
	if (life_marker > 0.0) {
		// Where life began: a ring that breathes outward, and a bright core.
		float ang = acos(clamp(dot(up, life_dir), -1.0, 1.0));
		float r = life_marker * (0.6 + 0.4 * life_pulse);
		float ring = 1.0 - smoothstep(0.0, life_marker * 0.18, abs(ang - r));
		float core = 1.0 - smoothstep(0.0, life_marker * 0.3, ang);
		col = mix(col, life_ring.rgb, max(ring * (1.0 - 0.5 * life_pulse), core) * 0.9);
	}
	return col;
}
