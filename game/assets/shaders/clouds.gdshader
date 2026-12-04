// Clouds: a shell a little above the surface, built on the smooth globe
// mesh, so each vertex is one cell. How much sky is cloudy comes from the
// simulation's cloud cover (rain, rising air, humidity); the shapes are noise
// carried along the cell's wind, so they drift with the trade winds and the
// westerlies and swirl where the winds turn.
shader_type spatial;
render_mode unshaded, blend_mix, cull_back, depth_draw_never, shadows_disabled;

#include "res://assets/shaders/globe_common.gdshaderinc"

uniform float shell = 1.016;      // radius of the cloud shell (globe radii)
uniform float opacity = 1.0;      // fades the clouds out of the data overlays
uniform float drift = 1.0;        // 0 holds the clouds still (reduced motion)

varying float v_cloud;
varying vec2 v_wind;
varying vec3 sphere_dir;

void vertex() {
	int id = int(CUSTOM0.x + 0.5);
	sphere_dir = normalize(VERTEX);
	VERTEX = sphere_dir * shell;
	v_cloud = fetch_d(id).r;
	v_wind = fetch_b(id).gb;
}

float clouds_at(vec3 p) {
	// Large weather systems, then the ragged detail inside them.
	float base = fbm(p * 7.0, 3);
	float detail = fbm(p * 26.0 + vec3(3.1, 7.4, 1.9), 3);
	return base * 0.65 + detail * 0.4;
}

void fragment() {
	vec3 up = normalize(sphere_dir);
	vec3 east = east_at(up);
	vec3 north = cross(up, east);
	vec3 wind = east * v_wind.x + north * v_wind.y;
	// About 0.004 radians a second at 10 m/s: weather you can watch move.
	vec3 travel = wind * 0.0004 * drift;
	vec2 ph = flow_phases(18.0);
	float w = abs(1.0 - 2.0 * ph.x);
	float a = clouds_at(up - travel * ph.x * 18.0);
	float b = clouds_at(up - travel * ph.y * 18.0 + vec3(0.37, 0.11, 0.53));
	float n = mix(a, b, w);
	// Cover sets how much of the noise becomes cloud.
	float cover = clamp(v_cloud + steam * 0.5, 0.0, 1.0);
	// (n runs about 0.25 to 0.85: cover 0.2 gives scattered cloud, 1 an overcast
	// with breaks.)
	float edge = 0.76 - cover * 0.4;
	float density = smoothstep(edge - 0.04, edge + 0.14, n);
	// Lit by the sun; the night side keeps a faint grey.
	float sun_h = dot(up, sun_dir);
	float day = mix(1.0, smoothstep(-0.18, 0.12, sun_h), day_night);
	vec3 col = mix(vec3(0.012, 0.016, 0.03), vec3(0.97, 0.98, 1.0), day);
	// Thicker cloud is a little greyer underneath.
	col *= mix(1.0, 0.82, smoothstep(0.6, 1.0, density) * cover);
	// Pale toward the limb, so the shell reads as a layer of air.
	float limb = clamp(dot(NORMAL, VIEW), 0.0, 1.0);
	ALBEDO = col;
	ALPHA = density * 0.88 * opacity * mix(0.55, 1.0, limb);
}
