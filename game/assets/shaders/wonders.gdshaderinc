// The ground of the legendary biomes (sim/wonders.h), from orbit to the grass blades. Where each lies comes
// as a small map laid flat about its heart (SimCore.wonder_maps, wonders_view.gd); the plants that stand on it
// read the same map. Nothing here runs on a planet, or a pixel, without one.
//
// Needs globe_common.gdshaderinc, planet_surface.gdshaderinc and terrain_relief.gdshaderinc; with WONDER_NEAR
// also land_paint.gdshaderinc.

const int WONDERS = 3;
uniform int wonder_count = 0;
uniform vec4 wonder_heart[WONDERS];   // its heart, and the sine of the angle out to the map's edge
uniform vec4 wonder_east[WONDERS];    // the way the map's u runs, and its kind (wonders::Kind)
uniform vec4 wonder_state[WONDERS];   // how deep the season's water stands, 0 to 1
uniform sampler2DArray wonder_map : filter_linear, repeat_disable;

// (its kind, how fully it holds the place, the season's water); kind -1 for none.
vec3 wonder_here(vec3 up) {
	for (int i = 0; i < wonder_count; ++i) {
		vec3 heart = wonder_heart[i].xyz;
		if (dot(up, heart) <= 0.0) continue;
		vec3 east = wonder_east[i].xyz;
		vec2 q = vec2(dot(up, east), dot(up, cross(heart, east))) / wonder_heart[i].w;
		if (max(abs(q.x), abs(q.y)) >= 1.0) continue;
		float hold = textureLod(wonder_map, vec3(q * 0.5 + 0.5, float(i)), 0.0).r;
		if (hold > 0.004) return vec3(wonder_east[i].w, hold, wonder_state[i].x);
	}
	return vec3(-1.0, 0.0, 0.0);
}

struct WonderLook {
	vec3 colour;
	vec3 normal_ws;
	float rough;
	float spec;
	vec3 emit;    // light it gives back: the sky in the brine
};

// `gm`: metres over the ground, wrapped at 4096 (0 on the globe), `px` metres a pixel, `grade` rise over run,
// `wood` how much of the painted canopy shows, `on` how much of the pixel is open land.
void paint_wonder(vec3 up, vec3 view_ws, vec2 gm, float px, float grade, float wood, float ice, vec4 air, float on, inout WonderLook o) {
	if (wonder_count == 0 || on <= 0.001) return;
	vec3 w = wonder_here(up);
	if (w.x < 0.0) return;
	vec3 km = up * radius_m * 0.001;
	float ragged = soft_value(km / 8.7 + 3.0) * smoothstep(2600.0, 1100.0, px) + 0.8 * soft_value(km / 2.6 + 3.0) * smoothstep(700.0, 260.0, px) + 0.6 * soft_value(km / 0.8 + 9.0) * smoothstep(800.0, 200.0, px);
	float held = clamp(w.y + 0.55 * ragged * (1.0 - w.y) * smoothstep(0.0, 0.25, w.y), 0.0, 1.0) * on;
	float lum = dot(o.colour, vec3(0.30, 0.59, 0.11));
	vec3 n8 = vec3(0.5), n32 = vec3(0.5), n128 = vec3(0.5), n512 = vec3(0.5);
	vec3 n2k = vec3(0.5);      // (each scale leaves before a pixel can miss its waves, or its tile be seen to repeat)
	if (px < 800.0) n2k += 0.5 * smoothstep(800.0, 300.0, px) * vec3(soft_value(km / 1.3), soft_value(km / 1.3 + 7.0), soft_value(km / 1.3 + 15.0));
#ifdef WONDER_NEAR
	float lod = log2(max(px, 1e-4) * 256.0);
	n2k = mix(paint_noise_lod(gm + 210.0, 2048.0, lod - 11.0), n2k, smoothstep(4.0, 16.0, px));
	if (px < 200.0) n512 = 0.5 + 0.5 * smoothstep(200.0, 70.0, px) * vec3(soft_value(km / 0.33 + 2.0), soft_value(km / 0.33 + 9.0), soft_value(km / 0.33 + 17.0));
	if (px < 8.0) n512 = mix(paint_noise_lod(gm + 70.0, 512.0, lod - 9.0), n512, smoothstep(2.0, 8.0, px));
	if (px < 14.0) n128 = mix(paint_noise_lod(gm + 11.0, 128.0, lod - 7.0), vec3(0.5), smoothstep(5.0, 14.0, px));
	if (px < 12.0) n32 = mix(paint_noise_lod(gm + 5.0, 32.0, lod - 5.0), vec3(0.5), smoothstep(4.0, 12.0, px));
	if (px < 3.0) n8 = mix(paint_noise_lod(gm + 2.0, 8.0, lod - 3.0), vec3(0.5), smoothstep(1.0, 3.0, px));
#endif
	if (int(w.x + 0.5) == 0) {
		// Glasswood. From above, a pale wood that gives the sky back and flashes under the sun; beneath it, grey
		// sand and mint-green moss in the shade, sown with splinters.
		held *= 1.0 - smoothstep(0.45, 0.95, grade);
		if (held <= 0.0) return;
		float stand = soft_value(km / 7.0 + 21.0);
		// (the leaves' own colours, as many as there are kinds of tree: sea green, slate blue, and rose where they are old)
		vec3 crown = mix(vec3(0.040, 0.108, 0.128), vec3(0.092, 0.190, 0.200), clamp(0.5 + 0.9 * stand + 0.9 * (n2k.g - 0.5), 0.0, 1.0));
		crown = mix(crown, vec3(0.092, 0.098, 0.180), 0.55 * smoothstep(-0.10, 0.50, 0.5 * soft_value(km / 3.1 + 5.0) + 1.2 * (n128.b - 0.5) + 0.7 * (n512.b - 0.5)));
		crown = mix(crown, vec3(0.185, 0.128, 0.140), 0.42 * smoothstep(0.10, 0.60, 0.4 * soft_value(km / 5.3 + 47.0) + 1.3 * (n128.r - 0.5) + 0.8 * (n512.g - 0.5)));
		crown *= clamp(lum / 0.055, 0.70, 1.20) * mix(0.62, 1.38, n512.r) * mix(0.66, 1.34, n128.g) * mix(0.75, 1.25, n32.g);
		crown = mix(crown, vec3(0.125, 0.135, 0.105), 0.55 * smoothstep(0.60, 0.74, 0.6 * n512.g + 0.4 * n2k.b));   // glades
		vec3 moss = mix(vec3(0.030, 0.066, 0.054), vec3(0.066, 0.118, 0.086), n8.r);
		vec3 sand = mix(vec3(0.090, 0.104, 0.100), vec3(0.168, 0.182, 0.176), 0.6 * n8.g + 0.4 * n32.b);
		vec3 ground = mix(sand, moss, smoothstep(0.26, 0.70, 0.30 * n32.r + 0.30 * n8.b + 0.22 * n128.b + 0.18 * n512.g));
		float above = smoothstep(1.4, 7.0, px);
		vec3 look = mix(ground, crown, above);
		float shine = 0.0;
#ifdef WONDER_NEAR
		for (int size = 0; size < 2; ++size) {      // splinters and whole fallen panes, each lying its own way
			float per_m = size == 0 ? 3.2 : 0.71;
			if (px * per_m > 0.36) continue;
			vec2 q = gm * per_m + float(size) * 17.0;
			vec2 id = floor(q);
			vec2 h = fract(sin(vec2(dot(id, vec2(127.1, 311.7)), dot(id, vec2(269.5, 183.3)))) * 43758.5453);
			vec2 off = fract(q) - 0.5 - 0.5 * (h - 0.5);
			float turn = h.x * 6.283;
			vec2 lie = vec2(off.x * cos(turn) + off.y * sin(turn), off.y * cos(turn) - off.x * sin(turn));
			float shard = step(0.55, h.y) * smoothstep(0.02, -0.01, max(abs(lie.x) - 0.26, abs(lie.y) - 0.07 * (1.0 - abs(lie.x) / 0.3))) * smoothstep(0.36, 0.14, px * per_m);
			look = mix(look, mix(vec3(0.150, 0.270, 0.270), vec3(0.340, 0.420, 0.400), h.x), shard * 0.8);
			shine = max(shine, shard);
		}
#endif
		look = mix(look, o.colour, 0.75 * smoothstep(0.25, 0.7, ice));
		o.colour = mix(o.colour, look, held);
		float glass = held * mix(0.35, 1.0, above) * (1.0 - smoothstep(0.25, 0.7, ice));
		o.rough = mix(o.rough, mix(0.62, 0.40, above), glass);
		o.spec = mix(o.spec, mix(0.20, 0.55, above), glass);
		o.rough = mix(o.rough, 0.18, shine * held);
		o.spec = mix(o.spec, 0.7, shine * held);
		return;
	}
	if (int(w.x + 0.5) == 8) {
		// Mirror Basin: salt laid level by water that comes each year and goes again. In its season a finger's
		// depth of brine stands on it, too thin for waves, and the land has a sky under it.
		// (from high up slopes are drawn steeper than they are)
		float lie = grade / (sqrt(max(1.0 - grade * grade, 0.01)) * max(exaggeration, 1.0));
		float level = 1.0 - smoothstep(0.010, 0.040, lie + 0.006 * (n512.g - 0.5));
		float floor_on = smoothstep(0.30, 0.62, held * mix(0.55, 1.0, level) + 0.16 * (n2k.r - 0.5) + 0.06 * (n512.b - 0.5)) * smoothstep(0.0, 0.2, level);
		if (floor_on <= 0.0) return;
		float heart = smoothstep(0.45, 0.95, held);
		vec3 salt = mix(vec3(0.395, 0.375, 0.350), vec3(0.560, 0.555, 0.545), clamp(heart + 0.5 * (n128.r - 0.5), 0.0, 1.0));
		// Old shores ring it: rose where salt-loving life blooms in the brine, ochre where the dust stops.
		float ring = heart + 0.22 * soft_value(km / 4.0 + 31.0) + 0.10 * (n2k.b - 0.5);
		salt = mix(salt, vec3(0.470, 0.245, 0.215), 0.62 * smoothstep(0.20, 0.42, ring) * (1.0 - smoothstep(0.50, 0.78, ring)));
		salt = mix(salt, vec3(0.330, 0.245, 0.150), 0.65 * (1.0 - smoothstep(0.08, 0.30, ring)));
		float ridge = 0.0;
#ifdef WONDER_NEAR
		if (px < 2.2) {
			vec2 plate = mud_plates(gm / 16.0 + 0.35 * (n32.rg - 0.5));
			ridge = (1.0 - smoothstep(0.015, 0.075 + px * 0.06, plate.x)) * (1.0 - smoothstep(0.7, 2.2, px));
			salt *= 0.95 + 0.09 * plate.y;
			salt = mix(salt, vec3(0.640, 0.640, 0.630), 0.8 * ridge);
		}
#endif
		salt *= mix(0.94, 1.05, n32.b);
		// The film: it gathers in the lowest of what is nearly level, and the ridges stand out of it last.
		float deep = 1.10 * w.z - 0.16 - 0.24 * soft_value(km / 9.4 + 13.0) - 0.30 * (n512.r - 0.5) - 0.22 * (n2k.g - 0.5) - 0.10 * (n128.b - 0.5) - 0.42 * (1.0 - heart) - 0.30 * ridge;
		// Brine this strong is still water when every lake round it is ice.
		float open_water = level * (1.0 - smoothstep(0.90, 1.0, ice));
		float film = smoothstep(0.0, 0.07, deep) * open_water;
		vec3 look = salt * mix(1.0, 0.72, smoothstep(-0.10, 0.02, deep) * open_water);   // damp before it is wet
		vec3 nw = normalize(mix(o.normal_ws, up, 0.92 * level));
		if (film > 0.0) {
			vec3 d = reflect(-view_ws, up);
			d = normalize(d + up * max(0.02 - dot(d, up), 0.0));
			vec3 sky = sample_ocean_sky(d, up, sun_dir, air.x, air.y);
			// (as light, not as a colour the sun shines on: that is what makes it a mirror)
			float given = film * mix(0.26, 0.96, pow(1.0 - clamp(dot(view_ws, up), 0.0, 1.0), 1.5));
			vec3 brine = salt * mix(vec3(0.62, 0.70, 0.72), vec3(0.34, 0.47, 0.50), smoothstep(0.25, 0.95, deep));
			look = mix(look, brine, film) * (1.0 - given);
			o.emit += sky * given * floor_on;
			nw = normalize(mix(nw, up, film));
		}
		o.colour = mix(o.colour, look, floor_on);
		o.normal_ws = normalize(mix(o.normal_ws, nw, floor_on));
		o.rough = mix(o.rough, mix(0.66, 0.10, film * smoothstep(400.0, 40.0, px)), floor_on);
		o.spec = mix(o.spec, mix(0.24, 0.20, film), floor_on);
	}
}
