// Zoom-adaptive cartographic territory fill shader (Pass 2):
//   - Soft, terrain-hugging inner territory tint weighted toward borders so the
//     underlying triplanar terrain, rivers, and fields stay crisp and legible
//   - Anti-aliased world-space diagonal hatching where two peoples share land
//   - Automatically dims into natural lighting across the day-night terminator.
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

global uniform float u_camera_altitude;
global uniform float u_zoom_blend;

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;

varying vec4 v_col;
varying vec4 v_secondary;   // rgb: secondary people colour (contested land), a: contested flag (0 or 1)
varying vec2 v_edge_data;   // x: radial cell pos (0 center .. 1 hex edge), y: border weight (0 interior .. 1 border)
varying vec3 v_world_dir;

void vertex() {
	v_col = COLOR;
	v_secondary = CUSTOM0;
	v_edge_data = UV;
	v_world_dir = normalize(VERTEX);
}

void fragment() {
	vec3 up = normalize(v_world_dir);
	float sun_h = dot(up, normalize(sun_dir));
	float day = mix(1.0, smoothstep(-0.14, 0.18, sun_h), day_night);
	float light_mod = mix(0.28, 1.0, day);

	// Edge-weighted inner tint: richer near civilization borders, airy in the interior
	// so mountains, forests, and farms breathe through the map overlay.
	float border_w = clamp(v_edge_data.y, 0.0, 1.0);
	float inner_wash = mix(0.045, 0.24, u_zoom_blend);
	float border_wash = mix(0.22, 0.42, u_zoom_blend);
	float alpha = mix(inner_wash, border_wash, smoothstep(0.15, 0.95, border_w));

	vec3 col = v_col.rgb;

	// Contested / shared land: clean anti-aliased cartographic diagonal hatching
	// between both peoples' colours instead of jagged triangle wedges.
	if (v_secondary.a > 0.5) {
		vec3 east = normalize(length(cross(vec3(0.0, 1.0, 0.0), up)) > 1e-4
			? cross(vec3(0.0, 1.0, 0.0), up) : vec3(1.0, 0.0, 0.0));
		vec3 north = cross(up, east);
		float stripe_freq = mix(420.0, 95.0, u_zoom_blend);
		float diag = (dot(up, east) + dot(up, north)) * stripe_freq;
		float wave = sin(diag * PI);
		float fw = max(fwidth(wave), 0.02);
		float stripe = smoothstep(-fw, fw, wave);
		col = mix(v_col.rgb, v_secondary.rgb, stripe);
		alpha = max(alpha, mix(0.18, 0.34, u_zoom_blend));
	}

	// Subtle anti-aliased hex contour edge along worked territory at regional zoom.
	float hex_edge = 1.0 - smoothstep(0.92, 1.0, v_edge_data.x);
	float contour = (1.0 - hex_edge) * (1.0 - smoothstep(0.12, 0.60, u_zoom_blend)) * 0.22;
	alpha = clamp(alpha + contour, 0.0, 0.52) * v_col.a;

	ALBEDO = col * light_mod;
	ALPHA = alpha;
}
