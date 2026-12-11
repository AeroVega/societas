// Zoom-adaptive organic settlement cluster & planetary beacon shader (Pass 2):
// Single batched MultiMeshInstance3D containing two tagged sub-geometries (via UV.y):
//   - UV.y > 0.5: Planetary cartographic beacon medallion (visible from orbit, fades
//                 out smoothly at regional zoom so no flat dots clutter close-ups)
//   - UV.y <= 0.5: Organic low-poly miniature settlement cluster (pitched roofs,
//                  courtyard plaza, warm dusk/night hearth windows) hugging terrain.
// INSTANCE_CUSTOM: x = pop_norm (0..1), y = way (0 forage, 1 farm, 2 herd),
//                  z = status alert, w = settlement level (-1 band, -2 camp, 0..3 built areas).
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;

global uniform float u_camera_altitude;
global uniform float u_zoom_blend;
global uniform float u_planet_time;

uniform vec3 sun_dir = vec3(1.0, 0.0, 0.0);
uniform float day_night = 1.0;
uniform float night_level = 0.03;
uniform float huts_shown = 1.0;  // sprint 13: 0 where the places' models stand for the village (region view)
uniform float cluster_near = 0.072;   // ~460 km / 6371 km where regional clusters start scaling in
uniform float cluster_blend = 0.014;  // ~90 km blend width around cluster_near

// Peoples You Can Tell Apart: each instance (the snapshot's groups in order) reads its people's wall and roof
// colours from this texture (society_view.gd _sync_cluster_look): 256 wide, a pair of rows (wall, roof) per
// 256 instances; alpha 0 = no look, the cluster keeps its generic colours.
uniform sampler2D cluster_look : source_color, filter_nearest, repeat_disable;
uniform float people_blend = 0.85;

varying flat vec3 v_own_wall;
varying flat vec3 v_own_roof;
varying flat float v_own;
varying vec4 v_col;
varying vec4 v_custom;
varying vec2 v_uv;
varying vec3 v_world_pos;
varying vec3 v_world_normal;
varying float v_is_beacon;
varying float v_part_type;   // 0 = ground clearing, 0.5 = walls, 1.0 = roof/hearth

void vertex() {
	v_col = COLOR;
	v_custom = INSTANCE_CUSTOM;
	v_uv = UV;
	v_is_beacon = step(0.5, UV.y);
	v_part_type = UV.x;
	int inst = int(INSTANCE_ID);
	ivec2 look_at = ivec2(inst % 256, ((inst / 256) % 4) * 2);
	vec4 lw = texelFetch(cluster_look, look_at, 0);
	v_own = lw.a;
	v_own_wall = lw.rgb;
	v_own_roof = texelFetch(cluster_look, look_at + ivec2(0, 1), 0).rgb;

	// Scale beacon vs 3D cluster smoothly in vertex space so hidden parts collapse cleanly.
	float beacon_vis = smoothstep(0.32, 0.72, u_zoom_blend);
	float cluster_vis = 1.0 - smoothstep(0.28, 0.68, u_zoom_blend);
	float part_scale = mix(cluster_vis, beacon_vis, v_is_beacon);
	// Sprint 11 (playtest): the settlement's level (INSTANCE_CUSTOM.w: 0 farmsteads, 1 hamlet,
	// 2 village, 3 town) shows the first 1, 3 or all 7 huts (each hut's index is UV.y / 0.05).
	if (v_is_beacon < 0.5) {
		float hut = floor(UV.y / 0.05 + 0.5);
		float level = INSTANCE_CUSTOM.w;
		float shown = level < 0.5 ? 1.0 : (level < 1.5 ? 3.0 : 7.0);
		if (hut >= shown || level < 0.0) {
			part_scale = 0.0;
		} else if (huts_shown < 0.5) {
			vec3 inst_origin = (MODEL_MATRIX * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
			float cam_d = distance(CAMERA_POSITION_WORLD, inst_origin);
			part_scale *= 0.72 * smoothstep(cluster_near - cluster_blend, cluster_near + cluster_blend, cam_d);
		}
	}
	VERTEX *= part_scale;

	vec4 wp = MODEL_MATRIX * vec4(VERTEX, 1.0);
	v_world_pos = wp.xyz;
	v_world_normal = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
}

void fragment() {
	vec3 up = normalize(v_world_pos);
	vec3 sun = normalize(sun_dir);
	float sun_h = dot(up, sun);
	float day = mix(1.0, smoothstep(-0.12, 0.16, sun_h), day_night);
	float night = (1.0 - day) * day_night;

	float beacon_vis = smoothstep(0.32, 0.72, u_zoom_blend);
	float cluster_vis = 1.0 - smoothstep(0.28, 0.68, u_zoom_blend);

	if (v_is_beacon > 0.5) {
		if (beacon_vis <= 0.02) discard;
		// Soft-edged glowing cartographic medallion from orbit.
		vec2 p = (v_uv - vec2(0.5, 0.75)) * vec2(2.0, 4.0);
		// Portable camps read as diamonds or rings; established places are filled discs.
		float r = v_custom.w == -1.0 ? abs(p.x) + abs(p.y) : length(p);
		if (r > 1.0) discard;
		float core = 1.0 - smoothstep(0.25, 0.62, r);
		float rim = (1.0 - smoothstep(0.62, 0.92, r)) * smoothstep(0.45, 0.65, r);
		if (v_custom.w < 0.0) core = (1.0 - smoothstep(0.75, 0.95, r)) * smoothstep(0.37, 0.57, r);
		float alert = v_custom.z;
		float pulse = alert > 0.4 ? (0.85 + 0.25 * sin(u_planet_time * 4.0)) : 1.0;

		vec3 base = mix(vec3(0.07, 0.06, 0.05), v_col.rgb, core);
		base = mix(base, vec3(0.05, 0.05, 0.07), rim * 0.75);
		// Warm hearth glow on the night side; subtle HDR accent on status beacons.
		vec3 hearth = mix(v_col.rgb, vec3(1.15, 0.78, 0.34), 0.45) * (0.45 + 0.65 * day + 0.55 * night) * pulse;
		ALBEDO = base * 0.2;
		EMISSION = mix(base, hearth, core) * beacon_vis;
		ROUGHNESS = 0.6;
		SPECULAR = 0.1;
	} else {
		if (cluster_vis <= 0.02) discard;
		// Organic miniature settlement cluster: ground plaza, timber/stone walls, terracotta/thatch roofs.
		vec3 nw = normalize(v_world_normal);
		float ndotl = max(dot(nw, sun), 0.0);
		float way = v_custom.y;     // 0 foragers, 1 farmers, 2 herders
		float alert = v_custom.z;

		// Natural architectural palette subtly keyed to way of life & status.
		vec3 plaza_col = vec3(0.20, 0.17, 0.12);
		vec3 wall_col = mix(vec3(0.68, 0.60, 0.48), vec3(0.76, 0.72, 0.64), step(0.5, way));
		vec3 thatch_roof = mix(vec3(0.58, 0.46, 0.30), vec3(0.66, 0.44, 0.28), step(0.5, way));
		if (huts_shown < 0.5) {
			wall_col *= 0.62;
			thatch_roof *= 0.68;
		}
		// A people's own wall and roof colour (the shading below still modulates them).
		wall_col = mix(wall_col, v_own_wall, people_blend * v_own);
		thatch_roof = mix(thatch_roof, v_own_roof, people_blend * v_own);
		// In regional view keep roofs natural warm thatch/terracotta, warming when under stress.
		float status_w = (huts_shown < 0.5) ? (0.18 + 0.45 * alert) : (0.48 + 0.32 * alert);
		status_w *= 1.0 - 0.6 * v_own;   // the people's roof stays its own; stress still shows (alert glow, beacon)
		vec3 roof_col = mix(thatch_roof, v_col.rgb * ((huts_shown < 0.5) ? 0.82 : 1.0), status_w);

		vec3 col = v_part_type < 0.25 ? plaza_col : (v_part_type < 0.72 ? wall_col : roof_col);
		// Slight ambient occlusion at building bases.
		float ao = v_part_type < 0.25 ? 0.80 : (v_part_type < 0.72 ? 0.88 : 1.0);

		// Warm hearth-fire glow on central roofs & windows at dusk/night, or warning pulse when hungry.
		float hearth_mask = step(0.30, v_part_type) * step(v_part_type, 0.72);
		vec3 night_hearth = vec3(1.25, 0.76, 0.28) * hearth_mask * (0.12 + 0.88 * night);
		vec3 alert_glow = alert > 0.4 ? v_col.rgb * alert * (0.25 + 0.2 * sin(u_planet_time * 4.2)) : vec3(0.0);

		ALBEDO = col * ao;
		ROUGHNESS = v_part_type > 0.72 ? 0.82 : 0.90;
		METALLIC = 0.0;
		SPECULAR = 0.14;
		// Gentle daytime skylight fill keeps shaded roof slopes warm terracotta instead of pitch black.
		vec3 sky_fill = col * ao * vec3(0.20, 0.22, 0.26) * day + col * night_level * 0.35 * night;
		EMISSION = (sky_fill + night_hearth * (0.35 + 0.65 * v_custom.x) + alert_glow + col * (0.14 + 0.12 * ndotl) * (1.0 - day_night));
	}
}
