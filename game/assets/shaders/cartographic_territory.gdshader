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
	float inner_wash = mix(0.025, 0.19, u_zoom_blend);
	float border_wash = mix(0.09, 0.35, u_zoom_blend);
	float alpha = mix(inner_wash, border_wash, smoothstep(0.15, 0.95, border_w));

	vec3 col = v_col.rgb;

	// Contested / shared land: clean anti-aliased cartographic diagonal hatching
	// between both peoples' colours instead of jagged triangle wedges.
	if (v_secondary.a > 0.001) {
		// Distance east plus distance north on the sphere (radians): the
		// stripes run diagonally at the same spacing everywhere. (The old
		// form, dot(up, east) + dot(up, north), was 0 everywhere: east and
		// north are both at right angles to up, so no stripe ever showed.)
		// One seam, where longitude wraps, far from any homeland.
		float lat = asin(clamp(up.y, -1.0, 1.0));
		float lon = atan(up.z, up.x);
		float stripe_freq = mix(1200.0, 120.0, u_zoom_blend);
		float diag = (lon * cos(lat) + lat) * stripe_freq;
		float wave = sin(diag * PI);
		float fw = max(fwidth(wave), 0.02);
		float stripe = smoothstep(-fw, fw, wave);
		col = mix(v_col.rgb, v_secondary.rgb, (0.29 + 0.42 * stripe) * v_secondary.a);
		alpha = mix(alpha, max(alpha, mix(0.065, 0.24, u_zoom_blend)), v_secondary.a);
	}

	// Sprint 10: no hex edge inside worked land (the land's own patterns show
	// the fields; the outline shows where a people's land ends).
	alpha = clamp(alpha, 0.0, 0.52) * v_col.a;

	ALBEDO = col * light_mod;
	ALPHA = alpha * smoothstep(0.002, 0.022, length(VERTEX));
}
