// The game's own trees, bushes and grasses (assets/art/foliage, foliage.gdshader) close by in a scene of the
// age of life: the same leaf cards, in metres, coloured by the biome's palette. COLOR.r is the part (bark,
// two greens, blossom), g the shade it was painted with, b how it sways, a which picture its face shows.
// INSTANCE_CUSTOM.r is how high the middle of a round crown stands over the foot (metres), 0 for other shapes.
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque, diffuse_lambert_wrap;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform sampler2D leaves : filter_linear_mipmap_anisotropic, repeat_disable;
uniform sampler2D far_trees : filter_linear_mipmap, repeat_disable;
uniform vec3 bark : source_color = vec3(0.30, 0.22, 0.15);
uniform vec3 deep : source_color = vec3(0.20, 0.36, 0.14);
uniform vec3 light : source_color = vec3(0.31, 0.45, 0.17);
uniform vec3 bloom : source_color = vec3(0.80, 0.52, 0.07);
uniform vec3 turned : source_color = vec3(0.72, 0.36, 0.08);
uniform float autumn = 0.0;            // how much of it has turned
uniform float bare = 0.0;              // how much of it has fallen
uniform float dried = 0.0;
uniform float snow = 0.0;
uniform float gust = 1.0;
uniform float finer = 2.3;             // how many sprays a card is made of, one way

varying vec3 v_at;
varying vec3 v_n;
varying vec4 v_own;
varying float v_high;
varying vec3 v_rest;

void vertex() {
	v_own = INSTANCE_CUSTOM;
	v_rest = VERTEX;
	v_high = VERTEX.y;
	vec3 origin = (MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	float t = u_planet_time;
	float ph = v_own.g * 6.283;
	float blow = 0.55 + 0.45 * sin(t * 0.37 + dot(origin.xz, vec2(0.05, 0.03)));
	VERTEX.xz += COLOR.b * gust * blow * (vec2(sin(t * 0.9 + ph), cos(t * 0.71 + ph * 1.3)) * (0.05 + 0.010 * max(VERTEX.y, 0.0))
		+ 0.030 * vec2(sin(t * 3.7 + VERTEX.x * 2.1 + ph), cos(t * 4.3 + VERTEX.z * 2.3)));
	v_at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	v_n = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	int part = int(floor(COLOR.r * 15.0 + 0.5));
	vec4 leaf = vec4(0.62, 0.0, 0.0, 1.0);
	float wood = part == 0 || part == 3 ? 1.0 : 0.0;
	float shade = COLOR.g;
	if (COLOR.a > 0.75) {
		leaf = texture(leaves, UV);
		// The sprays of a broad leaf (a page of four by four pictures) are drawn for a tree seen whole. In a close
		// view each is made of smaller ones, laid over one another, with daylight between them.
		vec2 page = floor(UV * 4.0);
		int one = int(page.y) * 4 + int(page.x);
		if (one == 2 || one == 3 || one == 4 || one == 7 || one == 8 || one == 14) {
			vec2 at = (UV * 4.0 - page) * finer;
			vec2 wide = dFdx(UV) * finer;
			vec2 tall = dFdy(UV) * finer;
			vec4 over = textureGrad(leaves, (page + fract(at + vec2(0.31, 0.12))) * 0.25, wide, tall);
			vec4 back = textureGrad(leaves, (page + fract(at.yx * vec2(-1.0, 1.0) + vec2(0.68, 0.57))) * 0.25, wide, tall);
			vec4 small = over.a > 0.42 ? over : back * vec4(0.72, 1.0, 1.0, 1.0);
			leaf = vec4(small.rgb, min(leaf.a, small.a));
		}
	} else if (COLOR.a > 0.25) {
		leaf = texture(far_trees, UV);
		wood = leaf.b;
		shade *= leaf.r * 1.05;
		leaf = vec4(0.40 + 0.45 * leaf.r, leaf.g * 0.6, 0.0, leaf.a);
	}
	float lost = 0.0;
	float twig = 0.0;
	if (bare > 0.0 && wood < 0.5) {
		float drop = texture(cosmic, v_rest.xz * 0.21 + v_rest.y * 0.13 + v_own.g).g;
		lost = step(drop, bare * 1.05 - 0.02);
		// Where the leaves were, the twigs that bore them: thin lines that part and part again.
		vec2 w = UV * vec2(26.0, 16.0) + (texture(cosmic, UV * 1.1 + v_own.g).rg - 0.5) * 2.2;
		float line = min(abs(fract(w.x + 0.35 * w.y) - 0.5), abs(fract(w.x * 0.8 - 0.55 * w.y) - 0.5));
		twig = lost * (1.0 - smoothstep(0.030, 0.060, line)) * step(0.05, leaf.a) * step(0.25, COLOR.a);
		lost *= 1.0 - twig;
		wood = max(wood, twig);
	}
	ALPHA = leaf.a * (1.0 - lost);
	ALPHA_SCISSOR_THRESHOLD = 0.42;
	vec3 green = mix(deep, light, clamp(0.15 + 0.55 * leaf.r + (part == 2 ? 0.25 : 0.0) + 0.3 * (v_own.b - 0.5), 0.0, 1.0));
	float l = dot(green, vec3(0.27, 0.62, 0.11));
	green = mix(green, l * vec3(0.98, 1.06, 0.34), 0.55) * mix(vec3(0.80, 0.95, 0.85), vec3(1.22, 1.10, 0.72), v_own.b);
	vec3 col = green * (0.28 + 1.25 * leaf.r * leaf.r + 0.25 * leaf.r) * mix(0.86, 1.14, v_own.a);
	float goes = smoothstep(v_own.g * 0.6, v_own.g * 0.6 + 0.4, autumn);
	col = mix(col, turned * mix(vec3(0.8, 0.6, 0.5), vec3(1.25, 1.25, 0.9), v_own.b) * (0.25 + 0.95 * leaf.r), goes * 0.92);
	col = mix(col, vec3(0.44, 0.35, 0.19) * (0.25 + 0.9 * leaf.r), dried * mix(0.55, 1.0, v_own.g));
	col = mix(col, bloom * (0.35 + 0.75 * leaf.r), leaf.b * (1.0 - dried));
	if (wood > 0.0) {
		vec3 grain = texture(cosmic, vec2(atan(v_rest.z, v_rest.x) * 0.6, v_rest.y * 0.11)).rgb;
		col = mix(col, bark * mix(0.45, 1.25, grain.g) * (COLOR.a > 0.25 ? 0.5 + leaf.r : 1.0), wood);
	}
	vec3 n = normalize(v_n);
	if (wood < 0.5 && v_own.r > 0.0) {
		// A crown takes the light as one round thing, not card by card.
		vec3 out_of = v_rest - vec3(0.0, v_own.r, 0.0);
		n = normalize(mix(n, normalize(mat3(MODEL_MATRIX) * (out_of * vec3(1.0, 1.25, 1.0) + vec3(0.0, 0.55 * v_own.r, 0.0))), 0.72) + 0.7 * (leaf.r - 0.5) * vec3(sin(leaf.r * 40.0), 0.6, cos(leaf.r * 40.0)));
	}
	if (snow > 0.0) {
		float held = smoothstep(0.95 - snow, 1.35 - snow, n.y * 0.6 + 0.55 * leaf.r + 0.15);
		col = mix(col, vec3(0.78, 0.84, 0.92) * (0.6 + 0.5 * leaf.r), held * (wood > 0.5 ? 0.35 : 0.85));
	}
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = under_sea(col, v_at, n) * (0.48 + 0.60 * shade);
	AO = clamp((v_own.r > 0.0 ? 0.72 : 0.50) + 0.60 * shade, 0.0, 1.0);
	BACKLIGHT = wood > 0.5 ? vec3(0.0) : col * vec3(1.45, 1.35, 0.55) * (0.45 + 0.60 * leaf.g) * (0.35 + 0.65 * shade);
	ROUGHNESS = 0.78;
	SPECULAR = 0.08;
	FOG = veil(length(VERTEX), v_at, (INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz);
}
