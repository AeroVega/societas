// Where a district's fields lie (SimCore::sync_farm_layout): one rule for the ground that paints them
// (farmland.gdshaderinc) and for the trees that give way to them (scenery_common.gdshaderinc).
// All distances on the ground are in km. A district's record: [centre, reach of the district],
// [its main place, how far that place's fields reach, or 0 for herders on the move], [axis, flags],
// [lane, people], [other places, farthest reserve, the main place's crowded middle, reserves], [the side of
// the main place's grid or 0, its step], the reserves, the other places with how far their fields reach,
// then the grid: how far each of its points is from the main place's streets and plots.
const int FARM_HEAD = 6;
uniform sampler2D farm_layout : filter_nearest, repeat_disable;
global uniform float u_fields_shown;   // where the fields stand between the bounds they had and their new ones, 0..1

vec4 farm_record(int i) {
	return texelFetch(farm_layout, ivec2(i % 1024, i / 1024), 0);
}

int farm_index(int c) {
	vec4 lookup = farm_record(c / 4);
	int m = c % 4;
	return int(m == 0 ? lookup.x : (m == 1 ? lookup.y : (m == 2 ? lookup.z : lookup.w)));
}

// How far a place's fields reach, km: its two reaches, in tens of metres, share a number (packed_reach).
float farm_reach(float two) {
	float from = floor(two / 4096.0);
	return 0.01 * mix(from, two - 4096.0 * from, u_fields_shown);
}

// How far `up` lies from the nearest of the district's places, as a share of how far that place's
// fields reach: the people of a hamlet work the land round the hamlet.
float farm_hold(vec3 up, int slot, vec4 site, vec4 counts, float d, float radius) {
	if (site.w <= 0.0) return 0.0;
	float hold = d / farm_reach(site.w);
	int first = slot + FARM_HEAD + int(counts.w);
	for (int j = 0; j < int(counts.x); j++) {
		vec4 place = farm_record(first + j);
		hold = min(hold, length(up - place.xyz) * radius / farm_reach(place.w));
	}
	return hold;
}

float farm_grid(int first, int k) {
	vec4 four = farm_record(first + k / 4);
	int m = k % 4;
	return m == 0 ? four.x : (m == 1 ? four.y : (m == 2 ? four.z : four.w));
}

// How far `up` is from ground that is built on, km; below 0 on it. `delta` leads there from the main place.
float farm_built_gap(vec3 up, int slot, vec3 site, vec3 delta, vec4 counts, float radius) {
	float gap = 1.0;
	int count = int(counts.w);
	for (int j = 0; j < count; j++) {
		vec4 reserve = farm_record(slot + FARM_HEAD + j);
		gap = min(gap, length((up - reserve.xyz) * radius) - reserve.w);
	}
	vec4 grid = farm_record(slot + 5);
	int side = int(grid.x);
	if (side > 1) {
		vec3 north = normalize(vec3(0.0, 1.0, 0.0) - site * site.y);
		vec2 at = vec2(dot(delta, cross(north, site)), dot(delta, north)) / grid.y + 0.5 * float(side - 1);
		if (all(greaterThanEqual(at, vec2(0.0))) && all(lessThan(at, vec2(float(side - 1))))) {
			ivec2 i = ivec2(at);
			vec2 f = at - vec2(i);
			int first = slot + FARM_HEAD + count + int(counts.x);
			int k = i.y * side + i.x;
			gap = min(gap, mix(mix(farm_grid(first, k), farm_grid(first, k + 1), f.x),
				mix(farm_grid(first, k + side), farm_grid(first, k + side + 1), f.x), f.y));
		}
	}
	return gap;
}

// Round the fields the woods are already felled and the ground is rough grass: land this ready to be worked, and
// readier, has no trees. Where people spread, the wood draws back first and the plough follows.
const float FARM_CLEARED = -0.07;
const float FARM_WORKED = 0.06;

// How readily the ground is worked (x) and how far it is from the margins of the holding (y).
// `far` is the distance from the middle of the district as a share of its reach, `d` from the main place.
vec2 farm_tilth(bool roams, float hold, float far, float d, float reach, float worked, float slope,
		float pocket, float fold, float valley) {
	// The land worked reaches out along the good ground and stops short on the poor: no ring round the town.
	hold *= clamp(1.0 + 2.6 * (0.5 - valley) + 1.2 * (0.5 - pocket), 0.55, 1.90);
	far *= 1.0 + 1.4 * clamp(0.62 - 0.7 * valley - 0.3 * pocket, 0.0, 0.5);   // nor at the district's round border
	float suitability = 0.43 * pocket + 0.21 * fold + 0.44 * worked + 0.48 * valley - 0.04;
	suitability -= roams ? 0.40 * far + 0.49 * d / reach : 0.62 * hold * hold;
	suitability -= 0.32 * smoothstep(28.0, 95.0, slope);
	float edge = 1.0 - smoothstep(0.80 + 0.06 * valley, 0.93 + 0.07 * pocket, far);
	if (!roams) {
		suitability = max(suitability, 0.75 * (1.0 - smoothstep(0.16, 0.55, hold)));
		edge *= 1.0 - smoothstep(0.86 + 0.34 * valley, 1.15 + 0.4 * pocket, hold);
	}
	return vec2(suitability, edge);
}
