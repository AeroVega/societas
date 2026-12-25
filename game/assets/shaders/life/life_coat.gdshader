// The hide of the grazers (assets/art/src/early_animals.py). Colour painted square-rooted; alpha 0.5
// hair, 1 horn, hoof, wet nose and eye. UV and UV2.x hold where a point stands at rest, y, z and x of
// the model, so the hair moves with the skin; UV2.y how long it is.
shader_type spatial;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform vec3 tint : source_color = vec3(1.0);
uniform float winter = 0.0;                 // a thicker, paler coat
uniform float gaunt = 0.0;                  // how far hunger has drawn the hide in over its ribs
instance uniform vec4 own = vec4(0.5);      // its own shade, and where it lies in the noise

varying vec3 v_rest;       // x across, y forward, z up
varying float v_long;
varying vec3 v_out;        // the way the skin faces, in the model

void vertex() {
	v_rest = vec3(UV2.x, UV.x, UV.y);
	v_long = UV2.y;
	v_out = NORMAL;
	if (gaunt > 0.0) {
		float trunk = smoothstep(-0.36, -0.16, UV.x) * smoothstep(0.34, 0.16, UV.x) * smoothstep(0.60, 0.70, UV.y);
		float under = smoothstep(0.86, 0.68, UV.y);
		VERTEX -= NORMAL * gaunt * trunk * (0.012 + 0.030 * under * smoothstep(0.10, -0.12, UV.x));
	}
}

// Hair lies back along the body and down the legs: streaks, long one way and fine the other.
float hair_at(vec3 p, vec3 lie, float side) {
	vec2 q = vec2(dot(p, lie), side);
	float fine = texture(cosmic, q * vec2(2.6, 34.0) + own.yz).b;
	float locks = texture(cosmic, q * vec2(1.7, 9.0) + own.zy + fine * 0.012).g;
	return mix(locks, fine, 0.55);
}

void fragment() {
	vec3 col = COLOR.rgb * COLOR.rgb;
	float hair = 1.0 - smoothstep(0.0, 0.3, abs(COLOR.a - 0.5));
	float hard = smoothstep(0.75, 1.0, COLOR.a);
	// Which way it lies, by where it grows.
	float leg = smoothstep(0.70, 0.58, v_rest.z);
	float neck = smoothstep(0.36, 0.50, v_rest.y);
	vec3 lie = normalize(mix(mix(vec3(0.0, -1.0, -0.30), vec3(0.0, -0.45, -1.0), neck), vec3(0.0, 0.0, -1.0), leg));
	vec3 over = vec3(0.0, -lie.z, lie.y);
	// Seen along whichever of the two ways across the hair the skin does not face.
	float flat_x = smoothstep(0.35, 0.65, abs(v_out.x));
	float h = mix(hair_at(v_rest, lie, v_rest.x), hair_at(v_rest, lie, dot(v_rest, over)), flat_x);
	float tuft = texture(cosmic, v_rest.yz * vec2(1.3, 1.7) + own.zw).r;
	col *= mix(1.0, mix(0.62, 1.34, h), hair * (0.75 + 0.25 * v_long));
	col *= mix(1.0, mix(0.86, 1.12, tuft), hair);
	if (gaunt > 0.0) {
		float ribs = smoothstep(-0.20, -0.08, v_rest.y) * smoothstep(0.26, 0.14, v_rest.y) * smoothstep(0.66, 0.74, v_rest.z) * smoothstep(0.93, 0.86, v_rest.z);
		col *= 1.0 - 0.42 * gaunt * ribs * smoothstep(0.1, 0.9, 0.5 + 0.5 * cos((v_rest.y + 0.25 * (v_rest.z - 0.8)) * 165.0));
		col = mix(col, vec3(dot(col, vec3(0.35, 0.5, 0.15))) * vec3(1.18, 1.05, 0.86), 0.35 * gaunt);
	}
	col *= mix(vec3(1.0), tint * mix(0.84, 1.14, own.x), hair);
	col = mix(col, mix(col, vec3(dot(col, vec3(0.35, 0.5, 0.15))) * vec3(1.15, 1.10, 1.02), 0.55) * 1.15, winter * hair);
	// Each lock leans a little its own way.
	vec3 rise = vec3(dFdx(h), dFdy(h), 0.0);
	float near = 1.0 - smoothstep(3.0, 14.0, length(VERTEX));
	NORMAL = normalize(NORMAL - rise * hair * (0.55 + 0.5 * v_long) * mix(0.35, 1.0, near));
	float graze = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 4.0);
	ALBEDO = col * (1.0 + 0.35 * graze * hair);
	ROUGHNESS = mix(mix(0.70, 0.62, h), 0.16 + 0.30 * smoothstep(0.02, 0.05, dot(COLOR.rgb, vec3(0.16))), hard);
	SPECULAR = mix(0.28, 0.55, hard);
	// Light through the thin of the ears and the ends of the hair.
	BACKLIGHT = col * hair * 0.18;
	vec3 ray = (INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz;
	FOG = veil(length(VERTEX), CAMERA_POSITION_WORLD + ray, ray);
}
