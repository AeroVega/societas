// A legendary beast in the sea (scripts/legends/beast_view.gd). The sea is one painted, opaque surface, so
// what lies under it is drawn just in front of it, along the same line of sight, and the water takes its
// colour with depth until nothing shows. Its place in the sea is `sink` metres down; the model's own origin
// stays at the surface.
shader_type spatial;
render_mode cull_disabled, blend_mix, depth_draw_always;
#include "res://assets/shaders/air.gdshaderinc"
#include "res://assets/shaders/legends/beast_body.gdshaderinc"

uniform float sink = 0.0;            // metres its back lies under the water's surface (negative: clear of it)
uniform float murk = 0.10;           // how much a metre of this water hides
uniform vec3 absorb = vec3(0.34, 0.075, 0.060);   // what a metre of it takes from each colour
uniform float gleam = 1.0;           // how brightly the light under a moving surface plays on it
uniform vec3 water : source_color = vec3(0.05, 0.20, 0.24);
uniform vec3 eye_m = vec3(0.0, 100.0, 0.0);   // the camera in the model's own metres
uniform float uncharted = 0.0;       // how far the unknown sea is washed out there (region_haze, globe_common.gdshaderinc)
uniform bool by_land = false;        // over streamed terrain that wash is cooler and darker
uniform float swell = 0.35;          // metres
varying float v_slant;               // metres of water along the way the light comes back

void vertex() {
	v_rest = vec3(VERTEX.x, -VERTEX.z, VERTEX.y);
	vec3 p = v_rest / unit;
	vec3 n = vec3(NORMAL.x, -NORMAL.z, NORMAL.y);
	move(p, n, UV, UV2);
	vec3 at = vec3(p.x, p.z, -p.y) * unit;
	at.y -= sink;
	NORMAL = normalize(vec3(n.x, n.z, -n.y));
	v_high = at.y;
	vec3 way = at - eye_m;
	float far = max(length(way), 0.01);
	float cross_at = at.y < 0.0 && eye_m.y > 0.0 ? eye_m.y / (eye_m.y - at.y) : 1.0;
	float beyond = far * (1.0 - cross_at);
	// Water bends the view down, so the way through it is shorter than the straight line's.
	v_slant = -min(at.y, 0.0) * 1.0 / sqrt(1.0 - 0.565 * (1.0 - pow(eye_m.y / far, 2.0)));
	float lead = 0.6 + 0.012 * far;
	float seen = far * cross_at - lead + min(0.010 * beyond, 0.8 * lead);
	VERTEX = eye_m + way * (seen / far);
}

void fragment() {
	float px = length(fwidth(v_rest));
	vec3 bump;
	vec4 h = hide(COLOR, px, bump);
	vec3 col = h.rgb;
	float t = u_planet_time;
	vec2 q = v_rest.xy * 0.05;
	float lap = texture(noise_tex, q + vec2(t * 0.013, -t * 0.009)).r + texture(noise_tex, q * 2.3 - vec2(t * 0.017, t * 0.011)).r - 1.0;
	float over = v_high + swell * 2.0 * lap;                 // the waterline runs up and down it
	float under = smoothstep(0.10, -0.25, over);
	float slant = max(v_slant, 0.0);
	vec3 left = exp(-absorb * slant);
	// Light gathers and spreads under a moving surface.
	float wide = gleam > 1.0 ? 0.28 : 1.0;      // and on a very large one in broader threads
	float net = 1.0 - abs(texture(noise_tex, v_rest.xy * 0.09 * wide + vec2(t * 0.021, t * 0.014) * wide).r + texture(noise_tex, v_rest.yx * 0.13 * wide - vec2(t * 0.016, 0.0) * wide).r - 1.0) * 2.4;
	float lifted = step(1.01, gleam);      // a bright one shows the light in threads
	vec3 wet = col * left * (mix(0.75, 1.0, lifted) + 0.55 * gleam * smoothstep(mix(0.5, 0.68, lifted), 1.0, net)) + water * (1.0 - left) * 0.55;
	float lum = dot(wet, vec3(0.299, 0.587, 0.114));
	wet = mix(wet, by_land ? vec3(0.79, 0.86, 0.94) * lum : mix(mix(vec3(lum), vec3(0.93, 0.83, 0.64) * (0.52 + 0.62 * lum), 0.65), vec3(0.80, 0.76, 0.68), 0.15), uncharted);
	float froth = smoothstep(0.55, 0.15, abs(over)) * smoothstep(0.42, 0.62, texture(noise_tex, v_rest.xy * 0.31 + vec2(t * 0.03, 0.0)).r);
	float damp = smoothstep(3.0, 0.0, over);
	col = mix(col * mix(1.0, 0.62, damp), wet, under);
	col = mix(col, vec3(0.62, 0.70, 0.72), 0.75 * froth);
	NORMAL = normalize(NORMAL - bump * 0.8 * (1.0 - under));
	vec3 n_ws = normalize((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz);
	float sun_h = dot(up_ws, sun_ws);
	float day = smoothstep(-0.08, 0.10, sun_h);
	float up_yet = mix(1.0, smoothstep(-0.05, 0.03, sun_h), day_night * u_air_on);
	ALBEDO = col * up_yet * step(0.5, day_night);
	ROUGHNESS = mix(h.a * mix(1.0, 0.55, damp), 0.8, max(under, froth));
	SPECULAR = 0.5 * (1.0 - under) * up_yet;
	EMISSION = day_night < 0.5 ? col : air_moonlight(col, dot(n_ws, up_ws)) * (1.0 - day);
	ALPHA = shown * mix(1.0, exp(-murk * slant), under);
}
