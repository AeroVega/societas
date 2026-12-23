// The hills of the emblem engraving themselves outward from the middle, and the river running
// down its bed: a thin bright head of water first, then the full stream, which slows until it is
// the picture's own. emblem_flow.png says when and where (tools/emblem_parts.py).
shader_type canvas_item;

#include "emblem_look.gdshaderinc"

uniform sampler2D ids : filter_nearest, repeat_disable;
uniform sampler2D flow : filter_linear, repeat_disable;
uniform float land = 1.0;
uniform float water = 1.0;       // how far down the river its head is; past 1, the whole is wet
uniform float running = 0.0;     // how strongly it still runs, 1 to 0
uniform float clock = 0.0;

const vec3 GLOW = vec3(1.0, 0.70, 0.34);

float wet_here(ivec2 at) {
	return float(int(texelFetch(ids, clamp(at, ivec2(0), textureSize(ids, 0) - 1), 0).r * 255.0 + 0.5) == 2);
}

void fragment() {
	vec2 size = vec2(textureSize(ids, 0));
	vec2 p = UV * size - 0.5;
	ivec2 i = ivec2(floor(p));
	vec2 f = fract(p);
	ivec4 four = ivec4(round(vec4(texelFetch(ids, i, 0).r, texelFetch(ids, i + ivec2(1, 0), 0).r, texelFetch(ids, i + ivec2(0, 1), 0).r, texelFetch(ids, i + ivec2(1, 1), 0).r) * 255.0));
	vec4 high = vec4(texelFetch(ids, i, 0).g, texelFetch(ids, i + ivec2(1, 0), 0).g, texelFetch(ids, i + ivec2(0, 1), 0).g, texelFetch(ids, i + ivec2(1, 1), 0).g);
	vec4 mine = vec4(lessThanEqual(four, ivec4(2))) * vec4(greaterThan(four, ivec4(0))) * vec4(lessThan(high, vec4(0.001)));
	float on = mix(mix(mine.x, mine.y, f.x), mix(mine.z, mine.w, f.x), f.y);
	float river = mix(mix(wet_here(i), wet_here(i + ivec2(1, 0)), f.x), mix(wet_here(i + ivec2(0, 1)), wet_here(i + ivec2(1, 1)), f.x), f.y);
	vec4 when = texture(flow, UV);
	vec4 c = deepened(texture(TEXTURE, UV));

	float left = land * 1.10 - when.r;
	float shown = smoothstep(0.0, 0.07, left);
	c.rgb += GLOW * smoothstep(0.0, 0.02, left) * smoothstep(0.14, 0.02, left) * 0.8 * step(land, 0.999);

	if (river > 0.0) {
		vec2 at = UV * size;
		float down = when.g;
		float bank = when.b;      // 0 at a bank, 1 out in the stream
		// The head runs first down the middle of the bed and fills it behind.
		float eddy = sin(at.x * 0.31 + sin(at.y * 0.43) * 1.7 - clock * 9.0) * sin(at.y * 0.37 + at.x * 0.11 + clock * 6.0);
		float past = water - down - 0.17 * pow(1.0 - bank, 1.6) - 0.014 * eddy;
		float wet = smoothstep(0.0, 0.03, past);
		vec3 bed = c.rgb * 0.22;
		vec3 stream = c.rgb;
		if (running > 0.001) {
			// The picture's own light carried downstream, in two turns that fade into each other.
			vec2 px = 3.0 / size;
			vec2 way = vec2(texture(flow, UV + vec2(px.x, 0.0)).g - texture(flow, UV - vec2(px.x, 0.0)).g,
					texture(flow, UV + vec2(0.0, px.y)).g - texture(flow, UV - vec2(0.0, px.y)).g);
			way = way / max(length(way), 0.004);
			float a = fract(clock * 1.25);
			float b = fract(clock * 1.25 + 0.5);
			float reach = 26.0 * bank * running;
			vec3 one = deepened(texture(TEXTURE, UV - way * (a - 0.5) * reach / size)).rgb;
			vec3 two = deepened(texture(TEXTURE, UV - way * (b - 0.5) * reach / size)).rgb;
			stream = mix(stream, mix(one, two, abs(a * 2.0 - 1.0)), min(running * 2.0, 1.0) * smoothstep(0.0, 0.3, bank));
			// And glints riding on it, short and broken.
			float glint = sin(down * 78.0 - clock * 13.0 + sin(at.y * 0.55 + down * 9.0) * 2.2) * sin(at.y * 0.9 + at.x * 0.07 - clock * 4.0);
			stream += GLOW * smoothstep(0.55, 1.0, glint) * 0.7 * running * bank;
		}
		float foam = smoothstep(0.0, 0.012, past) * exp(-max(past, 0.0) * 26.0);
		stream += vec3(1.0, 0.80, 0.46) * foam * (0.55 + 0.35 * eddy + 0.8 * c.g);
		c.rgb = mix(c.rgb, mix(bed, stream, wet), river);
	}
	c.a *= min(on * 2.0, 1.0) * shown;
	COLOR = c;
}
