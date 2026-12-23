// The title's emblem coming to light: the land and the tree first, then the orbits drawn round
// from the left, then the name, letter by letter, behind a bright edge. At reveal 1 it is the
// owner's picture unchanged, but for a slow gleam that passes over the metal now and then.
shader_type canvas_item;

uniform float reveal : hint_range(0.0, 1.0) = 1.0;
uniform float gleam = -1.0;       // where the passing light is, 0 to 1 across; outside, none
const float NAME = 0.845;         // the name begins here, from the top

float order(vec2 uv) {
	if (uv.y > NAME) return 0.60 + 0.28 * uv.x;
	vec2 c = (uv - vec2(0.49, 0.72)) * vec2(1.0, 0.836);
	float sweep = clamp(atan(-c.y, c.x) / PI, -0.2, 1.0);          // 1 at the left, 0 at the right
	float sky = 0.16 + 0.46 * (1.0 - sweep);
	float land = 0.02 + 0.55 * length(c * vec2(0.55, 1.0));
	return mix(land, sky, smoothstep(0.22, 0.50, length(c)));
}

void fragment() {
	vec4 c = texture(TEXTURE, UV);
	float left = reveal * 1.14 - order(UV);
	float shown = smoothstep(0.0, 0.13, left);
	float edge = smoothstep(0.0, 0.03, left) * smoothstep(0.22, 0.04, left) * step(reveal, 0.999);
	float luma = dot(c.rgb, vec3(0.35, 0.5, 0.15));
	float band = (UV.x + UV.y * 0.35 - gleam * 1.6 + 0.12) / 0.07;
	float pass_by = exp(-band * band) * step(0.0, gleam) * step(gleam, 1.0);
	c.rgb += vec3(1.0, 0.72, 0.36) * (edge * 0.75 + pass_by * 0.42 * smoothstep(0.25, 0.85, luma));
	c.a *= shown;
	COLOR = c * COLOR;
}
