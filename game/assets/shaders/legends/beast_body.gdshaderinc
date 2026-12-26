// How the legendary beasts move and what their skins are (assets/art/src/legendary_beasts.py says what the
// vertices carry). They have no bones: each point goes with its limb and its place along the spine, from the
// clock and the strides taken (scripts/legends/beast_view.gd). Everything is worked out in the units and
// axes each was built in: x to its right, y ahead, z up.
global uniform float u_planet_time;
uniform int kind = 0;            // the order of sim/legends.h; 9 what lies still (bones, a cave's mouth), 10 broken ice
uniform float unit = 16.0;       // metres in one of those units
uniform float gait = 0.0;        // strides taken
uniform float effort = 1.0;      // 0 at rest, 1 on its way
uniform float act = 0.0;         // what it is at: arms out of the water, a neck raised, a head down to feed
uniform float own = 0.0;         // sets its clock apart from others of its kind
uniform vec3 hips[12];           // where each limb is rooted
uniform vec3 sun_ws = vec3(0.0, 1.0, 0.0);
uniform vec3 up_ws = vec3(0.0, 1.0, 0.0);
uniform float day_night = 1.0;
uniform float shown = 1.0;       // 0 not there yet or gone
uniform sampler2D noise_tex : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;

varying vec3 v_rest;             // metres, at rest
varying float v_high;            // metres over the water (or the ground), as it stands

void turn(inout vec3 p, inout vec3 n, vec3 pivot, vec3 axis, float a) {
	float c = cos(a), s = sin(a);
	vec3 d = p - pivot;
	p = pivot + d * c + cross(axis, d) * s + axis * dot(axis, d) * (1.0 - c);
	n = n * c + cross(axis, n) * s + axis * dot(axis, n) * (1.0 - c);
}

// The spine carried `off` to the side (or up) at this y, where it slopes by `slope`; the body turns with it.
void spine_side(inout vec3 p, inout vec3 n, float off, float slope) {
	float a = atan(slope), c = cos(a), s = sin(a);
	p = vec3(off + p.x * c, p.y - p.x * s, p.z);
	n = vec3(n.x * c + n.y * s, n.y * c - n.x * s, n.z);
}

void spine_up(inout vec3 p, inout vec3 n, float z0, float off, float slope) {
	float a = atan(slope), c = cos(a), s = sin(a);
	p = vec3(p.x, p.y - (p.z - z0) * s, z0 + off + (p.z - z0) * c);
	n = vec3(n.x, n.y * c - n.z * s, n.z * c + n.y * s);
}

// Where the middle of one of the trenchweaver's arms lies off its line at rest: x outward, y along its flat, z up.
vec3 arm_at(float t, float k, float up_way, float T) {
	float reach = 0.5 + 0.5 * sin(T * 0.21 + k * 2.4);
	float outward = 2.0 * ((0.10 + 0.22 * reach) * t * t + 0.085 * t * sin(6.6 * t - T * 0.62 + k * 1.9));
	float aside = 2.0 * 0.10 * t * sin(5.4 * t - T * 0.47 + k * 2.7);
	float lifted = act * smoothstep(-0.25, 0.75, sin(T * 0.17 + k * 2.1)) * smoothstep(0.1, 0.8, up_way);
	float rise = lifted * (0.78 * sin(3.1416 * clamp(t * 1.22, 0.0, 1.0)) + 0.10 * sin(9.0 * t - T * 0.8) * t);
	return vec3(outward * (1.0 - 0.6 * lifted), aside, rise);
}

void move(inout vec3 p, inout vec3 n, vec2 uv, vec2 uv2) {
	float T = u_planet_time + own;
	int limb = int(uv.y * 32.0);
	float along = uv.x;
	float hold = uv2.x;
	float side = (limb & 1) == 1 ? 1.0 : -1.0;
	float row = float((limb - 1) / 2);
	float g = gait * 6.28318;
	const vec3 X = vec3(1.0, 0.0, 0.0), Y = vec3(0.0, 1.0, 0.0), Z = vec3(0.0, 0.0, 1.0);
	vec3 hip = limb > 0 && limb <= 12 ? hips[limb - 1] : vec3(0.0);
	if (kind == 0) {
		if (limb > 0) {      // four pairs of fins, the stroke running from the head back
			float ph = g - row * 1.05;
			turn(p, n, hip, Y, -side * hold * effort * (0.05 + 0.30 * max(cos(ph), 0.0)));
			turn(p, n, hip, Z, side * hold * effort * 0.52 * sin(ph));
		}
		float w = (0.012 + 0.030 * smoothstep(0.4, -1.0, p.y)) * effort;
		float q = p.y * 3.1 + g * 0.5;
		spine_side(p, n, w * sin(q), w * 3.1 * cos(q));
	} else if (kind == 1) {
		if (limb > 0) {
			float k = float(limb - 1);
			float a = (k + 0.5) / 8.0 * 6.28318;
			vec3 outward = vec3(cos(a), 0.0, sin(a)), flat_way = vec3(-sin(a), 0.0, cos(a));
			vec3 d = arm_at(along, k, outward.z, T);
			vec3 e = (arm_at(along + 0.02, k, outward.z, T) - d) / 0.02 / 2.04;   // for a step along the arm
			vec3 off = outward * d.x + flat_way * d.y + Z * d.z;
			vec3 lean = outward * e.x + flat_way * e.y + Z * e.z;
			p += off;
			p.y += along * 2.04 * 0.32 * min(dot(lean, lean), 1.6);      // what goes sideways is not left to go back
			n = normalize(n + Y * dot(lean, n));
		} else {
			float fin = abs(uv2.y);
			float q = p.y * 8.5 + T * 1.7;
			p.z += fin * 0.075 * sin(q);
			n = normalize(n - Y * (fin * 0.075 * 8.5 * cos(q)) * n.z);
			float squeeze = 1.0 + 0.035 * sin(T * 0.9) * smoothstep(0.15, 0.4, p.y);
			p.xz *= squeeze;
		}
	} else if (kind == 2) {
		if (limb == 1 || limb == 2) {
			turn(p, n, hip, Y, -side * hold * 0.13 * sin(g * 0.5));
			turn(p, n, hip, Z, side * hold * 0.24 * sin(g * 0.5 + 1.2) * effort);
		} else if (limb == 3 || limb == 4) {
			turn(p, n, hip, Y, -side * hold * 0.18 * sin(g * 0.5 + 2.0));
		}
		// Its humps rise and fall from the chest back; the neck rides on the chest as one.
		float neck = uv2.y;      // 0 on the body, to 1 at the head
		float ride = min(p.y, 0.55);
		float w = mix(0.022, 0.085, smoothstep(0.7, -1.2, ride)) * (0.35 + 0.65 * effort);
		float q = ride * 2.9 + g;
		// Travelling, it leans its neck out ahead; watching, it holds it high and looks over its water.
		float bend = smoothstep(0.0, 0.6, neck);
		turn(p, n, vec3(0.0, 0.58, 0.10), X, (-0.34 * (1.0 - act) + 0.035 * sin(T * 0.43)) * bend);
		turn(p, n, vec3(0.0, 0.66, 0.10), Z, (0.10 + 0.26 * act) * sin(T * 0.23) * smoothstep(0.1, 0.95, neck));
		spine_up(p, n, 0.0, w * sin(q), w * 2.9 * cos(q) * (1.0 - smoothstep(0.0, 0.35, neck)));
	} else if (kind == 3) {
		float h = abs(p.x), s = sign(p.x);
		float beat = sin(g) * effort;
		float lift = 0.10 + 0.20 * beat, late = 0.10 * sin(g - 1.3) * effort;
		p.z += lift * h * h * 0.9 + late * h * h * h;
		n = normalize(n - X * s * (1.8 * lift * h + 3.0 * late * h * h) * n.z);
		p.x *= 1.0 - 0.10 * abs(lift + late) * h;
		float q = p.y * 13.0 + T * 7.0 + h * 5.0;
		float slack = 0.0085 * hold * smoothstep(0.15, 0.8, along) * step(0.9, abs(uv2.y) + 1.0);
		p.z += slack * sin(q);
		n = normalize(n - Y * slack * 13.0 * cos(q) * n.z);
		float tail = smoothstep(-0.35, -1.0, p.y);
		p.x += tail * tail * 0.10 * sin(T * 0.8);
	} else if (kind == 4) {
		if (limb > 0) {      // a newt's walk: a foot and the other side's hind foot together
			float ph = g + (limb == 1 || limb == 4 ? 0.0 : 3.1416);
			turn(p, n, hip, Y, -side * hold * effort * 0.34 * max(cos(ph), 0.0));
			turn(p, n, hip, Z, side * hold * effort * 0.42 * sin(ph));
		} else if (uv2.y > 0.5 && uv2.y < 0.7) {
			p += vec3(0.010, 0.012, 0.008) * sin(T * vec3(0.9, 1.1, 0.7) + p.xyz * 11.0) * smoothstep(0.24, 0.42, abs(p.x));
		} else if (uv2.y > 0.7) {
			float tall = smoothstep(0.31, 0.45, p.z);
			p.xy += vec2(0.016, 0.010) * tall * sin(T * vec2(1.3, 1.0) + p.yx * 6.0);
		}
		p.z += 0.004 * sin(T * 0.55) * smoothstep(0.75, 0.3, abs(p.y)) * smoothstep(0.1, 0.25, p.z);     // it breathes
		float w = 0.055 * effort + 0.045 * smoothstep(-0.45, -1.05, p.y) * (0.4 + effort);
		float q = p.y * 2.7 + g + T * 0.25;
		spine_side(p, n, w * sin(q), w * 2.7 * cos(q));
	} else if (kind == 5) {
		if (limb > 0) {
			float ph = g + (limb == 1 ? 1.5708 : limb == 2 ? 4.7124 : limb == 3 ? 0.0 : 3.1416);
			turn(p, n, hip, X, hold * effort * 0.23 * sin(ph));
			p.z += hold * effort * 0.065 * max(cos(ph), 0.0);
		} else {
			// (uv2.y marks the neck and head 1 and the tail -1, so the shell over them holds still)
			float neck = smoothstep(0.52, 0.76, p.y) * clamp(uv2.y, 0.0, 1.0);
			turn(p, n, vec3(0.0, 0.52, 0.66), X, -neck * (0.17 * act + 0.025 * sin(T * 0.5)));
			turn(p, n, vec3(0.0, 0.52, 0.66), Z, neck * act * 0.16 * sin(T * 0.33));
			float tail = smoothstep(-0.86, -1.20, p.y) * clamp(-uv2.y, 0.0, 1.0);
			turn(p, n, vec3(0.0, -0.84, 0.65), Z, tail * 0.10 * sin(T * 0.35 + g));
			p.z += effort * 0.010 * sin(g * 2.0) * smoothstep(0.0, 0.4, p.z);
			p.x += effort * 0.016 * sin(g) * smoothstep(0.2, 0.6, p.z);
		}
	} else if (kind == 6) {
		// act is playback time. The knuckles strike first, then the throat opens.
		// The last four seconds are the sound returning from the cave.
		float call = smoothstep(0.28, 1.8, act) * (1.0 - smoothstep(4.7, 6.1, act));
		float breath = sin(T * 0.79);
		float held = 1.0;
		if (limb > 0 && limb <= 10) {
			float ph = g + row * 1.25 + (side > 0.0 ? 0.0 : 3.1416);
			float foot = smoothstep(0.15, 1.0, along);
			held -= smoothstep(0.0, 0.5, along);
			turn(p, n, hip, Z, side * effort * 0.17 * sin(ph) * foot);
			p.z += effort * 0.105 * max(cos(ph), 0.0) * foot;
			if (limb <= 2) {
				float knock = smoothstep(0.0, 0.16, act) * (1.0 - smoothstep(0.16, 0.26, act));
				turn(p, n, hip, X, 0.17 * knock * foot);
			}
		} else {
			if (limb > 10) {
				float curl = smoothstep(0.0, 0.92, along);
				turn(p, n, hip, Z, side * (0.13 * sin(T + side) - 0.22 * call) * curl);
				turn(p, n, hip, X, (0.13 * cos(T * 0.83 + side) + 0.32 * call) * curl);
			}
			float head = smoothstep(0.29, 0.69, p.y);
			float jaw = head * (1.0 - smoothstep(0.42, 0.68, p.z));
			turn(p, n, vec3(0.0, 0.49, 0.59), X, jaw * (0.26 - 0.35 * call + 0.038 * breath));
			turn(p, n, vec3(0.0, 0.26, 0.55), X, head * (0.13 + 0.29 * call + 0.02 * breath));
			float bellows = (1.0 - smoothstep(-0.54, -0.15, p.y)) * (0.024 * breath - 0.08 * call);
			p.xz += vec2(p.x, p.z - 0.57) * bellows;
		}
		p.z += held * (0.011 * breath + 0.016 * effort * sin(g * 2.0));
	} else if (kind == 7) {
		if (limb >= 1 && limb <= 4) {      // four long paddles, the hind pair following the fore
			float ph = T * 0.33 - row * 1.4;
			turn(p, n, hip, Y, -side * hold * (0.13 * sin(ph) - 0.02));
			turn(p, n, hip, X, hold * 0.14 * cos(ph) * effort);
		}
		if (uv2.y > 0.7) p.xy += vec2(0.010, 0.012) * sin(T * vec2(0.7, 0.55) + p.yx * 5.0);
		float w = 0.110 * smoothstep(0.1, -1.0, p.y) * (0.3 + 0.7 * effort);
		float q = p.y * 1.9 + g;
		spine_up(p, n, 0.0, w * sin(q), w * 1.9 * cos(q));
	} else if (kind == 8) {
		// The two hind flippers drive it, a seal's slow sweep to each side; the broad fore paddles only steer,
		// and are flung out on to the ice when it rears through it. act: nose up (to 1) or down.
		float stroke = sin(g);
		if (limb == 1 || limb == 2) {
			turn(p, n, hip, Y, -side * hold * (0.085 * sin(T * 0.34 + side * 0.4) * (0.4 + 0.6 * effort) + 0.36 * max(act, 0.0)));
			turn(p, n, hip, Z, side * hold * (0.07 * sin(T * 0.21) * effort + 0.06 * max(act, 0.0)));
		} else if (limb == 3 || limb == 4) {
			// Each opens wide as it pushes and folds as it comes back.
			float push = 0.5 + 0.5 * cos(g) * side;
			turn(p, n, hip, Z, hold * effort * (0.20 * cos(g - 0.7) + side * 0.16 * (push - 0.5)));
			turn(p, n, hip, Y, side * hold * 0.30 * (push - 0.5) * effort);
		}
		float w = 0.085 * smoothstep(0.15, -1.0, p.y) * (0.12 + 0.88 * effort);
		float q = p.y * 2.4 + g;
		spine_side(p, n, w * sin(q), w * 2.4 * cos(q));
		p.xz *= 1.0 + 0.012 * sin(T * 0.47) * smoothstep(0.6, 0.2, abs(p.y - 0.1));      // it breathes
		turn(p, n, vec3(0.0), X, 0.40 * act);
	}
}

// Its colour close to: the painted one broken up at a hand's breadth, and how rough. a: roughness.
vec4 hide(vec4 painted, float px, inout vec3 bump) {
	vec3 col = painted.rgb * painted.rgb;
	float wet = 1.0 - abs(painted.a - 0.5) * 2.0;
	vec2 q = kind == 7 || kind == 0 ? v_rest.xz : v_rest.zy;
	if (kind == 10) q = v_rest.xy + v_rest.z * vec2(0.71, -0.53);      // (ice faces every way: no streaks)
	float broad = texture(noise_tex, q * 0.055 + v_rest.y * 0.021).r;
	float fine = texture(noise_tex, q * 0.37 + v_rest.yx * 0.11).r;
	float near = 1.0 - smoothstep(0.15, 1.2, px);
	col *= mix(1.0, 0.72 + 0.56 * broad, kind == 10 ? 0.25 : 0.75);
	col *= mix(1.0, 0.66 + 0.68 * fine, (kind == 7 ? 0.3 : kind == 10 ? 0.16 : kind == 8 ? 0.45 : 0.8) * near);      // (the beyunga is smooth)
	bump = vec3(dFdx(fine), dFdy(fine), 0.0) * near;
	return vec4(col, mix(0.86, 0.42, wet));
}
