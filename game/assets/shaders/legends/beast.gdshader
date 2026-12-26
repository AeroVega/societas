// A legendary beast on land or in the air (scripts/legends/beast_view.gd).
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;
#include "res://assets/shaders/air.gdshaderinc"
#include "res://assets/shaders/legends/beast_body.gdshaderinc"

uniform float low = -100.0;          // metres: below this it is in the sand or the mire, and the ground clings to it
uniform vec3 cling : source_color = vec3(0.6, 0.5, 0.4);

void vertex() {
	v_rest = vec3(VERTEX.x, -VERTEX.z, VERTEX.y);
	vec3 p = v_rest / unit;
	vec3 n = vec3(NORMAL.x, -NORMAL.z, NORMAL.y);
	move(p, n, UV, UV2);
	VERTEX = vec3(p.x, p.z, -p.y) * unit;
	NORMAL = normalize(vec3(n.x, n.z, -n.y));
	v_high = VERTEX.y;
}

void fragment() {
	if (shown < 1.0 && fract(52.9829189 * fract(dot(FRAGCOORD.xy, vec2(0.06711056, 0.00583715)))) >= shown) discard;
	float px = length(fwidth(v_rest));
	vec3 bump;
	vec4 h = hide(COLOR, px, bump);
	vec3 col = h.rgb;
	float dirt = texture(noise_tex, v_rest.xy * 0.16).r;
	float stuck = smoothstep(low + 1.2, low - 0.2, v_high + 2.2 * (dirt - 0.5));
	col = mix(col, cling * (0.8 + 0.4 * dirt), 0.85 * stuck);
	NORMAL = normalize(NORMAL - bump * 0.8);
	float thin = smoothstep(0.55, 1.0, COLOR.a);
	vec3 n_ws = normalize((INV_VIEW_MATRIX * vec4(NORMAL, 0.0)).xyz);
	float sun_h = dot(up_ws, sun_ws);
	float day = smoothstep(-0.08, 0.10, sun_h);
	float up_yet = mix(1.0, smoothstep(-0.05, 0.03, sun_h), day_night * u_air_on);
	ALBEDO = col * up_yet * step(0.5, day_night);
	ROUGHNESS = mix(h.a, 0.9, stuck);
	SPECULAR = 0.35 * up_yet;
	BACKLIGHT = col * thin * 0.9 * up_yet;
	EMISSION = day_night < 0.5 ? col : air_moonlight(col, dot(n_ws, up_ws)) * (kind == 6 ? 2.6 : 1.0) * (1.0 - day);
	// Snow and ice pass light on: a face turned from the sun is pale in its shade, not navy.
	if (kind == 10) EMISSION += col * 0.22 * day * up_yet * (1.0 - smoothstep(-0.1, 0.45, dot(n_ws, sun_ws)));
	if (kind == 3) {
		// Amber eyes that hold the light under the wing's shadow.
		float eyes = step(COLOR.a, 0.05) * smoothstep(0.80, 0.90, COLOR.r) * (1.0 - smoothstep(0.20, 0.30, COLOR.b));
		EMISSION += vec3(0.55, 0.20, 0.004) * eyes;
	}
	if (kind == 6) {
		// The small red eyes catch the light even at the cave entrance.
		float eyes = smoothstep(0.75, 0.92, COLOR.r) * (1.0 - smoothstep(0.26, 0.45, COLOR.g));
		EMISSION += vec3(0.82, 0.056, 0.008) * eyes;
	}
}
