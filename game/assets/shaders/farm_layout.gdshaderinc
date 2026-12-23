// Where a district's fields lie (SimCore::sync_farm_layout): one rule for the ground that paints them
// (farmland.gdshaderinc) and for the trees that give way to them (scenery_common.gdshaderinc).
// All distances on the ground are in km. A district's record: [centre, reach of the district],
// [its main place, how far that place's fields reach, or 0 for a people that roams], [axis, flags],
// [lane, people], [other places, farthest reserve, the main place's crowded middle, reserves], the reserves, then the other places
// with how far their fields reach.
uniform sampler2D farm_layout : filter_nearest, repeat_disable;

vec4 farm_record(int i) {
	return texelFetch(farm_layout, ivec2(i % 1024, i / 1024), 0);
}

int farm_index(int c) {
	vec4 lookup = farm_record(c / 4);
	int m = c % 4;
	return int(m == 0 ? lookup.x : (m == 1 ? lookup.y : (m == 2 ? lookup.z : lookup.w)));
}

// How far `up` lies from the nearest of the district's places, as a share of how far that place's
// fields reach: the people of a hamlet work the land round the hamlet.
float farm_hold(vec3 up, int slot, vec4 site, vec4 counts, float d, float radius) {
	if (site.w <= 0.0) return 0.0;
	float hold = d / site.w;
	int first = slot + 5 + int(counts.w);
	for (int j = 0; j < int(counts.x); j++) {
		vec4 place = farm_record(first + j);
		hold = min(hold, length(up - place.xyz) * radius / place.w);
	}
	return hold;
}

// How readily the ground is worked (x) and how far it is from the margins of the holding (y).
// `far` is the distance from the middle of the district as a share of its reach, `d` from the main place.
vec2 farm_tilth(bool roams, float hold, float far, float d, float reach, float worked, float slope,
		float pocket, float fold, float valley) {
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
