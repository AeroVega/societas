// How one figure stands, walks and works. The mesh (street_folk.gd) holds a body and every load a person can
// carry; COLOR.b tells which part a corner belongs to (part / 31), and `code` is pose + 32 * load. A load that
// isn't carried shrinks to a point. `gait` runs 0 to 1 through the pose's cycle: a full pair of steps while they
// walk (the core counts it by the ground covered, so feet don't slide), one stroke while they work.
//
// Parts: 0 hips and skirt, 1 head, 2 left arm, 3 right arm, 4 and 5 thighs, 6 and 7 shins, 8 chest, 8 + load.
// Poses: 0 idle, 1 walk, 2 run, 3 carry on the shoulder, 4 trudge, 5 wade, 6 hoe, 7 shovel, 8 hammer, 9 sit,
// 10 talk, 11 beckon, 12 slump, 13 hold in front, 14 huddle.

const float HIP = 0.92;
const float KNEE = 0.48;
const float SHOULDER = 1.38;

// Swings a hanging limb forward (toward -Z) by `a` about a pivot at height `y`.
void swing(inout vec3 p, inout vec3 n, float y, float a) {
	float c = cos(a);
	float s = sin(a);
	p.y -= y;
	p.yz = vec2(p.y * c - p.z * s, p.y * s + p.z * c);
	p.y += y;
	n.yz = vec2(n.y * c - n.z * s, n.y * s + n.z * c);
}

void folk(int code, int part, float gait, inout vec3 p, inout vec3 n) {
	int pose = code & 31;
	int load = code >> 5;
	if (part > 8 && part != 8 + load) {
		p = vec3(0.0, HIP, 0.0);
		return;
	}
	float ph = gait * 6.28318;
	float s = sin(ph);
	float lean = 0.03;
	float nod = 0.0;          // the head, forward
	float left = 0.06;        // the arms, forward
	float right = 0.06;
	float stride = 0.0;       // the legs
	float bend = 0.0;         // the knees' lift while walking
	float thigh = 0.0;        // both thighs forward, for sitting
	float shin = 0.0;
	float drop = 0.0;
	float rise = 0.0;
	if (pose == 0) { lean += 0.02 * s; }
	else if (pose == 1) { stride = 0.52; bend = 0.7; lean = 0.06; left = -0.50 * s; right = 0.50 * s; }
	else if (pose == 2) { stride = 0.95; bend = 1.3; lean = 0.30; left = 0.5 - 0.95 * s; right = 0.5 + 0.95 * s; rise = 0.07 * abs(cos(ph)); }
	else if (pose == 3) { stride = 0.46; bend = 0.6; lean = 0.14; left = -0.35 * s; right = 2.45; }
	else if (pose == 4) { stride = 0.26; bend = 0.3; lean = 0.36; nod = 0.55; left = 0.30 - 0.10 * s; right = 0.30 + 0.10 * s; }
	else if (pose == 5) { stride = 0.42; bend = 0.9; lean = 0.20; left = 2.5 + 0.12 * s; right = 2.5 - 0.12 * s; }
	else if (pose == 6) { float up = 0.5 + 0.5 * s; lean = mix(0.62, 0.16, up); left = mix(0.75, 2.2, up); right = left; thigh = 0.12; shin = -0.2; }
	else if (pose == 7) { float up = 0.5 + 0.5 * s; lean = mix(0.72, 0.10, up); left = mix(0.45, 1.5, up); right = left; thigh = 0.2; shin = -0.35; }
	else if (pose == 8) { float up = pow(0.5 + 0.5 * s, 0.7); lean = 0.18; left = 0.9; right = mix(1.05, 2.7, up); }
	else if (pose == 9) { thigh = 2.05; shin = -2.05; drop = 0.74; lean = 0.30 + 0.02 * s; nod = 0.55; left = 1.15; right = 1.15; }
	else if (pose == 10) { lean = 0.05; right = 0.8 + 0.55 * s; left = 0.35 - 0.25 * sin(ph * 2.0); nod = 0.08 * s; }
	else if (pose == 11) { lean = 0.02; right = 2.75 + 0.45 * s; left = 2.75 - 0.45 * s; rise = 0.02 * s; }
	else if (pose == 12) { lean = 0.26 + 0.015 * s; nod = 0.65; left = 0.22; right = 0.22; }
	else if (pose == 13) { stride = 0.44; bend = 0.6; lean = 0.02; left = 0.95; right = 0.95; }
	else if (pose == 14) { thigh = 1.35; shin = -1.9; drop = 0.40; lean = 0.62 + 0.02 * s; nod = 0.35; left = 1.5; right = 1.5; }
	// A load decides what the hands do, whatever the legs are at.
	if (load == 2) { left = 1.2; right = 1.2; }                                   // both on the yoke
	if (load == 3 && pose != 9 && pose != 14) { left = 0.6; right = 0.6; }        // at the bundle's straps
	if (load == 4 && pose == 0) { left = 0.95; right = 0.95; }

	if (part == 6 || part == 7) {
		float step_up = max(0.0, part == 6 ? cos(ph) : -cos(ph));
		swing(p, n, KNEE, shin - bend * step_up);
	}
	if (part >= 4 && part <= 7) {
		float side = (part == 4 || part == 6) ? 1.0 : -1.0;
		swing(p, n, HIP, thigh + stride * side * s);
	}
	if (part == 0 && thigh > 1.0) p.y = mix(HIP, p.y, 0.45);     // a skirt gathers when they sit
	if (part == 2) swing(p, n, SHOULDER, left);
	if (part == 3 || part == 14 || part == 19) swing(p, n, SHOULDER, right);   // a tool goes with the hand
	if (part == 1) swing(p, n, 1.44, -nod);
	if (part == 1 || part == 2 || part == 3 || part >= 8) {
		if (part != 18) swing(p, n, HIP, -lean);                  // a staff stands on its own
	}
	if (part != 18) p.y += rise - drop;
}

// Weathered skin, and tunics that stand out from the earth and from each other.
vec3 folk_colour(int slot, float seed) {
	if (slot == 7) return mix(vec3(0.44, 0.24, 0.13), vec3(0.15, 0.075, 0.04), fract(seed * 13.7));
	float k = fract(seed * 7.13);
	if (k < 0.30) return vec3(0.74, 0.66, 0.50);   // undyed
	if (k < 0.50) return vec3(0.62, 0.30, 0.07);   // ochre
	if (k < 0.68) return vec3(0.40, 0.07, 0.04);   // madder
	if (k < 0.86) return vec3(0.09, 0.16, 0.34);   // woad
	return vec3(0.16, 0.23, 0.09);                 // weld over woad
}
