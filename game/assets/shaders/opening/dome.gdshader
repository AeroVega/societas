// The far sky of the opening: near-black, warmed by the star, with thin torn gas. The stars
// themselves are the main scene's (Primordial.stars), so they stay when this fades out.
shader_type spatial;
render_mode unshaded, blend_add, cull_disabled, depth_draw_never, shadows_disabled, skip_vertex_transform;
#include "res://assets/shaders/opening/primordial.gdshaderinc"
uniform mat3 field_basis = mat3(1.0);
uniform float amount = 1.0;
uniform float drift = 0.0;
varying vec3 v_dir;

void vertex() {
	v_dir = normalize(VERTEX);
	VERTEX = (VIEW_MATRIX * vec4(CAMERA_POSITION_WORLD + v_dir * 90.0, 1.0)).xyz;
}

float gas(vec3 d, float k, float slide) {
	vec3 w = pow(abs(d), vec3(4.0));
	w /= w.x + w.y + w.z;
	return texture(cosmic, d.yz * k + slide).r * w.x + texture(cosmic, d.zx * k - slide).r * w.y + texture(cosmic, d.xy * k + 0.3).r * w.z;
}

void fragment() {
	vec3 dir = normalize(v_dir);
	vec3 local = dir * field_basis;
	vec3 to_star = normalize(star_pos - CAMERA_POSITION_WORLD);
	float mu = max(dot(dir, to_star), 0.0);
	float plane = exp(-abs(local.y) * 2.6);
	float g = gas(local + 0.10 * vec3(gas(local, 0.9, 0.1)), 0.42, drift * 0.0006);
	float fine = gas(local, 1.3, drift * 0.0011);
	float torn = smoothstep(0.42, 1.0, g * 0.72 + fine * 0.34);
	vec3 c = vec3(0.0022, 0.0014, 0.0013);
	c += vec3(0.55, 0.22, 0.075) * torn * torn * (0.010 + 0.10 * pow(mu, 3.0) + 0.018 * plane);
	c += DUST_LIGHT * (0.005 * pow(mu, 2.0) + 0.085 * pow(mu, 16.0) + 0.36 * pow(mu, 160.0)) * star_gain;
	ALBEDO = c * amount;
}
