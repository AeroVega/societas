// Snow sliding off an ornadon's shell (scripts/legends/beast_view.gd, _shed_snow): every flake starts at a spill
// point on the rim and is moved here by the planet's clock, so nothing is stepped or remembered. Each spill pours
// for a part of its own cycle, then rests, and what lands puffs out and is gone. In metres, as the animal stands.
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;
#include "res://assets/shaders/air.gdshaderinc"
global uniform float u_planet_time;
uniform float own = 0.0;
uniform float shown = 1.0;
uniform vec3 sun_ws = vec3(0.0, 1.0, 0.0);
uniform vec3 up_ws = vec3(0.0, 1.0, 0.0);
uniform float day_night = 1.0;

const float POUR = 3.4;      // seconds a spill runs
const float FALL = 7.5;      // metres a second, once the air holds it
const float EASE = 0.8;      // and how long it takes to get there
const float SETTLE = 1.6;    // seconds the puff lasts where it lands

float hash(float n) { return fract(sin(n) * 43758.5453); }

void vertex() {
	// COLOR: the spill's moment and period, this flake's place in the pour and its own number. UV2: the way out.
	float period = mix(5.0, 9.0, COLOR.g);
	float t = mod(u_planet_time + own + COLOR.r * period, period) - COLOR.b * POUR;
	float k = COLOR.a * 97.0;
	vec3 out_way = vec3(UV2.x, 0.0, UV2.y);
	vec3 along = vec3(-UV2.y, 0.0, UV2.x);
	float high = VERTEX.y;
	float fallen = FALL * (t - EASE * (1.0 - exp(-t / EASE)));
	// When it reaches the ground: close enough for a fall this long.
	float lands = high / FALL + EASE;
	float after = max(t - lands, 0.0);
	float clump = step(0.93, hash(k));
	float spread = hash(k + 1.0) - 0.5;
	vec3 p = VERTEX + along * (spread * (0.4 + 1.5 * min(t, lands)) + 0.25 * sin(t * 3.0 + k));
	p += out_way * ((0.2 + 1.6 * hash(k + 2.0)) * min(t, lands) * 0.8);
	p.y = max(high - fallen * mix(1.0, 1.25, clump), 0.15);
	float puff = 1.0 - exp(-2.5 * after);
	p += (out_way * (hash(k + 3.0) - 0.2) + along * spread * 1.5) * puff * 3.2;
	p.y += puff * hash(k + 4.0) * 1.6 * (1.0 - after / SETTLE);
	float size = mix(0.09, 0.27, hash(k + 5.0)) * mix(1.0, 2.3, clump);
	// What has landed thins out flake by flake, so nothing needs to be see-through.
	float alive = step(0.0, t) * step(after, SETTLE * hash(k + 6.0));
	vec4 at = MODELVIEW_MATRIX * vec4(p, 1.0);
	float unit_m = length(MODELVIEW_MATRIX[0].xyz);
	// A falling flake is drawn out a little along its way.
	at.xy += UV * size * unit_m * alive * vec2(1.0, after > 0.0 ? 1.0 : 1.5);
	POSITION = PROJECTION_MATRIX * at;
	VERTEX = (inverse(MODELVIEW_MATRIX) * at).xyz;
	NORMAL = normalize((inverse(MODEL_MATRIX) * vec4(up_ws, 0.0)).xyz);
}

void fragment() {
	if (dot(UV, UV) >= 1.0) discard;
	if (shown < 1.0 && fract(52.9829189 * fract(dot(FRAGCOORD.xy, vec2(0.06711056, 0.00583715)))) >= shown) discard;
	vec3 col = vec3(0.93, 0.95, 1.0);
	float sun_h = dot(up_ws, sun_ws);
	float day = smoothstep(-0.08, 0.10, sun_h);
	float up_yet = mix(1.0, smoothstep(-0.05, 0.03, sun_h), day_night * u_air_on);
	ALBEDO = col * up_yet * step(0.5, day_night);
	ROUGHNESS = 0.9;
	SPECULAR = 0.1;
	BACKLIGHT = col * 0.3 * up_yet;
	EMISSION = day_night < 0.5 ? col : air_moonlight(col, 1.0) * (1.0 - day) + col * 0.22 * day;      // (loose snow is bright even in the shade)
}
