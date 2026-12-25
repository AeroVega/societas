// Zoom-adaptive cartographic trade, road & raid route shader (Pass 2):
//   - Planetary zoom: refined glowing trade arcs with animated flow pulses
//   - Regional zoom: organic cartographic dashed trails / worn roads hugging terrain
//   - UV.x = arc distance along route, UV.y = 0..1 across width, UV2.x = route kind
//     (0 contact dotted, 1 trade flow, 2 raid, 3 dried riverbed), UV2.y = traffic
//     and its way (SocietyView.route_flow).
shader_type spatial;
render_mode unshaded, blend_mix, cull_disabled, depth_draw_never, shadows_disabled;

global uniform float u_zoom_blend;
global uniform float u_planet_time;

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float motion_on = 1.0;
uniform bool show_routes = true;
uniform float fade = 1.0;  // One Continuous Zoom: the close-up routes come in as the camera comes down

varying vec4 v_col;
varying vec2 v_uv;
varying vec2 v_uv2;
varying vec3 v_world_dir;

void vertex() {
	v_col = COLOR;
	v_uv = UV;
	v_uv2 = UV2;
	v_world_dir = normalize(VERTEX);
}

void fragment() {
	vec3 up = normalize(v_world_dir);
	float sun_h = dot(up, normalize(sun_dir));
	float day = mix(1.0, smoothstep(-0.15, 0.18, sun_h), day_night);
	float light_mod = mix(0.35, 1.0, day);

	float d = abs(v_uv.y - 0.5) * 2.0;
	float fw = max(fwidth(d), 0.03);
	float kind = v_uv2.x;
	if (!show_routes && kind < 2.5) discard;
	// UV2.y (SocietyView.route_flow): busy signed by the way goods went
	// (+ along the path, - against it), or busy + 2 for both ways alike.
	float both = step(1.5, v_uv2.y);
	float busy = clamp(mix(abs(v_uv2.y), v_uv2.y - 2.0, both), 0.0, 1.0);
	float way = mix(sign(v_uv2.y), 0.0, both);

	// Soft anti-aliased cross-section: crisp core + dark ground-contrast casing.
	float core_w = mix(0.42, 0.54, u_zoom_blend);
	float core = 1.0 - smoothstep(core_w - fw, core_w + fw * 1.4, d);
	float casing = (1.0 - smoothstep(core_w, 0.96, d)) * 0.48;

	// Pattern along the route by kind.
	float pattern = 1.0;
	float pulse_boost = 0.0;
	if (kind < 0.5) {
		// Peoples who have met and trade nothing: fine dots, a few pixels apart at any height (a closed
		// trade route is dashed, trade_line.gdshader).
		float period = exp2(round(log2(max(length(vec2(dFdx(v_uv.x), dFdy(v_uv.x))) * 9.0, 1e-6))));
		pattern = smoothstep(0.45, 0.65, abs(fract(v_uv.x / period) - 0.5) * 2.0);
	} else if (kind > 2.5) {
		// A dried riverbed: gravel all the way down it, its edges uneven and without a casing.
		float bank = 0.72 + 0.14 * sin(v_uv.x * 61.0) + 0.10 * sin(v_uv.x * 149.0 + 2.0);
		core = 1.0 - smoothstep(bank - 0.35 - fw, bank + fw, d);
		casing = 0.0;
	} else if (kind < 1.5) {
		// Active trade route: subtle traveling golden flow pulse.
		float flow_freq = mix(14.0, 6.0, u_zoom_blend);
		// The pulse travels the way the goods go, and only while they go.
		float phase = v_uv.x * flow_freq - u_planet_time * 1.8 * motion_on * way;
		pulse_boost = pow(0.5 + 0.5 * sin(phase), 3.0) * (0.25 + 0.55 * busy) * step(0.001, busy);
		// Fine stitch texture at regional zoom so it reads like a mapped road.
		float stitch = mix(0.78 + 0.22 * sin(v_uv.x * 48.0), 1.0, u_zoom_blend);
		pattern = stitch;
	} else {
		// Raid route: urgent crimson pulse.
		float phase = v_uv.x * 16.0 - u_planet_time * 3.0 * motion_on;
		pulse_boost = pow(0.5 + 0.5 * sin(phase), 2.0) * 0.45;
	}

	vec3 casing_col = vec3(0.05, 0.04, 0.035);
	vec3 route_col = v_col.rgb * (light_mod + pulse_boost * mix(0.45, 1.15, u_zoom_blend));
	vec3 col = mix(casing_col, route_col, core);
	float alpha = clamp(max(core * 0.92, casing), 0.0, 1.0) * pattern * v_col.a * fade;
	if (alpha < 0.01) discard;

	ALBEDO = col;
	ALPHA = alpha;
}
