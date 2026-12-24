// What drifts through a close view, drawn from the clock alone: bubbles that rise (kind 0), motes that hang
// and glint (1), flakes of rust sinking (2), hot smoke from a vent (3), midges in the sun (4).
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform int kind = 0;
uniform float share = 1.0;           // how many of them show
uniform vec3 room = vec3(6.0, 4.0, 6.0);
uniform vec3 middle = vec3(0.0);
uniform float large = 0.02;
uniform vec3 colour : source_color = vec3(0.8, 0.95, 1.0);

varying vec4 v_own;
varying float v_life;
varying float v_away;
varying float v_heat;

void vertex() {
	vec4 own = INSTANCE_CUSTOM;
	v_own = own;
	float t = u_planet_time;
	vec3 at;
	v_heat = 0.0;
	float s = large * (0.35 + 1.3 * own.a * own.a);
	if (kind == 0) {
		// Out of the living mats in strings: many share a root.
		float root = floor(own.r * 24.0);
		vec2 from = vec2(fract(sin(root * 12.9898) * 43758.5453), fract(sin(root * 78.233) * 43758.5453)) - 0.5;
		float life = fract(own.g + t * (0.10 + 0.05 * own.a) );
		at = vec3(from.x * room.x, life * room.y, from.y * room.z);
		at.xz += (vec2(own.b, own.a) - 0.5) * 0.25 + vec2(sin(t * 3.1 + own.g * 40.0 + life * 14.0), cos(t * 2.7 + own.b * 40.0 + life * 11.0)) * (0.02 + 0.05 * life);
		s *= 0.6 + 0.9 * life;
		v_life = smoothstep(0.0, 0.03, life) * smoothstep(1.0, 0.94, life);
	} else if (kind == 3) {
		float life = fract(own.g + t * 0.16);
		float up = pow(life, 0.8);
		at = vec3((own.r - 0.5) * 0.10, up * room.y, (own.b - 0.5) * 0.10);
		float turn = own.a * 6.283 + life * 3.0;
		at.xz += vec2(cos(turn), sin(turn)) * (0.05 + 0.65 * up) * room.x * 0.30 + vec2(0.55, 0.12) * up * up * room.x * 0.5;
		s = large * (0.22 + 2.5 * up) * (0.7 + 0.6 * own.a);
		v_life = smoothstep(0.0, 0.05, life) * pow(1.0 - life, 1.4);
		v_heat = exp(-life * 9.0);
	} else {
		float fall = kind == 2 ? -0.10 : (kind == 4 ? 0.0 : -0.012);
		vec3 q = own.rgb + vec3(0.006, fall / room.y, 0.004) * t;
		at = (fract(q) - vec3(0.5, 0.0, 0.5)) * room;
		at += 0.10 * vec3(sin(t * 0.7 + own.a * 40.0), sin(t * 0.5 + own.r * 40.0) * 0.6, cos(t * 0.6 + own.g * 40.0)) * (kind == 4 ? 2.4 : 1.0);
		if (kind == 4) at += 0.12 * vec3(sin(t * 6.0 + own.a * 90.0), sin(t * 7.3 + own.r * 90.0), cos(t * 5.1 + own.g * 90.0));
		v_life = smoothstep(0.0, 0.08, fract(q.y)) * smoothstep(1.0, 0.92, fract(q.y));
	}
	if (own.b * 0.999 + 0.0005 > share) s = 0.0;
	vec4 view = VIEW_MATRIX * vec4(at + middle, 1.0);
	v_away = length(view.xyz);
	if (kind == 1) s *= 0.7 + 0.25 * v_away;    // motes near the eye do not fill it
	view.xy += VERTEX.xy * s;
	POSITION = PROJECTION_MATRIX * view;
}

void fragment() {
	vec2 q = (UV - 0.5) * 2.0;
	float r = length(q);
	float near = smoothstep(0.15, 0.5, v_away);
	vec3 col = colour;
	float a = 0.0;
	if (kind == 0) {
		float edge = smoothstep(0.62, 0.92, r) * (1.0 - smoothstep(0.92, 1.0, r));
		float glint = exp(-dot(q - vec2(-0.35, 0.42), q - vec2(-0.35, 0.42)) * 26.0) + 0.5 * exp(-dot(q - vec2(0.30, -0.45), q - vec2(0.30, -0.45)) * 18.0);
		a = clamp(edge * 0.62 + glint * 1.2 + 0.07 * step(r, 0.95), 0.0, 1.0);
		col = colour * (0.75 + glint * 1.6);
	} else if (kind == 3) {
		vec3 n = texture(cosmic, UV * 0.33 + v_own.rg + vec2(0.0, -u_planet_time * 0.02)).rgb;
		a = smoothstep(1.0, 0.15, r + (n.r - 0.5) * 0.9) * 0.62;
		col = colour * mix(0.30, 1.9, smoothstep(0.3, 0.8, n.g + q.y * 0.25 - q.x * 0.15));   // lit from above and the left, where the eye's lamp is
		col += vec3(1.0, 0.28, 0.05) * v_heat * mix(0.2, 0.8, n.g);
	} else if (kind == 2) {
		a = smoothstep(1.0, 0.35, r + 0.16 * sin(atan(q.y, q.x) * 3.0 + v_own.a * 20.0)) * (0.30 + 0.70 * abs(sin(u_planet_time * (0.8 + v_own.r) + v_own.g * 30.0)));
	} else {
		a = exp(-r * r * 5.0) * (0.25 + 0.75 * smoothstep(0.2, 1.0, sin(u_planet_time * (0.5 + v_own.b) + v_own.a * 60.0))) * (kind == 4 ? 1.0 : 0.6);
	}
	float clear = sea > 0.0 ? exp(-v_away * murk) : 1.0;
	ALBEDO = sea > 0.0 && kind != 3 ? mix(water, col, clear) : col;
	ALPHA = clamp(a, 0.0, 1.0) * v_life * near * clear;
	FOG = vec4(0.0);
}
