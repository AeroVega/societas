#[compute]
#version 450

// GPU counterpart of SimCore::ease_seasons (sim/bindings/sim_core.cpp).
// Packs the previous and target cloud cover into texture D's red channel
// (0..44 each, exact in RGBA16F) and stores the snow delta in alpha while
// advancing per-cell easing state in a persistent storage buffer.

layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

layout(set = 0, binding = 0, rgba16f) uniform restrict readonly image2D raw_a;
layout(set = 0, binding = 1, rgba16f) uniform restrict readonly image2D raw_d;
layout(set = 0, binding = 2, rgba16f) uniform restrict writeonly image2D out_d;
layout(set = 0, binding = 3, std430) buffer StateBuf {
	vec4 state[];  // (cloud_from, cloud_to, ice_from, ice_to)
};

layout(push_constant, std430) uniform Params {
	uint width;
	uint total_texels;
	uint active_cells;
	uint ease;
	float shown;
	float settled;
	uint pad0;
	uint pad1;
} pc;

void main() {
	uint ci = gl_GlobalInvocationID.x;
	if (ci >= pc.total_texels) {
		return;
	}
	ivec2 uv = ivec2(int(ci % pc.width), int(ci / pc.width));
	vec4 d = imageLoad(raw_d, uv);
	if (ci >= pc.active_cells) {
		imageStore(out_d, uv, d);
		return;
	}
	float to = clamp(d.r, 0.0, 1.0);
	float ice = clamp(imageLoad(raw_a, uv).a, 0.0, 1.0);
	if (pc.ease != 0u) {
		vec4 st = state[ci];
		float c_from = st.x + (st.y - st.x) * pc.shown;
		float i_from = st.z + (st.w - st.z) * pc.settled;
		state[ci] = vec4(c_from, to, i_from, ice);
		int fi = clamp(int(roundEven(c_from * 44.0)), 0, 44);
		int ti = clamp(int(roundEven(to * 44.0)), 0, 44);
		d.r = float(fi * 45 + ti);
		d.a = i_from - ice;
	} else {
		state[ci] = vec4(to, to, ice, ice);
		int ti = clamp(int(roundEven(to * 44.0)), 0, 44);
		d.r = float(ti * 45 + ti);
	}
	imageStore(out_d, uv, d);
}
