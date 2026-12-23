// The close view laid over the picture of the planet: on land its own ground in front of the real land and
// sky; at sea the camera goes under, and the waterline climbs the picture.
shader_type canvas_item;
render_mode blend_premul_alpha, unshaded;

uniform float shown = 0.0;
uniform bool plunge = false;
uniform float clock = 0.0;
uniform sampler2D cosmic : filter_linear_mipmap, repeat_enable;

void fragment() {
	vec4 c = texture(TEXTURE, UV);
	if (!plunge) {
		COLOR = c * shown;
	} else {
		float wave = 0.030 * sin(UV.x * 7.0 + clock * 3.1) + 0.018 * sin(UV.x * 17.0 - clock * 4.7) + 0.05 * (texture(cosmic, vec2(UV.x * 0.55, clock * 0.05)).r - 0.5);
		float line = mix(1.10, -0.14, shown) + wave;
		float under = smoothstep(0.0, 0.006, UV.y - line);
		float deep = UV.y - line;
		// The skin of the water, and the air dragged under with the eye.
		float skin = exp(-abs(deep) * 90.0) * 0.9 + exp(-max(deep, 0.0) * 22.0) * 0.35 * under;
		float froth = smoothstep(0.44, 0.76, 0.6 * textureLod(cosmic, vec2(UV.x * 1.1, UV.y * 0.6 + clock * 0.22), 4.0).b + 0.4 * textureLod(cosmic, vec2(UV.x * 0.5, UV.y * 0.3 + clock * 0.10), 4.0).r) * exp(-max(deep, 0.0) * 7.0) * under;
		float on = step(0.001, shown) * (1.0 - smoothstep(0.96, 1.0, shown));
		vec3 white = vec3(0.80, 0.93, 0.96) * clamp(skin + froth * 0.7, 0.0, 1.0) * on;
		float a = clamp(under + skin * on, 0.0, 1.0);
		COLOR = vec4(c.rgb * under + white * (1.0 - 0.4 * under), a);
		if (shown >= 1.0) COLOR = vec4(c.rgb, 1.0);
	}
}
