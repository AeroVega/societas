// The water of a waterfall, from the lip to the foot (scripts/falls_view.gd). Three sheets hang one before
// another; each is water in free fall, so what is drawn on it draws out longer the faster it goes, and the
// sheet that leaves the rock as green glass comes apart into white ropes and then into spray.
//
// The mesh is laid out by the vertex shader. VERTEX: x across (-1 to 1), y the time since the lip (0 to 1,
// below 0 on the way to it), z which sheet. Metres as drawn; y up from the foot, z the way the river goes.
shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, diffuse_lambert_wrap, specular_disabled, shadows_disabled;

global uniform float u_planet_time;
uniform sampler2D noise_tex : repeat_enable, filter_linear_mipmap;
uniform float drop_m = 200.0;
uniform float run_m = 60.0;
uniform float half_m = 30.0;
uniform float frozen = 0.0;
uniform float shown = 1.0;

varying vec3 v_at;      // across (m), time since the lip, which sheet
varying float v_side;

float flight_time() { return max(0.62 * sqrt(2.0 * drop_m / 9.8), 1.0); }

void vertex() {
	float u = VERTEX.x;
	float s = max(VERTEX.y, 0.0);
	float k = VERTEX.z;
	float fell = s * s;
	float t = u_planet_time * (1.0 - step(0.5, frozen));
	float big = clamp(drop_m / 260.0, 0.35, 1.6);
	float gust = textureLod(noise_tex, vec2(u * half_m / 160.0 + 0.31 * k, 0.9 * s - 0.9 * t / flight_time()), 0.0).r - 0.5;
	vec3 at;
	at.x = u * half_m * (1.05 + 0.10 * fell + 0.05 * k * fell) + 9.0 * big * gust * fell;
	at.y = drop_m * (1.0 - fell) + 0.5;
	at.z = VERTEX.y < 0.0 ? VERTEX.y * 90.0 : run_m * mix(fell, s, 0.55) + big * (1.5 + k * (1.0 + 9.0 * fell)) * smoothstep(0.0, 0.2, s) + 10.0 * big * gust * fell;
	v_at = vec3(u * half_m, VERTEX.y, k);
	v_side = abs(u);
	VERTEX = at;
	NORMAL = normalize(vec3(0.0, 0.75, 1.0));
}

void fragment() {
	float s = v_at.y;
	float fell = max(s, 0.0) * max(s, 0.0);
	float k = v_at.z;
	float t = u_planet_time * (1.0 - step(0.5, frozen)) / flight_time();
	float n1 = texture(noise_tex, vec2(v_at.x / 97.0 + 0.37 * k, 0.55 * s - 0.55 * t)).r;
	float n2 = texture(noise_tex, vec2(v_at.x / 31.0 + 0.71 * k, 1.3 * s - 1.3 * t)).b;
	float n3 = texture(noise_tex, vec2(v_at.x / 9.0 + 0.13 * k, 3.1 * s - 3.1 * t)).g;
	float still = texture(noise_tex, vec2(v_at.x / 44.0 + 0.5 * k, 0.05 * s)).b;   // where the lip lets more water over
	float ropes = 0.30 * n1 + 0.27 * n2 + 0.17 * n3 + 0.26 * still;
	float ragged = 1.0 - v_side + 0.55 * (ropes - 0.5) * smoothstep(0.0, 0.3, s);
	float body = smoothstep(0.0, 0.10, ragged);
	float need = mix(0.30, 0.47, smoothstep(0.02, 0.9, fell)) + 0.055 * k;
	float strands = smoothstep(need - 0.05, need + 0.09, ropes);
	float cover = k < 0.5 ? mix(0.93, 0.60 + 0.40 * strands, smoothstep(0.0, 0.15, fell)) : strands * (0.92 - 0.14 * k);
	cover = mix(cover, max(cover, 0.9), frozen);

	float white = smoothstep(0.0, 0.13, fell + 0.24 * (ropes - 0.42) + 0.05 * k);
	vec3 glass = mix(vec3(0.030, 0.115, 0.120), vec3(0.105, 0.280, 0.270), smoothstep(0.38, 0.60, ropes));
	float light = smoothstep(0.36, 0.60, 0.5 * ropes + 0.5 * n3);
	vec3 foam = mix(vec3(0.120, 0.185, 0.215), vec3(0.400, 0.460, 0.505), light);
	vec3 ice = mix(vec3(0.070, 0.170, 0.270), vec3(0.260, 0.380, 0.520), light);
	ALBEDO = mix(mix(glass, foam, white), ice, frozen);
	ROUGHNESS = 1.0;
	SPECULAR = 0.0;
	NORMAL = normalize(NORMAL + vec3(1.6 * (n2 - 0.5), 0.0, 0.0) + vec3(1.1 * (n3 - 0.5), 0.0, 0.0));
	BACKLIGHT = vec3(0.10, 0.12, 0.125) * white;
	ALPHA = body * cover * shown * smoothstep(-0.10, -0.02, s) * (1.0 - 0.6 * smoothstep(0.90, 1.0, s) * (1.0 - frozen));
}
