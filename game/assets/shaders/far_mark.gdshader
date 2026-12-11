// Far-range raid/abandoned mark shader for SocietyView (_marks_mm):
// Full disc visibility from orbit (places_on < 0.5); inside RegionView with
// PlacesView active (places_on >= 0.5), smoothly fades in over 540-700 km as
// PlacesView 3D ruins/LOD1 fade out.
shader_type spatial;
render_mode cull_disabled, depth_draw_never, blend_mix;

global uniform float u_zoom_blend;

uniform float places_on = 0.0;
uniform float planet_km = 6371.0;
uniform vec2 mark_handoff_km = vec2(540.0, 700.0);
uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float night_level = 0.03;

varying vec4 v_col;
varying vec3 v_world_pos;
varying vec3 v_up;
varying float v_radial;

void vertex() {
	v_col = COLOR;
	v_radial = clamp(length(VERTEX.xz), 0.0, 1.0);
	vec3 inst_origin = (MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
	if (places_on >= 0.5) {
		float cam_d_km = distance(CAMERA_POSITION_WORLD, inst_origin) * planet_km;
		VERTEX *= smoothstep(mark_handoff_km.x, mark_handoff_km.y, cam_d_km);
	}
	vec4 wp = MODEL_MATRIX * vec4(VERTEX, 1.0);
	v_world_pos = wp.xyz;
	v_up = normalize(inst_origin);
}

void fragment() {
	vec3 col = v_col.rgb;
	float alpha = v_col.a;
	if (places_on >= 0.5) {
		float cam_d_km = distance(CAMERA_POSITION_WORLD, v_world_pos) * planet_km;
		float fade_in = smoothstep(mark_handoff_km.x, mark_handoff_km.y, cam_d_km);
		float horizon_fade = 1.0 - smoothstep(1450.0, 1800.0, cam_d_km);
		float feather = 1.0 - smoothstep(0.88, 1.0, v_radial);   // the ring spans 0.62 to 0.86 of the radius
		float zoom_fade = 1.0 - smoothstep(0.25, 0.68, u_zoom_blend);
		alpha *= fade_in * horizon_fade * feather * zoom_fade * 0.85;
	}
	if (alpha <= 0.005) discard;

	float sun_h = dot(v_up, normalize(sun_dir));
	float day = mix(1.0, smoothstep(-0.12, 0.16, sun_h), day_night);
	float night = (1.0 - day) * day_night;

	ALBEDO = places_on >= 0.5 ? col * step(0.5, day_night) : vec3(0.0);
	EMISSION = places_on >= 0.5
		? col * (day_night < 0.5 ? vec3(1.0) : (vec3(0.20, 0.22, 0.26) * day + night_level * 0.35 * night))
		: col;
	ROUGHNESS = 0.94;
	SPECULAR = 0.06;
	METALLIC = 0.0;
	ALPHA = alpha;
}
