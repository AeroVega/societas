// The plants close up (game/assets/art/src/foliage.py): sprays of leaves on cards, whole trees on
// cards far off. They stand where scenery_view.gd and places_view.gd put them and follow the same
// rules as the other models (scenery.gdshader: INSTANCE_CUSTOM, the distance bands, clearing for
// fields and towns, snow, autumn); only how they are drawn differs.
//
// The textures hold no colour (r light and dark, g how thin the leaf, b blossom, a the leaf). The
// colour is the biome palette's, turned by the season and by each plant's own seed.
shader_type spatial;
render_mode cull_disabled, depth_draw_opaque, diffuse_burley;

#include "res://assets/shaders/foliage_body.gdshaderinc"
