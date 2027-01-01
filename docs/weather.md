# Weather: storms that are really there

How the planet's weather works, for whoever changes it. The climate ([architecture](architecture.md)) is the long-term pattern, which the player shapes. Weather is the living, variable expression of that pattern.

## Three layers

| Layer | Where | What it is |
| --- | --- | --- |
| Climate | `climate/climate.h`, `climate/weather.h` | The normal year of every place, and how wet, dry, warm or cold each real year is. |
| Regime | `storms::Regime` in `climate/storms.h` | What that climate offers to storms, month by month: warm water, moisture, steering winds, the winds aloft, temperature contrasts. |
| Storms | `storms::Storm` | Each storm: a birth, a track, a strength at every hour, an end. |

**Storms are a pure function of the regime, the seed and the season.** They are never stepped and never saved. So the camera, the graphics settings, the speed of time and a save and load cannot change them. What a storm did to people is history: that is saved.

- *Great storms* (`Regime::season`): every tropical cyclone, and fronts strong enough to do harm. Only these change what happens to people and to the season's rain.
- *Ordinary weather* (`Regime::batch`): fronts, thunderstorms, monsoon lows, dust. It is how the season's own rain arrives. Only who looks at the sky asks for it.

## One budget of rain

A season's rain at a place is the climate's normal, swung by the year's anomaly. Ordinary systems deliver that rain and add none: there are more of them where the season is wet, fewer in a drought. A tropical cyclone moves the total, by its departure from what cyclones bring the place on average (`Normals::storm_rain_mm`), and the anomaly's spread is narrowed there by the share cyclones account for. The climate's normal stays the mean, and nothing is counted twice.

## One picture of a storm

`game/assets/shaders/storm_shape.gdshaderinc` says how cloud, rain, height and lightning lie inside a storm. The cloud shaders include it, and the simulation compiles the same file (`climate/storm_shape.h`). Change a storm's look there and the rain on the ground follows. Fine texture (noise) belongs to the renderer alone.

From orbit, `clouds.gdshader` draws the storms through `sky_storms.gdshaderinc`: `weather_view.gd` uploads the rows as a float texture and a coarse index of up to 8 storms a patch, and places the lightning. Fast time turns the drawn bands more slowly than the rows say, so that they do not flicker. `tools/storm-views.json` is a tour of the pictures and `tools/storm-flash-views.json` the views for the flash check. Solid cloud is opaque from 1,000 km up and thins to the close view's value by 500 km, where the land has to read. The shell is lifted over relief that would stick through it. A cyclone's visible eye opens gradually from 31 to 37 m/s. Its nominal diameter is 25 to 50 km and the wall widens towards the top. The simulation keeps its own eye for the rain.

`SimCore.weather_frame` gives the view every storm alive; `SimCore.weather_at` reads the same storms at one place. `weather_view.gd` calls the first once a frame and holds the result for everyone. The fifth through eighth storm fields orient the shape. The ninth through twelfth supply strength, cloud-top height, lightning and rain.

### Depth from orbit

The mesh is a drawing surface above exaggerated relief. For the actual cloud, intersect the view ray with a sphere near the middle of the weather. Evaluate the expensive storm shape and climate cover once per column. `cloud_body.gdshaderinc` integrates absorption and visible height along that ray through a curved 18 km layer. The broad footprint is constant over this short path. The billows, vertical profile and sloping inner wall of a hurricane vary along it. The rotating shape still comes from the same storm as the rain. The local air field keeps its top-down eye mask.

The graphics preset controls the number of samples. The last sample covers a fractional interval so projected size can change smoothly. A clear column skips the march, an opaque one stops early. The existing 96³ RG volume supplies the texture. The light uses the planet's sun, the height and the difference in density toward the sun. The shadow is a translucent darkening behind the cloud from the existing offset footprint. It does not enter the terrain shadow map. Dust, cirrus, steam, ash, haze and lightning keep their separate treatments. See the [captures and timings](sprints/volumetric-clouds.md).

## Two clocks

At up to 1.5 storm days a second the sky shows the world's own moment. Faster than that a storm would be over in a blink, so the sky shows a *sample*: real storms of the season now passing, played at 0.02 storm days per second to keep fronts from flashing across a regional view, and exchanged by a slow cross-fade (`storms::ViewClock`). `weather_frame().live` says which. When time slows or stops, the sky goes back to the world's own moment.

## The preview

`T` (or the storm icon in the bar, or the button on the Water and Climate pages) opens **Climate and weather** (`ui/weather_preview.gd`). `,` and `.` step through its views; `Esc` closes it. It only reads.

- **Now**: the storms in the sky with where they have been (solid) and a widening cone of where one like each may go. The cone comes from the regime's steering winds (`forecast::cone`), never from the storm's own later nodes.
- **Winds, Temperature, Rain, Sea warmth, Storm seasons**: what is normal for this climate, by season or for the year, from the regime and `Normals`. Storm seasons shows the chance that cyclone gales reach a place, and days under fronts and thunderstorms.
- **Compare**: hold the present climate, or make a change while the layer is open and it holds the one before. The notes (`forecast::notes`) speak once the climate holds still; the pointer reads any place in words (`forecast::words_at`).

The summaries are made on a worker thread (`SimCore.forecast_layer`), only while the layer is open. The picture is 180 x 90, drawn smooth by `forecast_map.gdshaderinc`.

## Close to the land

The weather at the ground is the storm seen from orbit. Nothing near the ground invents weather.

- **The shell comes down with the camera** (`AirView._hand_over`, `Globe.set_shell_handover`). `clouds.gdshader` draws the storms from orbit all the way to about 30 km up. Its radius sinks from 1.016 toward the clouds' own height, `0.15` of the camera's height and at least 3.5 km over the ground, so that a cloud stays where it was as the camera nears it. Between 30 and 13 km it fades out (`SHELL_GIVES_KM`) while the air pass's clouds take the same storms over. The camera is never inside the shell. The deck thins across the view on descent. Shift+C toggles the overhead clouds and leaves local weather in place.
- **The field** (`air_field.gdshader`): a 96 x 96 picture of the storms round the view, drawn every frame from the same rows and the same grain as the shell (`storms_at`). The air pass reads it once a sample, for where thick cloud, rain and cleared sky lie, so that a storm has a place and an edge. It holds no dust.
- **The mood** (`AirView.mood`) is what the storm does where the camera looks: rain from `WeatherView.at` through `AirView.rain_strength` (about 5 mm an hour is steady, 20 and more the hardest), and cloud, dust, wind and lightning from the same call. Between storms the climate's fair cover and mist stay.
- **Seen from above** (`storm_deck` in `air.gdshader`): from about 4 km up, a storm is a soft, lumpy cloud deck lit by the sun, laid where the field has thick cloud, thinner when looking down, over ground darkened by its rain. The rain curtains are only for an eye under or beside the rain, looking along; marched from above they showed as stripes.
- **A gale** (`AirView.GALE_MS`): drops slant by the wind against their fall (8 m/s), up to 65 degrees, run long and in gusts, with torn low cloud overhead and spray over the land.
- **Casts** are drawn by `AirView.LOOKS` near the ground and by the shell from high up. A cast's own area takes the storm's place in the field (`u_air_look.w`), and its rain is left out of the field, so it is never drawn twice. A cleared sky opens the natural storms under it: the simulation (`storms::local`) and the sky shader (`storms_at`) each do it once, and the air pass takes their result.
- **Wind** is the climate's plus the storm's: it carries the air pass's clouds and leans the rain.

At fast speeds `WeatherView` turns a cyclone's bands more slowly than the simulation. The shell and the field use what is drawn; the mood and the rain sound read the simulation's storm, and can differ from the picture at those speeds.

## What storms do

`sim/storm_lore.h` turns great storms into consequences, and those are saved.

- **A strike** is applied once, at the hour the storm's strongest wind passes a village, whatever the length of a tick and whether anyone watches. It takes roofs, standing crops, stores, fishing and boat traffic; lives only in the greatest storms. What it takes depends on the wind there, the shore or floodplain, and what the village has built.
- **Good weather counts too.** A cyclone's rain above what the place usually gets from cyclones waters the crop; rains that end dry years are told in the record.
- **Wildlife** feels the year's cyclone rain and wind in its yearly step.
- **What people learn.** A people struck often enough learns the storms' season and signs (fewer die, less is spoiled), and later builds on higher ground with heavier walls. Neighbours who trade learn from it. New villages keep off shores where a strike is remembered. Knowledge and fear halve over generations without a storm.
- **The record** (`RecordKind::Storm`) says where a storm came from, in which season of that place, what it cost and what it led to, and, when the people were ready for it, the entry it traces back to is the one that says what they had learned. The worst storm gets a name in the people's own language, and can become a story (`MythKind::Storm`).

To follow one storm from the sky to the record, run the skipped test `storms: find one to follow` (`sim/tests/sim/storm_lore_test.cpp`): it lists the storms that reached a world's record, and writes that world as it was four days before one of them formed.
