// What volcanoes, impacts and the player's own hand left on the ground
// (Reimagine Part One): lava, the bright rock impacts threw out, and paler or
// darker ground, one value a cell in data_marks (SimCore.marks_image); and the
// small shapes of the land (craters, cones, valleys), which the globe reads
// from relief_chart (SimCore.relief_chart) above the height where streamed
// terrain takes over. Included by globe_common.

uniform sampler2D data_marks : filter_nearest, repeat_disable;  // lava, how fresh, ejecta, ground tone (128: natural)
uniform float marks_on = 0.0;
uniform sampler2DArray relief_chart : filter_linear, repeat_disable;  // a cube-sphere face a layer, metres
uniform float relief_chart_on = 0.0;
const float CHART_SIDE = 1024.0;  // SimCore::kChart, with kChartRim texels past each edge
const float CHART_RIM = 2.0;

// One cell's marks: lava, freshness and ejecta 0 to 1, the ground's tone -1 to 1.
vec4 fetch_marks(int id) {
	if (marks_on <= 0.0) return vec4(0.0);
	vec4 m = texelFetch(data_marks, texel(id), 0);
	return vec4(m.r, m.g, m.b, (m.a * 255.0 - 128.0) / 127.0);
}

float chart_m(vec3 up) {
	int face;
	vec2 uv;
	dir_to_core_cube(up, face, uv);
	vec2 at = ((uv + 1.0) * 0.5 * (CHART_SIDE - 2.0 * CHART_RIM) + CHART_RIM) / CHART_SIDE;
	return textureLod(relief_chart, vec3(at, float(face)), 0.0).r;
}

// The small relief at a point: its slope east and north (m per km) and its height (m).
vec3 chart_relief(vec3 up, vec3 east, vec3 north) {
	if (relief_chart_on <= 0.0) return vec3(0.0);
	float step_km = 8.0;
	float a = step_km * 1000.0 / radius_m;
	float e = chart_m(normalize(up + east * a)) - chart_m(normalize(up - east * a));
	float n = chart_m(normalize(up + north * a)) - chart_m(normalize(up - north * a));
	return vec3(vec2(e, n) / (2.0 * step_km), chart_m(up));
}

// A cell's share turned into an edge that wanders: 0 and 1 stay as they are.
float ragged_share(float share, float wander, float soft) {
	float t = share + wander * 6.0 * share * (1.0 - share);
	return smoothstep(0.42 - soft, 0.42 + soft, t);
}

// Paints the marks over the ground. `plants` is how much of it growth hides,
// `km` the camera's distance.
void paint_marks(vec3 up, float land, vec4 made, float plants, float ice, float km,
		inout vec3 col, inout float rough, inout float spec, inout vec3 emit) {
	if (marks_on <= 0.0 || land <= 0.0 || made.x + made.z + abs(made.w) < 0.004) return;
	float r_km = radius_m * 0.001;
	float broad = value_noise(up * (r_km / 70.0)) - 0.5;
	float mid = value_noise(up * (r_km / 19.0) + 3.7) - 0.5;
	float near = 1.0 - smoothstep(700.0, 1800.0, km);
	float fine = near > 0.0 ? (value_noise(up * (r_km / 3.1) + 9.1) - 0.5) * near : 0.0;
	float close = km < 220.0 ? value_noise(up * (r_km / 0.42) + 1.3) - 0.5 : 0.0;
	float wander = 0.75 * broad + 0.62 * mid + 0.5 * fine + 0.25 * close;
	float show = land * (1.0 - smoothstep(0.25, 0.8, ice));

	// The ground's own tone, as the player set it.
	float tone = made.w * (0.86 + 0.5 * mid);
	vec3 pale = mix(col, vec3(0.74, 0.69, 0.60), 0.78);
	vec3 dark = col * vec3(0.30, 0.27, 0.26);
	col = mix(col, tone > 0.0 ? pale : dark, clamp(abs(tone), 0.0, 1.0) * show * (1.0 - 0.8 * plants));

	// Rock an impact broke and threw: pale, and patchy where it thins out.
	float thrown = clamp(made.z * (1.0 + 1.5 * mid + 1.1 * fine + 0.5 * broad), 0.0, 1.0);
	vec3 rubble = vec3(0.56, 0.51, 0.45) * (0.88 + 0.55 * (mid + fine + close));
	col = mix(col, rubble, thrown * 0.80 * show * (1.0 - 0.85 * plants));

	// Lava: near black when it has just cooled, rust-brown as it weathers.
	float lava = ragged_share(made.x, wander, 0.16);
	if (lava > 0.002) {
		float fresh = clamp(made.y / max(made.x, 0.02), 0.0, 1.0);
		float lobes = 1.0 - abs(2.0 * fract(1.6 * (broad + 0.8 * mid + 0.55 * fine) + 0.5) - 1.0);
		vec3 young = mix(vec3(0.022, 0.021, 0.023), vec3(0.070, 0.066, 0.066), lobes);
		vec3 old = mix(vec3(0.070, 0.046, 0.035), vec3(0.150, 0.092, 0.062), lobes);
		vec3 rock = mix(old, young, smoothstep(0.05, 0.75, fresh)) * (1.0 + 0.7 * close + 0.4 * fine);
		// Weathered lava grows the richest soil there is: plants hide it, once there are any.
		float cover = lava * show * mix(1.0 - 0.9 * plants, 1.0, fresh);
		col = mix(col, rock, cover * 0.94);
		rough = mix(rough, mix(0.94, 0.62, fresh), cover);
		spec = mix(spec, mix(0.08, 0.30, fresh), cover);
	}
}
