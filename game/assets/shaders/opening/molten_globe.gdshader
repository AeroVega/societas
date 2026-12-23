// The magma ocean over the player's own planet, laid on the globe's tiles (molten.gdshaderinc).
shader_type spatial;
render_mode unshaded, shadows_disabled, blend_mix, depth_draw_never, cull_back;
#define GLOBE
#include "res://assets/shaders/opening/molten.gdshaderinc"
