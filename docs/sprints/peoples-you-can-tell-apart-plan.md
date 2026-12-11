# Peoples You Can Tell Apart: plan

The working plan for [Peoples You Can Tell Apart](peoples-you-can-tell-apart.md). It fixes the traits, their inputs and the interfaces between the core, the art and the view, so the parts can be built at the same time. The report replaces the brief when the sprint ends; this plan stays as the record of what was intended.

Source: `main` at `aac0ad8`.

## Where the player reads it

The regional view is the camera at about 0.08 planet radii (about 510 km), the reference's `far` view. There the places' models still draw at `LOD1` (buildings to 580 km, landmarks to 680 km); beyond about 560 km the settlement clusters (`settlement_cluster.gdshader`) stand for the village. A hut is a few pixels across at 510 km, so a town reads as a small blob: **roof colour and wall lightness carry identity at the regional zoom**, the field pattern carries it around farming towns, and roof form (silhouette) carries it at the middle zoom. Trim and banners are close-up details.

Colour-vision rule: every people-to-people difference that the trait rules produce must also show as a difference in lightness or form, not hue alone (wall wash lightness, roofing lightness, trim lightness and roof form all vary independently of hue).

## The look, derived from state (core)

`sim/core/include/societas/sim/look.h` and `sim/core/src/sim/look.cpp`. Not saved: worked out from saved state whenever asked, so a reopened save looks the same. Nothing in it knows the player.

```cpp
namespace look {
enum Roof : int32_t { kGable = 0, kSteep = 1, kFlat = 2, kRound = 3 };          // silhouette
enum Wall : int32_t { kDaub = 0, kTimber = 1, kMudbrick = 2, kStone = 3 };     // wall material
enum Roofing : int32_t { kThatch = 0, kShingle = 1, kTurf = 2, kEarth = 3 };   // roof material
}
struct PeopleLook {
    int32_t people = -1;
    look::Roof roof;  int32_t roof_from;   // the people whose roof form it keeps (its own id once its own)
    look::Wall wall;  look::Roofing roofing;
    float wash;        // wall wash lightness, 0 dark to 1 lime-white (lineage)
    float hue;         // trim and banner hue, 0..1 turns (lineage)
    float trim_light;  // trim lightness, 0..1 (lineage)
    float accent_hue;  int32_t accent_from;  // accent: its own (-1), or borrowed from a trading partner
    float drift;       // how far its look has drifted from its parent's, 0..1
    std::array<int32_t, culture::kPractices> practice_from;  // the people whose style a practice's works show (-1: own)
    int32_t faith = -1;  // reserved for faith markers (a shrine form, a trim motif); always -1 in this sprint
};
std::vector<PeopleLook> people_looks(const Society &s, const World-or-land-lookup, double now_years);
```

### Inputs and rules

| Trait | Inputs | Rule |
|---|---|---|
| Land (shared input) | the people's villages' land (`LandYield` rain, temperature), population-weighted | `rain`, `temp`, `forest = economy::forest_index(rain, temp)` |
| `wall` | land; villages' `GroupCulture::stone` bits | majority of villages built of stone (any `stone` bit), or `forest < 0.25` and `rain >= 350`: `kStone`; `forest < 0.25` and `rain < 350`: `kMudbrick`; `forest >= 0.6` and `temp < 8`: `kTimber`; else `kDaub` |
| `roofing` | land | `temp < 0` and `rain >= 300`: `kTurf`; `forest >= 0.5` and `temp < 6`: `kShingle`; `rain < 350`: `kEarth`; else `kThatch` |
| `roof` (own) | land; way of life | `temp < 2`: `kSteep`; `rain < 350` and `temp >= 10`: `kFlat`; `temp >= 18` or way herders or foragers: `kRound`; else `kGable` |
| `roof` (kept) | parent's look; `drift` | a daughter keeps its parent's roof form (`roof_from` = the parent's) while `drift < kKeepForm` (0.35); then its own |
| `drift` | lineage: years since it parted from its parent | `clamp((now - founded) / kLookYears, 0, 1)`, `kLookYears = 600` (custom and dress change within generations; speech takes 800) |
| `hue`, `wash`, `trim_light` | lineage | the first people: from the world's seed. A daughter: its parent's value, moved by `drift x span x dir`, `dir` in [-1, 1] from a hash of (seed, people id, trait). Spans: hue 0.30 turns, wash 0.55, trim light 0.55 (clamped) |
| `accent_hue`, `accent_from` | contacts: `ContactCulture::familiar`, state | the trading partner with the highest `familiar` at or above `culture::kBorrowWord` (0.4): its `hue`; otherwise the people's own hue + 0.5 turn |
| `practice_from[p]` | `PeopleCulture::learned_from[p]`, `practice_since[p]` | while it uses practice `p` learned from another people: that people; otherwise -1 |
| Strangers kept apart | all looks; lineage | after the rules, peoples in contact that are not close kin (`speech_apart >= culture::kParted`) and whose `hue` differs by less than 0.08 and `trim_light` by less than 0.2 are pushed apart, in id order, by a fixed step: a stranger never matches a neighbour by accident |

Identical inputs give identical looks. Changing one input changes only the traits whose row names it.

### In the snapshot

Each `society.peoples[i]` gets `look`: a `PackedFloat32Array` of fixed layout

```
0 roof  1 roof_from  2 wall  3 roofing  4 wash  5 hue  6 trim_light  7 accent_hue
8 accent_from  9 drift  10..14 practice_from[0..4]  15 faith
```

(integers stored as floats). Groups already carry `people`, `practices` and `stone`.

## The art (Blender, `societas_art.py`)

Built in the running Blender through the MCP bridge (exec `societas_art.py`, call `build_family`), with `.blend` beside each `.glb`; rebuilds stay byte-identical from `build.py`. The existing gable models are the `kGable` form. New variants, each with `LOD0` and `LOD1`, same footprint and palette-slot conventions (walls `daub` or `timber`, roofs `thatch`, trim `paint`, banner cloth `cloth`):

| Family | New variants |
|---|---|
| `hut` | `settled_steep`, `settled_flat`, `settled_round` |
| `town_house` | `cottage_steep`, `cottage_flat`, `cottage_round`, `timber_steep`, `timber_flat`, `timber_round`, `storehouse_steep`, `storehouse_flat`, `storehouse_round` |
| `hall` | `settled_steep`, `settled_flat`, `settled_round` |
| `crop_field` | `strip_ripe`, `strip_harvested`, `strip_fallow` (long, narrow: the plough's strips) |
| `defences` | `earth_wall` (a rammed-earth or bank-and-ditch run, same 8 m run length as `palisade`) |
| `town_props` | `banner` (a pole with a hanging cloth: pole `timber`, cloth `paint` with an `cloth` border) |

Roof forms: `steep` a high-pitched gable (snow); `flat` a flat earthen roof with a low parapet (dry lands); `round` round walls with a conical roof. The roof's colour comes from the `thatch` slot so the view can recolour it.

## The view

- `game/scripts/people_look.gd`: maps a people's `look` to colours (wall, roof, trim, accent) and keeps two small textures the scenery shader reads: `village_people` (group id to people id) and `people_look` (people id to its four colours, and the trim of each practice's lender).
- `scenery.gdshader`: a new flag `STYLED` (262144). For a `FOOD` item the people comes from `village_people` by its group id; for a `STYLED` item the seed's integer part is the people id itself. Built and stone-and-wood kinds then take the wall colour on `daub`, the roofing on `thatch`, the trim on `paint` and the accent on `cloth`, blended with the biome palette so places stay in their land.
- `places_view.gd`: buildings choose their roof-form variant (falling back to the gable when a mesh is missing); fields are laid in strips where the village uses the plough and on a grid along the channels where it uses canals; defences are earth walls where a people builds in mudbrick and the village's palisade is of stone; a banner stands at a hall or seat in the people's colours; a borrowed practice's works carry the lender's trim. `_village_sig` includes the roof form so a change lays the village out again.
- `settlement_cluster.gdshader`: the far clusters take the people's wall and roof colours.
- Faith: `PeopleLook.faith` and a marked hook in `_culture`'s shrine placement; nothing drawn.

## Proof

- Native tests: identical inputs give identical looks; one input changes only its traits; a daughter keeps its parent's look at first and drifts; a borrowed practice sets `practice_from`; strangers in contact never match.
- A scripted history (native generator, paused saves) with at least four peoples: two sharing a parent, one isolated, one in heavy contact. Captures at close, middle and regional zoom, labels off, before (`main`) and after.
- Recognition stills (unlabelled regional views) and the simulation's grouping, recorded separately.
- Greyscale and deuteranopia versions of the regional stills.
- Save and reopen: the same looks. Frame time: a focused check on the matched save, then the Part 2 benchmark on High.
