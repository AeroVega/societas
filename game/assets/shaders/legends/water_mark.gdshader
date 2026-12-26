// The sea about a legendary beast (scripts/legends/beast_view.gd): foam where its back breaks the surface,
// the wake behind it, the water it has stirred, and what a rimbore breaks in the ice.
// A flat square centred on the animal, UV -1 to 1 across it, `reach_m` metres to each side: x to its right, y ahead.
// (Mode 3 is a flat strip along its round instead: UV.x metres along it, UV.y -1 to 1 across.) Drawn before the air.
shader_type spatial;
render_mode blend_mix, cull_disabled, shadows_disabled, depth_draw_never;
global uniform float u_planet_time;
uniform int mode = 0;              // 0 about a body, 1 a hole in the ice, 2 water it has changed for a long way round, 3 a lead
uniform float head_m = 0.0;        // mode 3: how far along its round its head is,
uniform float long_m = 1000.0;     // and how long the round is
uniform vec2 body_m = vec2(6.0, 20.0);   // half its width and half its length where it meets the surface
uniform float ahead_m = 0.0;       // how far before the middle that part lies
uniform float reach_m = 100.0;
uniform float broken = 0.0;        // how far it stands out of the water, 0..1
uniform float speed = 1.0;         // metres a second
uniform float wake = 1.0;          // how strongly its wake's two arms show
uniform float shown = 1.0;
uniform float own = 0.0;
uniform float refrozen = 0.0;
uniform vec3 stain : source_color = vec3(0.12, 0.30, 0.20);
uniform vec3 up_ws = vec3(0.0, 1.0, 0.0);
uniform vec3 sun_ws = vec3(0.0, 1.0, 0.0);
uniform sampler2D noise_tex : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;

void vertex() {
	// Clear of the sea's own surface, along the line of sight: at least three metres, for its tiles sag and round.
	VERTEX = (MODELVIEW_MATRIX * vec4(VERTEX, 1.0)).xyz;
	VERTEX *= 1.0 - max(0.003, min(3.0 * length(MODELVIEW_MATRIX[1].xyz) / max(length(VERTEX), 1e-9), 0.1));
	POSITION = PROJECTION_MATRIX * vec4(VERTEX, 1.0);
	VERTEX = (inverse(MODELVIEW_MATRIX) * vec4(VERTEX, 1.0)).xyz;
}

float sq(float x) { return x * x; }   // (pow of a negative number is undefined)
float grain(vec2 m, float per) { return texture(noise_tex, m / per).r; }

vec2 hash22(vec2 p) {
	vec3 q = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
	q += dot(q, q.yzx + 33.33);
	return fract((q.xx + q.yz) * q.zy);
}

void fragment() {
	vec2 m = mode == 3 ? vec2(UV.x, UV.y * reach_m) : UV * reach_m;
	float t = u_planet_time;
	float r = length(m) / reach_m;
	float rim = 1.0 - smoothstep(0.72, 1.0, r);
	vec3 col = vec3(0.55, 0.63, 0.66);
	float a = 0.0;
	ROUGHNESS = 0.8;
	SPECULAR = 0.1;
	if (mode == 0) {
		vec2 q = vec2(m.x, m.y - ahead_m);
		// How far outside the body's outline, metres.
		float k = length(q / body_m);
		float out_m = (k - 1.0) * min(body_m.x, body_m.y) * mix(1.0, 1.6, clamp(k - 1.0, 0.0, 1.0));
		float f1 = grain(m + vec2(0.0, t * speed), 13.0), f2 = grain(m * 1.7 - vec2(t * 0.6, -t * speed * 0.9), 9.0);
		float foam = smoothstep(0.80, 1.25, f1 + f2 + 0.30 * (grain(m + vec2(0.0, t * speed), 3.1) - 0.5));
		float lap = exp(-sq(out_m / (1.6 + 0.8 * sin(t * 0.8 + own)))) * smoothstep(-2.5, 0.0, out_m);
		a = lap * (0.35 + 0.65 * foam) * broken;
		// Two arms of a wake, and the smooth water between them.
		float back = -(m.y - ahead_m) + body_m.y * 0.4;
		float open_at = body_m.x * 0.8 + back * 0.34;
		float arm = exp(-sq((abs(m.x) - open_at) / (1.2 + 0.045 * back))) * step(0.0, back);
		float fade_back = exp(-back / (reach_m * 0.42));
		float crest = 0.5 + 0.5 * sin((abs(m.x) * 0.55 + back * 0.32) * 1.1);
		a += arm * fade_back * smoothstep(0.1, 1.5, speed) * broken * (0.25 + 0.55 * foam * crest) * wake;
		float trail = smoothstep(open_at, open_at * 0.35, abs(m.x)) * step(0.0, back) * fade_back;
		a += trail * broken * 0.30 * smoothstep(0.3, 1.5, speed) * foam * foam;
		// Rings that spread from it while it lies still.
		float ring = sin(out_m * 0.62 - t * 1.6) * exp(-max(out_m, 0.0) / 16.0) * smoothstep(0.0, 1.0, out_m);
		a += 0.10 * max(ring, 0.0) * broken;
		// Where it has just gone under: a slick of smooth, dark water.
		float slick = smoothstep(1.7, 0.6, k + 0.4 * (f1 - 0.5)) * (1.0 - broken);
		col = mix(col, vec3(0.018, 0.060, 0.075), clamp(slick, 0.0, 1.0) * step(a, 0.08));
		a = max(a, 0.30 * slick);
	} else if (mode == 1) {
		// Slabs it has heaved aside, and the black water between them, skinned over where it has not been lately.
		float ang = atan(m.y, m.x);
		float edge = 0.66 + 0.07 * sin(ang * 2.0 + own) + 0.05 * sin(ang * 5.0 + own * 2.3) + 0.24 * (grain(m + own, 90.0) - 0.5);
		float inside = smoothstep(edge + 0.012, edge - 0.012, r);
		// (bent by noise, so that no two breaks run straight or alike)
		vec2 g = (m + 5.0 * vec2(grain(m + own, 61.0) - 0.5, grain(m - own, 53.0) - 0.5)) / 7.5 + own;
		vec2 id = floor(g);
		float d1 = 9.0, d2 = 9.0;
		vec2 who = vec2(0.0);
		for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) {
			vec2 c = id + vec2(float(i), float(j));
			vec2 h = hash22(c);
			vec2 at = c + 0.15 + 0.7 * h + 0.05 * sin(t * 0.25 + h * 40.0);
			float d = max(abs(dot(g - at, normalize(h - 0.5))), abs(dot(g - at, normalize((h - 0.5).yx * vec2(-1.0, 1.0)))));
			if (d < d1) { d2 = d1; d1 = d; who = h; } else if (d < d2) { d2 = d; }
		}
		float slab = smoothstep(0.035, 0.07, d2 - d1) * step(0.34 + 0.75 * (1.0 - smoothstep(0.10, edge, r)), who.x + 0.25);
		vec3 sea = vec3(0.006, 0.022, 0.030);
		vec3 ice = mix(vec3(0.23, 0.31, 0.38), vec3(0.42, 0.50, 0.57), who.y) * (0.82 + 0.36 * grain(m, 6.0));
		col = mix(sea, ice, max(slab, 0.72 * refrozen * (0.6 + 0.4 * grain(m, 12.0))));
		// The lip where slabs lie on each other.
		float lip = exp(-sq((r - edge - 0.03) / 0.035)) * smoothstep(0.42, 0.60, grain(m, 8.0));
		a = max(inside, 0.85 * lip);
		col = mix(col, vec3(0.50, 0.57, 0.63), lip * (1.0 - inside));
		float water_here = inside * (1.0 - slab) * (1.0 - refrozen);
		ROUGHNESS = mix(0.85, 0.12, water_here);
		SPECULAR = mix(0.2, 0.5, water_here);
	} else if (mode == 3) {
		// Black water with drifting floes where it has just been, skinned over where it has not been for longest.
		float since = mod(head_m - UV.x, long_m) / long_m;      // 0 just passed, near 1 about to come again
		float old = smoothstep(0.30, 0.92, since);
		float ragged = 0.60 + 0.34 * (grain(m, 70.0) - 0.5) + 0.16 * (grain(m, 17.0) - 0.5);
		float off = abs(UV.y);
		float inside = smoothstep(ragged + 0.025, ragged - 0.025, off);
		vec2 g = (m + 6.0 * vec2(grain(m, 71.0) - 0.5, grain(m.yx, 59.0) - 0.5)) / 9.0;
		vec2 id = floor(g);
		float d1 = 9.0, d2 = 9.0;
		vec2 who = vec2(0.0);
		for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) {
			vec2 c = id + vec2(float(i), float(j));
			vec2 h = hash22(c);
			vec2 at = c + 0.15 + 0.7 * h + 0.06 * sin(t * 0.21 + h * 40.0);
			float d = length(g - at);
			if (d < d1) { d2 = d1; d1 = d; who = h; } else if (d < d2) { d2 = d; }
		}
		// Floes: more of them toward the sides, and more as it closes over.
		float floe = smoothstep(0.07, 0.14, d2 - d1) * step(0.80 - 0.35 * smoothstep(0.2, ragged, off) - 0.45 * old, who.x);
		vec3 sea = mix(vec3(0.010, 0.050, 0.062), vec3(0.17, 0.27, 0.33), old * (0.65 + 0.35 * grain(m, 23.0)));
		vec3 ice = mix(vec3(0.52, 0.62, 0.68), vec3(0.74, 0.79, 0.83), who.y) * (0.90 + 0.20 * grain(m, 5.0));
		col = mix(sea, ice, floe);
		// The broken lip either side.
		float lip = exp(-sq((off - ragged - 0.035) / 0.045)) * smoothstep(0.35, 0.62, grain(m, 11.0));
		col = mix(col, vec3(0.66, 0.73, 0.78), lip * (1.0 - inside));
		a = max(inside, 0.9 * lip);
		float water_here = inside * (1.0 - floe) * (1.0 - old);
		ROUGHNESS = mix(0.85, 0.12, water_here);
		SPECULAR = mix(0.2, 0.5, water_here);
	} else {
		float cloudy = grain(m + vec2(t * 0.4, 0.0), reach_m * 1.1) * 0.6 + grain(m - vec2(0.0, t * 0.3), reach_m * 0.37) * 0.4;
		a = 0.55 * smoothstep(1.0, 0.0, r + 0.9 * (cloudy - 0.5)) * smoothstep(0.30, 0.62, cloudy);
		col = stain;
	}
	float up_yet = smoothstep(-0.05, 0.03, dot(up_ws, sun_ws));
	ALBEDO = col * up_yet;
	SPECULAR *= up_yet;
	EMISSION = col * 0.02 * (1.0 - up_yet);
	NORMAL = normalize((VIEW_MATRIX * vec4(up_ws, 0.0)).xyz);
	ALPHA = clamp(a, 0.0, 1.0) * mix(rim, 1.0, float(mode >= 2)) * shown;
}
