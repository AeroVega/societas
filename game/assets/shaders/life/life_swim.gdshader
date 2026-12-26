// What lives in the sea of the close views, and what first leaves it (assets/art/src/early_sea.py). Colour
// painted square-rooted; alpha how far a point gives way to the water. A swimmer is one unit long, its nose
// at -z: the wave of its swimming runs down it from there. Lobes beat and legs step one after the other.
shader_type spatial;
render_mode cull_disabled, diffuse_lambert_wrap;
#include "res://assets/shaders/life/life_light.gdshaderinc"

uniform float reach = 0.0;             // how far the tail swings to each side, in lengths
uniform float waves = 0.9;             // waves along the body
uniform float beat = 5.0;              // how fast (radians a second)
uniform float flap = 0.0;              // how far the lobes of the sides beat up and down
uniform float steps = 0.0;             // how far its legs swing
uniform float sway = 0.0;              // what stands on the floor: how far its top gives (metres)
uniform float gloss = 0.5;             // how wet or polished
uniform vec3 tint : source_color = vec3(1.0);
uniform float hue = 0.0;               // its colours turned round the wheel (radians): another sea, other colours
uniform float other = 0.0;             // how far a crowd of them differs in shade
uniform vec3 pearl : source_color = vec3(0.35, 0.62, 0.70);   // what flashes on it as it turns
uniform float pearly = 0.0;
instance uniform float phase = 0.0;
instance uniform float pace = 1.0;     // 0 still, 1 at its usual rate

varying vec3 v_at;
varying vec3 v_n;
varying float v_own;

void vertex() {
	float own = phase + INSTANCE_CUSTOM.g * 40.0;
	v_own = INSTANCE_CUSTOM.b;
	float t = u_planet_time;
	vec3 p = VERTEX;
	vec3 n = NORMAL;
	if (reach > 0.0) {
		float back = clamp(p.z + 0.5, 0.0, 1.2);
		float a = reach * pace * (0.10 + 0.90 * back * back);
		float run = p.z * waves * 6.2832 - t * beat - own - COLOR.a * 0.9;
		p.x += a * sin(run);
		n.z -= n.x * a * waves * 6.2832 * cos(run);
	}
	if (flap > 0.0) {
		float run = t * beat + p.z * 13.0 + own;
		p.y += flap * COLOR.a * sin(run);
		p.z += flap * 0.45 * COLOR.a * cos(run);
	}
	if (steps > 0.0) {
		float run = own + sign(p.x) * 1.7 + p.z * 11.0;
		p.z -= COLOR.a * cos(run) * steps * pace;
		p.y += COLOR.a * max(-sin(run), 0.0) * steps * 0.8 * pace;
	}
	vec3 at = (MODEL_MATRIX * vec4(p, 1.0)).xyz;
	if (sway > 0.0) {
		// The swell leans everything one way, and lets it back.
		float swell = sin(t * 0.85 + at.x * 0.25 + at.z * 0.18);
		at.xz += sway * COLOR.a * (vec2(0.85, 0.30) * swell + 0.25 * vec2(sin(t * 1.9 + own + at.y * 3.0), cos(t * 1.6 + own * 1.7 + at.y * 2.6)));
		at.y -= sway * COLOR.a * 0.35 * swell * swell;
	}
	v_at = at;
	v_n = normalize((MODEL_MATRIX * vec4(n, 0.0)).xyz);
	VERTEX = (inverse(MODEL_MATRIX) * vec4(at, 1.0)).xyz;
	NORMAL = normalize(n);
}

void fragment() {
	vec3 col = COLOR.rgb * COLOR.rgb;
	if (hue != 0.0) {
		vec3 k = vec3(0.57735);
		col = max(col * cos(hue) + cross(k, col) * sin(hue) + k * dot(k, col) * (1.0 - cos(hue)), vec3(0.0));
	}
	col *= tint * mix(1.0, mix(0.65, 1.4, v_own), other);
	vec3 n = normalize(FRONT_FACING ? v_n : -v_n);
	vec3 view_n = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	float rim = pow(1.0 - clamp(dot(view_n, VIEW), 0.0, 1.0), 3.0);
	if (pearly > 0.0) col = mix(col, pearl * (0.5 + 0.8 * abs(sin(v_own * 9.0 + n.y * 5.0 + v_at.x * 2.0))), pearly * smoothstep(0.15, 0.95, 1.0 - abs(n.y)) * 0.6);
	NORMAL = view_n;
	ALBEDO = under_sea(col, v_at, n);
	BACKLIGHT = col * COLOR.a * 0.9;
	ROUGHNESS = mix(0.80, 0.22, gloss);
	SPECULAR = mix(0.25, 0.6, gloss);
	if (sea > 0.0) EMISSION = water * rim * 0.22 * beams;
	FOG = veil(length(VERTEX), v_at, (INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz);
}
