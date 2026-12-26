// The first people (assets/art/src/early_people.py). Colour painted square-rooted; alpha 0 skin, 0.5
// hair and hide, 1 stone, wood and eyes. UV and UV2.x hold where a point stood on the body at rest,
// y, z and x, so what is drawn here moves with it; UV2.y 0 skin and eyes, 0.5 hair, 1 hide and stone.
shader_type spatial;
#include "res://assets/shaders/life/life_light.gdshaderinc"

varying vec3 v_rest;       // x across, y forward, z up
varying float v_what;

void vertex() {
	v_rest = vec3(UV2.x, UV.x, UV.y);
	v_what = UV2.y;
}

void fragment() {
	vec3 col = COLOR.rgb * COLOR.rgb;
	float hard = smoothstep(0.75, 0.95, COLOR.a);
	float eye = hard * (1.0 - smoothstep(0.1, 0.4, v_what));
	float hair = (1.0 - hard) * (1.0 - smoothstep(0.15, 0.4, abs(v_what - 0.5)));
	float hide = (1.0 - hard) * smoothstep(0.75, 0.95, v_what);
	float skin = clamp(1.0 - hard - hair - hide, 0.0, 1.0);
	// Fine enough for a face a hand's breadth away; gone before it can shimmer.
	vec2 wide = v_rest.xz + v_rest.yy * vec2(0.83, 0.31);
	vec3 blot = texture(cosmic, wide * 1.7).rgb;
	vec3 fine = texture(cosmic, wide * 9.0).rgb;
	float near = 1.0 - smoothstep(1.2, 5.0, length(VERTEX));

	// Skin: warmer where the blood lies near, smooth and a little oiled where it is stretched.
	vec3 of_skin = col * vec3(0.93, 1.02, 1.08) * mix(vec3(0.92, 0.90, 0.88), vec3(1.10, 1.09, 1.08), blot.g) * mix(0.97, 1.03, fine.b);
	// Hide: a nap that catches the light, worn in patches.
	vec3 of_hide = col * mix(0.74, 1.24, fine.b) * mix(0.84, 1.14, blot.r);
	col = of_skin * skin + of_hide * hide + col * (hair + hard) * (1.0 - 0.55 * eye);

	float bump = fine.b * (0.04 * skin + 0.42 * hide) + fine.g * 0.25 * hide;
	NORMAL = normalize(NORMAL - vec3(dFdx(bump), dFdy(bump), 0.0) * 0.8 * near);
	float graze = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 4.0);
	ALBEDO = col * (1.0 + graze * (0.45 * hide + 0.25 * hair));
	ROUGHNESS = skin * mix(0.68, 0.54, blot.b) + hide * 0.92 + hair * 0.62 + mix(0.62 * hard, 0.08, eye);
	SPECULAR = 0.32 * skin + 0.18 * hide + 0.30 * hair + mix(0.40 * hard, 0.6, eye);
	// Some light goes round and through: ears, fingers, the turn of a cheek.
	BACKLIGHT = col * vec3(0.55, 0.22, 0.14) * skin + col * 0.10 * hide;
	vec3 ray = (INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz;
	FOG = veil(length(VERTEX), CAMERA_POSITION_WORLD + ray, ray);
}
