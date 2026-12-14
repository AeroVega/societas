// Zoom-adaptive soft glowing cartographic ink border shader (Pass 2):
//   - Planetary zoom: soft glowing cartographic ink lines with dark drop-halo
//     and subtle HDR accent caught by WorldEnvironment ACES bloom
//   - Regional zoom: refined, crisp anti-aliased ink stroke hugging terrain relief
//   - War frontlines: subtle crimson pulse when war_pulse > 0.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

global uniform float u_camera_altitude;
global uniform float u_zoom_blend;
global uniform float u_planet_time;

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float war_pulse = 0.0;      // 1.0 on active war frontlines
uniform float opacity_scale = 1.0;

varying vec4 v_col;
varying vec2 v_uv;                  // x: arc length along border, y: 0..1 across ribbon width
varying vec3 v_world_dir;

void vertex() {
	v_col = COLOR;
	v_uv = UV;
	v_world_dir = normalize(VERTEX);
}

void fragment() {
	vec3 up = normalize(v_world_dir);
	float sun_h = dot(up, normalize(sun_dir));
	float day = mix(1.0, smoothstep(-0.16, 0.16, sun_h), day_night);

	// Distance from ribbon centerline: 0 at center, 1 at outer ribbon edge.
	float d = abs(v_uv.y - 0.5) * 2.0;
	float fw = max(fwidth(d), 0.025);

	// Subtle organic ink width variation along the border path.
	float grain = 0.94 + 0.06 * sin(v_uv.x * 19.0) * cos(v_uv.x * 7.3);

	// Core coloured ink stroke + crisp dark cartographic shadow halo underneath.
	float core_w = mix(0.34, 0.46, u_zoom_blend) * grain;
	float halo_w = mix(0.88, 0.98, u_zoom_blend);
	float core_mask = 1.0 - smoothstep(core_w - fw, core_w + fw * 1.3, d);
	float halo_mask = (1.0 - smoothstep(core_w * 0.55, halo_w, d)) * 0.80;
	float outer_glow = exp(-d * d * 4.5) * mix(0.14, 0.52, u_zoom_blend);

	// War frontlines breathe gently with crimson highlights.
	float pulse = 1.0;
	if (war_pulse > 0.5) {
		float wave = 0.5 + 0.5 * sin(u_planet_time * 3.2 - v_uv.x * 14.0);
		pulse = 0.85 + 0.35 * wave;
	}

	vec3 dark_ink = vec3(0.025, 0.025, 0.038);
	// Slight HDR lift at planetary zoom so ACES bloom creates a soft cartographic border glow.
	float hdr_boost = mix(0.92, 1.35, u_zoom_blend) * mix(0.45, 1.0, day) * pulse;
	vec3 ink_col = v_col.rgb * hdr_boost;

	vec3 final_col = mix(dark_ink, ink_col, clamp(core_mask + outer_glow * 0.55, 0.0, 1.0));
	float final_alpha = clamp(max(core_mask * 0.96, max(halo_mask, outer_glow * 0.62)), 0.0, 1.0);
	float walk_fade = war_pulse > 0.5 ? 1.0 : mix(0.12, 1.0, smoothstep(0.004, 0.024, u_camera_altitude));
	final_alpha *= v_col.a * opacity_scale * walk_fade * smoothstep(0.001, 0.008, length(VERTEX));

	if (final_alpha < 0.01) discard;
	ALBEDO = final_col;
	ALPHA = final_alpha;
}
