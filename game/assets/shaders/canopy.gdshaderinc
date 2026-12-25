// The forest past its standing trees, out to the horizon (land_paint.gdshaderinc paints it).
//
// Trees stand as models for a few kilometres and are below a pixel past a dozen. From there a wood is
// told by its crowns' light and shade, its darker stands, its glades and the dark lines where water
// runs under it, and each of these must keep its size on the screen as the land recedes, or the wood
// melts into flat paint. So the pattern follows the pixel: two copies of the noise, one twice as wide
// as the other, cross over as the ground a pixel covers grows.
//
// The textures are terrain_noise_tex and terrain_normal_tex again, read with anisotropic filtering:
// the player looks along this land, and an ordinary mip blurs it from side to side as well.

uniform sampler2D canopy_noise : hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D canopy_slope : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;

const float CANOPY_ACROSS = 260.0;   // pixels a tile of the pattern spans at least (its crowns are a tenth, its stands a quarter)
const float CANOPY_LONG = 4.0;       // how much longer than wide a pixel's ground may be and still be read sharp (the filter's reach)

struct Canopy {
	vec3 crowns;   // r broad stands, g the lines between them, b crowns, 0..1 about 0.5
	vec2 slope;    // the canopy's own slope, in gm's axes
};

// One copy: tiles `period` metres wide. Below 1 km the wrapped metres are exact; above, `lp` never wraps.
// A quarter turn and a shift of its own for each keeps one copy from lying in step with the next.
void canopy_layer(vec2 lp, vec2 gm, vec2 dx, vec2 dy, float level, out vec3 tone, out vec2 slope) {
	float period = 64.0 * exp2(level);
	vec2 at = (level < 4.5 ? gm : lp * 1000.0) / period;
	float odd = mod(level, 2.0);
	vec2 q = (odd > 0.5 ? vec2(-at.y, at.x) : at) + fract(level * vec2(0.37, 0.61));
	vec2 qx = (odd > 0.5 ? vec2(-dx.y, dx.x) : dx) / period;
	vec2 qy = (odd > 0.5 ? vec2(-dy.y, dy.x) : dy) / period;
	tone = textureGrad(canopy_noise, q, qx, qy).rgb;
	vec2 s = textureGrad(canopy_slope, q, qx, qy).rg * 2.0 - 1.0;
	slope = odd > 0.5 ? vec2(s.y, -s.x) : s;
}

Canopy canopy_at(vec2 lp, vec2 gm, vec2 dx, vec2 dy) {
	float a = length(dx), b = length(dy);
	float foot = max(min(a, b), max(a, b) / CANOPY_LONG);   // metres of ground in a pixel, the way it is read
	float level = max(log2(foot * CANOPY_ACROSS / 64.0), 0.0);
	float low = floor(level);
	float f = smoothstep(0.0, 1.0, level - low);
	vec3 t0, t1;
	vec2 s0, s1;
	canopy_layer(lp, gm, dx, dy, low, t0, s0);
	canopy_layer(lp, gm, dx, dy, low + 1.0, t1, s1);
	float keep = 1.0 / sqrt(f * f + (1.0 - f) * (1.0 - f));   // two patterns laid over one another flatten each other
	Canopy c;
	c.crowns = clamp((mix(t0, t1, f) - 0.5) * keep + 0.5, 0.0, 1.0);
	c.slope = mix(s0, s1, f) * keep;
	return c;
}
