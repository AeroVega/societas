// The clouds a waterfall throws up (scripts/falls_view.gd): spray that bursts from the foot, and mist that
// climbs out of it, swells, drifts off on the wind and thins to nothing. No particle is kept: where each puff
// is follows from the clock and its own numbers. The sun lights them, the cliff shades them, and with the sun
// behind the eye they hold a rainbow.
//
// INSTANCE_CUSTOM: four numbers of each puff's own. Metres as drawn, from the foot, z the way the river goes.
shader_type spatial;
render_mode blend_mix, cull_disabled, depth_draw_never, diffuse_lambert_wrap, specular_disabled, shadows_disabled, skip_vertex_transform;

global uniform float u_planet_time;
uniform sampler3D cloud_volume : repeat_enable, filter_linear;
uniform sampler2D scene_depth : hint_depth_texture, repeat_disable, filter_nearest;
uniform float half_m = 30.0;
uniform float drop_m = 200.0;
uniform float cloud_m = 90.0;       // how big a thing it is: the height of the thick of its mist
uniform vec2 wind = vec2(0.0);      // across and along, about 0 to 1
uniform float shown = 1.0;
uniform vec3 sun_ws = vec3(0.0, 1.0, 0.0);

varying vec4 v_own;
varying float v_alpha;
varying float v_size;     // drawn units
varying float v_burst;
varying vec2 v_uv;

void vertex() {
	vec4 own = INSTANCE_CUSTOM;
	float burst = step(own.a, 0.45);
	float life = mix(9.0 + 8.0 * own.g, 1.5 + 1.3 * own.g, burst) * sqrt(clamp(cloud_m / 90.0, 0.5, 2.5));
	float beat = u_planet_time / life + own.r * 7.0;
	float t = fract(beat);
	// (each time round it starts from another place)
	vec2 again = fract(vec2(own.g * 13.7, own.b * 9.3) + floor(beat) * vec2(0.618, 0.414));
	float across = again.x * 2.0 - 1.0;
	float up = 1.0 - (1.0 - t) * (1.0 - t);
	vec3 puff = vec3(across * half_m * 1.15, 0.05 * cloud_m,  cloud_m * (0.40 * again.y - 0.10));
	puff += cloud_m * vec3(across * 0.55 * t, up * (0.70 + 1.75 * own.b), 0.15 * up + 0.60 * t * again.y);
	puff += cloud_m * vec3(wind.x, 0.12 * length(wind), wind.y) * 1.5 * t * t;
	vec3 spray = vec3(across * half_m * 1.1, 0.0, cloud_m * (0.24 * again.y - 0.04));
	spray += cloud_m * vec3(across * 0.35 * t, (0.35 + 0.95 * own.b) * 2.6 * t * (1.0 - 0.80 * t) * 0.7, (0.10 + 0.55 * again.y) * t);
	float size = cloud_m * mix(0.26 + (0.42 + 0.42 * own.b) * up, 0.10 + 0.26 * t, burst);
	v_alpha = mix(smoothstep(0.0, 0.14, t) * pow(1.0 - t, 1.2) * 0.42, smoothstep(0.0, 0.08, t) * pow(1.0 - t, 0.9) * 0.80, burst) * shown;
	v_own = own;
	v_burst = burst;
	v_size = size * length(MODEL_MATRIX[0].xyz);
	v_uv = VERTEX.xy * 2.0;
	vec4 at = VIEW_MATRIX * MODEL_MATRIX * vec4(mix(puff, spray, burst), 1.0);
	at.xy += VERTEX.xy * 2.0 * v_size;
	v_alpha *= smoothstep(0.35, 1.3, -at.z / v_size);   // the eye goes into it without a wall of white
	VERTEX = at.xyz;
	NORMAL = vec3(0.0, 0.0, 1.0);
}

void fragment() {
	float r2 = dot(v_uv, v_uv);
	if (r2 >= 1.0) discard;
	vec3 q = vec3(v_uv * mix(0.21, 0.34, v_burst), v_own.r * 3.0 + u_planet_time * mix(0.014, 0.05, v_burst));
	q.xy += v_own.gb * 4.0 - vec2(0.0, u_planet_time * mix(0.018, 0.05, v_burst));
	float lump = texture(cloud_volume, q).r;
	float wisp = texture(cloud_volume, q * 2.7 + 0.4).g;
	float n = 0.55 * lump + 0.45 * wisp;
	float ball = 1.0 - r2;
	float dens = smoothstep(0.12, 0.95, ball * 0.95 + 3.3 * (n - 0.44)) * smoothstep(0.0, 0.25, ball);

	// It meets the rock and the water without an edge.
	float depth = textureLod(scene_depth, SCREEN_UV, 0.0).r;
	vec4 behind = INV_PROJECTION_MATRIX * vec4(SCREEN_UV * 2.0 - 1.0, depth, 1.0);
	float room = VERTEX.z - behind.z / behind.w;
	dens *= smoothstep(0.0, 0.45 * v_size, room);

	NORMAL = normalize(vec3(v_uv * 0.9 + 0.7 * vec2(lump - 0.5, wisp - 0.5), 0.55 + 0.6 * sqrt(ball)));
	ALBEDO = mix(vec3(0.150, 0.200, 0.245), vec3(0.380, 0.430, 0.485), smoothstep(0.34, 0.64, n));
	ROUGHNESS = 1.0;
	BACKLIGHT = vec3(0.13);
	float day = smoothstep(-0.05, 0.3, dot(sun_ws, normalize((MODEL_MATRIX * vec4(0.0, 1.0, 0.0, 0.0)).xyz)));
	EMISSION = vec3(0.030, 0.040, 0.050) * day * ALBEDO.g / 0.43;   // the light of the open sky, that reaches in under the cliff
	vec3 ray = normalize((INV_VIEW_MATRIX * vec4(VERTEX, 0.0)).xyz);
	float bow = (degrees(acos(clamp(dot(ray, -sun_ws), -1.0, 1.0))) - 40.0) / 2.8;   // red outside, violet within
	if (bow > 0.0 && bow < 1.0) {
		vec3 hue = clamp(vec3(1.0 - abs(bow - 0.86) * 3.4, 1.0 - abs(bow - 0.55) * 3.6, 1.0 - abs(bow - 0.22) * 4.0), 0.0, 1.0);
		EMISSION += hue * 0.10 * (1.0 - v_burst) * day;
	}
	ALPHA = dens * v_alpha;
}
