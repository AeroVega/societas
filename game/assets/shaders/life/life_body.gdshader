// Animals and people of the close views (assets/art/src/early_life.py: colour painted square-rooted;
// alpha 0 skin, 0.5 hair or hide, 1 horn or stone). `stepping` makes alpha a leg's reach instead: the
// legs of a millipede, whose rings each step a little after the one in front.
shader_type spatial;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform bool stepping = false;
uniform bool shell = false;
uniform float breath = 0.0;
instance uniform float phase = 0.0;
instance uniform float pace = 0.0;

varying float v_kind;
varying vec3 v_at;
varying vec3 v_own;

void vertex() {
	v_own = VERTEX;
	v_kind = COLOR.a;
	if (stepping) {
		float p = phase + sign(VERTEX.x) * 0.35 + VERTEX.z * 2.0;
		float swing = cos(p);
		VERTEX.z += COLOR.a * swing * 0.20 * pace;
		VERTEX.y += COLOR.a * max(-sin(p), 0.0) * 0.22 * pace;
		v_kind = 1.0;
	} else if (breath > 0.0) {
		float chest = exp(-pow((VERTEX.y - breath) * 5.0, 2.0));
		VERTEX += NORMAL * chest * 0.006 * sin(u_planet_time * 1.7 + phase);
	}
	if (shell) v_kind = 1.0;
	v_at = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	vec3 col = COLOR.rgb * COLOR.rgb;
	float hair = 1.0 - smoothstep(0.0, 0.3, abs(v_kind - 0.5));
	float hard = smoothstep(0.75, 1.0, v_kind);
	vec3 grain = texture(cosmic, v_own.xy * vec2(3.0, 1.2) + v_own.z * 1.7).rgb;
	col *= mix(1.0, mix(0.72, 1.28, grain.b), 0.35 + 0.5 * hair);
	float rim = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 3.0);
	ALBEDO = under_sea(col + col * rim * hair * 1.2, v_at, vec3(0.0, 1.0, 0.0));
	ROUGHNESS = mix(mix(0.66, 0.92, hair), 0.34, hard);
	SPECULAR = mix(mix(0.30, 0.15, hair), 0.55, hard);
	RIM = 0.25 * hair;
	RIM_TINT = 0.7;
	FOG = sea_fog(length(VERTEX), v_at.y);
}
