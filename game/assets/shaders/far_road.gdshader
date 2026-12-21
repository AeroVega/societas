// Far-range road ribbon shader for PlacesView (_far_roads):
// Draws deduplicated dry trade-route roads from 195-290 km out to 1,500+ km
// in a single draw call, handing over smoothly from 3D ways/LOD1 models with
// soft feathered edges and world lighting.
shader_type spatial;
render_mode cull_disabled, depth_draw_never, blend_mix;

global uniform float u_zoom_blend;
global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float night_level = 0.03;
uniform float planet_km = 6371.0;
uniform vec2 road_handoff_km = vec2(195.0, 290.0);

varying vec3 v_world_pos;
varying vec3 v_up;
varying vec2 v_uv;
varying float v_paved;

void vertex() {
	if (u_zoom_blend > 0.98) {
		VERTEX = vec3(0.0);
		v_world_pos = vec3(0.0);
		v_up = vec3(0.0, 1.0, 0.0);
		v_uv = vec2(0.0);
		v_paved = 0.0;
	} else {
		vec4 wp = MODEL_MATRIX * vec4(VERTEX, 1.0);
		v_world_pos = wp.xyz;
		v_up = normalize(v_world_pos + u_world_origin);
		v_uv = UV;
		v_paved = COLOR.a;
		vec3 to_cam = CAMERA_POSITION_WORLD - wp.xyz;
		float cam_d = length(to_cam);
		float m_per = max(planet_km, 1.0) * 1000.0;
		float pull = clamp(cam_d * 0.0018, 5.0 / m_per, 900.0 / m_per);
		VERTEX += transpose(mat3(MODEL_MATRIX)) * ((to_cam / max(cam_d, 1e-9)) * pull);
	}
}

void fragment() {
	if (u_zoom_blend > 0.98) discard;
	float cam_d_km = distance(CAMERA_POSITION_WORLD, v_world_pos) * planet_km;
	float fade_in = smoothstep(road_handoff_km.x, road_handoff_km.y, cam_d_km);
	float horizon_fade = 1.0 - smoothstep(1450.0, 1820.0, cam_d_km);
	float edge_fade = 1.0 - smoothstep(0.32, 1.0, abs(v_uv.x));
	float zoom_fade = 1.0 - smoothstep(0.24, 0.68, u_zoom_blend);
	float alpha = fade_in * horizon_fade * edge_fade * zoom_fade * mix(0.54, 0.70, v_paved);
	if (alpha <= 0.005) discard;

	vec3 track_col = vec3(0.31, 0.25, 0.18);
	vec3 paved_col = vec3(0.47, 0.44, 0.38);
	vec3 col = mix(track_col, paved_col, v_paved);

	float sun_h = dot(v_up, normalize(sun_dir));
	float day = mix(1.0, smoothstep(-0.12, 0.16, sun_h), day_night);
	float night = (1.0 - day) * day_night;

	ALBEDO = col * step(0.5, day_night);
	EMISSION = col * (day_night < 0.5 ? vec3(1.0) : (vec3(0.20, 0.22, 0.26) * day + night_level * 0.35 * night));
	ROUGHNESS = 0.92;
	SPECULAR = 0.08;
	METALLIC = 0.0;
	ALPHA = alpha;
}
