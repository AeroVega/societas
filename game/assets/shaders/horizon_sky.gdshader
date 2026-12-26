// Low-altitude horizon sky dome (RegionView oblique views):
// Renders on an inner sphere (cull_front, radius ~1.034) only while the camera
// sits close to the surface (u_camera_altitude < 0.075), blending smoothly from
// sunlit horizon haze into azure upper sky and fading to transparent overhead / at
// night / in orbit so orbital space and night stars remain completely untouched.
shader_type spatial;
render_mode unshaded, blend_mix, cull_front, depth_draw_never, shadows_disabled;

global uniform float u_camera_altitude;
global uniform float u_zoom_blend;
global uniform float u_early_air;  // the air before oxygen (Globe.set_early_air)
global uniform float u_air_on;
global uniform vec3 u_world_origin;  // planet-space point drawn at the origin (CameraRig.world_origin)

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform vec3 tint : source_color = vec3(0.35, 0.62, 1.0);
uniform float strength = 0.6;
uniform float thickness = 0.0;

varying flat float v_scale;
varying flat vec3 v_cam_up;
varying flat vec3 v_col_horizon;
varying flat vec3 v_col_zenith;
varying vec3 v_world_pos;

void vertex() {
	float low_alt = (1.0 - smoothstep(0.028, 0.075, u_camera_altitude)) * (1.0 - smoothstep(0.15, 0.65, u_zoom_blend));
	vec3 cam_up = normalize(CAMERA_POSITION_WORLD + u_world_origin);
	vec3 sun = normalize(sun_dir);
	float sun_h = dot(cam_up, sun);
	float day_lit = mix(1.0, smoothstep(-0.14, 0.22, sun_h), day_night);
	v_cam_up = cam_up;
	if (low_alt <= 0.002 || day_lit <= 0.002) {
		VERTEX = vec3(0.0);
		v_scale = 0.0;
		v_col_horizon = vec3(0.0);
		v_col_zenith = vec3(0.0);
		v_world_pos = vec3(0.0);
	} else {
		float dusk = day_night * exp(-pow((sun_h + 0.01) / 0.11, 2.0));
		float bright = clamp(0.82 + 0.28 * strength, 0.75, 1.15);
		vec3 air_tint = mix(vec3(1.0), clamp(tint / vec3(0.35, 0.62, 1.0), vec3(0.65), vec3(1.45)), 0.40);
		vec3 horizon_col = vec3(0.44, 0.64, 0.82) * mix(vec3(1.0), vec3(1.08, 0.96, 0.84), clamp(thickness * 0.5, 0.0, 1.0)) * air_tint;
		vec3 zenith_col = vec3(0.09, 0.26, 0.54) * air_tint;
		horizon_col = mix(horizon_col, vec3(0.78, 0.55, 0.33), u_early_air);
		zenith_col = mix(zenith_col, vec3(0.46, 0.29, 0.16), u_early_air);
		v_col_horizon = mix(horizon_col, vec3(0.88, 0.42, 0.18), dusk * 0.58) * bright;
		v_col_zenith = mix(zenith_col, vec3(0.24, 0.20, 0.34), dusk * 0.58) * bright;
		v_scale = low_alt * day_lit;
		v_world_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	}
}

void fragment() {
	if (v_scale <= 0.002) discard;

	vec3 ray_ws = normalize(v_world_pos - CAMERA_POSITION_WORLD);
	float elev = dot(ray_ws, v_cam_up);
	float sky_t = clamp((elev + 0.14) / 0.44, 0.0, 1.0);
	float st = sqrt(sky_t);
	vec3 col = mix(v_col_horizon, v_col_zenith, st);

	float alpha = clamp(v_scale, 0.0, 1.0);
	// Seen from above most of the air, it thins into space with the height a ray passes at.
	vec3 eye = CAMERA_POSITION_WORLD + u_world_origin;
	float above = length(eye) - 1.0;
	float passes = dot(ray_ws, eye) < 0.0 ? length(cross(ray_ws, eye)) - 1.0 : above;
	alpha *= mix(1.0, exp(-max(passes, 0.0) / 0.0075) * (1.0 - smoothstep(0.016, 0.028, passes)), smoothstep(0.010, 0.024, above));
	// Behind the air pass it shows only where a pixel is part land, part sky: between that pass's haze and the far sea in colour.
	alpha *= mix(1.0, smoothstep(0.00024, 0.0011, u_camera_altitude), u_air_on);
	col = mix(col, mix(vec3(0.19, 0.30, 0.46), vec3(0.40, 0.26, 0.14), u_early_air) * v_scale, u_air_on);
	if (alpha <= 0.004) discard;

	ALBEDO = col;
	EMISSION = col;
	ALPHA = alpha;
}
