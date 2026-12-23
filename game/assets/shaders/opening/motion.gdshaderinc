// Where the field's things are, as functions of the clocks alone, so any moment can be shown
// without playing the ones before it. Places are in the field's own axes: x toward the star,
// y above the plane, z along the orbit, the planet's centre at 0.
uniform float drift_time = 0.0;    // seconds the field has drifted
uniform float film_time = -1.0;    // seconds into the formation film; below 0, the field only drifts
uniform float film_from = 0.0;     // drift_time when the film began
uniform float field_length = 70.0;
uniform float field_show = 1.0;    // the rest of the field, once the planet has cleared its orbit
uniform float body_radius = 0.0;   // the forming planet
uniform mat3 field_basis = mat3(1.0);  // the field's axes in the world

// An instance's stored place, in the field's axes: its transform holds only that.
vec3 instance_home(mat4 model) {
	return model[3].xyz * field_basis;
}

// A sheet of orbits seen from one of them: what lies nearer the star overtakes, what lies
// farther falls behind, and everything breathes in and out along its own small ellipse.
// Returns the place, and in w how much of it to show (0 where it wraps around the far ends).
vec4 drifted(vec3 home, float phase, float t) {
	float shear = 0.0075 * home.x + 0.045;
	float z = home.z + shear * t * (1.0 + 0.3 * sin(phase * 5.0));
	z = mod(z + field_length * 0.5, field_length) - field_length * 0.5;
	float w = t * 0.09 + phase * TAU;
	vec3 p = vec3(home.x + 0.22 * sin(w), home.y + 0.16 * sin(w * 1.13 + phase * 2.0), z + 0.44 * cos(w));
	return vec4(p, smoothstep(0.0, 5.0, field_length * 0.5 - abs(z)));
}

vec3 around(vec3 p, vec3 axis, float a) {
	return p * cos(a) + cross(axis, p) * sin(a) + axis * dot(axis, p) * (1.0 - cos(a));
}

// The place of a thing `later` seconds from now. In the film, what lay near spirals in to the
// forming planet, the nearest first; the rest drifts on. fall: how far along its fall it is, 0
// to 1 (1: it has struck).
vec3 place(vec3 home, float phase, float later, out float show, out float fall) {
	fall = 0.0;
	if (film_time < 0.0) {
		vec4 at = drifted(home, phase, drift_time + later);
		show = at.w;
		return at.xyz;
	}
	vec4 at = drifted(home, phase, film_from);
	float d = length(at.xyz);
	float luck = fract(phase * 13.7);
	if (d > 17.0 && (luck > 0.42 || d > 19.0)) {
		at = drifted(home, phase, drift_time + later);
		show = at.w * field_show;
		return at.xyz;
	}
	show = at.w;
	float starts = 0.2 + 1.6 * fract(phase * 5.9);
	float lands = 3.4 + 19.0 * pow(d / 17.0, 0.85) + 2.4 * luck;
	fall = clamp((film_time + later - starts) / (lands - starts), 0.0, 1.0);
	float pull = pow(max(1.0 - fall * fall, 0.0), 0.62);
	vec3 q = around(at.xyz, vec3(0.0, 1.0, 0.0), 1.7 * fall * fall / (0.35 + pull));
	q.y *= mix(1.0, pull, 0.6 * fall);   // it settles into the plane on the way
	return q * pull;
}
