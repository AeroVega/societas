// The title's emblem, whole: the owner's picture unchanged, but for a slow gleam that passes over
// the metal now and then. How it is put together in the splash is in scripts/opening/emblem.gd.
shader_type canvas_item;

#include "emblem_look.gdshaderinc"

uniform float gleam = -1.0;       // where the passing light is, 0 to 1 across; outside, none

void fragment() {
	vec4 c = deepened(texture(TEXTURE, UV));
	float luma = dot(c.rgb, vec3(0.35, 0.5, 0.15));
	float band = (UV.x + UV.y * 0.35 - gleam * 1.6 + 0.12) / 0.07;
	float pass_by = exp(-band * band) * step(0.0, gleam) * step(gleam, 1.0);
	c.rgb += vec3(1.0, 0.72, 0.36) * (pass_by * 0.42 * smoothstep(0.08, 0.75, luma));
	COLOR = c;
}
