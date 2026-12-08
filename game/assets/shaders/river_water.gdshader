shader_type spatial;
render_mode unshaded, cull_disabled, shadows_disabled;

uniform float flow_time;
uniform sampler2D reach_data : filter_nearest, repeat_disable;

varying flat vec2 reach;

void vertex() {
	reach = texelFetch(reach_data, ivec2(UV2 + vec2(0.5)), 0).rg;
	float width = clamp(0.5 + 0.5 * reach.x, 0.25, 1.65);
	if (reach.y == 1.0) {
		width *= 0.78;
	} else if (reach.y == 4.0) {
		width = 1.35;
	}
	VERTEX += CUSTOM0.xyz * (reach.y == 0.0 ? 0.0 : width);
}

void fragment() {
	float kind = reach.y;
	float bank = abs(UV.x - 0.5) * 2.0;
	float downstream = UV.y - flow_time * (kind == 2.0 ? 0.25 : 0.08);
	float whitewater = sin(downstream * 48.0 + sin(UV.x * 13.0) * 0.75);
	vec3 water = vec3(0.045, 0.155, 0.24);
	if (kind == 1.0) {
		water = vec3(0.16, 0.33, 0.275);
	} else if (kind == 2.0) {
		water = vec3(0.12, 0.30, 0.36);
	} else if (kind == 4.0) {
		water = vec3(0.057, 0.18, 0.22);
	}
	if (kind != 4.0) {
		water = mix(water, vec3(0.48, 0.39, 0.27), clamp((reach.x - 1.35) * 0.55, 0.0, 0.7));
	}
	water *= mix(1.12, 0.72, smoothstep(0.32, 0.98, bank));
	vec3 silt = kind == 1.0 ? vec3(0.50, 0.43, 0.27) : vec3(0.29, 0.28, 0.17);
	water = mix(water, silt, smoothstep(0.76, 0.99, bank) * 0.85);
	float flash = smoothstep(0.65, 0.95, sin(downstream * 36.0 + UV.x * 22.0));
	float lane = 1.0 - smoothstep(0.015, 0.075, abs(bank - 0.29 - sin(UV.y * 10.0) * 0.06));
	float foam = flash * lane * (kind == 4.0 ? 0.035 : 0.22);
	if (kind == 2.0) {
		foam = smoothstep(0.80, 1.0, whitewater) * (1.0 - smoothstep(0.42, 0.82, bank)) * 0.78;
	}
	ALBEDO = mix(water, vec3(0.74, 0.85, 0.80), foam);
	ALPHA = 1.0;
}
