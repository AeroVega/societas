// The air over the land close up, shared by the pass that draws it (air.gdshader) and by the water
// that reflects it (planet_surface.gdshaderinc). Everything here works in the air frame: x and z
// along the ground (u_air_e, u_air_n), y up, kilometres, the camera at u_air_at. air_view.gd sets
// the globals each frame; the frame travels with the camera, so numbers stay small.
global uniform vec3 u_air_e;
global uniform vec3 u_air_n;
global uniform vec3 u_air_at;    // x, z: the camera's place over the cloud map (wind included); y: its height over the ground looked at
global uniform vec4 u_air_mood;  // cloud cover, storm, dust, mist: each 0..1; negative cover hides clouds even in storms
// The weather the player sent, or a drought: it has a place and an edge (air_view.gd).
global uniform vec4 u_air_area;  // its middle from the camera (km along u_air_e and u_air_n), its radius (km), how far it has come, 0..1
global uniform vec4 u_air_look;  // the cloud within it, the rain within it, rain of no cast's own, and nothing
global uniform float u_early_air;  // how much of the air before oxygen there is, 0..1 (Globe.set_early_air): 0 in play
global uniform float u_air_on;   // 0 from orbit and in the data overlays
global uniform sampler2D u_air_map : repeat_enable, filter_linear_mipmap;

const float AIR_MAP_KM = 34.0;   // the cloud map repeats over this distance
const float AIR_PUFF_KM = 15.0;
const float AIR_ACROSS_KM = 47.0;
const float AIR_COUNTRY_KM = 193.0;   // over which one country has more cloud than the next

vec3 air_dir(vec3 ws) {
	return vec3(dot(ws, u_air_e), dot(ws, cross(u_air_e, u_air_n)), dot(ws, u_air_n));
}

// The clouds stay over the head of someone near the ground, however far they step back; from higher up
// they lie below. Between the two the air is clear, so the view never has to pass through a cloud.
const float AIR_ABOVE_KM = 5.5;
float air_shadow_base() { return mix(1.75, 1.0, u_air_mood.y); }
float air_cloud_base() { return air_shadow_base() + (u_air_at.y < AIR_ABOVE_KM ? 0.9 * max(u_air_at.y, 0.0) : 0.0); }
float air_cloud_show() {
	return u_air_at.y < AIR_ABOVE_KM ? 1.0 - smoothstep(3.4, AIR_ABOVE_KM, u_air_at.y) : 0.62 * smoothstep(AIR_ABOVE_KM, 15.0, u_air_at.y);
}
float air_cloud_depth() { return mix(1.55, 3.6, u_air_mood.y); }

// How far a place of the cloud map lies within the weather area, 0..1. Its rim is ragged.
float air_area(vec2 km) {
	if (u_air_area.w <= 0.0) return 0.0;
	vec2 off = km - u_air_at.xz - u_air_area.xy;
	float rag = sin(km.x * 0.085 + 1.7 * sin(km.y * 0.052)) + 0.6 * sin(km.y * 0.143 + 2.1 * sin(km.x * 0.071));
	return u_air_area.w * (1.0 - smoothstep(0.66, 0.98, length(off) / u_air_area.z + 0.045 * rag));
}

// The storms where they lie, for the pass that has their picture (air.gdshader; air_field.gdshader).
#ifdef AIR_FIELD
const float AIR_RAIN_MM = 30.0;     // air_field.gdshader's
uniform sampler2D air_field : filter_linear, repeat_disable;
uniform vec4 field_at = vec4(0.0, 0.0, 200.0, 0.0);   // its middle (km from the camera), how far it reaches, how much it shows
uniform vec2 field_gain = vec2(1.0);                  // cloud and rain (the playtest layer switches)
uniform float field_fair = 0.4;                       // the land's own cover between storms
uniform float field_deck = 1.0;                       // how much of the storms' cloud is this pass's to draw (the rest is the shell's)
// AirView.rain_strength.
float air_rain_curve(float mm) { return pow(clamp(mm / 20.0, 0.0, 1.0), 0.6); }
// r: thick cloud, g: rain as it is drawn, a: how far the ordinary cloud is kept away. A cast's
// own area is drawn in its place (u_air_look.w).
vec4 air_storm(vec2 km) {
	if (field_at.w <= 0.0) return vec4(0.0);
	vec2 uv = (km - u_air_at.xz - field_at.xy) / field_at.z * 0.5 + 0.5;
	vec4 s = textureLod(air_field, uv, 0.0);
	s.g = air_rain_curve(s.g * AIR_RAIN_MM);
	s.rg *= field_gain;
	return s * field_at.w * (1.0 - u_air_look.w * air_area(km));
}
#else
vec4 air_storm(vec2 km) { return vec4(0.0); }
#endif

// How far the camera has risen over the rain clouds, 0..1.
float air_overhead() { return smoothstep(3.5, 6.5, u_air_at.y); }

// The cloud a place has to stand under, and the rain that falls there: showers with gaps between them.
float air_amount(vec2 km) {
	float own = u_air_mood.x;
#ifdef AIR_FIELD
	if (field_at.w > 0.0) {
		vec4 s = air_storm(km);
		own = mix(own, max(field_fair * (1.0 - s.a), s.r * field_deck * (1.0 - air_overhead())), field_at.w);
	}
#endif
	return mix(own, u_air_look.x, air_area(km));
}
float air_raining(vec2 km) { return max(max(u_air_look.z, u_air_look.y * air_area(km)), air_storm(km).g); }

bool air_has_clouds() {
	if (u_air_mood.x < 0.0) return false;
	if (u_air_mood.x > 0.01 || u_air_area.w > 0.0) return true;
#ifdef AIR_FIELD
	return field_at.w > 0.0;
#else
	return false;
#endif
}

// How much cloud stands over a place, 0..1, before the billows cut its edges.
float air_cover(vec2 km, float lod) {
	// From high up many repeats of the map are in view at once. Two readings of the banks at angles and
	// scales that never fall into step, and a wider one that gives one country more cloud than the next,
	// leave no lattice to see.
	float banks = textureLod(u_air_map, km / AIR_MAP_KM, lod).r;
	float across = textureLod(u_air_map, vec2(km.x * 0.79 - km.y * 0.61, km.x * 0.61 + km.y * 0.79) / AIR_ACROSS_KM, lod).r;
	float country = textureLod(u_air_map, vec2(km.x * 0.32 - km.y * 0.95, km.x * 0.95 + km.y * 0.32) / AIR_COUNTRY_KM, lod).r;
	float puffs = textureLod(u_air_map, km / AIR_PUFF_KM + 0.37, lod).b;
	return 0.5 + (banks + across - 1.0) * 0.50 + (country - 0.5) * 0.30 + (puffs - 0.5) * 0.30;
}

// The share of the sun the clouds let through to a point of the air frame.
float air_sunlit(vec3 p, vec3 sun) {
	float base = air_shadow_base();
	if (p.y > base + 0.5 || !air_has_clouds()) return 1.0;
	vec2 q = p.xz + sun.xz * ((base + 0.3 - p.y) / max(sun.y, 0.12));
	float c = air_cover(q, 0.0);
	float amount = air_amount(q) * 0.78;
	return 1.0 - smoothstep(0.95 - amount, 1.10 - amount, c);
}

// Rings where drops strike standing water: xy bends its normal, z is how bright a ring's crest is.
// `m` is metres on the ground.
vec3 air_rings(vec2 m, float t) {
	vec3 sum = vec3(0.0);
	for (int k = 0; k < 2; k++) {
		vec2 q = m * (k == 0 ? 0.9 : 1.7) + float(k) * 17.3;
		vec2 id = floor(q);
		float h = fract(sin(dot(id, vec2(12.9898, 78.233)) + float(k) * 3.1) * 43758.5453);
		float beat = t * (0.9 + 0.5 * h) + h * 37.0;
		float h2 = fract(sin(dot(id, vec2(39.346, 11.135)) + floor(beat) * 1.37) * 24634.6345);
		float age = fract(beat);
		vec2 off = fract(q) - 0.5 - 0.22 * vec2(h2 - 0.5, fract(h2 * 7.31) - 0.5);
		float d = length(off);
		float crest = exp(-pow((d - age * 0.34) / 0.045, 2.0)) * (1.0 - age) * smoothstep(0.0, 0.08, age);
		sum += vec3(off / max(d, 1e-3) * crest, crest);
	}
	return sum;
}

// The sun's colour through the air at a height (the sine of its elevation).
vec3 air_sun(float h) {
	return exp(-vec3(0.030, 0.105, 0.265) / (max(h, 0.0) + 0.07)) * smoothstep(-0.07, 0.06, h) * mix(vec3(1.0), vec3(0.98, 0.80, 0.52), u_early_air);
}

// The sky behind the clouds. `d` looks up from the ground (y up), `s` is toward the sun.
vec3 air_sky(vec3 d, vec3 s, vec3 tint) {
	float e = clamp(d.y, 0.0, 1.0);
	float mu = dot(d, s);
	float side = mu * 0.5 + 0.5;
	float low = 1.0 - smoothstep(0.05, 0.62, s.y);
	float day = smoothstep(-0.16, 0.12, s.y);
	vec3 zenith = vec3(0.013, 0.050, 0.150) * tint;
	vec3 horizon = vec3(0.070, 0.130, 0.220) * mix(vec3(1.0), tint, 0.5);
	zenith = mix(zenith, vec3(0.180, 0.098, 0.044), u_early_air);
	horizon = mix(horizon, vec3(0.360, 0.220, 0.105), u_early_air);
	vec3 glow = mix(mix(vec3(0.098, 0.145, 0.225), vec3(0.260, 0.160, 0.085), u_early_air), vec3(0.62, 0.310, 0.105), smoothstep(0.45, 0.97, side));
	horizon = mix(horizon, glow, low * (0.08 + 0.80 * side * side * side * side * side));
	vec3 col = mix(zenith, horizon, exp(-e * mix(4.2, 5.6, side)));
	// Light scattered forward by haze round the sun.
	float m = max(mu, 0.0);
	vec3 sun = air_sun(s.y);
	col += sun * (0.050 * pow(m, 12.0) + 0.30 * pow(m, 70.0) + 3.0 * pow(m, 1200.0));
	vec3 night = vec3(0.0055, 0.0105, 0.0230) + vec3(0.016, 0.029, 0.044) * exp(-e * 4.0);
	col = mix(night, col, day);
	// A storm takes the colour out of the air; dust fills it with its own.
	vec3 slate = vec3(0.050, 0.061, 0.071) * (0.46 + 1.5 * exp(-e * 8.0)) * day + night;   // the light left under the storm's edge
	col = mix(col, slate, u_air_mood.y * 0.92);
	vec3 dusty = vec3(0.335, 0.175, 0.090) * (0.35 + 0.85 * side * side) * day;
	return mix(col, dusty, u_air_mood.z * (0.30 + 0.62 * exp(-e * 3.6)));
}

// What still or gently moving water shows: the sky and the undersides of its clouds.
vec3 air_reflected(vec3 d, vec3 s, vec3 from, float lod) {
	d = normalize(vec3(d.x, max(d.y, 0.035), d.z));
	vec3 col = air_sky(d, s, vec3(1.0)) * (1.0 - 0.45 * u_air_mood.y);
	if (u_air_mood.x < 0.0) return col;
	float reach = (air_cloud_base() + 0.4 - min(from.y, 1.0)) / (d.y + 0.03);
	vec2 q = from.xz + d.xz * reach;
	float c = air_cover(q, lod);
	float cover = smoothstep(0.92 - u_air_mood.x * 0.78, 1.12 - u_air_mood.x * 0.78, c);
	float toward = air_cover(q + s.xz * 0.9, lod);   // brighter where the cloud thins toward the sun
	float lit = clamp(0.40 + 1.7 * (c - toward), 0.0, 1.0);
	vec3 cloud = mix(vec3(0.060, 0.092, 0.150), vec3(0.34, 0.36, 0.39), lit) * mix(1.0, 0.36, u_air_mood.y) * smoothstep(-0.12, 0.15, s.y);
	cloud += air_sun(s.y) * 0.30 * lit * pow(max(dot(d, s), 0.0), 8.0);
	return mix(col, cloud, cover * exp(-reach / 42.0));
}

// What the moon and the stars let one see of a surface at night. An eye used to the dark tells little between
// pale things: chalk and ripe fields are lifted less than dark woods, or they would shine out of the land.
vec3 air_moonlight(vec3 col, float facing_up) {
	float grey = dot(col, vec3(0.3, 0.59, 0.11));
	return mix(vec3(grey), col, 0.28) * (1.42 / (1.0 + 3.2 * grey)) * vec3(0.205, 0.285, 0.440) * (0.45 + 0.55 * clamp(facing_up, 0.0, 1.0)) * u_air_on;
}
