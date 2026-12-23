// The drifting rocks: one MultiMesh per shape, placed from the clock (rock_body.gdshaderinc).
shader_type spatial;
render_mode unshaded, shadows_disabled;
#define FIELD
#include "res://assets/shaders/opening/rock_body.gdshaderinc"
