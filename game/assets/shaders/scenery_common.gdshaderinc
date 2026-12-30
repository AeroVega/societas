// What the scenery's two shaders share: the models' (scenery.gdshader) and the plants' (foliage.gdshader).
// Needs globe_common.gdshaderinc first.

float hash11(float p) {
	p = fract(p * 0.1031);
	p *= p + 33.33;
	p *= p + p;
	return fract(p);
}

// INSTANCE_CUSTOM.w's flags (scenery_view.gd, places_view.gd).
const int INHABITED = 1;
const int LEAN = 2;
const int HUNGRY = 4;
const int BURNED = 8;
const int ABANDONED = 16;
const int CLEARABLE = 32;
const int BOB = 64;
const int SWAY = 128;
const int DECIDUOUS = 256;
const int SPIN = 512;         // a mill's wheel or sails turning (civic_meshes.gd)
const int SMOKE = 1024;       // a lit kiln's puffs rising
const int FOOD = 2048;
const int LANTERN = 4096;   // tested under kind == 3 only (A Living Town's lanterns)
const int WALK = 8192;      // tested under kind == 6 only (the opening's provisioning trips)
const int HEARTH = 16384;   // tested under kind == 6 only; its own bit, not LANTERN's
const int STYLED = 262144;  // the seed's integer part is a people id: its wall, roof, trim and accent colours (kinds 1 and 3)
const int BUFF_RED = 65536;  // kind 3 rock slots: desert rock, red-buff
const int BUFF_PALE = 131072; // paler buff
const int RUIN = 32768;     // tested under kind == 3 only (the bit PURPLE uses under kind 7): a ruin's model, the age fraction its progress
const int PURPLE = 32768;   // tested under kind == 7 only: lupin spikes and heather bloom (the paint slot) turn purple

// Trees give way to the fields the ground paints (farmland.gdshaderinc), by the same rule
// without the strip pattern. Only the instance's own district is asked.
#include "farm_layout.gdshaderinc"
uniform sampler2D terrain_noise_tex : hint_default_white, filter_linear_mipmap, repeat_enable;

float field_noise_2d(vec2 q, float s) {
	return textureLod(terrain_noise_tex, q * 0.18 + vec2(s * 0.37, s * 0.71), 0.0).r;
}

bool in_painted_field(vec3 up, int c) {
	if (c < 0 || textureSize(farm_layout, 0).x < 2) return false;
	int index = farm_index(c);
	if (index == 0) return false;
	float radius = radius_m * 0.001;
	vec4 district = farm_record(index);
	float distance_km = length(up - district.xyz) * radius;
	float reach = district.w;
	if (distance_km >= reach) return false;
	float herds = fetch_herds(c);
	float worked = max(fetch_g(c).g, herds);
	if (worked <= 0.0) return false;
	vec4 site = farm_record(index + 1);
	if (site.w <= 0.0 && herds <= 0.0) return false;   // as farmland.gdshaderinc
	vec3 delta = (up - site.xyz) * radius;
	float d = length(delta);
	float hold = farm_hold(up, index, site, farm_record(index + 4), d, radius);
	if (hold > 1.6) return false;
	vec4 axis = farm_record(index + 2);
	vec2 q = vec2(dot(delta, axis.xyz), dot(delta, cross(site.xyz, axis.xyz)));
	float seed = float(c % 997) * 0.083;
	float pocket = field_noise_2d(q * 0.39, seed);
	float fold = field_noise_2d(q * 1.08, seed + 4.2);
	float valley = field_noise_2d(q * vec2(0.145, 0.32), seed + 9.1);
	vec2 tilth = farm_tilth(site.w <= 0.0, hold, distance_km / reach, d, reach, worked, 0.0, pocket, fold, valley);
	return tilth.x >= mix(FARM_CLEARED, FARM_WORKED, 0.35) && tilth.y > 0.05;
}

// Keep the narrow line from the eye to a visited camp clear of foreground
// crowns. Work in surface directions so tall trees on slopes count too.
global uniform vec4 u_visit_site;
bool in_visit_path(vec3 up, vec3 eye) {
	if (u_visit_site.w <= 0.0) return false;
	vec3 to_eye = normalize(eye) - u_visit_site.xyz;
	vec3 offset = up - u_visit_site.xyz;
	float t = clamp(dot(offset, to_eye) / max(dot(to_eye, to_eye), 1e-15), 0.0, 1.0);
	return length(offset - to_eye * t) < u_visit_site.w;
}

// Whether the core's fields or many people have cleared this tree away.
bool tree_cleared(vec3 up, int cell, float seed) {
	float g_raw = texelFetch(data_g, texel(cell), 0).g;
	float fields = g_raw < 0.755 ? g_raw / 0.75 : 0.0;
	float herds = g_raw >= 0.755 ? clamp((g_raw - 0.76) / 0.24, 0.0, 1.0) : 0.0;
	float population = culture_tex_on > 0.0 ? fetch_h(cell).b : 0.0;
	if (fields > 0.004 || population > 0.62) {
		if (seed < woodland_clearance(fields, population, working_land(up))) return true;
	}
	// A few hedgerow trees stay on a field's margins; none stand in the crop.
	return (fields > 0.0 || herds > 0.0) && fract(seed * 13.7) > 0.03 && in_painted_field(up, cell);
}

// Each broadleaf turns red, orange or gold, and a few turn late or hold their green.
vec3 autumn_leaf(float season, float seed, bool light_leaf, float vary, out float amount) {
	float autumn = smoothstep(2.2, 2.8, season) * (1.0 - smoothstep(3.6, 3.95, season));
	float pick = hash11(seed * 71.0 + 1.3);
	float late = hash11(seed * 29.0 + 5.1);
	vec3 gold = vec3(0.93, 0.68, 0.14);
	vec3 orange = vec3(0.92, 0.40, 0.08);
	vec3 red = vec3(0.78, 0.15, 0.09);
	vec3 turned = pick < 0.34 ? red : (pick < 0.68 ? orange : gold);
	amount = clamp(autumn * 1.4 - 0.4 * late, 0.0, 1.0) * (late > 0.92 ? 0.3 : 1.0);
	return turned * (light_leaf ? 1.12 : 0.94) * mix(0.9, 1.1, vary);
}
