# Rebuilds Societas's scenery assets (sprint 13) in a background Blender:
#
#   blender --background --factory-startup --python game/assets/art/src/build.py -- all
#   blender --background --factory-startup --python game/assets/art/src/build.py -- tree_conifer hut
#
# Each family is written to game/assets/art/<folder>/<family>.blend and .glb;
# the triangle counts of every LOD are printed as JSON on the last line.
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import societas_art  # noqa: E402

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["all"]
root = os.path.normpath(os.path.join(HERE, ".."))
if args and args[0].startswith("--root="):
    root = args.pop(0)[len("--root="):]
names = societas_art.FAMILIES if (not args or args == ["all"]) else args
counts = societas_art.build_all(root, names)
import structures  # noqa: E402
if any(n in structures.CATALOGUE for n in names):
    structures.write_catalogue(root, societas_art.MEASURED)
print("TRIANGLES " + json.dumps(counts))
