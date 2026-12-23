// One of the emblem's planets, rolling as it runs: the stipple of its ground turns, the light on
// it stays. At spin 0 it is the picture's own. What is under the edge of the hills is hidden.
shader_type canvas_item;

#include "emblem_look.gdshaderinc"

uniform vec2 middle;        // in the picture's points
uniform float radius;
uniform float spin = 0.0;
uniform float heat = 0.0;
uniform vec2 now;           // where it is, in the same points
uniform sampler2D ids : filter_linear, repeat_disable;

void fragment() {
	vec2 size = 1.0 / TEXTURE_PIXEL_SIZE;
	vec2 p = (UV - 0.5) * 2.0 * (radius + 2.0) / radius;
	float r = length(p);
	vec4 here = texture(TEXTURE, (middle + p * radius) / size);
	vec3 c = here.rgb;
	float inner = smoothstep(0.94, 0.80, r) * smoothstep(0.0, 0.05, abs(spin));
	if (inner > 0.0) {
		vec3 n = vec3(p, sqrt(max(1.0 - r * r, 0.0)));
		float a = spin;
		n.xz = mat2(vec2(cos(a), sin(a)), vec2(-sin(a), cos(a))) * n.xz;
		vec2 q = n.xy * 0.84;
		vec3 ground = textureLod(TEXTURE, (middle + q * radius) / size, 0.0).rgb;
		vec3 its_light = textureLod(TEXTURE, (middle + q * radius) / size, 3.0).rgb;
		vec3 light = textureLod(TEXTURE, (middle + p * radius) / size, 3.0).rgb;
		c = mix(c, light * clamp(ground / max(its_light, vec3(0.06)), 0.3, 1.9), inner);
	}
	c = deepened(vec4(c, 1.0)).rgb + vec3(1.0, 0.66, 0.30) * heat * (0.3 + 0.7 * c.g);
	COLOR = vec4(c, here.a * smoothstep(1.0 + 1.2 / radius, 1.0, r) * smoothstep(0.75, 0.25, texture(ids, (now + p * radius) / size).b));
}
