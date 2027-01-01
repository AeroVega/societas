// The ordinary animals (sim/wildlife.h): one row a species. All of them are the planet's own: each
// fills a place in nature that an animal of Earth fills, with its numbers, and none is that animal.
#include <algorithm>
#include <cmath>
#include <cstring>

#include "societas/sim/living.h"
#include "societas/sim/wildlife.h"

namespace societas::wildlife {

namespace {

constexpr double kAny = 1e9;
// Places in the table that a rule below names (checked by the tests).
constexpr int kCliffwing = 22, kArcback = 34, kShorecrab = 35;

// Rows: id, name, plural, about; medium, diet, size, bond; kg, a km2, growth, vagility, crossing;
// warmth; rain; grass wood forest desert tundra hills wet coast; migrant; hunted danger pest raider;
// docile, tameable, services, herd kind; band.
const Species kTable[kSpecies] = {
    // --- Grazers and browsers -------------------------------------------------------------------------
    {"cragbuck", "cragbuck", "cragbucks", "sure-footed grazers of rough, dry hills, with heavy back-swept horns",
     Medium::Land, Diet::Mixed, kMedium, Bond::Herd, 48, 6.0, 0.28, 60, 0, -8, 0, 22, 30, 100, 200, 850, 1500,
     0.45, 0.45, 0.05, 0.35, 0.2, 1.0, 0.0, 0.0, false, 0.9f, 0.0f, 0.1f, 0.0f, 0.95f, true,
     kMeat | kMilk | kWool | kHide, living::kHillFlock, 6, 22},
    {"greatox", "great ox", "great oxen", "massive long-horned grazers of open, well-watered grassland",
     Medium::Land, Diet::Graze, kLarge, Bond::Herd, 620, 2.2, 0.16, 90, 0, -3, 4, 26, 32, 250, 400, 1300, 2100,
     1.0, 0.7, 0.15, 0.0, 0.05, 0.15, 0.3, 0.0, false, 0.9f, 0.35f, 0.25f, 0.0f, 0.8f, true,
     kMeat | kMilk | kHide | kPull | kCarry, living::kGreatGrazer, 8, 40},
    {"snowdeer", "snow deer", "snow deer", "broad-hoofed deer that cross the cold plains in thousands with the seasons",
     Medium::Land, Diet::Mixed, kLarge, Bond::Herd, 110, 3.0, 0.24, 420, 15, -19, -11, 3, 9, 90, 180, 1000, 1600,
     0.6, 0.35, 0.4, 0.0, 1.0, 0.3, 0.2, 0.0, true, 1.0f, 0.0f, 0.0f, 0.0f, 0.8f, true,
     kMeat | kMilk | kHide | kPull | kCarry, living::kColdHerd, 25, 160},
    {"steppecolt", "steppe runner", "steppe runners", "swift, short-maned grazers that live by outrunning everything",
     Medium::Land, Diet::Graze, kLarge, Bond::Herd, 290, 2.4, 0.18, 260, 0, -10, -1, 15, 21, 140, 230, 750, 1150,
     1.0, 0.25, 0.0, 0.2, 0.25, 0.1, 0.0, 0.0, false, 0.8f, 0.05f, 0.05f, 0.0f, 0.5f, true,
     kMeat | kMilk | kHide | kPull | kCarry | kRide, -1, 6, 28},
    {"lyrehorn", "lyrehorn", "lyrehorns", "light, nervous antelope that follow the rains across the savanna in great herds",
     Medium::Land, Diet::Graze, kMedium, Bond::Herd, 58, 14.0, 0.36, 380, 0, 12, 18, 31, 36, 220, 380, 1100, 1600,
     1.0, 0.75, 0.05, 0.12, 0.0, 0.05, 0.1, 0.0, true, 1.0f, 0.0f, 0.05f, 0.0f, 0.0f, true, 0, -1, 25, 140},
    {"duneback", "duneback", "dunebacks", "tall browsers of the drylands that store fat over the shoulder and go weeks without water",
     Medium::Land, Diet::Browse, kLarge, Bond::Herd, 460, 0.55, 0.11, 300, 0, 4, 12, 32, 38, 20, 50, 320, 520,
     0.35, 0.3, 0.0, 1.0, 0.0, 0.15, 0.0, 0.0, false, 0.7f, 0.1f, 0.0f, 0.0f, 0.55f, true,
     kMeat | kMilk | kWool | kHide | kCarry | kRide, -1, 4, 18},
    {"crownbrowser", "crown browser", "crown browsers", "long-necked browsers that crop the tops of savanna trees",
     Medium::Land, Diet::Browse, kHuge, Bond::Family, 1050, 0.7, 0.10, 70, 0, 14, 20, 32, 37, 300, 450, 1300, 1900,
     0.35, 1.0, 0.12, 0.0, 0.0, 0.0, 0.0, 0.0, false, 0.6f, 0.1f, 0.0f, 0.0f, 0.0f, false, 0, -1, 3, 9},
    {"tuskbearer", "tuskbearer", "tuskbearers", "the greatest of the land's animals; families keep woodland open and old paths to water",
     Medium::Land, Diet::Mixed, kHuge, Bond::Family, 3600, 0.65, 0.055, 160, 0, 8, 17, 32, 38, 260, 480, 2600, 4200,
     0.7, 1.0, 0.65, 0.05, 0.0, 0.05, 0.35, 0.0, false, 0.55f, 0.6f, 0.5f, 0.0f, 0.0f, true, kPull | kCarry, -1, 4, 14},
    {"woodhart", "wood hart", "wood harts", "red-coated deer of the forest edge; the males carry wide branching antlers",
     Medium::Land, Diet::Browse, kLarge, Bond::Family, 140, 3.2, 0.27, 70, 6, -7, 1, 17, 22, 380, 520, 2200, 3600,
     0.25, 0.8, 1.0, 0.0, 0.0, 0.3, 0.2, 0.0, false, 1.0f, 0.0f, 0.3f, 0.0f, 0.0f, true, 0, -1, 2, 9},
    {"mastswine", "mast hog", "mast hogs", "bristled, clever rooters of the woods, at home wherever something drops from a tree",
     Medium::Land, Diet::Mixed, kMedium, Bond::Family, 72, 3.6, 0.55, 60, 8, -2, 5, 29, 34, 420, 600, 3500, 5500,
     0.15, 0.75, 1.0, 0.0, 0.0, 0.1, 0.45, 0.0, false, 0.95f, 0.2f, 0.9f, 0.0f, 0.8f, true,
     kMeat | kHide, -1, 3, 14},
    {"wallower", "reed wallower", "reed wallowers", "barrel-bodied river animals that graze the banks by night and rule the shallows by day",
     Medium::Fresh, Diet::Graze, kHuge, Bond::Colony, 1500, 5.0, 0.09, 25, 0, 15, 20, 32, 37, 350, 600, 5000, 7000,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, false, 0.5f, 0.9f, 0.4f, 0.0f, 0.0f, false, 0, -1, 5, 20},
    {"woolback", "woolback", "woolbacks", "shaggy grazers of the tundra that meet danger in a ring, horns outward",
     Medium::Land, Diet::Graze, kLarge, Bond::Herd, 300, 0.9, 0.11, 60, 5, -24, -17, -3, 2, 60, 120, 700, 1200,
     0.35, 0.05, 0.0, 0.2, 1.0, 0.5, 0.0, 0.0, false, 0.8f, 0.2f, 0.0f, 0.0f, 0.0f, true, 0, -1, 6, 20},
    // --- Small mammals ---------------------------------------------------------------------------------
    {"longear", "long-eared leaper", "long-eared leapers", "small leapers of open country, everyone's food and never fewer for long",
     Medium::Land, Diet::Graze, kSmall, Bond::Alone, 2.6, 60.0, 1.3, 30, 4, -14, -5, 24, 31, 130, 220, 1400, 2300,
     1.0, 0.7, 0.2, 0.25, 0.5, 0.2, 0.0, 0.0, false, 0.6f, 0.0f, 0.35f, 0.0f, 0.0f, true, 0, -1, 1, 4},
    {"whistler", "whistler", "whistlers", "plump burrowers whose towns turn over the soil of whole hillsides",
     Medium::Land, Diet::Graze, kSmall, Bond::Colony, 4.2, 45.0, 0.6, 10, 0, -14, -6, 13, 19, 130, 220, 900, 1500,
     0.9, 0.05, 0.0, 0.12, 0.6, 1.0, 0.0, 0.0, false, 0.4f, 0.0f, 0.1f, 0.0f, 0.0f, false, 0, -1, 5, 16},
    {"leafhanger", "leafhanger", "leafhangers", "long-armed climbers that live, feed and quarrel in the crowns of warm forests",
     Medium::Land, Diet::Browse, kMedium, Bond::Family, 9, 22.0, 0.16, 12, 0, 15, 20, 30, 34, 1000, 1500, 6000, 9000,
     0.0, 0.1, 1.0, 0.0, 0.0, 0.05, 0.0, 0.0, false, 0.5f, 0.0f, 0.15f, 0.0f, 0.0f, true, 0, -1, 4, 12},
    // --- Hunters ---------------------------------------------------------------------------------------
    {"greycourser", "grey courser", "grey coursers", "long-legged pack hunters that run their prey down over an hour, not a minute",
     Medium::Land, Diet::Meat, kMedium, Bond::Pack, 38, 0.08, 0.32, 500, 10, -20, -11, 17, 23, 90, 180, 2200, 3600,
     0.9, 0.9, 0.8, 0.2, 0.9, 0.7, 0.0, 0.0, false, 0.25f, 0.25f, 0.0f, 0.7f, 0.6f, true,
     kGuard | kHunt | kCompany, -1, 4, 9},
    {"dapplecat", "dappled stalker", "dappled stalkers", "big spotted cats that wait at the edge of cover",
     Medium::Land, Diet::Meat, kLarge, Bond::Alone, 95, 0.06, 0.24, 200, 4, 3, 11, 32, 37, 180, 380, 5000, 8000,
     0.7, 1.0, 0.8, 0.12, 0.0, 0.35, 0.2, 0.0, false, 0.15f, 0.75f, 0.0f, 0.8f, 0.0f, true, 0, -1, 1, 2},
    {"browndelver", "brown delver", "brown delvers", "heavy, solitary foragers that dig, fish, eat berries and sometimes hunt",
     Medium::Land, Diet::Mixed, kLarge, Bond::Alone, 210, 0.05, 0.12, 120, 12, -13, -6, 12, 17, 280, 420, 3000, 4500,
     0.15, 0.55, 1.0, 0.0, 0.35, 0.8, 0.25, 0.0, false, 0.3f, 0.7f, 0.15f, 0.35f, 0.0f, true, 0, -1, 1, 3},
    {"redslink", "red slinker", "red slinkers", "small, quick hunters of mice and eggs, at home almost anywhere",
     Medium::Land, Diet::Meat, kSmall, Bond::Pair, 5.5, 0.9, 0.6, 180, 6, -18, -8, 24, 31, 100, 200, 2500, 4000,
     0.9, 1.0, 0.7, 0.3, 0.6, 0.5, 0.0, 0.0, false, 0.3f, 0.0f, 0.0f, 0.15f, 0.0f, true, 0, -1, 1, 2},
    // --- Birds -------------------------------------------------------------------------------------------
    {"scrubfowl", "scrub fowl", "scrub fowl", "ground birds that scratch under thickets and roost in low branches",
     Medium::Land, Diet::Mixed, kFowl, Bond::Family, 1.4, 16.0, 1.1, 20, 0, 12, 18, 31, 35, 500, 800, 4500, 7000,
     0.25, 1.0, 0.75, 0.0, 0.0, 0.05, 0.0, 0.0, false, 0.7f, 0.0f, 0.2f, 0.0f, 0.9f, true,
     kMeat | kEggs, -1, 4, 12},
    {"greygoose", "marsh goose", "marsh geese", "big grey waterbirds that cross half a continent twice a year in long lines",
     Medium::Fresh, Diet::Graze, kFowl, Bond::Flock, 3.6, 26.0, 0.45, 2600, 500, -16, -7, 19, 25, 200, 350, 2600, 4200,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.25, true, 0.8f, 0.0f, 0.25f, 0.0f, 0.7f, true,
     kMeat | kEggs | kGuard, -1, 14, 60},
    {"stiltwader", "stilt wader", "stilt waders", "tall rose-and-white birds that stand in the shallows in hundreds",
     Medium::Fresh, Diet::Water, kFowl, Bond::Flock, 2.6, 22.0, 0.2, 1800, 700, 9, 15, 32, 38, 80, 200, 3500, 5500,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.45, false, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 12, 90},
    {"cliffwing", "cliffwing", "cliffwings", "white sea birds that nest by the thousand on ledges above fishing water",
     Medium::Sea, Diet::Water, kFowl, Bond::Colony, 0.8, 9.0, 0.24, 3500, 3000, -15, -6, 18, 25, 0, 0, kAny, kAny,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, false, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 20, 120},
    {"seedflock", "seed wheeler", "seed wheelers", "thumb-sized grain eaters whose flocks turn like smoke",
     Medium::Land, Diet::Graze, kSmall, Bond::Flock, 0.03, 420.0, 1.4, 1200, 200, -6, 2, 31, 37, 160, 280, 1500, 2400,
     1.0, 0.7, 0.12, 0.2, 0.05, 0.05, 0.1, 0.0, false, 0.1f, 0.0f, 0.8f, 0.0f, 0.0f, false, 0, -1, 80, 320},
    {"longstrider", "long strider", "long striders", "flightless runners as tall as a man, with eyes that miss nothing",
     Medium::Land, Diet::Graze, kMedium, Bond::Family, 85, 1.0, 0.33, 180, 0, 8, 15, 32, 37, 80, 160, 700, 1100,
     1.0, 0.35, 0.0, 0.6, 0.0, 0.0, 0.0, 0.0, false, 0.7f, 0.1f, 0.05f, 0.0f, 0.0f, true, 0, -1, 3, 12},
    {"bonecrest", "bonecrest", "bonecrests", "bald soaring scavengers that find a death from ten kilometres off",
     Medium::Land, Diet::Carrion, kFowl, Bond::Flock, 7, 0.35, 0.10, 3000, 250, 0, 8, 34, 39, 80, 160, 1600, 2600,
     1.0, 0.7, 0.05, 0.6, 0.0, 0.7, 0.0, 0.0, false, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 3, 12},
    // --- Cold blood ---------------------------------------------------------------------------------------
    {"logjaw", "logjaw", "logjaws", "armoured river hunters that lie like drift timber until something drinks",
     Medium::Fresh, Diet::Meat, kLarge, Bond::Colony, 180, 3.2, 0.10, 40, 60, 16, 21, 33, 38, 250, 500, 6000, 9000,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.3, false, 0.35f, 0.9f, 0.0f, 0.4f, 0.0f, false, 0, -1, 2, 9},
    {"sunbasker", "sunbasker", "sunbaskers", "arm-long lizards that colour like the rocks they warm themselves on",
     Medium::Land, Diet::Mixed, kSmall, Bond::Alone, 1.8, 30.0, 0.45, 8, 0, 13, 19, 36, 42, 15, 40, 700, 1200,
     0.25, 0.45, 0.0, 1.0, 0.0, 0.7, 0.0, 0.0, false, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 1, 3},
    {"domeback", "domeback", "domebacks", "slow, long-lived shelled browsers that hold on where little hunts them",
     Medium::Land, Diet::Browse, kMedium, Bond::Alone, 60, 1.6, 0.05, 2, 40, 14, 19, 33, 38, 90, 200, 1300, 2200,
     0.6, 0.9, 0.15, 0.55, 0.0, 0.2, 0.0, 0.5, false, 0.9f, 0.0f, 0.0f, 0.0f, 0.0f, true, 0, -1, 1, 4},
    {"bellfrog", "bell frog", "bell frogs", "marsh callers whose ringing can be heard a valley away after rain",
     Medium::Fresh, Diet::Water, kSmall, Bond::Colony, 0.12, 700.0, 1.6, 4, 0, 4, 10, 31, 35, 450, 750, 7000, 10000,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, false, 0.15f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 3, 14},
    // --- The water ------------------------------------------------------------------------------------------
    {"silverrunner", "silver runner", "silver runners", "strong river fish that go down to the sea and climb home to breed",
     Medium::Fresh, Diet::Water, kGameFish, Bond::School, 3.8, 220.0, 0.6, 900, 300, -13, -5, 12, 17, 150, 300, 9000, 12000,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.5, true, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 12, 60},
    {"mudcarp", "mud whisker", "mud whiskers", "deep-bellied bottom feeders of slow, warm rivers and lakes",
     Medium::Fresh, Diet::Water, kGameFish, Bond::School, 2.4, 420.0, 0.7, 40, 0, 7, 13, 32, 37, 120, 250, 9000, 12000,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, false, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 6, 30},
    {"shoalsilver", "shoal silver", "shoal silvers", "hand-long plankton feeders in shoals that darken acres of cold sea",
     Medium::Sea, Diet::Plankton, kFry, Bond::School, 0.15, 42000.0, 0.9, 2500, 0, -14, -6, 15, 21, 0, 0, kAny, kAny,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, false, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 150, 420},
    {"reefpainter", "reef painter", "reef painters", "bright, flat fish that work over warm shallows in loose crowds",
     Medium::Sea, Diet::Water, kFry, Bond::School, 0.4, 9000.0, 0.8, 300, 0, 15, 20, 31, 36, 0, 0, kAny, kAny,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, false, 0.8f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 40, 160},
    {"arcback", "arcback", "arcbacks", "warm-blooded swimmers that hunt fish in talkative pods and ride before boats",
     Medium::Sea, Diet::Water, kLarge, Bond::Pack, 130, 0.30, 0.07, 4000, 0, -7, 2, 31, 37, 0, 0, kAny, kAny,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, false, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f, true, 0, -1, 4, 14},
    {"shorecrab", "tide scuttler", "tide scuttlers", "armoured scavengers that work every shore between the tides",
     Medium::Sea, Diet::Water, kSmall, Bond::Colony, 0.25, 5000.0, 1.0, 150, 0, -9, 0, 31, 37, 0, 0, kAny, kAny,
     0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, false, 0.7f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 10, 40},
    // --- The legendary biomes' own (docs/legendary-biomes.md): the last field says whose. Climate and country are
    // the biome's, so those columns only say what each could bear. ------------------------------------------------
    {"paneback", "paneback", "panebacks", "heavy, slow browsers that rasp glass bark with teeth that never stop growing, and lay the silica down in upright plates along the back",
     Medium::Land, Diet::Browse, kLarge, Bond::Family, 260, 1.3, 0.11, 60, 0, 2, 6, 28, 32, 600, 900, 4000, 5000,
     0.1, 0.5, 1.0, 0.0, 0.0, 0.4, 0.2, 0.0, false, 0.6f, 0.2f, 0.0f, 0.0f, 0.0f, false, 0, -1, 2, 7, 0},
    {"needleback", "needleback", "needlebacks", "burrowers that push splinters of glass bark among their quills, and ring like a dropped tray when they run",
     Medium::Land, Diet::Browse, kSmall, Bond::Colony, 2.1, 70.0, 0.75, 12, 0, 2, 6, 28, 32, 600, 900, 4000, 5000,
     0.1, 0.5, 1.0, 0.0, 0.0, 0.4, 0.2, 0.0, false, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 3, 9, 0},
    {"slantcat", "slantcat", "slantcats", "narrow, pale hunters barred like light through the trunks, that hunt when the sun is low and the forest dazzles",
     Medium::Land, Diet::Meat, kMedium, Bond::Alone, 34, 0.11, 0.26, 120, 0, 2, 6, 28, 32, 600, 900, 4000, 5000,
     0.1, 0.5, 1.0, 0.0, 0.0, 0.4, 0.2, 0.0, false, 0.2f, 0.25f, 0.0f, 0.3f, 0.0f, false, 0, -1, 1, 2, 0},
    {"mirrorstilt", "mirrorstilt", "mirrorstilts", "tall, slate-winged waders that sweep the brine with a scooped bill, and nest on salt that the flood has cut off",
     Medium::Land, Diet::Water, kFowl, Bond::Flock, 3.4, 34.0, 0.24, 400, 0, -2, 3, 36, 42, 0, 0, 600, 800,
     0.5, 0.2, 0.0, 1.0, 0.2, 0.2, 1.0, 0.0, false, 0.35f, 0.0f, 0.0f, 0.0f, 0.0f, false, 0, -1, 14, 70, 8},
    {"saltplough", "saltplough", "saltploughs", "low, plated grazers on wide feet that plough the crust with a horned snout for the living mats beneath",
     Medium::Land, Diet::Graze, kMedium, Bond::Herd, 82, 2.6, 0.17, 90, 0, -2, 3, 36, 42, 0, 0, 600, 800,
     0.5, 0.2, 0.0, 1.0, 0.2, 0.2, 1.0, 0.0, false, 0.6f, 0.1f, 0.0f, 0.0f, 0.0f, false, 0, -1, 4, 16, 8},
    {"panrunner", "panrunner", "panrunners", "great-eared, long-legged hunters of nestlings and strays that never drink, and cross a whole pan in a night",
     Medium::Land, Diet::Meat, kSmall, Bond::Pair, 7.5, 0.34, 0.45, 260, 0, -2, 3, 36, 42, 0, 0, 600, 800,
     0.5, 0.2, 0.0, 1.0, 0.2, 0.2, 1.0, 0.0, false, 0.2f, 0.0f, 0.0f, 0.1f, 0.0f, true, 0, -1, 1, 2, 8},
};

double band(double v, double lo0, double lo1, double hi1, double hi0) {
    const auto smooth = [](double x) {
        x = std::clamp(x, 0.0, 1.0);
        return x * x * (3.0 - 2.0 * x);
    };
    const double up = lo1 > lo0 ? smooth((v - lo0) / (lo1 - lo0)) : (v >= lo0 ? 1.0 : 0.0);
    const double down = hi0 > hi1 ? 1.0 - smooth((v - hi1) / (hi0 - hi1)) : (v <= hi1 ? 1.0 : 0.0);
    return up * down;
}

}  // namespace

const Species &species(int s) { return kTable[std::clamp(s, 0, kSpecies - 1)]; }

int species_by_id(const char *id) {
    for (int s = 0; s < kSpecies; ++s)
        if (std::strcmp(kTable[s].id, id) == 0) return s;
    return -1;
}

int species_of_kind(int living_kind) {
    for (int s = 0; s < kSpecies; ++s)
        if (kTable[s].living_kind == living_kind && living_kind >= 0) return s;
    return -1;
}

namespace {

// Ordinary country, for ordinary animals.
double suits_plain(int s, const Ground &g) {
    const Species &sp = species(s);
    const double warm = band(g.temp_c, sp.t0, sp.t1, sp.t2, sp.t3);
    if (warm <= 0.0) return 0.0;
    double where = 0.0;
    if (sp.medium == Medium::Sea) {
        // Shallow seas feed far more than the deep; the shore birds and crabs keep to the coast.
        if (g.kind & Ground::kDeep) where = sp.size == kFry || s == kShorecrab ? 0.0 : s == kArcback ? 0.35 : 0.06;
        else if (g.kind & Ground::kShelf) where = (g.kind & Ground::kCoast) || s != kShorecrab ? 1.0 : 0.0;
        if (s == kCliffwing && !(g.kind & Ground::kCoast)) where *= 0.25;
        if (g.kind & Ground::kIce) where *= 0.15;
        return warm * where;
    }
    if (!(g.kind & Ground::kLand)) return 0.0;
    if (sp.medium == Medium::Fresh) {
        if (g.kind & (Ground::kRiver | Ground::kLake)) where = sp.wet;
        else if (g.kind & Ground::kCoast) where = 0.35 * sp.coast;
        if (where <= 0.0) return 0.0;
        // Standing water keeps its own animals however little rain falls round it.
        return warm * where * (0.35 + 0.65 * band(g.rain_mm, sp.p0, sp.p1, sp.p2, sp.p3));
    }
    const double rain = band(g.rain_mm, sp.p0, sp.p1, sp.p2, sp.p3);
    if (rain <= 0.0) return 0.0;
    constexpr double k = 1.0 / 255.0;
    where = k * (g.grass * sp.grass + g.wood * sp.wood + g.forest * sp.forest + g.desert * sp.desert + g.tundra * sp.tundra);
    // Rough ground is a home for some and a poor one for the rest.
    const double rough = k * g.hills;
    where *= 1.0 - rough * (1.0 - sp.hills) * 0.75;
    where = std::max(where, rough * sp.hills * std::min(1.0, 3.0 * where));
    if (g.kind & (Ground::kRiver | Ground::kLake)) where = std::min(1.0, where * (1.0 + 0.5 * sp.wet) + 0.15 * sp.wet);
    return warm * rain * std::min(1.0, where);
}

}  // namespace

double suits(int s, const Ground &g) {
    const int native = species(s).native;
    const double hold = g.wonder >= 0 ? g.hold / 255.0 : 0.0;
    if (native >= 0) return native == g.wonder ? band(hold, 0.05, 0.75, 1.0, 2.0) : 0.0;
    // Nothing from outside has the teeth, the feet or the kidneys for the heart of such a place.
    return hold > 0.0 ? suits_plain(s, g) * (1.0 - band(hold, 0.15, 0.6, 1.0, 2.0)) : suits_plain(s, g);
}

}  // namespace societas::wildlife
