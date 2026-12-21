// Short-range occlusion for the continuous surface. Work in camera-relative
// metres so the same kernel covers a doorway on planets of different sizes.
shader_type spatial;
render_mode unshaded, blend_mix, fog_disabled, cull_disabled, depth_draw_never, depth_test_disabled;

uniform sampler2D scene_depth : hint_depth_texture, repeat_disable, filter_nearest;
uniform float metres;
uniform vec3 sun_ws;
uniform vec3 up_ws;
uniform float strength;

void vertex() {
	POSITION = vec4(VERTEX.xy, 1.0, 1.0);
}

vec3 position_m(vec2 uv, mat4 inv_proj) {
	float depth = textureLod(scene_depth, uv, 0.0).r;
	vec4 v = inv_proj * vec4(uv * 2.0 - 1.0, depth, 1.0);
	return v.xyz * (metres / max(v.w, 1e-7));
}

void fragment() {
	vec3 p = position_m(SCREEN_UV, INV_PROJECTION_MATRIX);
	float fade = strength * (1.0 - smoothstep(380.0, 1250.0, -p.z));
	if (fade <= 0.001) discard;
	vec3 sun = mat3(VIEW_MATRIX) * sun_ws;
	vec3 up = mat3(VIEW_MATRIX) * up_ws;
	float pixel_m = -2.0 * p.z / (VIEWPORT_SIZE.x * PROJECTION_MATRIX[0][0]);
	// A step towards the light must be behind a visible surface, but still
	// inside its approximate thickness. Don't project across gaps to the sky.
	float shade = 0.0;
	float grain = fract(52.982 * fract(dot(floor(FRAGCOORD.xy), vec2(0.06711, 0.005837))));
	for (int i = 0; i < 32; i++) {
		float t = (float(i) + 0.5 + 0.55 * grain) / 32.0;
		float reach = 0.09 + t * (5.0 + 18.0 * t);
		vec3 q = p + up * (0.06 + 0.68 * pixel_m) + sun * reach;
		vec4 clip = PROJECTION_MATRIX * vec4(q / metres, 1.0);
		vec2 uv = 0.5 + 0.5 * clip.xy / max(clip.w, 1e-9);
		if (clip.w <= 0.0 || any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
		vec3 hit = position_m(uv, INV_PROJECTION_MATRIX);
		float dz = hit.z - q.z;
		float blocked = smoothstep(0.04, 0.15 + pixel_m, dz) * (1.0 - smoothstep(0.39 + pixel_m, 0.85 + pixel_m + reach * 0.095, dz));
		// Reject the same sloping surface at shallow camera angles.
		blocked *= smoothstep(0.04, 0.22 + pixel_m, dot(hit - p, up));
		shade = max(shade, blocked * (1.0 - smoothstep(6.0, 23.0, reach)));
	}
	// Local horizon around the foot of a trunk or wall, including its unlit side.
	float cavity = 0.0;
	for (int i = 0; i < 12; i++) {
		float angle = float(i) * 2.4 + grain;
		float radius = 1.0 + (float(i) + 0.5) * min(1.65, 0.19 / pixel_m);
		vec2 uv = SCREEN_UV + vec2(cos(angle), sin(angle)) * radius / VIEWPORT_SIZE;
		vec3 offset = position_m(uv, INV_PROJECTION_MATRIX) - p;
		float dist = length(offset);
		cavity += smoothstep(0.30, 0.84, dot(offset, up) / max(0.01, dist)) * (1.0 - smoothstep(1.0, 5.0, dist));
	}
	ALBEDO = vec3(0.008, 0.013, 0.022);
	ALPHA = fade * min(0.73, 0.49 * shade + 0.085 * cavity);
}
