# Legendary biomes

> **This page gives the secret away.** The game never says that these places exist. To find one yourself first, read the [playtest checklist](sprints/legendary-biomes.md#playtest-checklist) and stop there.

A planet with ordinary country enough to live on also has two or three places where an unusual conjunction of rock, water, climate and life has made something found nowhere else. Most of the surface is ordinary. No map, list, count or notice mentions them. A player sees one from orbit, comes upon it on the ground, or hears of it when a people gives it a name.

Two of the nine are built: **Glasswood** and **Mirror Basin**. The other seven are designed below, and their country is already found and surveyed by the same rules, but the game does not make them yet (`KindRules::built`). How it was tested is in the [sprint report](sprints/legendary-biomes.md).

![A Glasswood from orbit to the forest floor](legendary-biomes/glasswood-descent.jpg)

![A Mirror Basin in flood and dry, and a village on its frozen lake's shore](legendary-biomes/mirror-basin-descent.jpg)

## Four things kept apart

| Question | Where | Rule |
| --- | --- | --- |
| Could it live here? | `Lands::fit` | 0 to 1 for each cell and kind, from the world as it stands. It never looks at luck. Nothing is ever placed where it is 0. |
| Did it come about? | `arise` | Once, before the first people. Two or three kinds are drawn from those with a home. |
| Does it last? | `step` | Every ten years each cell gains or loses ground by its habitat and by what people do there. What is lost stays lost. |
| Does anyone know? | `Tie`, and the player's own eyes | Each people meets it, names it and takes its own stance. Many never do. |

### The guarantee, without force

The guarantee is about *which history we are shown*. Among all the histories a planet could have had, the game picks one in which two or three of these places came about. It does so by drawing without replacement from the homes that exist, each weighted by its size, so no home is invented:

1. Every kind's connected country is measured. A **home** needs a kind-specific area, each cell counted by its fit.
2. Two or three (even odds) are drawn, all of different kinds, with their hearts at least 900 km apart.
3. The first drawn lies between 600 and 2,500 km on foot from the first people's home if any full home does, or else within 6,000 km. Otherwise luck alone decides. Without this, a people reached one in only two of six histories of 700 to 2,000 years. Close-up scenery is drawn only in country some people know, so a biome no one reaches can only be seen from high up.
4. A planet short of full homes may use small **relict** ones, down to 35% of the usual area. None of the 50 surveyed planets needed one.
5. A planet without homes gets fewer, or none. A mild, flat, green world with no volcano, desert, closed lake or ice has none, and a planet where nothing ever lived ashore can only have the three that are salt or bare rock.

The [legendary beasts](legendary-beasts.md#how-one-comes-to-be) follow the same idea by a separate draw. Neither draw knows of the other.

### Afterwards

Climate and the player's changes to land and water move the habitat, and the region follows at its own pace (`grow_years`, `wither_years`). People clear it for fields and cut it for what it yields. A Glasswood cell takes about 180 years to grow and 60 to die. A region that reaches nothing ends, with its cause: climate or people. Nothing brings it back, and its own animals go with it.

## The nine

Each needs a reason to exist, a silhouette, a movement of its own, and animals that belong only there. "Bent" says where imagination goes beyond the science.

### Glasswood (built)

- **Reason:** volcanic ash weathers quickly and releases silica. Rain all year carries it to the roots. Many real plants store silica (grasses, horsetails, some tropical trees); here one lineage of trees has made it their timber.
- **Country:** 20–140,000 km² of ash soil more than about 20 km from a live vent, 900–4,600 mm of rain, 6–28 °C, forest, not too steep.
- **Look:** open woodland of pale trunks and broad, angular panes in sea green, slate and rose. Light comes through them and their colour turns with the sun. Fallen panes litter the floor and catch the light.
- **Movement:** glints that travel over the canopy as the view or the sun moves.
- **Animals:** the **paneback** (260 kg) rasps bark with ever-growing teeth and lays the silica down in plates along its back. The **needleback** (2 kg, in colonies) dresses its quills with splinters. The **slantcat** (34 kg, alone) is barred like light between trunks and hunts when the sun is low.
- **People:** heartwood splits to an edge, takes a polish and keeps stores from mice and damp. It is cut in one country, is traded far, and takes two centuries to grow again. Others hold the forest sacred, fear it, or leave it alone.
- **Bent:** real wood is a few per cent silica at most. Panes this large and clear are invented.

### Mirror Basin (built)

- **Reason:** water runs in and no river leaves. Each year's flood evaporates and lays its salt down level.
- **Country:** 6–70,000 km² round a closed salt lake, under 520 mm of rain, nearly level, at least 25 km inland.
- **Look:** white polygons of crust to the horizon, rose and ochre at old shorelines, ridges of buckled salt and brine chimneys. After the rains a finger's depth of still brine turns it into a mirror.
- **Movement:** the flood itself, spreading and drying with the planet's seasons, and the sky moving in it.
- **Animals:** the **mirrorstilt** (flocks of tall slate-winged waders) nests on salt the flood has cut off. The **saltplough** (82 kg, plated herds) turns the crust for living mats underneath. The **panrunner** (7.5 kg, in pairs) never drinks and crosses a pan in a night.
- **People:** salt is cut in the dry season and hardly at all in the flood. Nobody camps on the pan itself.
- **Bent:** little. Salar de Uyuni does this. Several shallow lakes and pans this level in one basin are unusual.

### Lantern Marsh (designed)

- **Reason:** warm, still, fresh water over level ground, where nutrients stay put. Light in the water is made by microbes and by the animals that eat them.
- **Country:** 15–90,000 km² of slow water, over 1,100 mm of rain, 17–33 °C, below 550 m.
- **Look:** by day black water, domed sedge islands and tall hollow reeds. At night blue-green light follows whatever moves, and reeds glow from the waterline up.
- **Movement:** rings and wakes of light that show where animals and boats have passed.
- **Animals:** a wading browser with lamp-lit gill fringes that signals its herd; a still hunter that dangles a glowing lure under lily rafts; night birds that read the wakes from above.
- **People:** night fishing without fire, feasts at the brightest season, or a taboo on disturbing the water.
- **Bent:** freshwater bioluminescence is very rare on Earth.

### Crimson Expanse (designed)

- **Reason:** iron-rich beds, dry for an age, rusted grain by grain with no rain or upheaval to bury them.
- **Country:** 60–350,000 km² inland, under 260 mm of rain, level, quiet ground.
- **Look:** blood-red dunes with dark crests, and slim fluted towers of ironstone in rows along the wind.
- **Movement:** streamers of red sand off the crests, and shadows of towers that sweep like clock hands.
- **Animals:** a long-legged browser that drinks fog off its own ridged neck; a burrower that seals its doors with rust and spittle; a kite-winged scavenger that rides the towers' updraughts.
- **People:** pigment, iron-rich stones and rare wells that whole routes depend on.
- **Bent:** the towers' slenderness.

### Prism Reefs (designed)

- **Reason:** warm, clear, sunlit shelf, and a reef-building lineage whose skeleton is laid in thin sheets, so that its colour is structure and not dye.
- **Country:** 15–120,000 km² of sea 4–180 m deep, 22–31.5 °C, near a coast. It bleaches fast and grows back slowly.
- **Look:** terraces and fans that shift from violet to gold with the angle of view. From high up, a coast edged in moving colour.
- **Movement:** bands of colour that slide as waves pass over, and polyps that open at dusk.
- **Animals:** a flat grazer that carries living reef as camouflage; a shoaling fish that flashes in unison; a slow reef-warden that weeds the terraces.
- **People:** fishing, inlay and dye trade, reefs closed by custom.
- **Bent:** iridescent skeletons on this scale.

### Skyroot Forest (designed)

- **Reason:** the wettest old rainforest on ground that streams have cut. Trees that lose their soil hold on by bridging to each other.
- **Country:** 25–160,000 km², over 2,100 mm of rain, warm, broken but not mountainous, few earthquakes.
- **Look:** crowns twice the height of the forest round them, and living root bridges over every gully, thick with ferns.
- **Movement:** mist that falls through the bridges, and long roots that sway over the water.
- **Animals:** a bridge-walking herd animal with grasping split hooves; a gliding seed-eater; a root-spider that strings nets between bridges.
- **People:** villages that train roots into paths over generations. Felling one tree can close a valley's road.
- **Bent:** height. Living root bridges themselves are real and made by people.

### Singing Hollows (designed)

- **Reason:** soft, well-cemented sandstone standing in a dry wind for a very long time.
- **Country:** 15–100,000 km², under 460 mm of rain, sloping, quiet ground.
- **Look:** honeycombed walls, arches and organ-pipe flutes in cream and rust.
- **Movement:** sound first. Chords rise and fall with the real wind and direction, and sand runs in the hollows.
- **Animals:** a cliff goat with hollow horns that answers the wind; a bat-like swarm that roosts by pitch; a pale climber that hunts by listening.
- **People:** instruments, gatherings on the windy days, routes timed by the calm.
- **Bent:** how often cavities resonate together.

### Frozen Bloom (designed)

- **Reason:** ice that lasts, melting at its face under a summer sun that hardly sets. Snow algae on Earth already turn it red and green.
- **Country:** 40–250,000 km² of high-latitude ice margin, −19 to −4.5 °C, near enough to the sea for snow.
- **Look:** white in winter. In summer, veins and terraces of crimson, jade and saffron follow the meltwater.
- **Movement:** colour that spreads down the ice as it wakes, over weeks, and fades.
- **Animals:** a woolly grazer that scrapes the bloom and wears its colour; an ice-worm that knits meltwater channels; a white hunter that turns with the season.
- **People:** summer herding camps, pigments, a calendar kept by the bloom.
- **Bent:** thickness and the range of colour.

### Emerald Caldera (designed)

- **Reason:** an old volcano's own walls keep the wind out and the rain in. Life inside has been apart from the rest for a very long time.
- **Country:** 700–6,000 km² within about 45 km of a vent, over 700 mm of rain, mild. The smallest of the nine.
- **Look:** a ring of dark cliffs with waterfalls inside, giant mosses and tree ferns, warm pools, cloud that pours over the rim.
- **Movement:** cloud over the rim at dawn, and steam.
- **Animals:** dwarfs and giants, as on islands: a knee-high browser, a flightless bird that hunts, a great moss-backed toad.
- **People:** a refuge with one or two ways in, easy to hold and easy to exhaust. An eruption ends it.
- **Bent:** the depth of the isolation.

## The parts, and how to add a kind

| Part | Path |
| --- | --- |
| Rules, habitat, emergence, persistence, saving | `sim/core/*/sim/wonders.h`, `wonders.cpp` |
| Peoples: wear, words, stances, stories | `sim/core/src/sim/wonders_people.cpp` |
| Animals of their own | `Species::native` in `sim/core/src/sim/wildlife_species.cpp` |
| Goods | `economy::kGlasswood`; salt in `make_rate` and `season_rate` |
| What the view may ask | `sim/bindings/sim_wonders.cpp`: `wonder_maps`, `wonder_flood`, `wonder_ties` |
| The ground, from orbit to the feet | `game/assets/shaders/wonders.gdshaderinc`, called by both the globe and the region shader |
| What stands on it | `game/scripts/wonders_view.gd`, `scenery_view.gd`, `grove_view.gd`, `glasswood*.gdshader*` |
| Models | `game/assets/art/src/wonders.py`, `wildlife.py` |

One field, how fully a region holds a cell, drives the ground's colour, the plants, the animals, the crafts and the wear. What is seen from orbit is therefore what stands on the ground. The view never writes to the simulation.

To build another kind: give it its branch in `paint_wonder`, its scenery and models, at least three species with `native` set, its words in `words()`, a use only if people would really have one, then set `built`. Existing saves keep the regions they have. The survey (`wonders: survey*`) must then be run again.

**Limits to know:** the wildlife masks hold 64 species (42 used), so three each for the other seven kinds would just fit at 63. The shaders take three regions at once.

## For other systems

- **Technology web:** `economy::kGlasswood` is a good like obsidian: rare, standing, traded. `SocietyWorld::wonder_near(cell, kind)` says whether the material or place is at hand. `wonders::State::tie(people, region)` says whether a people knows it and what it does about it. Knowing a craft and having the material stay separate: heartwood can arrive by trade in a country that has never seen the forest. This branch adds no entry to the web.
- **Scenarios to build there later:** a cutting edge without metal; storage that changes how long a village can wait out a drought; a salt route that opens only in the dry season; a craft that outlives its forest, kept alive by old pieces; two peoples who want opposite things of one place; a tradition of instruments from the Hollows carried far from them.

## Acceptance scenarios

Each is a test in `sim/tests/sim/wonders_test.cpp` or a measurement in the report.

1. Every cell a region holds suits it. Glasswood never stands on ground without ash and rain.
2. A planet with homes has two or three regions, of different kinds and at least 900 km apart. No kind appears on every planet.
3. A planet without homes has none, and nothing fails.
4. The same planet always has the same regions, saved and loaded, watched or not.
5. Left alone, a region lasts. Cleared, it ends, and stays ended through a save.
6. Its animals live there and nowhere else. Ordinary animals reach its edges and not its heart. When it goes, they go.
7. A people that lives beside one long enough names it once, and takes a stance of its own. Those who hold it sacred cut none.
8. The basin floods after its rains and is dry at the end of the drought.
9. Two or three kinds of beast are alive when the first people arrive, wherever they have homes, by a draw of their own.
10. Damaged saves are refused.
