// The molten planet. The same surface twice: on the body that grows in the film (a ball of its
// own, lumpy while it is small), and laid over the real globe's tiles once the planet the player
// asked for is there, where the lava lies in the real basins and leaves the real land first.
// render_mode and GLOBE are set by the two files that include this.
#include "res://assets/shaders/opening/primordial.gdshaderinc"
uniform float lava_time = 0.0;
uniform float melt = 1.0;        // 1 an ocean of magma, 0 dark crust
uniform vec4 strikes[6];         // where something struck (in the planet's frame), and how wide
uniform vec4 strike_heat[6];     // x: how hot now, y: how far its wave has run (radians), z: the wave's strength
uniform mat3 planet_basis = mat3(1.0);  // the planet's frame in the world

varying vec3 v_dir;
varying vec3 v_world;
varying float v_low;             // 1 the deepest basins, 0 the heights

#ifdef GLOBE
uniform sampler2D data_a : filter_nearest, repeat_disable;
uniform sampler2D data_lake : filter_nearest, repeat_disable;
uniform float lake_on = 0.0;
uniform int tex_width = 2048;
uniform float ocean_level = 0.0;
uniform float radius_m = 6371000.0;
uniform float exaggeration = 30.0;
uniform float lift = 0.0006;
uniform float bare = 0.0;        // 0 all covered, 1 the planet's own surface everywhere
#else
uniform float body_radius = 1.0;
uniform float lumps = 0.0;       // how far from round
#endif

vec3 three(vec3 d, float k, float slide) {
	vec3 w = pow(abs(d), vec3(5.0));
	w /= w.x + w.y + w.z;
	return texture(cosmic, d.yz * k + slide).rgb * w.x + texture(cosmic, d.zx * k + 0.31 - slide).rgb * w.y + texture(cosmic, d.xy * k + 0.67 + slide).rgb * w.z;
}

#ifndef GLOBE
float shape_at(vec3 d) {
	vec3 w = pow(abs(d), vec3(5.0));
	w /= w.x + w.y + w.z;
	float broad = textureLod(cosmic, d.yz * 0.16, 4.0).r * w.x + textureLod(cosmic, d.zx * 0.16 + 0.31, 4.0).r * w.y + textureLod(cosmic, d.xy * 0.16 + 0.67, 4.0).r * w.z;
	float fine = textureLod(cosmic, d.yz * 0.55, 3.0).g * w.x + textureLod(cosmic, d.zx * 0.55 + 0.31, 3.0).g * w.y + textureLod(cosmic, d.xy * 0.55 + 0.67, 3.0).g * w.z;
	return 1.0 + lumps * ((broad - 0.5) * 0.85 + (fine - 0.5) * 0.24) - 0.004 * (1.0 - melt) * fine;
}
#endif

void vertex() {
	vec3 d = normalize(VERTEX);
	v_dir = d;
#ifdef GLOBE
	int id = int(CUSTOM0.x + 0.5);
	float elev = texelFetch(data_a, ivec2(id % tex_width, id / tex_width), 0).r;
	// A lake stands above its bed (globe_body.gdshaderinc): the magma has to lie over it too.
	vec4 lake = lake_on > 0.0 ? texelFetch(data_lake, ivec2(id % tex_width, id / tex_width), 0) : vec4(0.0);
	float top = lake.a > 0.5 ? max(elev, lake.r) : elev;
	VERTEX = d * (1.0 + lift + exaggeration * max(top, ocean_level) / radius_m);
	NORMAL = d;
	v_low = clamp(0.5 - (elev - ocean_level) / 7000.0, 0.0, 1.0);
#else
	vec3 t = normalize(cross(d, abs(d.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
	vec3 b = cross(d, t);
	float e = 0.02;
	vec3 p0 = d * shape_at(d);
	vec3 dt = normalize(d + t * e), db = normalize(d + b * e);
	NORMAL = normalize(cross(db * shape_at(db) - p0, dt * shape_at(dt) - p0));
	NORMAL *= sign(dot(NORMAL, d));
	VERTEX = p0 * body_radius;
	v_low = 0.5;
#endif
	v_world = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	vec3 d = normalize(v_dir);
	vec3 n = normalize((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz);
	vec3 v = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
	float flow = lava_time * 0.0016;
	vec3 stir = three(d, 0.22, flow);
	vec3 a = three(d + 0.05 * (stir - 0.5), 0.34, flow * 0.7);
	vec3 f = three(d + 0.03 * (a - 0.5), 1.25, -flow);
	// Plates of crust with seams between them; the hotter it is, the wider the seams.
	float seam = pow(a.g, 3.0) * 0.75 + pow(f.g, 4.0) * 0.45;
	float bulk = stir.r * 0.6 + a.r * 0.4;
	float hot = melt * (0.42 + 0.55 * bulk + 0.35 * (v_low - 0.5)) + seam * (0.35 + 1.05 * melt) * smoothstep(0.0, 0.25, melt) + (melt - 0.75) * 0.8;
	for (int i = 0; i < 6; ++i) {
		if (strike_heat[i].x <= 0.0 && strike_heat[i].z <= 0.0) continue;
		float away = acos(clamp(dot(d, strikes[i].xyz), -1.0, 1.0));
		float ragged = away * (0.82 + 0.36 * a.r);
		hot += strike_heat[i].x * exp(-pow(ragged / strikes[i].w, 2.0)) * (0.75 + 0.5 * f.g);
		float wave = (away - strike_heat[i].y) / 0.10;
		hot += strike_heat[i].z * exp(-wave * wave) * (0.5 + 0.8 * a.g);
	}
	// A sea of magma still has its darker skins: heat past a point only spreads, it does not whiten.
	hot = hot < 0.6 ? hot : 0.6 + (1.0 - exp(-(hot - 0.6) * 0.8)) * (0.02 + 1.05 * seam * seam + 0.52 * smoothstep(0.35, 0.9, bulk));
	float crust = 1.0 - smoothstep(0.30, 0.85, hot);
	vec3 rock = mix(vec3(0.030, 0.024, 0.022), vec3(0.085, 0.064, 0.052), f.r * 0.6 + a.b * 0.25);
	vec3 bent = normalize(n + (f - 0.5) * 0.30 * crust);
	float ndl = max(dot(bent, normalize(star_pos - v_world)), 0.0);
	vec3 c = rock * (STAR_LIGHT * ndl * 3.0 + DUST_LIGHT * 0.03 + HEAT_LIGHT * 0.30 * melt) * crust;
	c += rock * (point_light(flash_a, v_world, n) + point_light(flash_b, v_world, n));
	float face = clamp(dot(n, v), 0.0, 1.0);
	c += heat_colour(hot * 1.08) * mix(0.62, 1.0, face);
	// Hot vapour stands over the edge.
	c += HEAT_LIGHT * pow(1.0 - face, 3.0) * (0.55 * melt + 0.1 * smoothstep(0.0, 0.3, melt));
	ALBEDO = c;
#ifdef GLOBE
	// The heights come clear first, the basins last; the line between them still glows.
	float order = 0.70 * v_low + 0.20 * bulk + 0.16 * f.r;
	float left = order - (bare * 1.45 - 0.22);
	ALPHA = smoothstep(0.0, 0.07, left);
	ALBEDO += heat_colour(0.9) * smoothstep(0.09, 0.03, left) * smoothstep(0.0, 0.03, left) * smoothstep(0.75, 0.45, bare) * (0.15 + 1.2 * seam);
#endif
}
