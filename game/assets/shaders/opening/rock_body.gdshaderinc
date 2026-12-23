#include "res://assets/shaders/opening/primordial.gdshaderinc"
#include "res://assets/shaders/opening/motion.gdshaderinc"
uniform sampler2D detail : filter_linear_mipmap, repeat_enable, hint_default_black;
uniform float heat = 0.0;          // the whole rock's own glow
uniform float glow_side = 0.0;     // and of the side that faces the planet, as it falls
#ifdef FRAGMENTS
uniform float age = -1.0;          // seconds since the impact
uniform float life = 6.0;
uniform float reach = 1.0;         // how far the pieces go, and how large they are
uniform vec3 out_dir = vec3(0.0, 1.0, 0.0);
uniform float spread = 1.0;
uniform vec3 centre = vec3(0.0);
uniform float piece = 1.0;        // the pieces' own size, against how far they go
#endif

varying vec3 v_object;
varying vec3 v_object_n;
varying vec3 v_world;
varying float v_heat;
varying float v_side;
varying float v_shade;

mat3 spin(vec3 axis, float a) {
	float c = cos(a), s = sin(a), t = 1.0 - c;
	return mat3(vec3(t * axis.x * axis.x + c, t * axis.x * axis.y + s * axis.z, t * axis.x * axis.z - s * axis.y),
			vec3(t * axis.x * axis.y - s * axis.z, t * axis.y * axis.y + c, t * axis.y * axis.z + s * axis.x),
			vec3(t * axis.x * axis.z + s * axis.y, t * axis.y * axis.z - s * axis.x, t * axis.z * axis.z + c));
}

void vertex() {
	v_heat = heat;
	v_side = glow_side;
	v_shade = 1.0;
	v_object = VERTEX;
	v_object_n = NORMAL;
#ifdef FIELD
	// INSTANCE_CUSTOM: phase, size.
	vec3 home = instance_home(MODEL_MATRIX);
	vec4 c = INSTANCE_CUSTOM;
	float show, fall;
	vec3 at = place(home, c.x, 0.0, show, fall);
	float size = c.y * show * mix(1.0, 0.55, fall);
	if (fall > 0.0) size *= smoothstep(body_radius * 0.90, body_radius * 1.04 + 0.01, length(at));
	size *= fall >= 1.0 ? 0.0 : smoothstep(1.2, 3.0, distance(field_basis * at, CAMERA_POSITION_WORLD) / max(c.y * 3.0, 0.4));
	vec3 axis = normalize(vec3(sin(c.x * 7.0), cos(c.x * 11.0), sin(c.x * 17.0 + 1.0)));
	mat3 turn = spin(axis, c.x * 57.0 + drift_time * (0.05 + 0.16 * fract(c.x * 3.7)) + fall * fall * 6.0);
	VERTEX = turn * VERTEX * size + at - home;
	NORMAL = turn * NORMAL;
	float near = smoothstep(3.0 * body_radius + 0.12, body_radius, length(at)) * step(0.001, fall);
	v_heat += near * near * 0.30;
	v_side += near * 0.75;
	v_shade = 0.72 + 0.5 * fract(c.x * 5.3);
#endif
#ifdef FRAGMENTS
	// The instance's place: a direction in the unit ball; INSTANCE_CUSTOM: phase, size, speed, heat.
	vec3 ball = instance_home(MODEL_MATRIX);
	vec4 c = INSTANCE_CUSTOM;
	float t = max(age, 0.0);
	vec3 dir = normalize(mix(out_dir * 1.2, ball, spread) + ball * 0.35);
	float gone = 1.0 - smoothstep(0.55, 1.0, t / (life * (0.6 + 0.4 * c.w)));
	vec3 axis = normalize(ball + vec3(0.01, 0.3, 0.0));
	mat3 turn = spin(axis, c.x * 6.0 + t * (0.6 + 2.0 * c.x));
	VERTEX = turn * VERTEX * c.y * reach * piece * gone * step(0.0, age) + dir * c.z * reach * (1.0 - exp(-t * 0.55)) + centre - ball;
	NORMAL = turn * NORMAL;
	v_heat += (0.35 + 0.9 * c.w) * exp(-t * 0.75);
#endif
	vec4 w = MODEL_MATRIX * vec4(VERTEX, 1.0);
	v_world = w.xyz;
}

void fragment() {
	vec3 n = normalize((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz);
	vec3 v = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
	float sky = COLOR.r, proud = COLOR.g, height = 0.5;
#ifdef PLACED
	// Fine relief in the rock's own frame, laid on from three sides, at two sizes.
	vec3 on = normalize(v_object_n);
	vec3 w3 = pow(abs(on), vec3(5.0));
	w3 /= w3.x + w3.y + w3.z;
	vec3 bent = vec3(0.0);
	for (int i = 0; i < 2; ++i) {
		float k = i == 0 ? 0.85 : 2.9;
		float a = i == 0 ? 1.0 : 0.65;
		vec3 tx = texture(detail, v_object.yz * k).rgb;
		vec3 ty = texture(detail, v_object.zx * k + 0.37).rgb;
		vec3 tz = texture(detail, v_object.xy * k + 0.71).rgb;
		bent += a * (vec3(0.0, tx.xy - 0.5) * w3.x + vec3(ty.y - 0.5, 0.0, ty.x - 0.5) * w3.y + vec3(tz.xy - 0.5, 0.0) * w3.z);
		height += (dot(vec3(tx.z, ty.z, tz.z), w3) - 0.5) * a * 0.8;
	}
	vec3 bent_world = (MODEL_MATRIX * vec4(bent, 0.0)).xyz / max(length(MODEL_MATRIX[0].xyz), 1e-4);
	n = normalize(n + bent_world * 1.5);
#else
	height = texture(detail, v_object.xy * 0.6 + v_object.z * 0.43).b;
#endif
	// Charcoal rock, a little browner on worn edges; pits hold dark dust.
	vec3 rock = mix(vec3(0.050, 0.040, 0.034), vec3(0.150, 0.112, 0.082), clamp(0.55 * proud + 0.75 * (height - 0.2), 0.0, 1.0));
	rock *= v_shade;
	float open = sky * smoothstep(-0.1, 0.75, height + 0.25);
	vec3 c = rock * rock_light(v_world, n, v, open, proud);
	if (v_heat > 0.0 || v_side > 0.0) {
		float seams = texture(cosmic, v_object.xy * 0.55 + v_object.z * 0.31).g;
		float side = v_side * smoothstep(-0.2, 1.0, dot(n, normalize(-v_world)));
		float h = v_heat + side;
		c += heat_colour(h * (0.35 + 0.95 * smoothstep(0.45, 1.0, seams) + 0.5 * (1.0 - height)));
	}
	vec3 dir = -v;
	float d = distance(CAMERA_POSITION_WORLD, v_world);
	ALBEDO = mix(c, dust_glow(dir, CAMERA_POSITION_WORLD), dust_amount(d) * 0.85);
}
