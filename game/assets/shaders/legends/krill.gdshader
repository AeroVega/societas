// The shrimp a beyunga feeds on (scripts/legends/beast_view.gd, _swarm): rose-gold threads that wind in to
// its mouth. Every one is placed by the planet's clock, so nothing is stepped or remembered. In metres, as the
// animal lies: its head is toward -z and the sea's surface is at y = 0. They are drawn just over the water,
// as the foam about it is (water_mark.gdshader), for the sea is one painted, opaque surface.
shader_type spatial;
render_mode blend_mix, cull_disabled, shadows_disabled, depth_draw_never;
#include "res://assets/shaders/air.gdshaderinc"
global uniform float u_planet_time;
uniform float own = 0.0;
uniform float shown = 1.0;
uniform float moving = 1.0;              // 0 holds them still (reduce motion)
uniform float mouth_m = 100.0;           // how far ahead of its middle the mouth lies
uniform vec3 sun_ws = vec3(0.0, 1.0, 0.0);
uniform vec3 up_ws = vec3(0.0, 1.0, 0.0);
uniform float day_night = 1.0;
varying float v_fade;
varying float v_tint;

float hash(float n) { return fract(sin(n) * 43758.5453); }

// Where a thread lies, u along it from its far end (0) to the mouth (1): ahead of the animal and off each side.
vec2 thread_at(float s, float u, float T) {
	float side = mod(s, 2.0) < 0.5 ? 1.0 : -1.0;
	float from = side * (0.15 + 2.1 * hash(s * 7.3 + 1.0));      // radians from dead ahead
	float reach = mix(55.0, 125.0, hash(s * 3.1 + 2.0));
	float wind = -side * mix(0.8, 2.6, hash(s * 5.7 + 3.0));
	float left = 1.0 - u;
	float a = from + wind * u * u + 0.22 * sin(u * 7.0 + s + T * 0.11);
	float r = reach * pow(left, 0.8) + 3.0;
	// The threads end along both lips, not at one point.
	vec2 lips = vec2(side * (6.0 + 15.0 * hash(s * 9.1)), -(mouth_m - 26.0 * hash(s * 11.9)));
	return lips + vec2(sin(a), -cos(a)) * r * vec2(1.0, 0.75);
}

void vertex() {
	// COLOR: the thread's number / 32, this shrimp's place along it, and two numbers of its own. UV: its corner.
	float T = u_planet_time * moving + own;
	float s = floor(COLOR.r * 32.0 + 0.5);
	float k = COLOR.g * 517.0 + COLOR.b * 131.0 + s;
	float u = fract(COLOR.g + T * 0.018 * mix(0.8, 1.2, hash(s)));
	vec2 p = thread_at(s, u, T);
	vec2 along = thread_at(s, min(u + 0.02, 1.0), T) - p;
	along = dot(along, along) > 1e-6 ? normalize(along) : vec2(0.0, -1.0);
	vec2 across = vec2(-along.y, along.x);
	// Close to the middle of the thread for the most part, with strays about it.
	float stray = (COLOR.b - 0.5) * 2.0;
	p += across * stray * abs(stray) * mix(7.0, 1.4, u) + along * (hash(k) - 0.5) * 4.0;
	p += 0.35 * vec2(sin(T * 2.3 + k), cos(T * 1.9 + k * 1.7));
	vec3 at = vec3(p.x, 0.5, p.y);
	float metre = length(MODELVIEW_MATRIX[0].xyz);
	float far = max(length((MODELVIEW_MATRIX * vec4(at, 1.0)).xyz) / max(metre, 1e-12), 1.0);
	// Never smaller than a dot on the screen, and fainter for what it was made larger.
	float size = mix(0.20, 0.55, hash(k + 3.0)) * (hash(k + 4.0) > 0.96 ? 1.9 : 1.0);
	float drawn = max(size, far * 0.0011);
	v_fade = smoothstep(0.0, 0.16, u) * (1.0 - smoothstep(0.93, 1.0, u)) * pow(size / drawn, 0.8);
	// Too small to be made out from high up, where they would mark the animal like a flag.
	v_fade *= 1.0 - smoothstep(700.0, 2400.0, far);
	v_tint = hash(k + 5.0);
	at.xz += (along * UV.y * 2.1 + across * UV.x * 0.85) * drawn;
	vec4 seen = MODELVIEW_MATRIX * vec4(at, 1.0);
	// Nearer than what the water hides of the animal (beast_sea.gdshader), so they lie over its sunken jaw.
	seen.xyz *= 1.0 - min((2.4 + 0.012 * far) * metre / max(length(seen.xyz), 1e-9), 0.1);
	POSITION = PROJECTION_MATRIX * seen;
	VERTEX = (inverse(MODELVIEW_MATRIX) * seen).xyz;
	NORMAL = normalize((inverse(MODEL_MATRIX) * vec4(up_ws, 0.0)).xyz);
}

void fragment() {
	float r = dot(UV, UV);
	vec3 col = mix(vec3(0.90, 0.17, 0.10), vec3(1.0, 0.58, 0.24), v_tint);
	float sun_h = dot(up_ws, sun_ws);
	float day = smoothstep(-0.08, 0.10, sun_h);
	float up_yet = mix(1.0, smoothstep(-0.05, 0.03, sun_h), day_night * u_air_on);
	ALBEDO = col * up_yet * step(0.5, day_night);
	ROUGHNESS = 0.9;
	SPECULAR = 0.0;
	EMISSION = day_night < 0.5 ? col : col * mix(0.20, 0.45, day);      // (they shine a little of themselves)
	ALPHA = clamp((1.0 - r) * 1.6, 0.0, 1.0) * v_fade * shown;
}
