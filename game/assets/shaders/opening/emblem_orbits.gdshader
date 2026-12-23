// The emblem's three orbits, drawn by the light of the planet that runs along each one.
shader_type canvas_item;

#include "emblem_look.gdshaderinc"

uniform vec4 rings[3];       // middle, half width, half height, in the picture's points
uniform vec3 drawn;          // up to where each one is there: an angle, falling from the left horizon
uniform vec3 head;           // where its planet is
uniform vec3 speed;          // how fast it runs, 0 to 1

void fragment() {
	vec2 at = UV / TEXTURE_PIXEL_SIZE;
	int ring = 0;
	float nearest = 1e9;
	for (int i = 0; i < 3; i++) {
		float off = abs(length((at - rings[i].xy) / rings[i].zw) - 1.0) * rings[i].z;
		if (off < nearest) {
			nearest = off;
			ring = i;
		}
	}
	vec2 d = (at - rings[ring].xy) / rings[ring].zw;
	float angle = atan(-d.y, d.x);
	if (angle < -PI * 0.5) angle += TAU;
	vec4 c = deepened(texture(TEXTURE, UV));
	float shown = smoothstep(0.0, 0.05, angle - drawn[ring]);
	// The light it trails, going round with it.
	float behind = mod(angle - head[ring], TAU);
	float trail = exp(-behind * 3.2) * speed[ring];
	c.rgb += vec3(1.0, 0.70, 0.34) * (trail * (0.35 + c.g));
	c.a *= shown;
	COLOR = c;
}
