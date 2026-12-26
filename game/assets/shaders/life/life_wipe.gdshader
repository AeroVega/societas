// The way into a close view and out of it: a sheet of something that belongs there (the sea's surface, a
// wave, blown snow, dust, leaves) sweeps over the picture. Ahead of it is the planet, behind it the close
// view, and the sheet itself is solid: nowhere is one seen through the other.
shader_type canvas_item;
render_mode blend_premul_alpha, unshaded;

uniform float shown = 0.0;             // 0 nothing of the close view, 1 all of it
uniform int kind = 0;                  // LifeStage.SEA_LINE..
uniform bool leaving = false;          // on the way out it goes on the same way, or back down for the sea
uniform float passing = -1.0;          // 0 to 1: a sheet as wide as the picture goes over it, between two shots
uniform float clock = 0.0;
uniform vec3 light : source_color = vec3(0.9);
uniform vec3 dark : source_color = vec3(0.3);
uniform float aspect = 1.7778;
uniform bool mirrored = false;         // LifeScene.mirrored
uniform sampler2D cosmic : filter_linear_mipmap, repeat_enable;

vec3 noisy(vec2 p, float lod) {
	return textureLod(cosmic, p, lod).rgb;
}

void fragment() {
	vec3 scene = texture(TEXTURE, mirrored ? vec2(1.0 - UV.x, UV.y) : UV).rgb;
	if (shown <= 0.0) discard;
	bool over = passing >= 0.0;
	if (shown >= 1.0 && !over) {
		COLOR = vec4(scene, 1.0);
	} else if (kind == 0) {
		// The sea climbs the picture as the camera goes under, and falls as it comes up.
		float wave = 0.030 * sin(UV.x * 7.0 + clock * 3.1) + 0.018 * sin(UV.x * 17.0 - clock * 4.7) + 0.05 * (noisy(vec2(UV.x * 0.55, clock * 0.05), 2.0).r - 0.5);
		float line = mix(1.08, -0.46, shown) + wave;
		float deep = UV.y - line;
		float px = 1.5 * fwidth(UV.y);
		float under = smoothstep(-px, px, deep);
		// Its skin, and the air dragged under with the eye: solid down to where the foam ends.
		float ragged = noisy(vec2(UV.x * 1.1, UV.y * 0.6 + clock * 0.22), 2.0).b * 0.6 + noisy(vec2(UV.x * 0.5, UV.y * 0.3 + clock * 0.10), 1.0).r * 0.4;
		float reach = 0.05 + 0.26 * ragged * smoothstep(0.0, 0.25, shown) * (leaving ? 0.35 : 1.0);
		float froth = 1.0 - smoothstep(reach - px, reach + px, deep);
		float bubble = smoothstep(0.35, 0.75, noisy(vec2(UV.x * 3.1, UV.y * 1.9 + clock * 0.35), 1.0).g);
		vec3 white = mix(dark, light, clamp(0.35 + 0.55 * bubble + 0.7 * exp(-max(deep, 0.0) * 30.0) - 1.6 * deep, 0.0, 1.0));
		COLOR = vec4(mix(scene, white, froth), 1.0) * under;
	} else if (kind == 6) {
		// Calm: down to a plain dark and up from it, for those who asked for less motion.
		COLOR = shown < 0.5 ? vec4(0.0, 0.0, 0.0, shown * 2.0) : vec4(scene * (shown * 2.0 - 1.0), 1.0);
	} else {
		// From the left. What is blown (snow, dust, smoke, spray) thins out into streaks at its edges; a trunk
		// close to the lens passes with edges that are only a little rough, and out of focus.
		float x = UV.x;
		float y = UV.y;
		bool trunk = kind == 4;
		vec2 q = vec2(x * aspect, y);
		float wide = over ? 1.75 : (kind == 1 ? 0.46 : (trunk ? 0.40 : 0.70));
		float run = clock * (trunk ? 0.0 : 1.7);
		float front_torn;
		float back_torn;
		float soft;
		if (trunk) {
			front_torn = 0.07 * (noisy(vec2(y * 0.030 + 0.1, 0.3), 3.0).r - 0.5) + 0.016 * (noisy(vec2(y * 0.30, 0.7), 2.0).g - 0.5);
			back_torn = 0.07 * (noisy(vec2(y * 0.030 + 0.6, 0.8), 3.0).g - 0.5) + 0.016 * (noisy(vec2(y * 0.27 + 0.5, 0.2), 2.0).b - 0.5);
			soft = 0.011;
		} else {
			vec2 blown = vec2(q.x * 0.10 - run * 0.10, q.y * 0.62);
			float streaks = noisy(blown, 2.0).g * 0.55 + noisy(blown * vec2(2.3, 2.1) + 0.37, 1.0).b * 0.45 - 0.5;
			front_torn = (noisy(vec2(y * 0.11 + 0.1, clock * 0.05), 3.0).r - 0.5) * 0.42 + streaks * 0.42;
			back_torn = (noisy(vec2(y * 0.09 + 0.6, 0.2 + clock * 0.04), 3.0).g - 0.5) * 0.42 - streaks * 0.42;
			soft = kind == 1 ? 0.007 : 0.050;
		}
		float gone = over ? passing : (leaving ? 1.0 - shown : shown);
		float lean = trunk ? 0.05 * (0.5 - y) : 0.16 * (0.5 - y);
		float line = mix(-0.55, 1.55 + wide, gone) + lean;
		float front = line + front_torn;
		float back = line - wide + back_torn;
		float ahead = smoothstep(front - soft, front + soft, x);   // where the sheet has not come yet
		float gate = min(back, front - 2.0 * soft - 0.05);
		float past = 1.0 - smoothstep(gate - soft, gate + soft, x);   // and where it has gone by
		vec3 col;
		if (trunk) {
			// Bark, in its own shade but for the side the light comes from.
			float u = clamp((x - back) / max(front - back, 0.05), 0.0, 1.0);
			float across = line - x;
			float grain = noisy(vec2(across * 0.55, y * 0.07), 1.5).g * 0.65 + noisy(vec2(across * 1.6 + 0.3, y * 0.16), 1.5).r * 0.35;
			float round_ = sqrt(max(1.0 - pow(2.0 * u - 1.0, 2.0), 0.0));
			float lit = pow(u, 1.8) * round_;
			col = mix(dark, light, clamp(0.10 + 0.85 * lit, 0.0, 1.0)) * mix(0.45, 1.35, smoothstep(0.30, 0.68, grain)) * (0.35 + 0.65 * round_);
		} else {
			vec3 big = noisy(vec2(q.x * 0.16 - run * 0.42, q.y * 0.42), 2.0);
			vec3 fine = noisy(vec2(q.x * 0.34 - run * 1.1, q.y * 1.6), 1.0);
			float body = big.r * 0.6 + fine.g * 0.4;
			float rim = exp(-abs(x - front) * 26.0) + exp(-abs(x - back) * 20.0);
			col = mix(dark, light, clamp(0.30 + 1.1 * (body - 0.35) + 0.35 * rim * (kind == 1 ? 1.0 : 0.3), 0.0, 1.0));
		}
		if (over) COLOR = vec4(mix(col, scene, max(past, ahead)), 1.0);
		else if (leaving) COLOR = vec4(mix(col, scene, ahead), 1.0) * (1.0 - past);
		else COLOR = vec4(mix(col, scene, past), 1.0) * (1.0 - ahead);
	}
}
