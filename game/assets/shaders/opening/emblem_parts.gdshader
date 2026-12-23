// The loose parts of the emblem while it is put together: leaves, wood, stones, tiles, letters.
// Every part is a piece of the emblem's own picture, cut out by emblem_ids.png. A vertex's
// colour carries which part it is (red, green), how hot (blue) and how far it has come (alpha).
shader_type canvas_item;

#include "emblem_look.gdshaderinc"

uniform sampler2D ids : filter_nearest, repeat_disable;

varying flat int part;
varying float heat;
varying float come;     // below 0 not there, above 1 there; between, its glowing edge

void vertex() {
	part = int(COLOR.r * 64.0 + 0.5) + 64 * int(COLOR.g * 64.0 + 0.5);
	heat = COLOR.b * 2.0;
	come = COLOR.a * 3.0 - 1.0;
}

float mine(ivec2 at) {
	vec4 t = texelFetch(ids, clamp(at, ivec2(0), textureSize(ids, 0) - 1), 0);
	return float(int(t.r * 255.0 + 0.5) + 256 * int(t.g * 255.0 + 0.5) == part);
}

void fragment() {
	vec2 p = UV * vec2(textureSize(ids, 0)) - 0.5;
	ivec2 i = ivec2(floor(p));
	vec2 f = fract(p);
	float on = mix(mix(mine(i), mine(i + ivec2(1, 0)), f.x), mix(mine(i + ivec2(0, 1)), mine(i + ivec2(1, 1)), f.x), f.y);
	vec4 c = deepened(texture(TEXTURE, UV));
	float edge = smoothstep(0.0, 0.25, come) * smoothstep(1.0, 0.45, come);
	c.rgb += vec3(1.0, 0.66, 0.28) * (edge * 0.9 + heat * (0.25 + 0.75 * c.g));
	// Twice the share of the part that lies here, so that two neighbours leave no seam.
	c.a *= min(on * 2.0, 1.0) * smoothstep(0.0, 0.3, come);
	COLOR = c;
}
