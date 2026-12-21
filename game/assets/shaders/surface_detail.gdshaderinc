// Close-range surface detail for the ground (region_body.gdshaderinc) and the
// models (scenery.gdshader): twenty seamless materials built in Blender by
// game/assets/art/src/surface_textures.py and stacked in two texture arrays
// (game/assets/textures, bound by Globe._bind_procedural_textures).
//
//   surface_albedo  RGB the material's colour over its own mean, halved, so
//                   0.5 leaves the game's colour as it is; A height 0..1.
//   surface_normal  RG tangent normal, B ambient occlusion over its mean,
//                   halved like the colour; A roughness.
//
// The detail only modulates what the game already paints: the biome, season,
// people and state still decide the colour, and far off the mipmaps average
// each layer to its mean, so the view from orbit is unchanged. Nothing here is
// drawn past the pixel size where it would show (SD_FADE), so its cost stays
// with the close views. u_surface_detail (GraphicsQuality "surface_detail")
// turns it off.
uniform sampler2DArray surface_albedo : filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2DArray surface_normal : filter_linear_mipmap_anisotropic, repeat_enable;
global uniform float u_surface_detail;

// The layers, in surface_textures.LAYERS order.
const int SD_GRASS = 0;
const int SD_DRY_GRASS = 1;
const int SD_SOIL = 2;
const int SD_SAND = 3;
const int SD_ROCK = 4;
const int SD_GRAVEL = 5;
const int SD_MUD = 6;
const int SD_SNOW = 7;
const int SD_LITTER = 8;
const int SD_MOSS = 9;
const int SD_BARK = 10;
const int SD_FOLIAGE = 11;
const int SD_WOOD = 12;
const int SD_THATCH = 13;
const int SD_PLASTER = 14;
const int SD_CLOTH = 15;
const int SD_STONE = 16;
const int SD_CLAY = 17;
const int SD_METAL = 18;
const int SD_WEAVE = 19;

// Each layer's tile in metres (surface_layers.json). Every period divides the
// terrain's 4096 m coordinate wrap (sim_core.cpp build_terrain_tile_arrays).
const float SD_PERIOD[20] = {
	2.0, 2.0, 2.0, 2.0, 4.0, 1.0, 4.0, 4.0, 2.0, 2.0,
	1.0, 1.0, 1.0, 1.0, 2.0, 0.5, 1.0, 1.0, 1.0, 0.5
};
// How much of each layer's colour (x) and relief (y) shows: 1 is as baked.
const vec2 SD_STRENGTH[20] = {
	vec2(1.0, 1.0), vec2(1.0, 1.0), vec2(1.0, 1.0), vec2(1.4, 1.6), vec2(1.1, 1.6),
	vec2(0.9, 1.0), vec2(1.0, 1.4), vec2(2.0, 1.6), vec2(0.7, 1.0), vec2(0.9, 1.0),
	vec2(0.8, 1.0), vec2(0.9, 0.9), vec2(0.9, 1.6), vec2(1.0, 0.8), vec2(1.5, 3.0),
	vec2(1.3, 1.2), vec2(1.1, 2.0), vec2(1.5, 2.0), vec2(2.0, 3.0), vec2(0.9, 1.2)
};

struct SurfaceDetail {
	vec3 tint;     // multiplies the colour; 1 on average
	vec2 slope;    // tangent-space normal x, y
	float height;  // 0..1
	float ao;
	float rough;
};

// Sampled with explicit gradients (`gx`, `gy`: the uv's change across a pixel), so
// the callers may branch on distance without breaking the mipmaps.
SurfaceDetail sd_fetch(vec2 uv, vec2 gx, vec2 gy, int layer) {
	vec3 p = vec3(uv, float(layer));
	vec4 a = textureGrad(surface_albedo, p, gx, gy);
	vec4 b = textureGrad(surface_normal, p, gx, gy);
	vec2 s = SD_STRENGTH[layer];
	SurfaceDetail d;
	d.tint = mix(vec3(1.0), a.rgb * 2.0, s.x);
	d.height = a.a;
	d.slope = (b.rg * 2.0 - 1.0) * s.y;
	d.ao = b.b * 2.0;
	d.rough = b.a;
	return d;
}

SurfaceDetail sd_mix(SurfaceDetail a, SurfaceDetail b, float t) {
	a.tint = mix(a.tint, b.tint, t);
	a.slope = mix(a.slope, b.slope, t);
	a.height = mix(a.height, b.height, t);
	a.ao = mix(a.ao, b.ao, t);
	a.rough = mix(a.rough, b.rough, t);
	return a;
}

SurfaceDetail sd_add(SurfaceDetail a, SurfaceDetail d, float w) {
	a.tint += d.tint * w;
	a.slope += d.slope * w;
	a.height += d.height * w;
	a.ao += d.ao * w;
	a.rough += d.rough * w;
	return a;
}

// How much detail a pixel `px_m` metres across can show. The camera stops about
// 115 m from what it looks at (CameraRig.MIN_DIST), where a pixel covers 5 to
// 20 cm of ground, so the detail stays to almost a metre a pixel.
float sd_fade(float px_m) {
	return (1.0 - smoothstep(0.3, 0.9, px_m)) * u_surface_detail;
}

// The same for a model, whose tiles are smaller: gone by the time a house is a few pixels wide.
float sd_fade_model(float px_m) {
	return (1.0 - smoothstep(0.12, 0.35, px_m)) * u_surface_detail;
}

// One layer at two scales: its own tile, for ground a few metres off, and the
// same tile turned and four times larger, whose blades, clods and pebbles are
// a few pixels across from the closest zoom. Up close the larger one stays a
// little, so the small tile does not repeat visibly across a field.
// `gx`, `gy`: metres per pixel; `px` their larger length.
SurfaceDetail sd_layer(vec2 metres, vec2 gx, vec2 gy, float px, int layer) {
	float big = 0.25 / SD_PERIOD[layer];
	SurfaceDetail d = sd_fetch(vec2(metres.y, -metres.x) * big + 0.37, vec2(gx.y, -gx.x) * big,
		vec2(gy.y, -gy.x) * big, layer);
	float near = 1.0 - smoothstep(0.006, 0.03, px * 2.0 / SD_PERIOD[layer]);
	if (near > 0.0) {
		float small = 1.0 / SD_PERIOD[layer];
		SurfaceDetail e = sd_fetch(metres * small, gx * small, gy * small, layer);
		// The near tile keeps only its fine grain (its colour over its own
		// 8 x 8 texel mip): patches a tile wide would repeat as a lattice.
		// The large sample carries the patches.
		vec3 coarse = textureLod(surface_albedo, vec3(metres * small, float(layer)), 6.0).rgb;
		vec3 grain = e.tint / max(mix(vec3(1.0), coarse * 2.0, SD_STRENGTH[layer].x), vec3(0.3));
		vec3 tint = d.tint * mix(vec3(1.0), grain * (0.92 + 0.16 * d.height), 0.7 * near);
		d = sd_mix(d, e, 0.7 * near);
		d.tint = tint;
	}
	return d;
}

// --- The ground --------------------------------------------------------------------------
// Ten ground layers by weight (w0: grass, dry grass, soil, sand; w1: rock,
// gravel, mud, snow; w2: litter, moss). The two heaviest are drawn, meeting
// along the taller of their reliefs rather than in a soft fade.
float sd_weight(vec4 w0, vec4 w1, vec2 w2, int i) {
	return i < 4 ? w0[i] : (i < 8 ? w1[i - 4] : w2[i - 8]);
}

SurfaceDetail ground_detail(vec2 metres, vec2 gx, vec2 gy, vec4 w0, vec4 w1, vec2 w2) {
	float px = max(length(gx), length(gy));
	int first = 0;
	int second = 0;
	float wf = -1.0;
	float ws = -1.0;
	for (int i = 0; i < 10; i++) {
		float w = sd_weight(w0, w1, w2, i);
		if (w > wf) {
			second = first;
			ws = wf;
			first = i;
			wf = w;
		} else if (w > ws) {
			second = i;
			ws = w;
		}
	}
	SurfaceDetail a = sd_layer(metres, gx, gy, px, first);
	float share = max(ws, 0.0) / max(wf + max(ws, 0.0), 1e-4);
	if (share < 0.04) return a;
	SurfaceDetail b = sd_layer(metres, gx, gy, px, second);
	// Height blend: the higher surface (plus its share) shows, in a narrow band where they meet.
	float ha = a.height + (1.0 - share) * 1.2;
	float hb = b.height + share * 1.2;
	float top = max(ha, hb) - 0.22;
	float ka = max(ha - top, 0.0);
	float kb = max(hb - top, 0.0);
	return sd_mix(a, b, kb / max(ka + kb, 1e-4));
}

// A tangent-space slope laid on a view-space normal, the frame taken from the
// screen-space derivatives of the view-space position (`dp1`, `dp2`) and of
// the texture's metres (`duv1`, `duv2`): no stored tangents.
vec3 sd_perturb_view(vec3 n_view, vec3 dp1, vec3 dp2, vec2 duv1, vec2 duv2, vec2 slope) {
	vec3 dp2perp = cross(dp2, n_view);
	vec3 dp1perp = cross(n_view, dp1);
	vec3 t = dp2perp * duv1.x + dp1perp * duv2.x;
	vec3 b = dp2perp * duv1.y + dp1perp * duv2.y;
	float inv = inversesqrt(max(max(dot(t, t), dot(b, b)), 1e-30));
	return normalize(n_view + (t * slope.x + b * slope.y) * inv);
}

// --- The models --------------------------------------------------------------------------
// Which layer a model's face shows, from its fixed material (Built From Every
// Age, scenery.gdshader MAT_*) or else its palette slot (SceneryPalette) and
// the kind of scenery; -1 for none (glass, glaze, lacquer, ice, openings).
const int SD_MAT_LAYER[32] = {
	-1, SD_PLASTER, SD_THATCH, SD_CLOTH, SD_CLAY, SD_PLASTER, SD_STONE, SD_WOOD,
	-1, SD_METAL, -1, SD_METAL, SD_METAL, SD_STONE, SD_PLASTER, SD_STONE,
	SD_CLAY, SD_GRASS, SD_STONE, SD_WEAVE, -1, -1, SD_STONE, SD_STONE,
	SD_ROCK, SD_METAL, -1, SD_CLOTH, SD_METAL, -1, SD_WOOD, SD_BARK
};
// Slots: bark, leaf, leaf2, stone, rock, timber, thatch, daub, soil, crop, grain, rope, cloth, char, moss, paint.
const int SD_SLOT_LAYER[16] = {
	SD_BARK, SD_FOLIAGE, SD_FOLIAGE, SD_STONE, SD_ROCK, SD_WOOD, SD_THATCH, SD_PLASTER,
	SD_SOIL, SD_GRASS, SD_THATCH, SD_WEAVE, SD_CLOTH, -1, SD_MOSS, SD_PLASTER
};

int model_layer(int slot, int mat, int kind) {
	if (kind == 6) return -1;   // the opening's figures and hearths: too small to carry it
	if (mat > 0) return SD_MAT_LAYER[mat];
	if (kind == 2) return (slot == 3 || slot == 4) ? SD_GRAVEL : SD_SOIL;   // tracks and kerbs
	if (kind == 1 && slot == 4) return SD_STONE;   // slate and stone roofs
	return SD_SLOT_LAYER[clamp(slot, 0, 15)];
}

// Projected along the model's own axes (metres), blended by its normal (`n`,
// model space); `dpx`, `dpy` are the position's change across a pixel. Each
// projection's slope is laid along the two axes its coordinates follow, so a
// bump leans the right way on every face. Grain that runs up and down (bark,
// thatch) is taken from the sides only, so it follows a trunk and runs down a
// roof's slope.
SurfaceDetail model_detail(vec3 pos, vec3 dpx, vec3 dpy, vec3 n, int layer, out vec3 n_out) {
	vec3 bw = pow(abs(n), vec3(6.0));
	if (layer == SD_BARK || layer == SD_THATCH) {
		bw.y *= 0.02;
	}
	bw = mix(vec3(0.0), bw, step(vec3(0.02), bw / max(dot(bw, vec3(1.0)), 1e-5)));
	bw /= max(dot(bw, vec3(1.0)), 1e-5);
	float inv_p = 1.0 / SD_PERIOD[layer];
	vec3 p = pos * inv_p;
	vec3 gx = dpx * inv_p;
	vec3 gy = dpy * inv_p;
	SurfaceDetail acc;
	acc.tint = vec3(0.0);
	acc.slope = vec2(0.0);
	acc.height = 0.0;
	acc.ao = 0.0;
	acc.rough = 0.0;
	vec3 bend = vec3(0.0);
	if (bw.x > 0.0) {
		SurfaceDetail d = sd_fetch(p.zy, gx.zy, gy.zy, layer);
		bend += vec3(0.0, d.slope.y, d.slope.x) * bw.x;
		acc = sd_add(acc, d, bw.x);
	}
	if (bw.y > 0.0) {
		SurfaceDetail d = sd_fetch(p.xz, gx.xz, gy.xz, layer);
		bend += vec3(d.slope.x, 0.0, d.slope.y) * bw.y;
		acc = sd_add(acc, d, bw.y);
	}
	if (bw.z > 0.0) {
		SurfaceDetail d = sd_fetch(p.xy, gx.xy, gy.xy, layer);
		bend += vec3(d.slope.x, d.slope.y, 0.0) * bw.z;
		acc = sd_add(acc, d, bw.z);
	}
	n_out = normalize(n + bend);
	return acc;
}
