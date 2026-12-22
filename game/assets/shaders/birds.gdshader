// Flocks that wheel over the place looked at (sky_life.gd). Each instance is one bird: a body and two
// wings; its colour carries the flock (r), its place in it (g, b) and its own beat (a). Everything
// moves from the clock alone, so nothing is computed or stored between frames. Metres; y is up.
shader_type spatial;
render_mode cull_disabled, shadows_disabled, diffuse_burley;

global uniform float u_planet_time;
uniform float shown = 0.0;     // how many of them are out, 0..1
uniform float large = 1.0;     // drawn larger than life from high up, so a flock still reads
uniform float reach = 300.0;   // how wide they circle
uniform float ceiling = 90.0;  // and how high

void vertex() {
	vec4 own = INSTANCE_CUSTOM;
	float flock = floor(own.r * 7.99);
	float turn = mix(0.030, 0.055, fract(flock * 0.37)) * (mod(flock, 2.0) < 0.5 ? 1.0 : -1.0);
	// The flock leans round a wide, uneven ring; its birds hold loose lines behind the first.
	float along = u_planet_time * turn + flock * 2.4 - (0.02 + 0.10 * own.g) * sign(turn);
	float ring = reach * (0.45 + 0.55 * fract(flock * 0.61)) * (1.0 + 0.22 * sin(along * 2.0 + flock));
	vec2 dir = vec2(cos(along), sin(along));
	vec3 at = vec3(dir.x * ring, ceiling * (0.45 + 0.55 * fract(flock * 0.83)), dir.y * ring);
	vec2 ahead = vec2(-dir.y, dir.x) * sign(turn);
	float side = (own.b - 0.5) * 2.0;
	at.xz += (dir * side * (0.25 + own.g) * 13.0) * large;
	at.y += sin(u_planet_time * 0.6 + own.a * 40.0) * 1.2 * large + own.a * 4.0;
	// Wings beat in bursts and are held between them.
	float burst = smoothstep(-0.2, 0.5, sin(u_planet_time * 0.5 + own.a * 31.0));
	float beat = sin(u_planet_time * (8.0 + 3.0 * own.a) + own.a * 60.0) * mix(0.12, 0.75, burst) + 0.16;
	vec3 v = VERTEX * large * (step(own.a, shown) * step(0.001, shown));
	v.y += abs(VERTEX.x) * beat * large * step(own.a, shown);
	VERTEX = at + vec3(ahead.y, 0.0, -ahead.x) * v.x + vec3(ahead.x, 0.0, ahead.y) * v.z + vec3(0.0, v.y, 0.0);
	NORMAL = vec3(0.0, 1.0, 0.0);
	COLOR = mod(flock, 3.0) < 1.5 ? vec4(0.74, 0.73, 0.70, 1.0) : vec4(0.060, 0.055, 0.052, 1.0);
}

void fragment() {
	ALBEDO = COLOR.rgb;
	EMISSION = COLOR.rgb * 0.10;
	ROUGHNESS = 0.9;
	SPECULAR = 0.05;
}
