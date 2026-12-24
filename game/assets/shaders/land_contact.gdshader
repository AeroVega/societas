// Short-range occlusion and river reflections. Work in camera-relative
// metres so the same kernel covers a doorway on planets of different sizes.
shader_type spatial;
render_mode unshaded, blend_mix, fog_disabled, cull_disabled, depth_draw_never, depth_test_disabled;

uniform sampler2D scene_depth : hint_depth_texture, repeat_disable, filter_nearest;
uniform sampler2D scene_colour : hint_screen_texture, repeat_disable, filter_linear_mipmap;
uniform sampler2D surface_data : hint_normal_roughness_texture, repeat_disable, filter_nearest;
uniform float metres;
uniform vec3 sun_ws;
uniform vec3 up_ws;
uniform float strength;

void vertex() {
	POSITION = vec4(VERTEX.xy, 1.0, 1.0);
}

// Fast view-space position from depth without full 4x4 matrix multiply per sample.
vec3 position_m_fast(vec2 uv, vec4 p_inv) {
	float depth = textureLod(scene_depth, uv, 0.0).r;
	float z = -metres / max(depth * p_inv.z + p_inv.w, 1e-7);
	vec2 ndc = uv * 2.0 - 1.0;
	return vec3(ndc * p_inv.xy * (-z), z);
}

// Trace a reflection in the opaque scene. Return confidence separately so
// an off-screen tree or a missed ray leaves the sky reflection intact.
vec4 reflected_scene(vec3 p, vec3 normal_vs, vec3 up, mat4 proj, vec4 p_inv, float pixel_m) {
	vec3 ray = reflect(normalize(p), normal_vs);
	if (dot(ray, up) < 0.015) return vec4(0.0);
	float inv_m = 1.0 / metres;
	float front = 0.0;
	for (int i = 1; i <= 24; i++) {
		float t = float(i) / 24.0;
		float reach = 0.18 + t * (7.0 + 106.0 * t);
		vec3 q = p + ray * reach;
		vec4 clip = proj * vec4(q * inv_m, 1.0);
		if (clip.w <= 0.0) break;
		vec2 uv = 0.5 + 0.5 * clip.xy / clip.w;
		vec2 border = min(uv, 1.0 - uv);
		if (min(border.x, border.y) <= 0.0) break;
		vec3 hit = position_m_fast(uv, p_inv);
		if (hit.z < q.z) {
			front = reach;
			continue;
		}
		// Refine across the first depth crossing to resolve slim bridge
		// piers. Reject foreground silhouettes and the water surface itself.
		float back = reach;
		for (int j = 0; j < 4; j++) {
			float mid = (front + back) * 0.5;
			vec3 m = p + ray * mid;
			vec4 c = proj * vec4(m * inv_m, 1.0);
			vec2 sample_uv = 0.5 + 0.5 * c.xy / c.w;
			vec3 h = position_m_fast(sample_uv, p_inv);
			if (h.z >= m.z) {
				back = mid;
				hit = h;
				uv = sample_uv;
			} else {
				front = mid;
			}
		}
		float gap = hit.z - (p.z + ray.z * back);
		float confident = 1.0 - smoothstep(0.48, 1.9 + 2.0 * pixel_m, gap);
		confident *= smoothstep(0.12, 0.55, dot(hit - p, up));
		confident *= smoothstep(0.0, 0.055, min(border.x, border.y)) * (1.0 - smoothstep(65.0, 113.0, back));
		if (confident > 0.0) {
			vec3 colour = textureLod(scene_colour, uv, 0.85 + 0.017 * back).rgb;
			return vec4(colour, confident);
		}
	}
	return vec4(0.0);
}

void fragment() {
	// Standard perspective inverse-projection coefficients:
	// x_v = ndc.x * (-z_v) / P[0][0], y_v = ndc.y * (-z_v) / P[1][1],
	// w_inv = depth * invP[2][3] + invP[3][3], z_v = -1 / w_inv.
	vec4 p_inv = vec4(1.0 / PROJECTION_MATRIX[0][0], 1.0 / PROJECTION_MATRIX[1][1],
		INV_PROJECTION_MATRIX[2][3], INV_PROJECTION_MATRIX[3][3]);
	vec3 p = position_m_fast(SCREEN_UV, p_inv);
	float fade = strength * (1.0 - smoothstep(380.0, 1250.0, -p.z));
	vec3 sun = mat3(VIEW_MATRIX) * sun_ws;
	vec3 up = mat3(VIEW_MATRIX) * up_ws;
	float pixel_m = -2.0 * p.z / (VIEWPORT_SIZE.x * PROJECTION_MATRIX[0][0]);
	float inv_m = 1.0 / metres;
	// A step towards the light must be behind a visible surface, but still
	// inside its approximate thickness. Don't project across gaps to the sky.
	float shade = 0.0;
	// Each pixel of a group of four starts a quarter step on from the last; the group shares its result below.
	ivec2 cell = ivec2(FRAGCOORD.xy) % 2;
	float cavity = 0.0;
	if (fade > 0.001) {
		float grain = (float((cell.x ^ cell.y) * 2 + cell.y) + 0.5) * 0.25;
		vec3 p_lifted = p + up * (0.06 + 0.68 * pixel_m);
		for (int i = 0; i < 16; i++) {
			float t = (float(i) + 0.5 + 0.55 * grain) / 16.0;
			float reach = 0.09 + t * (5.0 + 18.0 * t);
			vec3 q = p_lifted + sun * reach;
			vec4 clip = PROJECTION_MATRIX * vec4(q * inv_m, 1.0);
			vec2 uv = 0.5 + 0.5 * clip.xy / max(clip.w, 1e-9);
			if (clip.w <= 0.0 || any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
			vec3 hit = position_m_fast(uv, p_inv);
			float dz = hit.z - q.z;
			float blocked = smoothstep(0.04, 0.15 + pixel_m, dz) * (1.0 - smoothstep(0.39 + pixel_m, 0.85 + pixel_m + reach * 0.095, dz));
			// Reject the same sloping surface at shallow camera angles.
			blocked *= smoothstep(0.04, 0.22 + pixel_m, dot(hit - p, up));
			shade = max(shade, blocked * (1.0 - smoothstep(6.0, 23.0, reach)));
		}
		// Local horizon around the foot of a trunk or wall, including its unlit side.
		float rad_step = min(1.65, 0.19 / pixel_m);
		vec2 inv_vp = 1.0 / VIEWPORT_SIZE;
		for (int i = 0; i < 8; i++) {
			float angle = float(i) * 2.4 + grain;
			float radius = 1.0 + (float(i) * 1.5 + 0.75) * rad_step;
			vec2 uv = SCREEN_UV + vec2(cos(angle), sin(angle)) * radius * inv_vp;
			vec3 offset = position_m_fast(uv, p_inv) - p;
			float dist = length(offset);
			cavity += smoothstep(0.30, 0.84, dot(offset, up) / max(0.01, dist)) * (1.0 - smoothstep(1.0, 5.0, dist));
		}
	}
	float occlusion = fade * min(0.73, 0.49 * shade + 0.1275 * cavity);
	vec2 way = vec2(1.0) - 2.0 * vec2(cell);
	float row = occlusion + 0.5 * way.x * dFdxFine(occlusion);
	float four_mean = row + 0.5 * way.y * dFdyFine(row);
	if (fwidth(p.z) < 6.0 * pixel_m + 0.4) occlusion = four_mean;
	vec4 reflected = vec4(0.0);
	if (fade > 0.001) {
		vec4 surface = textureLod(surface_data, SCREEN_UV, 0.0);
		vec3 n = normalize(surface.xyz * 2.0 - 1.0);
		// Only smooth, upward-facing surfaces receive this local reflection.
		if (surface.a < 0.18 && dot(n, up) > 0.94) {
			vec3 water_n = normalize(mix(up, n, 0.52));
			reflected = reflected_scene(p, water_n, up, PROJECTION_MATRIX, p_inv, pixel_m);
			float grazing = 1.0 - clamp(dot(-normalize(p), water_n), 0.0, 1.0);
			reflected.a *= fade * (1.0 - smoothstep(0.15, 0.18, surface.a)) * (0.44 + 0.36 * grazing * grazing);
		}
	}
	float mirror = reflected.a * (1.0 - occlusion);
	float alpha = occlusion + mirror;
	if (alpha <= 0.001) discard;
	ALBEDO = (vec3(0.008, 0.013, 0.022) * occlusion + reflected.rgb * vec3(0.74, 0.86, 0.90) * mirror) / max(alpha, 0.0001);
	ALPHA = alpha;
}
