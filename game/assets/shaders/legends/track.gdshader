// What a legendary beast leaves on the ground: a ribbon laid over the land (scripts/legends/beast_view.gd).
// UV.x metres along it, UV.y across it, -1 to 1. Each kind of mark is worked out as a shape pressed into the
// ground and only its light and shade are laid on, so it suits whatever ground it crosses. Drawn before the
// air, which then hazes it with the land.
shader_type spatial;
render_mode blend_mix, unshaded, cull_disabled, shadows_disabled, depth_draw_never;
global uniform float u_planet_time;
uniform int kind = 0;              // the order of sim/legends.h
uniform float half_m = 10.0;       // half its width
uniform float stride_m = 1.0;      // distance between prints of the same foot
uniform float from_m = 0.0;         // where it begins
uniform float long_m = 1000.0;     // and its whole length
uniform float shown = 1.0;
uniform float pool = 0.0;           // 1: not a trail but the pool it wallows in
uniform float silt = 0.0;           // 1: not a trail but the mud it stirs up in the shallows
uniform float worn = 0.0;          // 0 fresh .. 1 nearly gone
uniform vec3 sun_ws = vec3(0.0, 1.0, 0.0);
uniform vec3 up_ws = vec3(0.0, 1.0, 0.0);
uniform float day_night = 1.0;
uniform sampler2D noise_tex : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
varying vec3 v_along;
varying vec3 v_across;

void vertex() {
	v_along = normalize((MODEL_MATRIX * vec4(TANGENT, 0.0)).xyz);
	v_across = normalize((MODEL_MATRIX * vec4(cross(NORMAL, TANGENT), 0.0)).xyz);
	// Clear of the ground it lies on, along the line of sight.
	VERTEX = (MODELVIEW_MATRIX * vec4(VERTEX, 1.0)).xyz;
	VERTEX *= 1.0 - max(0.004, min(1.0 * length(MODELVIEW_MATRIX[1].xyz) / max(length(VERTEX), 1e-9), 0.1));
	POSITION = PROJECTION_MATRIX * vec4(VERTEX, 1.0);
	VERTEX = (inverse(MODELVIEW_MATRIX) * vec4(VERTEX, 1.0)).xyz;
}

float sq(float x) { return x * x; }   // (pow of a negative number is undefined)
float grain(vec2 m, float per) { return texture(noise_tex, m / per).r; }

// The ground's height where it was disturbed (metres), and how much its colour changed there (y: 0..1).
vec2 pressed(vec2 m) {
	float u = m.y / half_m;
	float wander = 0.16 * (grain(vec2(m.x, 3.0), 260.0) - 0.5);
	u += wander;
	float a = abs(u);
	if (kind == 0) {        // sand thrown up to either side, slumped back between
		float ridge = exp(-sq((a - 0.62) / 0.17));
		float trough = exp(-sq(a / 0.40));
		float ripple = 0.35 * sin(m.x * 0.55 + 3.0 * abs(u) * half_m * 0.16) * exp(-sq((a - 0.42) / 0.20));
		float lump = grain(m, 90.0) - 0.5 + 0.35 * (grain(m, 31.0) - 0.5);
		return vec2(2.6 * ridge - 1.5 * trough + 0.5 * ripple + 1.3 * lump * smoothstep(1.0, 0.5, a), 0.55 * trough + 0.10 * ridge);
	}
	if (kind == 5) {        // deep round holes in the snow or moss, two by two, and a shallow drag between
		vec2 q = vec2(m.x / stride_m, u * 2.6);
		float side = step(0.0, q.y);
		q.x += 0.5 * side;
		vec2 d = vec2((fract(q.x) - 0.5) * 3.4, abs(q.y) - 1.35);
		float print = smoothstep(0.80, 0.40, length(d) + 0.5 * (grain(m, 9.0) - 0.5));
		float rim = exp(-sq((length(d) - 0.80) / 0.16));
		float drag = smoothstep(0.9, 0.5, abs(q.y)) * smoothstep(0.55, 0.64, grain(vec2(m.x * 0.25, m.y), 9.0));
		return vec2(0.34 * rim - 0.60 * print - 0.08 * drag, max(0.55 * print, 0.20 * drag));
	}
	// A channel pushed through reeds and mud: a wide belly's groove, and feet set out to the sides.
	float belly = smoothstep(0.42, 0.26, a + 0.10 * (grain(m, 7.0) - 0.5));
	vec2 q = vec2(m.x / stride_m + 0.5 * step(0.0, u), (abs(u) - 0.62) * 4.6);
	float foot = smoothstep(0.75, 0.45, length(vec2((fract(q.x) - 0.5) * 3.6, q.y)));
	float bank = exp(-sq((a - 0.50) / 0.10));
	return vec2(0.5 * bank - 0.6 * belly - 0.35 * foot, max(belly, 0.8 * foot));
}

void fragment() {
	vec2 m = vec2(UV.x, UV.y * half_m);
	if (pool > 0.5) {
		// Brown water in trodden mud, weed over part of it, and the sky in what is open.
		vec2 q = vec2((UV.x - from_m) / long_m * 2.0 - 1.0, UV.y);
		vec2 o = m + from_m * 1.7;
		float r = length(q) + 0.42 * (grain(o, 47.0) - 0.5) + 0.16 * (grain(o, 13.0) - 0.5);
		float water = smoothstep(0.64, 0.60, r), mud = smoothstep(0.86, 0.62, r + 0.20 * (grain(o, 5.0) - 0.5));
		float weed = water * smoothstep(0.50, 0.56, grain(o + 7.0, 19.0) + 0.22 * (grain(o, 4.0) - 0.5) + 0.25 * smoothstep(0.30, 0.62, r));
		float lit = mix(1.0, smoothstep(-0.05, 0.10, dot(normalize(up_ws), sun_ws)), day_night);
		float ripple = grain(o + vec2(u_planet_time * 0.35, 0.0), 6.0) - grain(o - vec2(0.0, u_planet_time * 0.30), 5.0);
		vec3 col = mix(vec3(0.050, 0.036, 0.020), vec3(0.020, 0.026, 0.017) + vec3(0.050, 0.068, 0.080) * smoothstep(-0.1, 0.35, ripple), water);
		col = mix(col, vec3(0.085, 0.120, 0.022) * (0.7 + 0.6 * grain(o, 2.3)), weed);
		ALBEDO = col * mix(0.10, 1.0, lit);
		ALPHA = max(water * 0.94, mud * 0.80) * shown * (1.0 - 0.6 * worn);
	} else if (silt > 0.5) {
		float late = (UV.x - from_m) / long_m;      // 1 where it is now, 0 where it was long ago: spread and settled
		float cloud = 0.6 * grain(m + vec2(0.0, u_planet_time * 0.2), 17.0) + 0.4 * grain(m - vec2(0.0, u_planet_time * 0.3), 6.0);
		float wide = smoothstep(1.0, 0.0, abs(UV.y) / mix(1.0, 0.45, late) + 0.9 * (cloud - 0.5));
		float lit = mix(1.0, smoothstep(-0.05, 0.10, dot(normalize(up_ws), sun_ws)), day_night);
		ALBEDO = vec3(0.115, 0.078, 0.038) * (0.8 + 0.5 * cloud) * mix(0.10, 1.0, lit);
		ALPHA = 0.85 * wide * late * smoothstep(1.0, 0.97, late) * shown * (1.0 - worn);
	} else {
		float px = max(length(fwidth(m)), 0.05);
		float e = max(kind == 0 ? 0.8 : 0.15, px);
		vec2 at = pressed(m);
		float dx = (pressed(m + vec2(e, 0.0)).x - at.x) / e, dy = (pressed(m + vec2(0.0, e)).x - at.x) / e;
		vec3 up = normalize(up_ws);
		vec3 n = normalize(up - v_along * dx - v_across * dy);
		float sun_h = dot(up, sun_ws);
		float day = mix(1.0, smoothstep(-0.05, 0.10, sun_h), day_night);
		float change = (dot(n, sun_ws) - sun_h) * day;
		float ends = smoothstep(0.0, 0.12, (UV.x - from_m) / long_m) * smoothstep(1.0, 0.985, (UV.x - from_m) / long_m);
		float edge = smoothstep(1.0, 0.72, abs(UV.y));
		float keep = shown * ends * edge * (1.0 - worn);
		vec3 bright = kind == 0 ? vec3(0.95, 0.76, 0.50) : vec3(0.80, 0.80, 0.76);
		vec3 dark = kind == 0 ? vec3(0.16, 0.085, 0.040) : kind == 5 ? vec3(0.075, 0.095, 0.135) : vec3(0.018, 0.022, 0.014);
		float stain = at.y * (kind == 0 ? 0.42 : kind == 5 ? 0.70 : 0.86);
		float light = max(change, 0.0) * (kind == 0 ? 0.75 : 0.6), shade = max(-change, 0.0) * 1.1;
		float a = clamp(stain + light + shade, 0.0, 0.92);
		vec3 col = (dark * (stain + shade) + bright * light) / max(stain + light + shade, 1e-4);
		if (kind == 4) col += vec3(0.05, 0.07, 0.085) * at.y * day * smoothstep(0.45, 0.6, grain(m + vec2(0.0, u_planet_time * 0.15), 11.0));   // standing water, and the sky in it
		ALBEDO = col * mix(0.10, 1.0, day);
		ALPHA = a * keep;
	}
}
