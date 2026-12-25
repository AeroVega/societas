# One animal, as game/assets/art/src/wildlife.py builds it and tools/wildlife-assets.ps1 stores it: three
# levels of detail, and every pose of its clips as a picture the shader reads (three texels a bone, a row a pose).
class_name WildlifeModel
extends Resource

@export var lods: Array[ArrayMesh] = []
@export var poses: Image
# name, tall and long (m), bones, pattern, pat_col, pat_scale, body, and clips: name -> [first row, seconds, metres a stride].
@export var info := {}
