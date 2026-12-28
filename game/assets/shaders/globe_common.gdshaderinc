// Shared by the smooth globe (globe.gdshader) and the crisp developer-mode
// globe (globe_cells.gdshader): the data textures, the overlay colours and
// the lighting. Colours come from scripts/palette.gd as uniforms, the one
// palette the legends read too.

uniform sampler2D data_a : filter_nearest, repeat_disable;  // elevation m, temperature C, precipitation mm/yr, ice
uniform sampler2D data_b : filter_nearest, repeat_disable;  // biome id, wind east, wind north, annual temperature C
uniform sampler2D data_c : filter_nearest, repeat_disable;  // slope east, slope north (m/km), annual precipitation mm/yr
uniform sampler2D data_d : filter_nearest, repeat_disable;  // cloud cover (two, packed: clouds.gdshader), ocean current east, north (m/s), seasonal ice range
uniform sampler2D data_e : filter_nearest, repeat_disable;  // 8 bits: ash, haze, steam, current heat (fetch_e decodes)
global uniform float u_weather_on;   // how much of a cast's weather this height shows: 0 from high altitude (air_view.gd)
uniform sampler2D data_f : filter_nearest, repeat_disable;  // 8 bits: life's arrival (two bytes), its cover, wet ground (fetch_f decodes)
uniform sampler2D data_g : filter_nearest, repeat_disable;  // 8 bits, Part 2: soil water, fields, crop, flood (fetch_g decodes)
uniform sampler2D data_h : filter_nearest, repeat_disable;  // 8 bits, Part 2: culture id, night lights, pop density, territory flags
uniform sampler2D data_known : filter_nearest, repeat_disable;  // R8, Part 2: 0 unknown, 64..255 known inward fade
uniform sampler2D data_lake : filter_nearest, repeat_disable;   // RGBAH, Part 2: surface_m, salinity, log10(area_km2), presence
uniform sampler2D tile_cover : filter_nearest, repeat_disable;  // 384x64 R8: active streamed L6 tile coverage (6 faces)
uniform float society_on = 0.0;  // 1 once the society's texture G is there
uniform float culture_tex_on = 0.0;  // 1 once per-hex culture/population texture H is active
uniform float known_on = 0.0;  // 1 once data_known is bound
uniform float open_world = 0.0;  // 1 in Part 1: terrain streams everywhere, and no land is uncharted
uniform float lake_on = 0.0;   // 1 once data_lake is bound
uniform float tile_cover_on = 0.0;  // 1 once tile_cover is active
uniform float air_tex_on = 1.0;  // 0 when data_e has zero ash/haze/steam (texture_e_key != 0)
// Rings on the land (sprint 6): problems the people face, and where a weather
// tool's moisture goes downwind. xyz: the centre (unit vector), w: the
// ring's angular radius; the colour's alpha is its strength.
uniform vec4 marks[12];
uniform vec4 mark_colors[12];
uniform int mark_count = 0;
uniform int tex_width = 2048;
// Life (sprint 5): the planet's age shown, in million years. In play it is
// the clock; the eon film moves it through the history, so life spreads on
// screen as it did in the simulation's history.
uniform float eon_myr = 0.0;
uniform float arrival_per_myr = 5.0;
// The region the species knows: its centre and reach (radians). In the age of
// life (region_cut 1) the globe gives way to the region's own detailed patch;
// as the camera comes down (region_dim to 1) the land beyond lies under the
// haze of the unknown.
uniform vec3 region_dir = vec3(0.0, 1.0, 0.0);
uniform float region_angle = 0.0;
uniform float region_cut = 0.0;
uniform float region_dim = 0.0;
uniform float region_ring = 0.0;  // 1: a faint ring marks the known land from afar
uniform vec4 life_forest;
uniform vec4 life_grass;
uniform vec4 life_dry;
uniform vec4 life_tundra;
uniform vec4 life_sea;
// The living planet (main.gd): flow_time runs while time does, in seconds
// of the view's animation; season_cos is +1 at the depth of the northern
// winter of the illustrative year (the ice range is zero when the real
// seasons show).
uniform float flow_time = 0.0;
uniform float season_cos = 0.0;
global uniform float u_snow_behind;    // how much of the last season's snow and ice still lies, 1 to 0
uniform float current_shimmer = 1.0;
uniform sampler2D ripple_base : filter_nearest, repeat_disable;  // annual rainfall before the player's last change
uniform float ripple = 0.0;  // 1 while the ripple shows, fading to 0

// Where the rain shifted since the last change: teal wetter, amber drier.
vec3 ripple_colour(vec3 col, float rain_now, float rain_before) {
	if (ripple <= 0.0) return col;
	float r = (rain_now + 40.0) / (rain_before + 40.0);
	float wet = smoothstep(1.15, 1.6, r);
	float dry = smoothstep(0.87, 0.62, r);
	col = mix(col, vec3(0.28, 0.70, 0.98), wet * ripple * 0.65);  // a clear blue: never read as green, even under haze
	return mix(col, vec3(0.98, 0.66, 0.25), dry * ripple * 0.65);
}
uniform float ocean_level = 0.0;
uniform float radius_m = 6371000.0;
uniform float exaggeration = 30.0;
uniform int overlay = 0;            // 0 true colour, 1 temperature, 2 rainfall, 3 biomes, 4 winds, 5 ice, 6 ocean currents, 7 hardships, 8 plates, 9 knowledge, 10.. the society views (10 + sim/ledger.h's View)
// A Ledger for a Growing World: SimCore.society_map, the society view's picture (four bytes a
// pixel, their meaning by view: sim/ledger.h), read sharp for categories and smooth for amounts;
// its colours from Palette.SOCIETY (apply_society) and the peoples' colours.
uniform sampler2D society_map : filter_nearest, repeat_enable;
uniform sampler2D society_map_soft : filter_linear, repeat_enable;
uniform int society_map_view = -1;  // the view encoded by the uploaded bytes
uniform vec4 society_ramp[5];
uniform vec4 society_kinds[16];
uniform vec4 people_colors[12];
uniform vec4 society_land = vec4(0.34, 0.34, 0.33, 1.0);
uniform int good_kind_of[19];
// Capabilities You Can See: SimCore.knowledge_map (RG the year it arrived + 1 as 16 bits, 0 not
// yet; B where a place had it first) and the span: the first year, now, years between front lines.
uniform sampler2D knowledge_map : filter_nearest, repeat_enable;
uniform vec3 knowledge_span = vec3(0.0, 1.0, 100.0);
uniform sampler2D plate_map : filter_nearest, repeat_enable;  // SimCore.plate_map: plate, boundary on edges, marks, quake hazard
uniform vec4 plate_spin[24];         // each plate's spin (radians a million years, the view's frame)
uniform float plate_radius_km = 6371.0;
uniform sampler2D hardship_map : filter_linear, repeat_enable;
uniform sampler2D hardship_delta : filter_linear, repeat_enable;
uniform vec3 hardship_focus = vec3(0.0);
uniform vec4 hardship_pulse = vec4(0.0);
uniform int hardship_layer = -2;
uniform int hardship_delta_layer = -1;
uniform float hardship_delta_amount = 0.0;
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;      // 1: show the terminator, 0: even lighting
uniform float night_level = 0.2;
uniform vec3 map_light = vec3(0.4, 0.6, 0.7);
uniform vec3 cursor_dir = vec3(0.0, 1.0, 0.0);
uniform float cursor_angle = 0.0;   // radians; 0 hides the ring
uniform vec3 cursor_color : source_color = vec3(1.0);  // amber when gravity limits the stroke
uniform int selected_cell = -1;
uniform vec3 life_dir = vec3(0.0, 1.0, 0.0);  // where first life appeared
uniform float life_marker = 0.0;              // ring radius in radians; 0 hides it
uniform float life_pulse = 0.0;               // 0 to 1, animates the ring
uniform vec3 probe_dir = vec3(0.0, 1.0, 0.0);  // the place under the pointer on a mini map
uniform float probe_on = 0.0;
// The sky (the core's SkyReading): the clear air's straight-up optical depth
// in red, green and blue. Local ash and haze come from data_e.
uniform vec3 tau_air = vec3(0.131, 0.199, 0.354);
// Erupting provinces and growing volcanoes (the snapshot's): direction and how
// strongly each shows; lava glows across lava_reach (radians).
uniform vec4 lava_sites[16];
uniform float lava_reach[16];
uniform int lava_count = 0;
// The planet's rock molten by the collision that makes its moon (moon_view.gd).
uniform vec3 molten_dir = vec3(0.0, 1.0, 0.0);
uniform float molten = 0.0;
// A comet's strike: the ring of its shock racing out over the surface.
uniform vec3 shock_dir = vec3(0.0, 1.0, 0.0);
uniform float shock_radius = 0.0;   // radians; 0 hides it
uniform float shock_alpha = 0.0;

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
uniform vec4 life_ring;
uniform vec4 current_warm;
uniform vec4 current_cold;
uniform vec4 current_calm;
uniform vec4 current_land;

ivec2 texel(int id) { return ivec2(id % tex_width, id / tex_width); }
// The age of life (scripts/life): over how many million years a stand of plants grows up once life
// has reached its ground (0, as everywhere in Part 2: what grows stands grown), and a hard age laid
// over the world as it is (SimCore.get_texture_survival: r the share of each place's plants that
// live through it, g its ice), by how much of it shows.
uniform float life_grow = 0.0;
uniform sampler2D hard_age : filter_nearest, repeat_disable;
uniform float hard_age_shown = 0.0;

vec4 fetch_a(int id) {
	vec4 a = texelFetch(data_a, texel(id), 0);
	if (hard_age_shown > 0.0) a.a = mix(a.a, max(a.a, texelFetch(hard_age, texel(id), 0).g), hard_age_shown);
	return a;
}
vec4 fetch_b(int id) { return texelFetch(data_b, texel(id), 0); }
vec4 fetch_c(int id) { return texelFetch(data_c, texel(id), 0); }
vec4 fetch_d(int id) { return texelFetch(data_d, texel(id), 0); }
// Texture E is 8 bits a channel (the core's Snapshot::kE constants): ash
// optical depth 0 to 6, haze 0 to 4, steam 0 to 1, the current's heat -40
// to 40 W/m2 with 127 as none.
vec4 fetch_e(int id) {
	vec4 e = texelFetch(data_e, texel(id), 0);
	return vec4(e.r * 6.0, e.g * 4.0, e.b, (e.a * 255.0 - 127.0) * (40.0 / 127.0));
}

// Texture F: when life reached the cell (million years of the planet's age;
// 1e7 where it never did), its potential cover (plants on land, sea life at
// sea) and the paid rain's wet ground.
vec3 fetch_f(int id) {
	vec4 f = texelFetch(data_f, texel(id), 0);
	float code = round(f.r * 255.0) * 256.0 + round(f.g * 255.0);
	if (hard_age_shown > 0.0) f.b *= mix(1.0, texelFetch(hard_age, texel(id), 0).r, hard_age_shown);
	return vec3(code >= 65535.0 ? 1e7 : code / arrival_per_myr, f.b, f.a * u_weather_on);   // no wet ground from high altitude
}

// Texture G (sprint 6, Part 2): the last season's soil water relative to
// normal (1 normal, 2 twice), the share of the land under fields, the crop
// relative to normal (1 normal), and flood water on a river's plain.
// Sprint 10: green below 0.75 is a farming village's share of its land
// (decoded here to 0..1); from 0.76 up a herding camp (fetch_herds).
vec4 fetch_g(int id) {
	vec4 g = texelFetch(data_g, texel(id), 0);
	float fields = g.g < 0.755 ? g.g / 0.75 : 0.0;
	return vec4(g.r * 2.0, fields, g.b * 2.0, g.a);
}

// How fully a herding camp stocks its pasture (0: no herds).
float fetch_herds(int id) {
	float g = texelFetch(data_g, texel(id), 0).g;
	return g >= 0.755 ? clamp((g - 0.76) / 0.24, 0.0, 1.0) : 0.0;
}

// Decodes both soil/fields/crop/flood and herding intensity from a single data_g fetch.
vec4 fetch_g_and_herds(int id, out float herds) {
	vec4 g = texelFetch(data_g, texel(id), 0);
	float fields = g.g < 0.755 ? g.g / 0.75 : 0.0;
	herds = g.g >= 0.755 ? clamp((g.g - 0.76) / 0.24, 0.0, 1.0) : 0.0;
	return vec4(g.r * 2.0, fields, g.b * 2.0, g.a);
}

// Texture H (per-hex civilization GPU lookup):
//   r: primary culture/people id (0 = unclaimed, 1..254 = id + 1)
//   g: night lights (0..1): population and capabilities (Capabilities You Can See)
//   b: log-normalized population density (0..1)
//   a: flags byte (bit 0 land_use, bit 1 border, bit 2 contested, bit 3 war)
vec4 fetch_h(int id) {
	return texelFetch(data_h, texel(id), 0);
}

vec4 fetch_lake(int id) {
	if (lake_on <= 0.0) return vec4(0.0);
	return texelFetch(data_lake, texel(id), 0);
}

float fetch_known(int id) {
	return known_on > 0.0 ? texelFetch(data_known, texel(id), 0).r : 0.0;
}

// High nibble of H.a, from the surface alone. Shared by rock models and regional ground.
vec3 weathering(int mark) {
    if (mark == 1) return vec3(0.86, 0.88, 0.90); // salt crust
    if (mark == 2) return vec3(0.035, 0.49, 0.30); // green wash
    if (mark == 3) return vec3(0.57, 0.105, 0.035); // rust
    if (mark == 4) return vec3(0.98, 0.95, 0.81); // chalky streak
    if (mark == 5) return vec3(0.12, 0.15, 0.23); // blue-grey vein
    if (mark == 6) return vec3(0.70, 0.81, 0.93); // pale vein
    if (mark == 7) return vec3(0.96, 0.49, 0.055); // ochre gravel
    if (mark == 8) return vec3(0.018, 0.015, 0.014); // black seam
    return vec3(0.92, 0.74, 0.035); // vent crust
}

// The ground kind (A Richer Landscape, scripts/ground_kind.gd and
// docs/ground-kind.md): r the kind (GroundKind's enum, 0 to 10), g the biome
// id, b volcanic influence, a big-river influence (8 bits a channel).
uniform sampler2D data_ground : filter_nearest, repeat_disable;
uniform float ground_on = 0.0;  // 1 once GroundKind's texture is bound

// One cell's kind as three one-hot vec4s (kinds 0-3, 4-7, 8-10), weighted by
// `w`, so a vertex can sum its three cells and the fragment gets a smooth mix.
// k2.w carries the volcanic influence (there is no kind 11).
void ground_weights(int id, float w, inout vec4 k0, inout vec4 k1, inout vec4 k2) {
	vec4 g = texelFetch(data_ground, texel(id), 0);
	float k = round(g.r * 255.0);
	k0 += w * vec4(equal(vec4(k), vec4(0.0, 1.0, 2.0, 3.0)));
	k1 += w * vec4(equal(vec4(k), vec4(4.0, 5.0, 6.0, 7.0)));
	k2 += w * vec4(vec3(equal(vec3(k), vec3(8.0, 9.0, 10.0))), g.b);
}

// How far life has come in at the age shown: 0 before it arrived, 1 once it
// has had `ramp` million years.
float life_shown(float arrival, float ramp) {
	return clamp((eon_myr - arrival) / ramp, 0.0, 1.0);
}

// Plants by the climate: forest where it is wet, grass and then scrub as it
// dries, tundra in the cold.
vec3 vegetation_colour(float annual_t, float annual_rain) {
	vec3 v = mix(life_dry.rgb, life_grass.rgb, smoothstep(250.0, 700.0, annual_rain));
	v = mix(v, life_forest.rgb, smoothstep(800.0, 1700.0, annual_rain));
	return mix(life_tundra.rgb, v, smoothstep(-3.0, 8.0, annual_t));
}

// True colour with life on it: green only where life has arrived (art
// direction: green means life), sea life in productive water, and the dark,
// greening ground where a paid rain fell.
vec3 with_life(vec3 col, float land, vec3 life, float annual_t, float annual_rain, float ice) {
	if (life.x > 1e6 && life.z <= 0.0) return col;
	float grown = life_shown(life.x, 30.0);
	// Even thin cover colours the land from orbit: grassland reads as green.
	float plants = smoothstep(0.02, 0.55, life.y) * grown * (1.0 - clamp(ice, 0.0, 1.0));
	vec3 land_col = mix(col, vegetation_colour(annual_t, annual_rain), plants * 0.9);
	land_col = mix(land_col, land_col * 0.6, life.z * 0.55);
	land_col = mix(land_col, life_grass.rgb, life.z * 0.45 * grown);
	float sea_life = smoothstep(0.1, 0.8, life.y) * life_shown(life.x, 60.0) * (1.0 - clamp(ice, 0.0, 1.0));
	vec3 sea_col = mix(col, life_sea.rgb, sea_life * 0.55);
	return mix(sea_col, land_col, land);
}

// Angle between two unit vectors, precise for small angles.
float angle_to(vec3 a, vec3 b) {
	return atan(length(cross(a, b)), dot(a, b));
}

// The ring round the pointer and the dot at its middle: a few pixels wide at every height (x), on a faint
// dark edge (y) that keeps them readable over snow and sand.
vec2 cursor_ring(vec3 up) {
	float ang = angle_to(up, cursor_dir);
	float pixel = max(fwidth(ang), 1e-7);
	float px = min(abs(ang - cursor_angle), max(ang - 2.0 * pixel, 0.0)) / pixel;
	return vec2(1.0 - smoothstep(0.8, 1.9, px), 1.0 - smoothstep(1.5, 4.0, px));
}

// Ice and snow at this point of the illustrative year: the annual mean
// swept by the seasonal range, winter in one hemisphere and summer in the
// other. While the real seasons show, `range` is how much more there was last
// season, and the snow comes and goes over some seconds (SimCore::ease_seasons).
float season_ice(float ice, float range, vec3 up) {
	return clamp(ice + range * (season_cos * (up.y >= 0.0 ? 1.0 : -1.0) + u_snow_behind), 0.0, 1.0);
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

// The shore and the edge of the ice run straight from cell to cell, which from afar draws the grid's
// teeth. This wanders them to either side by up to about half a cell (-1 to 1).
float edge_wander(vec3 up) {
	vec3 q = up * plate_radius_km;
	return (value_noise(q / 62.0) + 0.55 * value_noise(q / 27.0 + 5.3) + 0.25 * value_noise(q / 12.0 + 2.1)) * (2.0 / 1.8) - 1.0;
}

// How grown a stand is at the age shown: 1 outside the age of life. `wait`, how long after life's
// arrival it starts, and `span`, how long it takes, are shares of life_grow: with the raggedness
// (0.2 at most) they add up to no more than 1, so that long after the arrival everything stands.
// The front comes in over valleys and spurs, not cell by cell.
float stand_grown(float arrival, vec3 up, float wait, float span) {
	if (life_grow <= 0.0) return 1.0;
	float km = radius_m * 0.001;
	float ragged = value_noise(up * km * 0.21) * 0.12 + value_noise(up * km * 1.9) * 0.08;
	return clamp(((eon_myr - arrival) / life_grow - wait - ragged) / span, 0.0, 1.0);
}

// A plant's size as it grows: a seedling at once, then up and out.
vec3 growing(float grown) {
	if (grown >= 1.0) return vec3(1.0);
	float rise = 1.0 - (1.0 - grown) * (1.0 - grown);
	float tall = smoothstep(0.0, 0.03, grown) * mix(0.07, 1.0, rise);
	return vec3(tall * mix(0.62, 1.0, grown), tall, tall * mix(0.62, 1.0, grown));
}

// A cell's life for the vertices. While the ages pass, arrivals far from the age shown (or that never
// come) are brought near it: between a green cell and a bare one the front then lies half way.
const float LIFE_NEAR = 90.0;
vec3 life_of(int id) {
	vec3 f = fetch_f(id);
	if (life_grow > 0.0) f.x = clamp(f.x, eon_myr - LIFE_NEAR, eon_myr + LIFE_NEAR);
	return f;
}

// Tongues and islands for a boundary that would else run straight from cell to cell: -0.5 to 0.5.
float front_noise(vec3 up) {
	float km = radius_m * 0.001;
	return value_noise(up * km / 24.0) * 0.50 + value_noise(up * km / 8.0) * 0.30 + value_noise(up * km / 2.6) * 0.20 - 0.5;
}

// Life's arrival as the ages show it. The front between two cells is drawn over the land in tongues and
// islands, not along the cells: the steeper the arrival climbs, the further it strays. (Fragments only.)
vec3 life_front(vec3 life, vec3 up) {
	if (life_grow <= 0.0) return life;
	float km = radius_m * 0.001;
	float climb = fwidth(life.x) / max(length(fwidth(up)) * km, 1e-6);
	if (climb <= 0.0) return life;
	return vec3(life.x + min(climb * 60.0, LIFE_NEAR * 1.7) * front_noise(up), life.yz);
}

// 1 on ground no life has reached, in the ages before the species.
float barren(float arrival) {
	if (open_world <= 0.0) return 0.0;
	return life_grow > 0.0 ? 1.0 - life_shown(arrival, 30.0) : 1.0;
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

// Keep stands of trees and open parcels at a stable scale in world space.
float working_land(vec3 up) {
	float blocks = value_noise(up * (radius_m / 8500.0) + vec3(11.6, 3.7, 19.1));
	return mix(0.28, 1.0, smoothstep(0.20, 0.78, blocks));
}

float woodland_clearance(float fields, float population, float parcels) {
	float built = smoothstep(0.62, 0.95, population);
	return clamp((fields * 0.88 + built * 0.44) * parcels, 0.0, 0.94);
}

// The society on the land, in True colour: ground parched or soaked by the
// season, and flood water over a river's plain. Farmland has its own
// district lookup so interpolated neighbours cannot invent a crop.
vec3 with_society(vec3 col, float land, vec4 g) {
	if (society_on <= 0.0) return col;
	float water = g.r;
	float dry = smoothstep(0.85, 0.35, water) * land;
	float wet = smoothstep(1.25, 2.0, water) * land;
	col = mix(col, mix(col, vec3(0.66, 0.55, 0.36), 0.7), dry * 0.8);
	col = mix(col, col * vec3(0.74, 0.90, 0.76), wet * 0.6);
	col = mix(col, vec3(0.34, 0.41, 0.40), smoothstep(0.05, 0.6, g.a) * land * 0.75);
	return col;
}


// The east and north directions at a point of the unit sphere (Y is the spin axis).
vec3 east_at(vec3 up) {
	vec3 e = cross(vec3(0.0, 1.0, 0.0), up);
	return length(e) < 1e-4 ? vec3(1.0, 0.0, 0.0) : normalize(e);
}

// Equiangular cube-sphere face mapping matching C++ dir_to_cube_face (up_godot -> core frame).
void dir_to_core_cube(vec3 up_godot, out int face, out vec2 uv) {
	vec3 c = normalize(vec3(up_godot.x, -up_godot.z, up_godot.y));
	float ax = abs(c.x);
	float ay = abs(c.y);
	float az = abs(c.z);
	vec2 ab;
	if (ax >= ay && ax >= az) {
		if (c.x >= 0.0) { face = 0; ab = vec2(c.y, c.z) / ax; }
		else { face = 1; ab = vec2(-c.y, c.z) / ax; }
	} else if (ay >= ax && ay >= az) {
		if (c.y >= 0.0) { face = 2; ab = vec2(-c.x, c.z) / ay; }
		else { face = 3; ab = vec2(c.x, c.z) / ay; }
	} else {
		if (c.z >= 0.0) { face = 4; ab = vec2(c.x, c.y) / az; }
		else { face = 5; ab = vec2(c.x, -c.y) / az; }
	}
	uv = clamp(atan(ab) * 1.273239545, vec2(-1.0), vec2(1.0));
}

bool tile_covered_raw(vec3 up_godot) {
	int f;
	vec2 uv;
	dir_to_core_cube(up_godot, f, uv);
	ivec2 t = clamp(ivec2(floor((uv + 1.0) * 32.0)), ivec2(0), ivec2(63));
	return texelFetch(tile_cover, ivec2(f * 64 + t.x, t.y), 0).r >= 0.5;
}

bool tile_covered_inset(vec3 up_godot) {
	int f;
	vec2 uv;
	dir_to_core_cube(up_godot, f, uv);
	vec2 ft = (uv + 1.0) * 32.0;
	ivec2 t = clamp(ivec2(floor(ft)), ivec2(0), ivec2(63));
	if (texelFetch(tile_cover, ivec2(f * 64 + t.x, t.y), 0).r < 0.5) return false;
	vec2 fr = fract(ft);
	if (fr.x < 0.008 && t.x > 0 && texelFetch(tile_cover, ivec2(f * 64 + t.x - 1, t.y), 0).r < 0.5) return false;
	if (fr.x > 0.992 && t.x < 63 && texelFetch(tile_cover, ivec2(f * 64 + t.x + 1, t.y), 0).r < 0.5) return false;
	if (fr.y < 0.008 && t.y > 0 && texelFetch(tile_cover, ivec2(f * 64 + t.x, t.y - 1), 0).r < 0.5) return false;
	if (fr.y > 0.992 && t.y < 63 && texelFetch(tile_cover, ivec2(f * 64 + t.x, t.y + 1), 0).r < 0.5) return false;
	// Across a cube-face seam (~0.008 * 156 km ~ 1.2 km), step a sliver past the face edge.
	if (1.0 - abs(uv.x) < 0.0005 || 1.0 - abs(uv.y) < 0.0005) {
		vec3 e_u = east_at(up_godot);
		vec3 e_v = cross(up_godot, e_u);
		if (!tile_covered_raw(normalize(up_godot + e_u * 0.0004)) ||
			!tile_covered_raw(normalize(up_godot - e_u * 0.0004)) ||
			!tile_covered_raw(normalize(up_godot + e_v * 0.0004)) ||
			!tile_covered_raw(normalize(up_godot - e_v * 0.0004))) {
			return false;
		}
	}
	return true;
}

// Sphere-wide distortion-free local km and tangent axes (e0, n0) on cube face `forced_face` (or dominant axis if < 0).
void cube_local_km(vec3 up_godot, int forced_face, out vec2 lp, out vec3 e0, out vec3 n0) {
	vec3 c = normalize(vec3(up_godot.x, -up_godot.z, up_godot.y));
	int face = forced_face;
	if (face < 0) {
		float ax = abs(c.x), ay = abs(c.y), az = abs(c.z);
		if (ax >= ay && ax >= az) face = c.x >= 0.0 ? 0 : 1;
		else if (ay >= ax && ay >= az) face = c.y >= 0.0 ? 2 : 3;
		else face = c.z >= 0.0 ? 4 : 5;
	}
	vec2 ab;
	vec3 tu_core;
	if (face == 0) {
		float d = max(c.x, 1e-4); ab = vec2(c.y, c.z) / d; tu_core = vec3(0.0, 1.0, 0.0);
	} else if (face == 1) {
		float d = max(-c.x, 1e-4); ab = vec2(-c.y, c.z) / d; tu_core = vec3(0.0, -1.0, 0.0);
	} else if (face == 2) {
		float d = max(c.y, 1e-4); ab = vec2(-c.x, c.z) / d; tu_core = vec3(-1.0, 0.0, 0.0);
	} else if (face == 3) {
		float d = max(-c.y, 1e-4); ab = vec2(c.x, c.z) / d; tu_core = vec3(1.0, 0.0, 0.0);
	} else if (face == 4) {
		float d = max(c.z, 1e-4); ab = vec2(c.x, c.y) / d; tu_core = vec3(1.0, 0.0, 0.0);
	} else {
		float d = max(-c.z, 1e-4); ab = vec2(c.x, -c.y) / d; tu_core = vec3(1.0, 0.0, 0.0);
	}
	vec2 uv = atan(ab) * 1.273239545;
	lp = uv * (radius_m * 0.001 * 0.785398163);
	vec3 tu = vec3(tu_core.x, tu_core.z, -tu_core.y);
	e0 = normalize(tu - up_godot * dot(tu, up_godot));
	n0 = normalize(cross(up_godot, e0));
}

#include "res://assets/shaders/ground_marks.gdshaderinc"
#include "res://assets/shaders/terrain_relief.gdshaderinc"

// The edge of the known region (radians from its centre): fallback before data_known is bound.
float region_edge(vec3 up) {
	return region_angle * (1.0 + 0.07 * (value_noise(up * 260.0) - 0.5));
}

// In the close-up view: true where the globe gives way to a resident streamed terrain tile.
bool in_region_cut(vec3 up) {
	if (region_cut <= 0.0) return false;
	if (known_on > 0.0 || open_world > 0.0) {
		return tile_cover_on > 0.0 && tile_covered_inset(up);
	}
	return region_angle > 0.0 && angle_to(up, region_dir) < region_edge(up) * 0.97;
}

// The land beyond what the species knows is uncharted: washed to parchment under a light haze,
// strongest far from known land and fading across the frontier as the people come to know it.
// From afar a faint contour marks the edge of known land across every continent.
vec3 region_haze(vec3 col, vec3 up, float known_val, float natural) {
	if (open_world > 0.0) return col;
	if (known_on > 0.0) {
		if (region_dim <= 0.0 && region_ring <= 0.0) return col;
		if (region_dim > 0.0 && known_val < 0.56) {
			float n = (value_noise(up * 260.0) - 0.5) * 0.14;
			float k = clamp(known_val + n, 0.0, 1.0);
			float beyond = 1.0 - smoothstep(0.08, 0.48, k);
			float lum = dot(col, vec3(0.299, 0.587, 0.114));
			vec3 parchment = mix(vec3(lum), vec3(0.93, 0.83, 0.64) * (0.52 + 0.62 * lum), 0.65);
			// Keep unknown land muted at close range without bleaching a dark
			// channel or a shaded forest to the brightness of the paper.
			vec3 wash = mix(parchment, vec3(0.80, 0.76, 0.68), 0.15);
			wash = mix(wash, vec3(0.79, 0.86, 0.94) * lum, natural);
			col = mix(col, wash, beyond * 0.5 * region_dim);
		}
		if (region_ring > 0.0) {
			float fw = max(fwidth(known_val), 0.008);
			float core = 1.0 - smoothstep(0.0, fw * 1.4, abs(known_val - 0.28));
			float halo = (1.0 - smoothstep(0.0, fw * 3.8, abs(known_val - 0.28))) * 0.22;
			float strength = clamp(core + halo, 0.0, 1.0) * step(0.02, known_val);
			col = mix(col, vec3(0.98, 0.89, 0.66), strength * 0.38 * region_ring);
		}
		return col;
	}
	if (region_angle <= 0.0 || (region_dim <= 0.0 && region_ring <= 0.0)) return col;
	float ang = angle_to(up, region_dir);
	if (region_dim > 0.0) {
		float beyond = 1.0;
		if (ang < region_angle * 1.32) {
			float edge = region_edge(up);
			beyond = smoothstep(edge, edge + region_angle * 0.25, ang);
		}
		col = mix(col, vec3(0.30, 0.33, 0.38) * (0.55 + 0.45 * dot(col, vec3(0.33))), beyond * 0.55 * region_dim);
	}
	if (region_ring > 0.0 && abs(ang - region_angle) < 0.03) {
		float ring_w = clamp(fwidth(ang) * 1.8, 0.0014, 0.004);
		float core = 1.0 - smoothstep(0.0, ring_w, abs(ang - region_angle));
		float halo = (1.0 - smoothstep(0.0, ring_w * 4.5, abs(ang - region_angle))) * 0.25;
		vec3 tangent = up - region_dir * dot(up, region_dir);
		vec3 re = east_at(region_dir);
		vec3 rn = cross(region_dir, re);
		float theta = atan(dot(tangent, rn), dot(tangent, re));
		float dash = smoothstep(0.15, 0.45, abs(sin(theta * 36.0)));
		float strength = clamp(core * mix(0.45, 1.0, dash) + halo, 0.0, 1.0);
		col = mix(col, vec3(0.98, 0.89, 0.66), strength * 0.40 * region_ring);
	}
	return col;
}

// A field advected along a flow without stretching forever: two copies,
// half a cycle apart, each reset while the other is at full weight. Returns
// each copy's phase (0 to 1) in a cycle of cycle_time seconds; blend them
// with weight abs(1 - 2 x phase.x).
vec2 flow_phases(float cycle_time) {
	float t = flow_time / cycle_time;
	return vec2(fract(t), fract(t + 0.5));
}

// Ocean currents in True colour: a faint tint of warm water running poleward
// and cold water equatorward. The flow itself is drawn as lines (flow_view.gd).
vec3 current_colour(vec3 sea, vec3 up, vec2 current) {
	// Poleward changes sign at the equator. Fade the tint through neutral
	// over the nearest degree instead of drawing a line across the ocean.
	float poleward = current.y * clamp(up.y / 0.01745, -1.0, 1.0);
	float warmth = clamp(poleward / 0.6, -1.0, 1.0);
	vec3 tint = warmth > 0.0 ? vec3(0.10, 0.55, 0.62) : vec3(0.06, 0.18, 0.42);
	return mix(sea, mix(sea, tint, 0.85), abs(warmth) * 0.35);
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

#include "res://assets/shaders/hardship_map.gdshaderinc"
#include "res://assets/shaders/forecast_map.gdshaderinc"

vec2 hardship_uv(vec3 up) {
	return vec2(0.5 + atan(-up.z, up.x) / 6.2831853,
		clamp(0.5 - asin(clamp(up.y, -1.0, 1.0)) / 3.14159265, 0.005, 0.995));
}

vec3 hardship_colour(float land, vec3 up) {
	vec2 data = texture(hardship_map, hardship_uv(up)).rg;
	vec3 land_col = hardship_land(data.r / max(0.01, data.g));
	if (hardship_layer == 9) {
		// Sprint 7 (7.7): high-contrast eligible vs ineligible start land that does not
		// rely on green against grey: bright warm gold for eligible sites, dark hatched
		// slate for ineligible land, and a luminous contour along the boundary.
		float feed = clamp(data.r / max(0.01, data.g), 0.0, 1.0);
		float elig = smoothstep(0.35, 0.65, data.g);
		float u_h = dot(up, normalize(vec3(0.7, 0.2, 0.68))) * 1100.0;
		float fw_h = fwidth(u_h);
		float hatch = mix(step(0.72, fract(u_h)), 0.28, smoothstep(0.15, 0.5, fw_h));
		vec3 bad = mix(vec3(0.14, 0.16, 0.21), vec3(0.08, 0.09, 0.13), hatch);
		vec3 good = mix(vec3(0.76, 0.56, 0.20), vec3(0.99, 0.89, 0.50), feed);
		float rim = 1.0 - smoothstep(0.04, 0.22, abs(data.g - 0.5));
		land_col = mix(bad, good, elig);
		land_col = mix(land_col, vec3(1.0, 0.96, 0.82), rim * 0.55);
	}
	vec3 col = mix(hardship_sea(), land_col, land);
	if (dot(hardship_focus, hardship_focus) > 0.5) {
		float arc = length(up - hardship_focus);
		// Bold double-contrast target ring: dark halo + crisp white ring + center dot.
		float halo = 1.0 - smoothstep(0.0055, 0.0085, abs(arc - 0.028));
		float ring = 1.0 - smoothstep(0.0022, 0.0046, abs(arc - 0.028));
		float dot_halo = 1.0 - smoothstep(0.0065, 0.0095, arc);
		float dot_core = 1.0 - smoothstep(0.0035, 0.0055, arc);
		col = mix(col, vec3(0.03, 0.04, 0.06), max(halo * 0.88, dot_halo * 0.88));
		col = mix(col, vec3(1.0, 1.0, 1.0), max(ring, dot_core));
	}
	return col;
}

// Night lights (Capabilities You Can See): a place's lights at night from texture H's G channel
// (its people and what it knows how to do; sim_runner.cpp). Lit land shows as points of light, more
// of them the brighter the place, over a faint glow; bright cities burn whiter.
// For the globe: each value stands for 28 km of country. From a few hundred kilometres they would lie on the
// land as great flat blots, and settlement_far.gdshader lights the places themselves.
const vec2 NIGHT_FIELD_KM = vec2(180.0, 620.0);  // the field comes in over this distance

vec3 night_lights(vec3 up, float lit) {
	float n = value_noise(up * 1400.0);
	float points = smoothstep(0.80 - 0.30 * lit, 0.86 - 0.26 * lit, n);
	float glow = pow(lit, 1.4) * (0.10 + 0.90 * points);
	vec3 tint = mix(vec3(1.15, 0.62, 0.24), vec3(1.25, 0.95, 0.62), smoothstep(0.55, 0.9, lit));
	return tint * glow * 1.4;
}

// The knowledge layer (Capabilities You Can See): land a capability reached,
// deep blue where it came first through to warm gold where it came lately,
// with a line at each front (every knowledge_span.z years) so the spread reads
// as dated rings; the places that had it as their own are lighter; land it
// has not reached stays grey.
float knowledge_year(vec2 uv) {
	vec4 px = texture(knowledge_map, uv);
	return floor(px.r * 255.0 + 0.5) * 256.0 + floor(px.g * 255.0 + 0.5) - 1.0;
}

vec3 knowledge_colour(float land, vec3 up) {
	vec2 uv = hardship_uv(up);
	float year = knowledge_year(uv);
	vec3 col = mix(hardship_sea(), vec3(0.27, 0.28, 0.29), land);
	if (year < 0.0) return col;
	float t = clamp((year - knowledge_span.x) / max(1.0, knowledge_span.y - knowledge_span.x), 0.0, 1.0);
	vec3 early = vec3(0.16, 0.20, 0.58), middle = vec3(0.20, 0.62, 0.62), late = vec3(0.98, 0.80, 0.30);
	vec3 k = t < 0.5 ? mix(early, middle, t * 2.0) : mix(middle, late, t * 2.0 - 1.0);
	if (texture(knowledge_map, uv).b > 0.5) k = mix(k, vec3(1.0), 0.35);
	// A front: a neighbouring texel in another span of years (or not reached).
	vec2 texel = 1.0 / vec2(textureSize(knowledge_map, 0));
	float band = floor(year / knowledge_span.z);
	float edge = 0.0;
	for (int i = 0; i < 4; i++) {
		vec2 o = vec2(i == 0 ? 1.0 : (i == 1 ? -1.0 : 0.0), i == 2 ? 1.0 : (i == 3 ? -1.0 : 0.0)) * texel;
		float y = knowledge_year(uv + o);
		if (y >= 0.0 && floor(y / knowledge_span.z) != band && y > year) edge = 1.0;
	}
	k *= 1.0 - 0.45 * edge;
	return mix(col, k, land);
}

// The society views (A Ledger for a Growing World). Land no people uses and
// the sea are drawn as on the knowledge layer; land a people uses carries the
// view's value. Amounts read from the smooth picture so they shade across
// cells; categories read sharp so a people or a belief never blends into
// another. Hatching (in planet space, so it holds still as the camera moves)
// marks hunger and war.
vec3 society_ramp_at(float t) {
	t = clamp(t, 0.0, 1.0) * 4.0;
	int i = min(int(t), 3);
	return mix(society_ramp[i].rgb, society_ramp[i + 1].rgb, t - float(i));
}

float society_hatch(vec3 up, float width) {
	float u = dot(up, normalize(vec3(0.7, 0.2, 0.68))) * 2600.0;
	// Seen from far, the stripes are finer than a pixel: their average, not their shimmer.
	float w = fwidth(u);
	return mix(step(1.0 - width, fract(u)), width, smoothstep(0.15, 0.5, w));
}

vec3 people_colour_of(float code) {
	int id = int(code * 255.0 + 0.5);
	return id == 0 ? society_land.rgb : people_colors[(id - 1) % 12].rgb;
}

vec3 society_colour(float land, vec3 up) {
	int view = overlay - 10;
	vec3 col = mix(hardship_sea(), vec3(0.27, 0.28, 0.29), land);
	// While the worker builds this layer, use the same neutral ground as
	// unmapped cells. Another layer's bytes have a different meaning.
	if (society_map_view != view) return col;
	vec2 uv = hardship_uv(up);
	// The picture's pixels (about 20 km) would show as squares close up: the sharp lookup
	// wanders by up to a pixel with smooth noise, so edges between kinds follow wavy lines.
	vec2 texel = 1.0 / vec2(textureSize(society_map, 0));
	vec3 q = up * 320.0;
	vec2 warp = vec2(value_noise(q), value_noise(q + vec3(7.3, 1.9, 4.7))) - 0.5;
	vec4 px = texture(society_map, uv + warp * texel * 1.8);
	vec4 soft = texture(society_map_soft, uv);
	if (px.a < 0.5) return col;
	vec3 k = society_land.rgb;
	if (view == 0) {
		// Population: people per cell, log scale.
		if (soft.r > 0.01) k = society_ramp_at(soft.r);
	} else if (view == 1) {
		// Peoples: whose land; mixed land striped with the second people; borders darker.
		k = people_colour_of(px.g);
		if (px.b > 0.0) k = mix(k, people_colour_of(px.b), society_hatch(up, 0.5));
		k = mix(k * 0.78, k, 1.0 - px.r * 0.6);
	} else if (view == 2) {
		// Settlements: the place's rank, strongest on the place and fading over its reach.
		int rank = int(px.r * 255.0 + 0.5);
		if (rank > 0) k = mix(society_land.rgb, society_kinds[clamp(rank - 1, 0, 5)].rgb, 0.35 + 0.65 * soft.b);
	} else if (view == 3) {
		// Trade: goods carried through the cell; brighter the more, tinted by the good most carried.
		if (px.r > 0.0) {
			int good = clamp(int(px.g * 255.0 + 0.5) - 1, 0, 18);
			vec3 tint = society_kinds[clamp(good_kind_of[good], 0, 4)].rgb;
			k = mix(society_ramp_at(px.r), tint, 0.55);
			if (px.b > 0.5) k = mix(k, vec3(0.55, 0.80, 1.0), 0.25);
		}
	} else if (view == 4) {
		// Food: months ahead, red to teal; hunger hatched.
		k = society_ramp_at(soft.r);
		k = mix(k, vec3(0.55, 0.05, 0.05), society_hatch(up, 0.45) * smoothstep(0.05, 0.4, px.b));
	} else if (view == 5) {
		// Capabilities: how many a place uses.
		k = society_ramp_at(soft.r);
	} else if (view == 6) {
		// Beliefs: a people's strongest, stronger colour the more firmly held.
		int b = int(px.g * 255.0 + 0.5);
		if (b > 0) k = mix(society_land.rgb, society_kinds[clamp(b - 1, 0, 3)].rgb, 0.45 + 0.55 * px.r);
	} else if (view == 7) {
		// Speech: each family in the colour of its first people; dark lines where families meet.
		k = people_colour_of(px.g) * 0.9;
		k = mix(k, vec3(0.08), px.r * 0.7);
	} else if (view == 8) {
		// Conflict: war fronts hatched red, raids orange fading with the years, the threat of raids yellow.
		k = mix(k, society_kinds[2].rgb, px.b * 0.8);
		k = mix(k, society_kinds[1].rgb, soft.g);
		k = mix(k, society_kinds[0].rgb, px.r * (0.55 + 0.45 * society_hatch(up, 0.5)));
	} else if (view == 9) {
		// Crops and herds: where each wild ancestor grows, hatched in its colour (two kinds
		// alternate); a place's crop solid over its land, its herd striped over that.
		// R: the wild kinds 0 to 6; G: the crop + 1 (low four bits) and the wild fibres 7, 8 (bits 4, 5).
		int g8 = int(px.g * 255.0 + 0.5);
		int wild = int(px.r * 255.0 + 0.5) | ((g8 >> 4) << 7);
		int crop = g8 & 15;
		int herd = int(px.b * 255.0 + 0.5);
		if (wild > 0) {
			int first = -1;
			int second = -1;
			for (int b = 0; b < 9; b++) {
				if (((wild >> b) & 1) != 0) {
					if (first < 0) first = b;
					else if (second < 0) second = b;
				}
			}
			vec3 wk = society_kinds[first].rgb;
			if (second >= 0) wk = mix(wk, society_kinds[second].rgb, society_hatch(up * 1.3, 0.5));
			k = mix(col, wk, 0.30 + 0.45 * society_hatch(up, 0.35));
		}
		if (crop > 0) k = society_kinds[clamp(crop - 1, 0, 9)].rgb;
		if (herd > 0) k = mix(k, society_kinds[clamp(herd - 1, 0, 6)].rgb, crop > 0 ? 0.55 * society_hatch(up, 0.4) : 0.85);
	}
	return mix(col, k, land);
}

// The plates layer (Restless Ground): each plate its own muted colour,
// darker at sea, with streaks drifting the way it moves; the shaking ground
// warmer; the boundaries by kind; volcanoes and plumes as dots.
vec3 plate_colour(float land, vec3 up) {
	vec4 px = texture(plate_map, hardship_uv(up));
	int id = clamp(int(px.r * 255.0 + 0.5), 0, 23);
	int edge = int(px.g * 255.0 + 0.5);
	int mark = int(px.b * 255.0 + 0.5);
	float hue = fract(float(id) * 0.618034 + 0.12);
	vec3 base = clamp(abs(fract(vec3(hue) + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
	base = mix(vec3(0.45), base, 0.62);
	vec3 col = mix(base * 0.42, base * 0.92, land);
	vec3 v = cross(plate_spin[id].xyz, up) * plate_radius_km;  // mm a year
	float speed = length(v);
	if (speed > 1.0) {
		vec3 dir = v / speed;
		vec2 ph = flow_phases(10.0);
		float w = abs(1.0 - 2.0 * ph.x);
		vec3 p = up * 140.0;
		p -= dir * dot(p, dir) * 0.97;  // long streaks along the motion
		float shift = 0.25 + speed / 60.0;
		float a = value_noise(p - dir * shift * ph.x * 10.0);
		float b = value_noise(p - dir * shift * ph.y * 10.0 + vec3(5.2, 1.3, 7.7));
		col = mix(col, vec3(0.95, 0.96, 0.92), smoothstep(0.70, 0.92, mix(a, b, w)) * 0.3);
	}
	col = mix(col, vec3(0.86, 0.42, 0.20), px.a * 0.45);
	if (edge > 0) {
		vec3 e = vec3(0.55);                                       // 7: a quiet edge
		if (edge == 1) e = vec3(0.35, 0.85, 0.95);                 // a mid-ocean ridge
		else if (edge == 2) e = vec3(0.95, 0.85, 0.35);            // a rift
		else if (edge == 3 || edge == 4) e = vec3(0.92, 0.28, 0.55);  // plates diving
		else if (edge == 5) e = vec3(0.78, 0.48, 0.25);            // continents colliding
		else if (edge == 6) e = vec3(0.92, 0.92, 0.92);            // sliding past
		col = e;
	}
	if (mark == 1) col = vec3(0.45, 0.03, 0.02);
	else if (mark == 2) col = vec3(1.0, 0.62, 0.10);
	return col;
}

vec3 hardship_ripple(vec3 col, float land, vec3 up) {
	if (hardship_delta_amount <= 0.001) return col;
	float glow;
	bool worse;
	if (overlay == 7) {
		if (hardship_layer != hardship_delta_layer) return col;
		vec2 shift = texture(hardship_delta, hardship_uv(up)).rg;
		glow = smoothstep(0.015, 0.5, max(shift.r, shift.g));
		worse = shift.r >= shift.g;
	} else {
		// The regular globe lights the point of greatest change. Only the
		// dedicated survey samples a full geographical difference texture.
		float at = dot(up, hardship_pulse.xyz);
		glow = smoothstep(0.997, 0.9995, at);
		worse = hardship_pulse.w > 0.0;
	}
	vec3 tone = worse ? vec3(0.95, 0.33, 0.10) : vec3(0.11, 0.85, 0.82);
	return mix(col, tone, land * hardship_delta_amount * glow * 0.65);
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

// The ocean currents layer: the sea coloured by the heat its current brings
// (the climate's own transport: warm red-orange, cold blue), under the lines
// of the flow (flow_view.gd); land and ice dimmed.
vec3 currents_colour(float land, float ice, float heat) {
	float warmth = clamp(heat / 34.0, -1.0, 1.0);
	vec3 sea = mix(current_calm.rgb, warmth > 0.0 ? current_warm.rgb : current_cold.rgb, 0.85 * abs(warmth));
	sea = mix(sea, vec3(0.62, 0.66, 0.70), clamp(ice, 0.0, 1.0) * 0.8);
	return mix(sea, current_land.rgb, land);
}

// The overlay colour from a point's values. `land` is 1 on land, 0 at sea,
// and in between across an antialiased coastline. `biome` is the biome's
// colour (categories blend as colours, never as numbers). `air` is texture
// E: ash, haze, steam and the current's heat.
vec3 overlay_colour(float land, float elev, float temp, float precip, float ice, float wind_u, float annual_rain,
		vec3 biome, vec3 up, vec2 current, vec4 air) {
	vec3 col;
	if (overlay == 7) {
		return hardship_colour(land, up);
	} else if (overlay == 8) {
		return plate_colour(land, up);
	} else if (overlay == 9) {
		return knowledge_colour(land, up);
	} else if (overlay >= 10) {
		return society_colour(land, up);
	} else if (overlay == 6) {
		return currents_colour(land, ice, air.a);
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
		// A steaming sea (the simulation's steam, from its temperature): paler
		// under the mist the cloud shell draws above it.
		sea = mix(sea, vec3(0.74, 0.78, 0.80), air.b * 0.45 * (0.6 + 0.4 * value_noise(up * 30.0 + vec3(0.0, flow_time * 0.05, 0.0))));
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
	float ice = season_ice(a.a, d.a, up);
	vec3 col = overlay_colour(land, a.r, a.g, a.b, ice, b.g, c.b, biome_colour(b.r), up, d.gb, fetch_e(id));
	return overlay == 0 ? with_life(col, land, fetch_f(id), b.a, c.b, ice) : col;
}

// Sunlight on the ground, relative to Earth's at noon, through the clear air
// and the local ash and haze (red, green, blue). The sun's slant path makes
// the light dimmer and redder toward the terminator; haze whitens and dims
// it, ash darkens it (it absorbs). Part of the scattered light still
// reaches the ground as skylight (40% of the clear air's, 15% of the haze's,
// which scatters mostly forward and up), over at most three air masses.
const vec3 TAU_EARTH = vec3(0.131, 0.199, 0.354);
const vec3 INV_SUNLIGHT_EARTH = vec3(1.0795281, 1.1214158, 1.2178414);
const vec3 HAZE_SPECTRUM = vec3(0.86, 1.0, 1.17);
vec3 sunlight(float sun_h, float ash, float haze) {
	float m = min(1.0 / max(sun_h, 0.07), 14.0);
	float m3 = min(m, 3.0);
	vec3 aerosol = haze * HAZE_SPECTRUM + 0.35 * ash;
	float absorb = 0.65 * ash;
	vec3 direct = exp(-(tau_air + aerosol + absorb) * m);
	vec3 sky = (0.4 * (1.0 - exp(-tau_air * m3)) + 0.15 * (1.0 - exp(-aerosol * m3))) * exp(-absorb * m3);
	return (direct + sky) * INV_SUNLIGHT_EARTH;
}

// Lava across each erupting province: fissures glowing through dark, fresh
// basalt. Returns the glow to add (it shows by night) and, in w, how much
// fresh basalt darkens the ground.
vec4 lava_at(vec3 up) {
	vec4 out_l = vec4(0.0);
	for (int i = 0; i < lava_count; i++) {
		float ang = length(up - lava_sites[i].xyz);  // the chord: exact for small volcanoes too
		float lava_radius = lava_reach[i];
		float reach = 1.0 - smoothstep(lava_radius * 0.35, lava_radius, ang);
		if (reach <= 0.0) continue;
		float strength = lava_sites[i].w;
		// Fissures: a few long glowing rifts where coarse noise crosses its
		// middle, with lava pooled around the vents near the centre.
		vec3 p = (up - lava_sites[i].xyz) * (4.15 / lava_radius) + lava_sites[i].xyz * 86.0;
		float n = value_noise(p) * 0.7 + value_noise(p * 2.3) * 0.3;
		float d = abs(n - 0.5);
		float fissure = (1.0 - smoothstep(0.0, 0.045, d)) + 1.2 * (1.0 - smoothstep(0.0, 0.012, d));
		float pool = smoothstep(0.62, 0.8, value_noise(p * 1.6 + vec3(4.0))) * (1.0 - smoothstep(0.0, lava_radius * 0.6, ang));
		float flicker = 0.7 + 0.3 * value_noise(p * 2.5 + vec3(flow_time * 1.3));
		float hot = max(fissure, pool * 1.4);
		// Red at the edges, yellow-white where it is hottest.
		vec3 glow = mix(vec3(0.95, 0.22, 0.04), vec3(1.0, 0.82, 0.45), clamp(hot - 0.9, 0.0, 1.0));
		out_l.rgb += glow * hot * reach * strength * flicker * 1.8;
		out_l.w = max(out_l.w, reach * strength * 0.7);
	}
	return out_l;
}

// Molten rock spreading from the giant impact, crusting over in plates as
// `molten` falls: the glow, and in w how much of the ground it covers.
vec4 molten_at(vec3 up) {
	float far = length(up - molten_dir) * 0.5;
	float amount = clamp(molten * 1.7 - far * 0.7, 0.0, 1.0);
	if (amount <= 0.0) return vec4(0.0);
	// Slow swirls of melt, and crust in rafts on it that widen and join as it cools.
	vec3 q = up + 0.10 * (vec3(value_noise(up * 5.0), value_noise(up * 5.0 + 17.0), value_noise(up * 5.0 + 41.0)) - 0.5);
	float broad = value_noise(q * 7.0 + 3.0);
	float plates = broad * 0.45 + value_noise(q * 19.0) * 0.33 + value_noise(q * 53.0) * 0.22;
	float seam = 1.0 - smoothstep(0.0, 0.16, abs(plates - 0.5));   // the lines the rafts part along
	float near = exp(-far * far * 9.0);                             // hottest where it was struck
	float swell = smoothstep(0.30, 0.70, broad);
	float hot = clamp(seam * mix(0.25, 1.0, amount) + (0.35 * swell + 0.75 * near - 0.15) * amount * amount, 0.0, 1.0);
	vec3 glow = mix(vec3(0.10, 0.008, 0.002), vec3(0.62, 0.085, 0.010), smoothstep(0.0, 0.45, hot));
	glow = mix(glow, vec3(1.25, 0.42, 0.075), smoothstep(0.40, 1.0, hot));
	return vec4(glow * smoothstep(0.0, 0.6, amount), smoothstep(0.0, 0.25, amount));
}

// Lighting shared by both globes: relief from the surface normal (world
// space), the day-night terminator, the light through the air (True
// colour), and the brush ring. `air` is the local ash and haze.
vec3 lit(vec3 col, vec3 nw, vec3 up, vec2 air) {
	vec3 light = normalize(mix(map_light, sun_dir, day_night));
	float relief = clamp(1.0 + 2.2 * (dot(nw, light) - dot(up, light)), 0.55, 1.35);
	float sun_h = dot(up, sun_dir);
	float day = mix(1.0, smoothstep(-0.12, 0.10, sun_h), day_night);
	vec3 sun_light = vec3(1.0);
	if (overlay == 0) {
		// Under even lighting (day-night off) the light is the noon sun's.
		sun_light = sunlight(mix(1.0, max(sun_h, 0.0), day_night), air.x, air.y);
	}
	col *= mix(vec3(night_level), sun_light, day) * relief;
	// A band of dusk along the terminator, in True colour: warm, and deeper
	// red through haze (volcanic sunsets), dulled under ash.
	if (overlay == 0) {
		vec3 dusk = vec3(0.32, 0.14, 0.02) * (1.0 + 2.2 * air.y) * exp(-air.x);
		col += dusk * day_night * exp(-pow((sun_h + 0.02) / (0.045 + 0.03 * air.y), 2.0)) * 0.16;
	}
	// The night side keeps a faint blue, so its shapes still read.
	col += vec3(0.004, 0.007, 0.016) * (1.0 - day);
	if (cursor_angle > 0.0) {
		vec2 ring = cursor_ring(up);
		col = mix(col * (1.0 - 0.3 * ring.y), cursor_color, ring.x * 0.85);
	}
	if (shock_radius > 0.0) {
		// A thin bright leading edge with a soft glow trailing inside it.
		float ang = acos(clamp(dot(up, shock_dir), -1.0, 1.0));
		float ahead = ang - shock_radius;
		float edge = 1.0 - smoothstep(0.0, 0.004 + shock_radius * 0.04, abs(ahead));
		float trail = ahead < 0.0 ? exp(ahead / (0.25 * shock_radius + 1e-4)) * 0.45 : 0.0;
		col = mix(col, vec3(1.0, 0.92, 0.78), clamp(max(edge, trail), 0.0, 1.0) * shock_alpha);
	}
	for (int i = 0; i < mark_count; i++) {
		// Sprint 14: a thin line, a few km wide however big the ring (at least about a pixel and a
		// half), still at rest. A mark whose alpha is above 1 is the one in focus (the pointer is
		// in it, or a tool shows it): its line is the alpha less 1, and the ring is filled softly.
		float focus = step(1.0, mark_colors[i].a);
		float strength = mark_colors[i].a - focus;
		float ang = acos(clamp(dot(up, marks[i].xyz), -1.0, 1.0));
		float width = max(clamp(marks[i].w * 0.012, 0.0006, 0.0016), fwidth(ang) * 1.5);
		float ring = 1.0 - smoothstep(0.0, width, abs(ang - marks[i].w));
		float inside = (1.0 - smoothstep(marks[i].w * 0.85, marks[i].w, ang)) * 0.10 * focus;
		col = mix(col, mark_colors[i].rgb, clamp(max(ring * strength, inside * strength), 0.0, 1.0));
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
