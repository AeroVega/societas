// Living chronicles (sprint 7): see sim/chronicles.h.
#include "societas/sim/chronicles.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#include "society_internal.h"

namespace societas {

using namespace detail;

const char *voice_role_name(VoiceRole r) {
    switch (r) {
        case VoiceRole::Farmer: return "a farmer";
        case VoiceRole::Herder: return "a herder";
        case VoiceRole::Fisher: return "a fisher";
        case VoiceRole::Hunter: return "a hunter";
        case VoiceRole::Elder: return "an elder";
        case VoiceRole::Trader: return "a trader";
        case VoiceRole::Mother: return "a mother";
        case VoiceRole::Landing: return "the landing";
        case VoiceRole::Granary: return "the granary";
    }
    return "a farmer";
}

const char *voice_topic_name(VoiceTopic t) {
    switch (t) {
        case VoiceTopic::Dry: return "the rain";
        case VoiceTopic::LowRiver: return "the river";
        case VoiceTopic::Flood: return "the flood";
        case VoiceTopic::Wet: return "the wet";
        case VoiceTopic::Cold: return "the cold";
        case VoiceTopic::Crowded: return "the land";
        case VoiceTopic::Hunger: return "hunger";
        case VoiceTopic::Salt: return "salt";
        case VoiceTopic::Trade: return "trade";
        case VoiceTopic::RouteFlood: return "the way";
        case VoiceTopic::RaidFear: return "the neighbours";
        case VoiceTopic::Raided: return "the raid";
        case VoiceTopic::Myth: return "a story";
        case VoiceTopic::River: return "the river's course";
        case VoiceTopic::Plenty: return "good years";
        case VoiceTopic::Beast: return "something out there";
    }
    return "the rain";
}

void Voice::save(ByteWriter &w) const {
    w.put(id);
    w.put(years);
    w.put(people);
    w.put(group);
    put_vec(w, place);
    w.put_string(where);
    w.put(static_cast<int32_t>(role));
    w.put(static_cast<int32_t>(topic));
    w.put_string(speaker);
    w.put_string(text);
    w.put_string(truth);
    w.put<uint8_t>(misleading ? 1 : 0);
    w.put(problem);
    w.put<uint8_t>(resolved ? 1 : 0);
    w.put(resolved_years);
}

bool Voice::load(ByteReader &r) {
    int32_t ro = 0, to = 0;
    if (!r.get(id) || !get_finite(r, years) || !r.get(people) || !r.get(group) || !get_vec(r, place) ||
        !r.get_string(where, 4096) || !r.get(ro) || ro < 0 || ro > kLastVoiceRole || !r.get(to) || to < 0 ||
        to > kLastVoiceTopic || !r.get_string(speaker, 256) || !r.get_string(text, 4096) || !r.get_string(truth, 4096) ||
        !get_bool(r, misleading) || !r.get(problem) || !get_bool(r, resolved) || !get_finite(r, resolved_years))
        return false;
    role = static_cast<VoiceRole>(ro);
    topic = static_cast<VoiceTopic>(to);
    return true;
}

void RecurringVoice::save(ByteWriter &w) const {
    w.put(key.cell);
    w.put(static_cast<int32_t>(key.role));
    w.put_string(label);
    w.put<uint8_t>(active ? 1 : 0);
    w.put<uint32_t>(static_cast<uint32_t>(history.size()));
    for (const Voice &v : history) v.save(w);
    w.put<uint32_t>(static_cast<uint32_t>(changes.size()));
    for (const RecurringVoiceChange &change : changes) {
        w.put(change.years);
        w.put_string(change.text);
    }
}

bool RecurringVoice::load(ByteReader &r, int cells) {
    int32_t role = 0;
    uint8_t on = 0;
    uint32_t count = 0;
    if (!r.get(key.cell) || key.cell < 0 || key.cell >= cells || !r.get(role) || role < 0 || role > 1 ||
        !r.get_string(label, 256) || !r.get(on) || on > 1 || !r.get(count) || count > 120) return false;
    key.role = static_cast<RecurringRole>(role);
    active = on != 0;
    history.resize(count);
    for (Voice &v : history) if (!v.load(r)) return false;
    if (!r.get(count) || count > 120) return false;
    changes.resize(count);
    for (RecurringVoiceChange &change : changes)
        if (!get_finite(r, change.years) || !r.get_string(change.text, 4096)) return false;
    return true;
}

std::vector<RecurringVoiceKey> recurring_voice_roles(const Society &s) {
    std::vector<RecurringVoiceKey> keys;
    for (const Group &g : s.groups)
        if (g.cell >= 0 && g.culture.uses(culture::kGranaries))
            keys.push_back({g.cell, RecurringRole::Granary});
    for (const Route &r : s.routes) {
        if (!r.open || r.path.size() != r.modes.size() + 1) continue;
        for (size_t i = 0; i < r.modes.size();) {
            if (r.modes[i] != TravelMode::River) { ++i; continue; }
            const size_t first = i;
            while (i < r.modes.size() && r.modes[i] == TravelMode::River) ++i;
            if (r.path[first] >= 0) keys.push_back({r.path[first], RecurringRole::RiverLanding});
            if (r.path[i] >= 0) keys.push_back({r.path[i], RecurringRole::RiverLanding});
        }
    }
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    return keys;
}

namespace {

struct Candidate {
    double priority = 0.0;
    uint64_t key = 0;
    Voice v;
    bool can_mislead = false;
    bool weather_reply = false;
    std::string neighbours;  // for misleading words that blame them
    int32_t myth = -1;       // a story being told
};

VoiceRole role_for(SocietyWorld &world, const Group &g) {
    switch (g.way) {
        case Way::Farming: return VoiceRole::Farmer;
        case Way::Herding: return VoiceRole::Herder;
        case Way::Foraging: break;
    }
    const LandYield &y = world.land(g.cell);
    return y.forage_water >= 0.5 * y.forage && y.forage_water > 0.0 ? VoiceRole::Fisher : VoiceRole::Hunter;
}

std::string share_of_usual(double ratio) {
    if (ratio < 0.2) return "a trickle of what it should be";
    if (ratio < 0.3) return "a quarter of what it should be";
    if (ratio < 0.4) return "a third of what it should be";
    if (ratio < 0.6) return "half what it should be";
    if (ratio < 0.75) return "two thirds of what it should be";
    if (ratio < 0.9) return "lower than it should be";
    if (ratio < 1.3) return "about as it should be";
    if (ratio < 1.8) return "half again higher than it should be";
    if (ratio < 2.5) return "twice what it should be";
    return "three times what it should be";
}

// A village can try dozens of quotes before finding an unused one. Borrow the
// options (including temporary strings) only until we copy the selected line.
std::string pick(std::initializer_list<std::string_view> options, uint64_t key) {
    return std::string(options.begin()[key % options.size()]);
}

}  // namespace

bool voice_fits(VoiceTopic t, std::string_view line, const Group &g, double now_years) {
    // Does a word starting with any of these stems stand in the line?
    const auto speaks_of = [&](std::initializer_list<std::string_view> stems) {
        for (const std::string_view stem : stems)
            for (size_t at = line.find(stem); at != std::string_view::npos; at = line.find(stem, at + 1)) {
                const char before = at > 0 ? line[at - 1] : ' ';
                if (!std::isalpha(static_cast<unsigned char>(before))) return true;
            }
        return false;
    };
    const bool farms = g.way == Way::Farming;
    const bool herds = g.way == Way::Herding || (g.tamed & living::kAnimals) != 0;
    // Trade and raids are about the other side's food too: only what they call their own must be theirs.
    if (t == VoiceTopic::Trade || t == VoiceTopic::RaidFear || t == VoiceTopic::Raided) {
        if (!farms && speaks_of({"harvest", "our granar", "our grain", "our field", "The granaries"})) return false;
        if (!herds && speaks_of({"our cattle", "our herd", "our flock"})) return false;
    } else {
        if (!farms && speaks_of({"field", "harvest", "sow", "Sow", "plough", "furrow", "grain", "granar", "sheaf", "sheaves", "barley",
                                 "seed", "crop", "ditch", "thresh", "husk", "fallow", "strips", "plots", "loaves", "loaf", "bread",
                                 "chaff", "headland"}))
            return false;
        if (!herds && speaks_of({"cattle", "calves", "ewes", "lamb", "ox ", "goats", "herds", "flock", "pasture", "slaughter", "hay "}))
            return false;
    }
    // A band on the move has no village, houses or jars to speak of.
    if (g.survival.mobile() && speaks_of({"village", "town", "house", "roof", "loft", "street", "doorway", "jar", "granar"})) return false;
    // What they say they have seen must have had the time to happen.
    if (now_years < 2.0 && speaks_of({"in a row", "last year", "Last year", "years ago", "Every year", "every year", "year after year"}))
        return false;
    if (g.well_seasons < 2 * people::kSeasons && speaks_of({"in a row"})) return false;
    return true;
}

namespace {

// What a person says about a trouble, as they see it (true to its cause).
template <typename Select>
auto select_line(VoiceTopic t, VoiceRole r, const Group &g, const std::string &neighbours, int season, Select select) {
    const bool hungry = g.hunger > society::kCrisisHunger;
    switch (t) {
        case VoiceTopic::Dry:
            if (r == VoiceRole::Herder)
                return select({"The grass is brown a month early. The animals walk farther every day for less.",
                                "No rain since the spring. We drive the herds to the last green hollows, and so does everyone.",
                                "Even the upland pasture crunches underfoot. The calves are thin before autumn.",
                                "We broke camp twice looking for water. Every creek bed we reach is dust.",
                                "The ewes give half the milk they did last year. The steppe has turned to straw.",
                                "We traded a lamb for a sack of dry reeds. Nothing green grows on the flat."});
            if (r == VoiceRole::Hunter || r == VoiceRole::Fisher)
                return select({"The game has gone to wetter country. We walk for days and come back with nothing.",
                                "The springs are dry. The animals have left, and the roots are hard as stone.",
                                "The reed beds shrank back from the shore. Even the waterfowl flew north.",
                                "We followed tracks two valleys over and found only dry salt pans.",
                                "The stream pools are warm and shallow. We set traps all week for two hares.",
                                "No dew on the leaves at dawn. Even the berries withered on the branch."});
            if (g.way != Way::Farming)
                return select({"The roots are hard as stone, and the berries dried on the branch. The children ask, and we have nothing to give.",
                                "We dig in the stream bed for water, and share it out by the mouthful.",
                                "I have walked this country all my life, and I have not seen the springs like this.",
                                "We go out before dawn and come back at dusk, and one small basket feeds us all.",
                                "Half of us eat once a day and pretend it is enough."});
            if (hungry || r == VoiceRole::Mother)
                return select({"The jars are empty and the harvest is far off. The children ask and we have nothing to give.",
                                "We have started on the seed grain. If the rain does not come, there is nothing to sow.",
                                "I boiled chaff and wild greens for supper. The youngest cried herself to sleep.",
                                "We scrape the bottom of the storage pit every morning now, measuring by the handful.",
                                "Half the village eats one meal a day and pretends it is enough.",
                                "The well takes an hour to fill a single jug. Nobody talks of anything but clouds."});
            if (season == 0)
                return select({"The ground is too hard to sow. We wait for a rain that does not come.",
                                "We sowed into dust. If the rain holds off, the seed is lost.",
                                "The plough breaks clods like baked brick. Half the seed sits uncovered for the birds.",
                                "Spring is half gone and the furrows are still pale as ash.",
                                "My neighbours held back half their seed, waiting for a cloud that never comes."});
            if (season == people::kSeasons - 1)
                return select({"The granaries are emptying, and still no rain for the sowing.",
                                "Last year's harvest was thin, and the jars won't last to the next one.",
                                "Winter winds lift the topsoil right off the dry strips. What will hold the next crop?",
                                "We counted the sacks twice hoping we had missed one. There is barely enough for spring.",
                                "Every dry week now steals from next year's bread."});
            return select({"Not a drop since the sowing. The grain stands yellow at knee height.",
                            "The rain went somewhere else this year. We are digging into the stores early.",
                            "Every morning the sky is clear, and every evening the fields are paler.",
                            "The furrows are cracked wide enough to lose a hand in.",
                            "The clouds come over the hills and go on past. Not one has stopped for us since spring.",
                            "The stalks headed out early and half the husks are empty.",
                            "Dust hangs over the threshing floor before we have even cut a sheaf.",
                            "Even the weeds along the ditches have curled up and died."});
        case VoiceTopic::LowRiver:
            if (r == VoiceRole::Fisher || r == VoiceRole::Hunter)
                return select({"The river is so low the fish crowd into the pools, and die there.",
                                "My nets hang dry on the poles. A child can walk across the shoals where we used to pole skiffs.",
                                "The channel shrank to the far bank. Only mud and dead mussels lie by the landing.",
                                "Half the backwaters are cut off from the stream. The fry won't live through the month."});
            return select({"The river is " + share_of_usual(g.season_river) + ". The fields at the water's edge should be drowned by now, and they are cracking.",
                            "The flood did not come this year. Without it the low fields are dust, though it has rained here.",
                            "The river is " + share_of_usual(g.season_river) + ", and our fields live on its flood, not on the rain.",
                            "A child can wade the river where boats crossed last year. The flood fields are bare.",
                            "Our irrigation ditches sit a full pace above the waterline. We carry buckets by hand and lose the race.",
                            "No fresh silt reached the lower terraces this spring. The barley is stunted and tough."});
        case VoiceTopic::Flood:
            if (g.way != Way::Farming)
                return select({"We carried what we could to the high ground. The rest is under the river.",
                                "The water came through the camp before dawn. We saved the children and the fire.",
                                "We have slept three nights on the ridge under wet hides, watching brown water where we slept before.",
                                "The banks where we gather are under the river, and the fish have gone where no one can reach them.",
                                "The water is too muddy to drink and too fast to cross."});
            if (r == VoiceRole::Mother || hungry)
                return select({"We carried what we could to the high ground. The rest is under the river.",
                                "Water crept through the doorway before dawn. We saved the children and one sack of meal.",
                                "The storage pits filled with muddy water. Everything we put by smells sour already.",
                                "We have slept three nights on the ridge under wet hides, watching our roofs stand in brown water."});
            return select({"The river took the low fields and the seed in them.",
                            "The river is " + share_of_usual(g.season_river) + ". Water to the knees in the fields: the grain will rot standing.",
                            "The banks gave way past the bend. Trees and fences went rushing down the valley.",
                            "Three seasons of ditchwork washed clean away in one night of rising water.",
                            "The water is too muddy to drink and too fast to cross. Even the ferryman pulled his boat inland.",
                            "What the current did not tear out, the standing water is drowning."});
        case VoiceTopic::Wet:
            if (g.way != Way::Farming)
                return select({"It rains and rains. Nothing we gather will dry, and what does not dry rots.",
                                "Every track is knee-deep mire. We come back with less than we went out for.",
                                "The fire smokes and the hides never dry. The little ones cough all night.",
                                "Weeks of grey drizzle, and the animals keep to the thick cover.",
                                "The low ground is a pond. What grew there has drowned."});
            return select({"It rains and rains. The fields are mud and the seed rots in it.",
                            "Too much rain: the furrows are ponds, and the grain is yellow at the root.",
                            "The sheaves are black with mildew before we can dry them. Nothing dries in this air.",
                            "The ox sinks to its hocks at the headland. We cannot get a plough through the bottom land.",
                            "Every track out of the village is knee-deep mire, and the grain lodged flat in the squalls.",
                            "Weeks of grey drizzle and no sun to fill the ears. Half the crop is soft and sour."});
        case VoiceTopic::Cold:
            if (g.way != Way::Farming)
                return select({"The summer never came. The berries are still green, and the nights are cold already.",
                                "Ice on the pools in midsummer. What we gather in the warm months is not there.",
                                "The hills kept their white caps right through the warm months.",
                                "We burn next winter's wood already, just to sleep.",
                                "The cold came down off the ridge and never left. The young animals did not live."});
            return select({"Frost in the growing months. The grain will not ripen before the winter.",
                            "The summer never came. The ears are still green, and the nights are cold already.",
                            "Ice crusted the water troughs in midsummer. Half the young shoots turned black overnight.",
                            "We cut the barley green rather than lose it all to the early snow.",
                            "The hills kept their white caps right through the warm months. Even the hay stayed short.",
                            "Cold winds off the ridge never let up. We burned next winter's kindling just to keep the hearth going."});
        case VoiceTopic::Crowded:
            if (g.way != Way::Farming && (r == VoiceRole::Mother || r == VoiceRole::Elder))
                return select({"Too many mouths around one fire. We come back with the same baskets, and they empty sooner.",
                                "When I was young we walked half a day for all we could carry. Now the near ground is picked bare.",
                                "There are more of us than this land can easily carry. The young ones talk of new country.",
                                "Someone has already been to every good place by the time we reach it."});
            if (r == VoiceRole::Mother)
                return select({"Too many mouths. The stores never fill any more, even in a good year.",
                                "Every year another hearth goes up on the common, and the loaves on our table get smaller.",
                                "We share one field among three brothers' families now. A single bad rain will break us.",
                                "My children have nowhere to build when they marry. The houses press right up against the plots.",
                                "Even after a clean harvest, we start rationing before winter is half spent.",
                                "There is no spare corner left in the village, and no spare grain in the jars."});
            if (r == VoiceRole::Elder)
                return select({"When I was a boy a man could walk a mile from the edge of town through open woods. Now it is all plots and fences.",
                                "Too many roofs for one valley. The young ones talk of packing up for new country.",
                                "We cleared the last steep slopes years ago, and the thin soil there barely pays back the seed.",
                                "The well runs low every evening now. The land has more people than it can easily carry."});
            if (r == VoiceRole::Herder)
                return select({"Every pasture is grazed down to the roots before summer ends. Too many flocks share the hills.",
                                "Our herds rub shoulders with our neighbours' on every ridge. There is no fresh grass left.",
                                "Farmers took the bottom meadows and left the herds only stony slopes."});
            if (r == VoiceRole::Fisher || r == VoiceRole::Hunter)
                return select({"Too many nets in the same stretch of water. Every catch is smaller than the one before.",
                                "The woods near the settlement are hunted out. We walk twice as far for half the game.",
                                "Every cove and bend has someone working it from dawn to dusk."});
            return select({"Every field from here to the hills is worked, and still it is not enough.",
                            "My sons will have no land of their own. There is nothing left here to clear.",
                            "We split the strips again this spring. Soon a man won't have room to turn a plough.",
                            "We stopped letting fields rest fallow because we cannot spare the grain, and the yield drops every year.",
                            "People are farming rocky ground my grandfather wouldn't graze goats on.",
                            "Even the good years feel tight now. One lean season and half the street will leave."});
        case VoiceTopic::Hunger:
            if (g.way != Way::Farming)
                return select({"The children are thin, and there is nothing left to dig.",
                                "I have seen hunger before. This is worse.",
                                "We boiled bark and roots. After that we boiled hides.",
                                "The old ones skip their share so the young can keep standing. It cannot go on much longer.",
                                "Every morning we wake lighter and weaker."});
            return select({"The children are thin. We have eaten the seed grain.",
                            "I have seen hunger before. This is worse.",
                            "We boiled bark and roots after the last sack gave out. Half the houses have no smoke at dusk.",
                            "People trade tools and cloaks for a handful of meal, and there is barely any to buy.",
                            "The old ones skip their share so the young can keep standing. It cannot go on much longer.",
                            "Every morning we wake lighter and weaker. We need a harvest or help from outside."});
        case VoiceTopic::Salt:
            return select({"The meat spoils before the cold months. We have nothing to cure it with.",
                            "Fish and meat both rot by midwinter. On the coast, they say, they rub it with salt.",
                            "We smoked the catch as hard as we could, and still half of it turned before the thaw.",
                            "A handful of salt would save half our autumn slaughter. Nobody brings it this far inland.",
                            "Without salt the winter stores go sour. We eat it fast in autumn and starve in spring."});
        case VoiceTopic::Trade:
            return select({"Grain came from " + neighbours + " this season. We will eat until the harvest.",
                            "We gave hides and the grain came back along the way from " + neighbours + ". Good neighbours in a bad year.",
                            "The pack train from " + neighbours + " reached the square at dusk. People cheered when the sacks came down.",
                            "Carters from " + neighbours + " brought enough meal to carry us over the lean weeks.",
                            "Good thing the road to " + neighbours + " stayed open. Their surplus saved our winter."});
        case VoiceTopic::RouteFlood:
            return select({"The river is up. No one can cross to " + neighbours + " until it falls.",
                            "High water took the ford to " + neighbours + ". The loads wait stacked on the bank.",
                            "The crossing toward " + neighbours + " is running white and deep. Even the mules refused it.",
                            "Traders turned back from the river today. Nothing moves to " + neighbours + " till the water drops."});
        case VoiceTopic::RaidFear:
            if (r == VoiceRole::Hunter || r == VoiceRole::Herder || r == VoiceRole::Farmer)
                return select({sentence(neighbours) + " have grain to spare, a few days away. Why should our children starve?",
                                "The granaries of " + neighbours + " are full. Ours are empty. The young men are talking.",
                                "Men sharpen spears behind the huts and look toward " + neighbours + ". Hunger makes bold plans.",
                                "We asked " + neighbours + " for grain and got nothing. Some here say we should take it."});
            return select({"The children of " + neighbours + " are thin, and our granaries are full. They will come.",
                            "Keep the dogs loose at night. " + sentence(neighbours) + " are hungry.",
                            "Scouts saw men from " + neighbours + " watching our cattle from the ridge. Lock the stores.",
                            "We posted watches on the road from " + neighbours + ". Hungry neighbours rarely stay quiet."});
        case VoiceTopic::Raided:
            return select({"They came at night and took the grain. The houses burned.",
                         sentence(neighbours) + " burned our village. We will not forget it.",
                            "Riders from " + neighbours + " broke open the granary before anyone could rally.",
                            "Half our stores and six good roofs are ashes. " + sentence(neighbours) + " left nothing behind.",
                            "We hid in the reeds while " + neighbours + " drove off the herds. We will rebuild, and remember."});
        case VoiceTopic::River:
        case VoiceTopic::Myth:
        case VoiceTopic::Plenty:
        case VoiceTopic::Beast: break;
    }
    return select({""});
}

std::string say(VoiceTopic t, VoiceRole r, uint64_t key, const Group &g, const std::string &neighbours, double now_years, int season = 1) {
    return select_line(t, r, g, neighbours, season, [&](std::initializer_list<std::string_view> lines) {
        for (uint64_t k = 0; k < lines.size(); ++k)
            if (const std::string_view line = lines.begin()[(key + k) % lines.size()]; voice_fits(t, line, g, now_years))
                return std::string(line);
        return pick(lines, key);
    });
}

// A voice that misreads its trouble, or wants what would harm them, and why it was wrong.
std::string mislead(VoiceTopic t, uint64_t key, const std::string &neighbours, std::string &truth) {
    switch (t) {
        case VoiceTopic::LowRiver:
            if (key % 2 == 0 && !neighbours.empty()) {
                truth = "Nobody took the water: the rains had failed far upstream, in the river's own hills.";
                return "The river is low because " + neighbours + " upriver are taking our water.";
            }
            truth = "Their fields drink the river's flood, not the rain: rain over their own fields helped little; rain over the river's upper reaches would have raised it.";
            return "If it would only rain here, on our own fields, we would be saved.";
        case VoiceTopic::Dry:
            if (key % 2 == 0 && !neighbours.empty()) {
                truth = "The rains failed over a wide land; " + neighbours + " had nothing to do with it.";
                return "It is " + neighbours + " and their herds: they ate the grass, and the rain went with it.";
            }
            truth = "The dry year came from the weather, over a wide land; a river nearby would not have stopped it, and the rain returned the next year.";
            return "This land is cursed with dry years. We should leave it for good.";
        case VoiceTopic::Flood:
            truth = "More rain upstream would have raised the river higher still: the flood came from too much rain in its hills. Clear skies there would have brought it down.";
            return "A good rain upstream would wash the flood out to the sea.";
        case VoiceTopic::Wet:
            truth = "The soil was not worn out: a very wet year had waterlogged the fields, and they recovered when it dried.";
            return "The soil is worn out. We should leave for new land.";
        case VoiceTopic::Cold:
            truth = "The rain was ordinary: the summer was cold, too short for the grain to ripen.";
            return "The rain rotted the grain this year. Too much rain.";
        case VoiceTopic::Crowded:
            truth = "The rains were ordinary: there were more people than the land could feed. Rain only put off the day some had to leave.";
            return "The rains fail us year after year. If only it would rain as it used to.";
        case VoiceTopic::Salt:
            truth = "The heat was ordinary: they had no salt to cure meat with. Salt from the coast, or a salt lake, would have kept their stores.";
            return "It is the heat that spoils the meat. The summers are hotter than they were.";
        case VoiceTopic::RaidFear:
            truth = sentence(neighbours) + " were well fed: no raid was coming.";
            return sentence(neighbours) + " will come for our grain. Everyone says so.";
        default: break;
    }
    truth.clear();
    return "";
}

VoiceTopic topic_of(SocietyWorld &world, const Problem &p, const Group &g) {
    switch (p.kind) {
        case ProblemKind::Drought:
            return world.land(g.cell).river && g.way == Way::Farming && g.season_river < std::min(0.85, g.season_rain)
                       ? VoiceTopic::LowRiver
                       : VoiceTopic::Dry;
        case ProblemKind::Flood:
            return world.land(g.cell).river && g.season_river > 1.4 ? VoiceTopic::Flood : VoiceTopic::Wet;
        case ProblemKind::Cold: return VoiceTopic::Cold;
        case ProblemKind::Crowding: return VoiceTopic::Crowded;
    }
    return VoiceTopic::Dry;
}

// A neighbour people, by name, for voices that speak of them (the nearest contact's other side).
std::string neighbour_of(Ctx &x, int32_t people) {
    for (const Contact &c : x.s.contacts)
        if (c.current && (c.a == people || c.b == people)) return who(x, c.a == people ? c.b : c.a);
    return "";
}

struct VoiceIndex {
    std::unordered_map<int32_t, std::vector<size_t>> by_group;
    explicit VoiceIndex(const Society &s) {
        by_group.reserve(s.voices.size() + 8);
        for (size_t i = 0; i < s.voices.size(); ++i) by_group[s.voices[i].group].push_back(i);
    }
    bool spoke_lately(const Society &s, int32_t group, VoiceTopic t, double now, double years) const {
        const auto it = by_group.find(group);
        if (it == by_group.end()) return false;
        const auto &list = it->second;
        for (auto ri = list.rbegin(); ri != list.rend(); ++ri) {
            const Voice &v = s.voices[*ri];
            if (now - v.years >= years) break;
            if (v.topic == t) return true;
        }
        return false;
    }
    bool group_used_text(const Society &s, int32_t group, std::string_view text) const {
        const auto it = by_group.find(group);
        if (it == by_group.end()) return false;
        for (const size_t idx : it->second)
            if (s.voices[idx].text == text) return true;
        return false;
    }
};

struct FastSvHash {
    size_t operator()(std::string_view sv) const noexcept {
        const size_t len = sv.size();
        uint64_t h = static_cast<uint64_t>(len) * 0x9E3779B97F4A7C15ull;
        if (len > 0) {
            auto load8 = [&](size_t off) {
                uint64_t v = 0;
                const size_t take = std::min<size_t>(8, len - off);
                for (size_t i = 0; i < take; ++i)
                    v |= static_cast<uint64_t>(static_cast<uint8_t>(sv[off + i])) << (8 * i);
                return v;
            };
            h ^= load8(0) * 0xbf58476d1ce4e5b9ull;
            if (len > 8) h ^= load8(len / 2) * 0x94d049bb133111ebull;
            if (len > 16) h ^= load8(len - 8) * 0x517cc1b727220a95ull;
        }
        h ^= h >> 30;
        h *= 0xbf58476d1ce4e5b9ull;
        return static_cast<size_t>(h ^ (h >> 31));
    }
};

using SeasonTextSet = std::unordered_set<std::string_view, FastSvHash>;

// True if this exact quote was already spoken at this group (in the kept voices)
// or by another candidate already chosen this season.
bool quote_used(const Society &s, const VoiceIndex &vidx, int32_t group, std::string_view text,
                const SeasonTextSet &season_text_set) {
    if (season_text_set.find(text) != season_text_set.end()) return true;
    return vidx.group_used_text(s, group, text);
}

std::string pick_fresh_text(const Society &s, const VoiceIndex &vidx, VoiceTopic t, VoiceRole &r, uint64_t key, const Group &g,
                            const std::string &neighbours, int season, double now_years,
                            const SeasonTextSet &season_text_set) {
    const VoiceRole base_role = r;
    // Search while the line options are alive. Allocate only the line we keep.
    const auto find_fresh = [&](VoiceRole role, uint64_t attempts, bool allow_first_empty) {
        return select_line(t, role, g, neighbours, season, [&](std::initializer_list<std::string_view> lines)
                               -> std::optional<std::string> {
            const uint64_t limit = std::min<uint64_t>(attempts, static_cast<uint64_t>(lines.size()));
            for (uint64_t k = 0; k < limit; ++k) {
                const std::string_view line = lines.begin()[(key + k) % lines.size()];
                if ((!line.empty() || (allow_first_empty && k == 0)) && voice_fits(t, line, g, now_years) &&
                    !quote_used(s, vidx, g.id, line, season_text_set))
                    return std::string(line);
            }
            return std::nullopt;
        });
    };
    if (auto fresh = find_fresh(r, 16, true)) return std::move(*fresh);
    // If this role's pool was exhausted at this place, try another natural role (Elder or Mother).
    for (VoiceRole alt_role : {VoiceRole::Elder, VoiceRole::Mother, base_role}) {
        if (alt_role == r) continue;
        if (auto fresh = find_fresh(alt_role, 12, false)) {
            r = alt_role;
            return std::move(*fresh);
        }
    }
    return say(t, r, key, g, neighbours, now_years, season);
}

Voice base(Ctx &x, const Group &g, VoiceTopic t, VoiceRole r, uint64_t key) {
    Voice v;
    v.years = x.now;
    v.people = g.people;
    v.group = g.id;
    v.place = x.world.grid().center(g.cell);
    v.where = town(g);
    v.role = r;
    v.topic = t;
    v.speaker = person_name(x.world.seed(), key);
    return v;
}

}  // namespace

namespace detail {

std::string least_told(const Society &s, int32_t group, const std::vector<std::string> &options, uint64_t key) {
    size_t best = 0;
    size_t best_at = std::numeric_limits<size_t>::max();
    for (size_t k = 0; k < options.size() && best_at > 0; ++k) {
        const size_t i = static_cast<size_t>((key + k) % options.size());
        size_t at = 0;  // one past the last voice that said it here; 0 = nobody has
        for (size_t v = s.voices.size(); v > 0 && at == 0; --v)
            if (s.voices[v - 1].group == group && s.voices[v - 1].text == options[i]) at = v;
        if (at < best_at) {
            best_at = at;
            best = i;
        }
    }
    return options[best];
}

void reconcile_recurring_voices(Ctx &x, const std::vector<RecurringVoiceKey> &roles) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    // End a role as soon as its place no longer has the underlying work.
    for (RecurringVoice &voice : s.recurring_voices) {
        const bool exists = std::binary_search(roles.begin(), roles.end(), voice.key);
        if (voice.active == exists) continue;
        voice.active = exists;
        if (exists) {
            RecordEntry returned;
            returned.years = x.now;
            returned.kind = voice.key.role == RecurringRole::Granary ? RecordKind::Culture : RecordKind::Trade;
            returned.title = voice.label + " returns";
            returned.text = voice.key.role == RecurringRole::Granary
                ? "The village uses raised granaries here again."
                : "An open trade route uses this river landing again.";
            returned.has_place = true;
            returned.place = world.grid().center(voice.key.cell);
            voice.changes.push_back({x.now, returned.text});
            if (voice.changes.size() > 120) voice.changes.erase(voice.changes.begin());
            s.add(std::move(returned));
            continue;
        }
        RecordEntry e;
        e.years = x.now;
        e.kind = voice.key.role == RecurringRole::Granary ? RecordKind::Culture : RecordKind::Trade;
        e.title = voice.label + " falls quiet";
        e.text = voice.key.role == RecurringRole::Granary
            ? "The granary practice is no longer used at this place."
            : "No open trade route uses this river landing any longer.";
        if (voice.key.role == RecurringRole::Granary) {
            const bool village_here = std::any_of(s.groups.begin(), s.groups.end(),
                [&](const Group &g) { return g.cell == voice.key.cell; });
            e.cause = village_here ? "The village no longer uses raised granaries."
                                   : "The village is no longer at this place.";
        } else {
            e.cause = "No current open route uses a river segment ending here.";
            for (const Route &route : s.routes) {
                if (route.open || route.closed_why.empty() || route.closed_years < 0.0 ||
                    x.now - route.closed_years < 0.0 || x.now - route.closed_years > 1.0 ||
                    route.path.size() != route.modes.size() + 1) continue;
                bool ended_here = false;
                for (size_t i = 0; i < route.modes.size(); ++i) {
                    if (route.modes[i] != TravelMode::River) continue;
                    ended_here = ended_here || (route.path[i] == voice.key.cell &&
                        (i == 0 || route.modes[i - 1] != TravelMode::River));
                    ended_here = ended_here || (route.path[i + 1] == voice.key.cell &&
                        (i + 1 == route.modes.size() || route.modes[i + 1] != TravelMode::River));
                }
                if (!ended_here) continue;
                e.cause += " A route closed because " + route.closed_why + ".";
                break;
            }
        }
        e.has_place = true;
        e.place = world.grid().center(voice.key.cell);
        voice.changes.push_back({x.now, e.text + " " + e.cause});
        if (voice.changes.size() > 120) voice.changes.erase(voice.changes.begin());
        s.add(std::move(e));
    }

}

void seasonal_voices(Ctx &x, const std::vector<int32_t> &first_weather) {
    Society &s = x.s;
    SocietyWorld &world = x.world;
    const uint64_t seed = world.seed();
    const double repeat = chronicles::kRepeatYears;
    std::vector<Candidate> cands;
    // Only traces empty at the start of this season can speak for the first time.
    // Rank communities by their own balance, even where the two footprints overlap.
    for (const WeatherTrace &t : s.weather_traces) {
        if (std::find(first_weather.begin(), first_weather.end(), t.record) == first_weather.end()) continue;
        const WeatherTrace::Change *gain = nullptr, *loss = nullptr;
        for (const auto &change : t.changes) {
            const Group *g = s.group(change.group);
            if (!g || g->merged) continue;
            const double months = change.local + change.downwind;
            if (months > (gain ? gain->local + gain->downwind : 1e-9)) gain = &change;
            if (months < (loss ? loss->local + loss->downwind : -1e-9)) loss = &change;
        }
        for (const auto *change : {gain, loss}) {
            if (!change) continue;
            const Group &g = *s.group(change->group);
            const auto &rules = tool_rules(t.tool);
            const bool echo = std::fabs(change->downwind) > std::fabs(change->local);
            const bool temperature = rules.rain_mm == 0.0 && rules.hold_share == 0.0;
            const bool wet = (rules.rain_mm > 0.0 || rules.hold_share < 0.0) != echo;
            const bool helped = change == gain;
            const auto topic = temperature ? (rules.warm_c < 0 ? VoiceTopic::Cold : VoiceTopic::Plenty)
                                           : (wet ? VoiceTopic::Wet : VoiceTopic::Dry);
            Candidate c;
            c.key = key_of(seed, s.season, g.id, t.record);
            c.priority = 100.0 + std::fabs(change->local + change->downwind);
            c.weather_reply = true;
            c.v = base(x, g, topic, role_for(world, g), c.key);
            if (temperature)
                c.v.text = helped ? "What a welcome turn in the air. We bring more food home."
                                  : "The air turned and now we bring less home. How long will this last?";
            else if (wet)
                c.v.text = helped ? "What a gift that rain was. We have more to eat."
                                  : "Enough rain! It has left us less to eat.";
            else
                c.v.text = helped ? "At last the rain let up. We can bring more food home."
                                  : "Where did our rain go? We bring less home to our children.";
            c.v.truth = std::string(rules.name) + (helped ? " increased" : " reduced") +
                        " food production here" + (echo ? ", downwind of your cast." : ".");
            cands.push_back(std::move(c));
        }
    }
    std::deque<std::string> season_texts;
    SeasonTextSet season_text_set;
    season_text_set.reserve(256);
    const VoiceIndex vidx(s);
    auto spoke_lately = [&](const Society &so, int32_t group, VoiceTopic t, double now, double years) {
        return vidx.spoke_lately(so, group, t, now, years);
    };
    std::unordered_map<int32_t, const Problem *> problem_by_id;
    problem_by_id.reserve(s.problems.size() * 2 + 8);
    for (const Problem &p : s.problems) problem_by_id[p.id] = &p;
    std::unordered_map<int32_t, std::string> neighbour_cache;
    neighbour_cache.reserve(s.peoples.size() + 8);
    auto neighbour_fast = [&](int32_t people) -> const std::string & {
        auto [it, inserted] = neighbour_cache.emplace(people, std::string());
        if (inserted) it->second = neighbour_of(x, people);
        return it->second;
    };

    // Troubles: each group in one speaks of it, as it sees it.
    // (Simulation Pace, path 3: no voice comes from an aggregate's villages.)
    for (const Group &g : s.groups) {
        if (g.merged || g.problem < 0) continue;
        const auto pit = problem_by_id.find(g.problem);
        const Problem *p = pit != problem_by_id.end() ? pit->second : nullptr;
        if (!p || p->stage == ProblemStage::Over) continue;
        const VoiceTopic t = topic_of(world, *p, g);
        const bool signs = p->stage == ProblemStage::Signs;
        if (spoke_lately(s, g.id, t, x.now, signs ? chronicles::kSignsRepeatYears : repeat)) continue;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g.id), static_cast<uint64_t>(t));
        VoiceRole r = role_for(world, g);
        const double u_role = unit(key ^ 0x3u);
        if (g.hunger > society::kCrisisHunger && u_role < 0.35) r = VoiceRole::Mother;
        else if (t == VoiceTopic::Crowded && u_role < 0.30) r = VoiceRole::Mother;
        else if (t == VoiceTopic::Crowded && u_role < 0.55) r = VoiceRole::Elder;
        Candidate c;
        c.key = key;
        c.priority = (1.0 + static_cast<double>(p->stage)) * (1.0 + std::log10(std::max(10.0, g.population)));
        c.neighbours = neighbour_fast(g.people);
        const int season = s.season_of_year();
        const std::string fresh = pick_fresh_text(s, vidx, t, r, key >> 8, g, c.neighbours, season, x.now, season_text_set);
        c.v = base(x, g, t, r, key);
        c.v.text = fresh;
        season_texts.push_back(fresh);
        season_text_set.insert(season_texts.back());
        c.v.truth = p->cause;
        c.v.problem = p->id;
        c.can_mislead = true;
        cands.push_back(std::move(c));
    }
    // Wet years that grew a valley past its ordinary yield, and downwind neighbours losing food:
    // voices reveal the risk before stores run dry, strictly in their own terms.
    for (const Group &g : s.groups) {
        if (g.merged || g.population < people::kMinGroup) continue;
        const FoodExposure exp = food_exposure(s, world, g, x.now);
        if (exp.exposed && g.hunger <= society::kCrisisHunger && !spoke_lately(s, g.id, VoiceTopic::Crowded, x.now, 4.0)) {
            const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g.id), 0xE8905Eull);
            Candidate c;
            c.key = key;
            c.priority = 7.5 + std::min(5.0, exp.ordinary_gap / std::max(1.0, g.population) * 20.0);
            const VoiceRole role = g.way == Way::Farming ? (unit(key ^ 0x11u) < 0.5 ? VoiceRole::Farmer : VoiceRole::Elder)
                                                         : VoiceRole::Elder;
            c.v = base(x, g, VoiceTopic::Crowded, role, key);
            const std::vector<std::string> farm_lines = {
                "Our granaries are full from the wet years, yet more families live in the valley now. An ordinary dry summer will not feed us all.",
                "Good rain filled our bins, and the young stayed home. If the clouds return to their old habits, next harvest will come up short.",
                "We have stores enough for now, but the fields only fed this many because the skies stayed wet."
            };
            const std::vector<std::string> wild_lines = {
                "Good rain made the valley rich, and more mouths stayed. An ordinary dry year will stretch us thin.",
                "The stores look full today, yet there are more of us here than ordinary years usually feed."
            };
            c.v.text = least_told(s, g.id, g.way == Way::Farming && !g.first_crop ? farm_lines : wild_lines, key >> 8);
            c.v.truth = "Without extra rain, ordinary production and trade feed about " + people_words(exp.ordinary_total) +
                        " of their " + people_words(g.population) + ".";
            cands.push_back(std::move(c));
        }
        if (exp.weather_downwind_months < -std::max(1.0, 0.2 * g.population) &&
            !spoke_lately(s, g.id, VoiceTopic::Dry, x.now, 4.0)) {
            const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g.id), 0xD000D0ull);
            Candidate c;
            c.key = key;
            c.priority = 7.0 + std::min(5.0, -exp.weather_downwind_months / std::max(1.0, g.population));
            c.v = base(x, g, VoiceTopic::Dry, role_for(world, g), key);
            const std::vector<std::string> lines = {
                "The rain clouds empty before they cross our ridge. Our stores are thinner than they were.",
                "The wind brings dry air over our land while the far valley stays green. We bring less home each season.",
                "Season after season the rain stops short of us. The dry wind is eating into our stores."
            };
            c.v.text = least_told(s, g.id, lines, key >> 8);
            c.v.truth = "Drier air downwind of recent rain reduced food production here.";
            cands.push_back(std::move(c));
        }
    }
    // Grievances traced to real losses between neighbours in contact (spoken in their own terms).
    for (const Contact &ct : s.contacts) {
        if (!ct.current || ct.war) continue;
        for (int side = 0; side < 2; ++side) {
            const double grudge = side == 0 ? ct.culture.grudge_a : ct.culture.grudge_b;
            if (grudge < 0.15) continue;
            const int32_t aggrieved = side == 0 ? ct.a : ct.b;
            const int32_t other = side == 0 ? ct.b : ct.a;
            const Group *g = s.group(side == 0 ? ct.group_a : ct.group_b);
            if (!g || g->merged || spoke_lately(s, g->id, VoiceTopic::Trade, x.now, 6.0)) continue;
            const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0x680D6Eull);
            Candidate c;
            c.key = key;
            c.priority = 6.5 + grudge * 3.0;
            c.v = base(x, *g, VoiceTopic::Trade, unit(key ^ 0x7u) < 0.5 ? VoiceRole::Elder : VoiceRole::Trader, key);
            const std::string them = who(x, other);
            const std::vector<std::string> lines = {
                "We have not forgotten how " + them + " kept full stores while our side went short. Talk at the border stays cold.",
                "Old losses between us and " + them + " are not buried yet. Our young still speak bitterly of them.",
                "When we trade with " + them + ", nobody forgets the lean years their valley escaped and ours paid for."
            };
            c.v.text = least_told(s, g->id, lines, key >> 8);
            c.v.truth = sentence(who(x, aggrieved)) + " hold a grievance against " + them + " from real losses across their border.";
            cands.push_back(std::move(c));
        }
    }
    // A raid's victims, and hunger beside full stores on either side of a route.
    for (const Group &g : s.groups) {
        if (g.merged || x.now - g.raided_years > 1.0 || spoke_lately(s, g.id, VoiceTopic::Raided, x.now, 2.0)) continue;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g.id), 0x5A1Dull);
        Candidate c;
        c.key = key;
        c.priority = 9.0;
        c.v = base(x, g, VoiceTopic::Raided, unit(key) < 0.5 ? VoiceRole::Elder : VoiceRole::Mother, key);
        c.v.text = say(VoiceTopic::Raided, c.v.role, key >> 8, g, who(x, g.raided_by), x.now);
        c.v.truth = "Raiders from " + who(x, g.raided_by) + " took their stores.";
        cands.push_back(std::move(c));
    }
    for (const Contact &ct : s.contacts) {
        if (!ct.current) continue;
        for (int side = 0; side < 2; ++side) {
            const int threat = side == 0 ? ct.threat_ab : ct.threat_ba;
            const int32_t raider = side == 0 ? ct.a : ct.b, target = side == 0 ? ct.b : ct.a;
            const Group *gr = s.group(side == 0 ? ct.group_a : ct.group_b);
            const Group *gt = s.group(side == 0 ? ct.group_b : ct.group_a);
            if (threat <= 0 || !gr || !gt) continue;
            for (const Group *g : {gt, gr}) {
                if (spoke_lately(s, g->id, VoiceTopic::RaidFear, x.now, repeat)) continue;
                const bool raiders_side = g == gr;
                const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0xFEA2ull);
                Candidate c;
                c.key = key;
                c.priority = 8.0;
                c.v = base(x, *g, VoiceTopic::RaidFear, raiders_side ? role_for(world, *g) : VoiceRole::Elder, key);
                c.v.text = say(VoiceTopic::RaidFear, c.v.role, key >> 8, *g, who(x, raiders_side ? target : raider), x.now);
                c.v.truth = sentence(who(x, raider)) + " were going hungry beside " + who(x, target) + "'s full stores.";
                cands.push_back(std::move(c));
            }
        }
        // Trade this season, and a way cut by a flood.
        const Group *gb = s.group(ct.group_b);
        const Group *ga = s.group(ct.group_a);
        if (ga && gb && x.now - ct.last_trade_years < 1e-6 && ct.food_ab + ct.food_ba >= 1.0) {
            const Group *g = ct.food_ab >= ct.food_ba ? gb : ga;
            if (!spoke_lately(s, g->id, VoiceTopic::Trade, x.now, 3.0)) {
                const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0x7AADull);
                Candidate c;
                c.key = key;
                c.priority = 4.0;
                c.v = base(x, *g, VoiceTopic::Trade, VoiceRole::Trader, key);
                c.v.text = say(VoiceTopic::Trade, VoiceRole::Trader, key >> 8, *g, who(x, g == gb ? ct.a : ct.b), x.now);
                c.v.truth = "Food came along the way from " + who(x, g == gb ? ct.a : ct.b) + ".";
                cands.push_back(std::move(c));
            }
        }
        if (ga && !spoke_lately(s, ga->id, VoiceTopic::RouteFlood, x.now, 2.0)) {
            for (const int32_t cell : ct.path) {
                if (!world.drainage().river(cell)) continue;
                const SeasonWeather w = world.season_weather(cell, s.year_index(), s.season, s.season_start_years,
                                                             s.season_end_years(), s.events);
                if (w.river <= 1.5) continue;
                const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(ga->id), 0xF100Dull);
                Candidate c;
                c.key = key;
                c.priority = 5.0;
                c.v = base(x, *ga, VoiceTopic::RouteFlood, VoiceRole::Trader, key);
                c.v.text = say(VoiceTopic::RouteFlood, VoiceRole::Trader, key >> 8, *ga, who(x, ct.b), x.now);
                c.v.truth = "A river on the way to " + who(x, ct.b) + " was in flood, at " + pct(w.river) + " of its usual flow.";
                cands.push_back(std::move(c));
                break;
            }
        }
    }
    // A people without salt.
    for (const People &p : s.peoples) {
        if (p.salt || p.salt_traded || p.groups == 0) continue;
        const Group *g = nullptr;
        for (const Group &gg : s.groups)
            if (gg.people == p.id && (!g || gg.population > g->population)) g = &gg;
        if (!g || spoke_lately(s, g->id, VoiceTopic::Salt, x.now, 10.0)) continue;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0x5A17ull);
        Candidate c;
        c.key = key;
        c.priority = 1.5;
        c.v = base(x, *g, VoiceTopic::Salt, role_for(world, *g) == VoiceRole::Farmer ? VoiceRole::Mother : role_for(world, *g), key);
        c.v.text = say(VoiceTopic::Salt, c.v.role, key >> 8, *g, "", x.now);
        c.v.truth = sentence(who(x, p.id)) + " have no salt of their own, and none reaches them by trade.";
        c.can_mislead = true;
        cands.push_back(std::move(c));
    }
    // A river moved: those whose fields it left, and those it came to.
    for (const RiverMove &m : s.river_moves) {
        if (x.now - m.years > 30.0) continue;
        for (const Group &g : s.groups) {
            const bool dried = std::find(m.dried.begin(), m.dried.end(), g.cell) != m.dried.end();
            const bool watered = std::find(m.watered.begin(), m.watered.end(), g.cell) != m.watered.end();
            if ((!dried && !watered) || spoke_lately(s, g.id, VoiceTopic::River, x.now, 8.0)) continue;
            const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g.id), 0x217Eull);
            Candidate c;
            c.key = key;
            c.priority = 6.0;
            c.v = base(x, g, VoiceTopic::River, g.way == Way::Farming ? VoiceRole::Farmer : VoiceRole::Elder, key);
            if (g.way != Way::Farming)
                c.v.text = dried ? pick({"The river left us. The old bed is stones and cracked mud.",
                                         "One flood season the river went away and did not come back. We dig for water now."},
                                        key >> 8)
                                 : pick({"The river came to us. The dry ground drinks, and everything is green.",
                                         "It was dry ground here when I was young. Now we fish it."},
                                        key >> 8);
            else c.v.text = dried ? pick({"The river left us. The old bed is stones and cracked mud, and the low fields are dust.",
                                     "One flood season the river went away and did not come back. We dig wells now."},
                                    key >> 8)
                             : pick({"The river came to us. The dry ground drinks, and the low fields are green.",
                                     "My father grazed goats where the river runs now. We sow its flood plain."},
                                    key >> 8);
            c.v.truth = dried ? "The river was moved away from their land." : "The river was moved to their land.";
            cands.push_back(std::move(c));
        }
    }
    // Stories: an elder near the place a story is about tells it now and then.
    const double inv_radius = 1.0 / world.radius_km();
    const HexGrid &grid = world.grid();
    for (const Myth &m : s.myths) {
        if (x.now - m.told_years < 12.0) continue;
        const double limit_km = m.radius_km + 150.0;
        const double limit_rad = limit_km * inv_radius;
        const double cos_lo = std::cos(std::min(kPi, limit_rad + 1e-9));
        const Group *g = nullptr;
        for (const Group &gg : s.groups) {
            if (gg.people != m.people) continue;
            if (g && gg.population <= g->population) continue;
            const Vec3 &pos = grid.center(gg.cell);
            const double dp = dot(m.place, pos);
            if (dp < cos_lo) continue;
            if (world.distance_km(m.place, pos) <= limit_km) g = &gg;
        }
        if (!g || spoke_lately(s, g->id, VoiceTopic::Myth, x.now, 6.0)) continue;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(m.id), 0x3717ull);
        Candidate c;
        c.key = key;
        c.priority = 3.0;
        c.v = base(x, *g, VoiceTopic::Myth, VoiceRole::Elder, key);
        c.v.text = m.story;
        c.v.truth = m.effect;
        c.myth = m.id;
        cands.push_back(std::move(c));
    }

    // What someone found, saw or heard tell of this season, near an animal nobody can account for (sim/legends.h).
    for (size_t i = 0; i < s.legends.tellings.size(); ++i) {
        const legends::Telling &t = s.legends.tellings[i];
        const Group *g = s.group(t.group);
        if (!g) continue;
        Candidate c;
        c.key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0xBEA57ull + i);
        c.priority = t.weight;
        c.v = base(x, *g, VoiceTopic::Beast, static_cast<VoiceRole>(t.role), c.key);
        c.v.text = t.text;
        c.v.truth = t.truth;
        cands.push_back(std::move(c));
    }

    if (s.aggregates.any)
        cands.erase(std::remove_if(cands.begin(), cands.end(), [&](const Candidate &c) {
                        const Group *g = s.group(c.v.group);
                        return g && g->merged;
                    }),
                    cands.end());
    const auto roles = recurring_voice_roles(s);
    reconcile_recurring_voices(x, roles);

    // A real trouble, told by several voices: now and then one of them misreads it.
    std::sort(cands.begin(), cands.end(), [](const Candidate &a, const Candidate &b) {
        return a.priority != b.priority ? a.priority > b.priority : a.key < b.key;
    });
    std::vector<int32_t> misled_problem;
    for (size_t i = 0; i < cands.size(); ++i) {
        Candidate &c = cands[i];
        if (!c.can_mislead) continue;
        // Only where others have already spoken truly of the same trouble, more of them than
        // spoke wrongly (or no trouble stands behind it): a wrong voice is never alone.
        // (Sprint 11: counted among voices spoken, not this season's candidates, which may not speak.)
        int others = 0, wrong = 0;
        for (const Voice &v : s.voices)
            if (c.v.problem >= 0 && v.problem == c.v.problem) (v.misleading ? wrong : others) += 1;
        if (c.v.problem >= 0 && others < wrong + 1) continue;
        if (c.v.problem >= 0 && std::find(misled_problem.begin(), misled_problem.end(), c.v.problem) != misled_problem.end())
            continue;
        // At most one wrong voice a trouble in a few years, and only for some troubles.
        bool misled_lately = false;
        for (const Voice &v : s.voices)
            misled_lately = misled_lately || (v.misleading && x.now - v.years < chronicles::kMisleadEveryYears &&
                                              v.problem == c.v.problem &&
                                              (c.v.problem >= 0 || (v.people == c.v.people && v.topic == c.v.topic)));
        if (misled_lately) continue;
        const uint64_t window = static_cast<uint64_t>(std::floor(x.now / chronicles::kMisleadEveryYears));
        const uint64_t which = c.v.problem >= 0 ? key_of(seed, 0x9A1E5ull, static_cast<uint64_t>(c.v.problem), window) : c.key;
        if (unit(which) >= chronicles::kMisleadShare) continue;
        std::string truth;
        const std::string text = mislead(c.v.topic, c.key >> 16, c.neighbours, truth);
        if (text.empty()) continue;
        c.v.text = text;
        c.v.truth = truth;
        c.v.misleading = true;
        if (c.v.problem >= 0) misled_problem.push_back(c.v.problem);
    }
    std::sort(cands.begin(), cands.end(), [](const Candidate &a, const Candidate &b) {
        return a.priority != b.priority ? a.priority > b.priority : a.key < b.key;
    });
    std::vector<int32_t> spoke;
    // A first-of-its-kind voice this season (culture.cpp, tell_practice) takes one of the places.
    int added = static_cast<int>(std::count_if(s.voices.begin(), s.voices.end(), [&](const Voice &v) { return v.years > x.now - s.season_years + 1e-9; }));
    for (Candidate &c : cands) {
        if (added >= chronicles::kPerSeason) break;
        if (c.v.text.empty() || std::find(spoke.begin(), spoke.end(), c.v.group) != spoke.end()) continue;
        spoke.push_back(c.v.group);
        // Reuse a selected chronicle slot; no extra utterance is added.
        const Group *g = s.group(c.v.group);
        RecurringVoiceKey role;
        bool has_role = false;
        if (g) {
            const bool river_topic = c.v.topic == VoiceTopic::LowRiver || c.v.topic == VoiceTopic::Flood ||
                                     c.v.topic == VoiceTopic::Trade || c.v.topic == VoiceTopic::RouteFlood;
            role = {g->cell, river_topic ? RecurringRole::RiverLanding : RecurringRole::Granary};
            const bool stores_topic = c.v.topic == VoiceTopic::Dry || c.v.topic == VoiceTopic::Hunger;
            has_role = !c.weather_reply && (river_topic || stores_topic) && std::binary_search(roles.begin(), roles.end(), role);
        }
        if (has_role) {
            auto it = std::find_if(s.recurring_voices.begin(), s.recurring_voices.end(),
                                   [&](const RecurringVoice &v) { return v.key == role; });
            if (it == s.recurring_voices.end() && s.recurring_voices.size() < 4096) {
                RecurringVoice voice;
                voice.key = role;
                std::string place = g->place;
                if (place.size() > 220) {
                    place.resize(220);
                    while (!place.empty() && (static_cast<unsigned char>(place.back()) & 0xC0) == 0x80) place.pop_back();
                    if (!place.empty() && static_cast<unsigned char>(place.back()) >= 0xC0) place.pop_back();
                }
                voice.label = (role.role == RecurringRole::Granary ? "The granary at " : "The landing at ") + place;
                s.recurring_voices.push_back(std::move(voice));
                it = s.recurring_voices.end() - 1;
            }
            if (it != s.recurring_voices.end() &&
                (it->history.empty() || x.now - it->history.back().years >= chronicles::kRecurringEvery)) {
                it->active = true;
                c.v.speaker = it->label;
                c.v.role = role.role == RecurringRole::Granary ? VoiceRole::Granary : VoiceRole::Landing;
                if (!c.v.misleading && role.role == RecurringRole::Granary) {
                    const double grain = g->econ.stock[economy::kGrain];
                    if (grain < 0.5 * g->population)
                        c.v.text = pick({"The grain stores hold less than half a year of food.",
                                         "There is less than half a year's grain left in the stores."}, c.key);
                    else if (grain < g->population)
                        c.v.text = pick({"The grain stores hold less than a year of food.",
                                         "The grain put by would not feed the village for a whole year."}, c.key);
                    else
                        c.v.text = pick({"The grain stores hold at least a year of food.",
                                         "There is enough grain put by to feed the village for a year."}, c.key);
                }
                if (!c.v.misleading && role.role == RecurringRole::RiverLanding) {
                    if (c.v.topic == VoiceTopic::LowRiver)
                        c.v.text = "The river is low at the landing, " + share_of_usual(g->season_river) + ". The boats' way runs through here.";
                    else if (c.v.topic == VoiceTopic::Flood)
                        c.v.text = "The river is high at the landing, " + share_of_usual(g->season_river) + ". The boats' way runs through here.";
                }
                c.v.id = s.next_voice++;
                it->history.push_back(c.v);
                if (it->history.size() > 120) it->history.erase(it->history.begin());
            } else {
                c.v.id = s.next_voice++;
            }
        } else {
            c.v.id = s.next_voice++;
        }
        for (Myth &m : s.myths)
            if (m.id == c.myth) m.told_years = x.now;
        s.voices.push_back(std::move(c.v));
        ++added;
    }
    // Calm times: an elder remembers, now and then, so the land is never silent for long.
    double last_calm = -1e9;
    for (const Voice &v : s.voices)
        if (v.topic == VoiceTopic::Plenty) last_calm = std::max(last_calm, v.years);
    // (The largest village in full: an aggregate's villages speak no voices.)
    const Group *calm = nullptr;
    for (const Group &gg : s.groups)
        if (!gg.merged && (!calm || gg.population > calm->population)) calm = &gg;
    if (added == 0 && x.now - last_calm >= chronicles::kQuietEvery && calm) {
        const Group *g = calm;
        const uint64_t key = key_of(seed, static_cast<uint64_t>(s.season), static_cast<uint64_t>(g->id), 0xCA1Bull);
        Voice v = base(x, *g, VoiceTopic::Plenty, VoiceRole::Elder, key);
        // What they expect to eat in the year ahead, and what they have put by, are two things: only
        // those who hold it speak of full stores.
        const bool full = g->food_year >= 1.2;
        const bool stored = full && g->stores >= 0.5 * g->population;
        std::vector<std::string> pool;
        if (g->way == Way::Farming && stored)
            pool = {"Good years. The granaries are full and the children are fat. It never lasts.",
                    "My grandmother said the harvests were never this good. We will see.",
                    "Every loft in the village smells of fresh grain and dried fruit. People have time to mend roofs.",
                    "The traders stay an extra day to feast. Nobody remembers a quieter winter.",
                    "Two full harvests in a row and the cattle came fat off the hills. Long may it hold.",
                    "Even the youngest families have a spare jar set aside this year."};
        else if (g->way == Way::Farming)
            pool = {"Nothing to spare and nothing missing. A year like any other.",
                    "They say the land was emptier when my grandmother was young. Now every valley has its smoke.",
                    "We sowed on time, reaped on time, and mended the weir before the rains.",
                    "The river kept to its banks and the frost stayed away until the sheaves were in.",
                    "An ordinary season — hard work at the plough, enough on the table, and quiet nights.",
                    "Folks complain about the tax of walking to the far plots, which means they have nothing worse to worry over."};
        else if (g->way == Way::Herding && full)
            pool = {"The animals are fat and the milk is thick. It never lasts.",
                    "The young ones are all on their feet, and the grass is still green behind us.",
                    "There is grass enough that two families can share a hill and nobody argues.",
                    "My grandmother moved twice as often for half the milk. We will see how long it holds."};
        else if (g->way == Way::Herding)
            pool = {"Nothing to spare and nothing missing. We follow the grass.",
                    "An ordinary season: long days behind the animals, enough in the pot, and quiet nights.",
                    "We lost a few animals and a few were born. It comes out even.",
                    "The young ones complain about the walk to water. They have nothing worse to complain about."};
        else if (full)
            pool = {"There is more here than we can gather. Nobody goes to sleep hungry.",
                    "The children are fat on this country. It never lasts, but it is good while it does.",
                    "We go out in the morning and come back early with enough for every fire.",
                    "My grandmother walked farther than this for less. We will see how long it holds.",
                    "People have time to sit, to mend, and to argue about nothing."};
        else
            pool = {"Nothing to spare and nothing missing. We gather, we eat, we sleep.",
                    "We know which slopes give and which do not. That is enough for now.",
                    "Some days the snares are empty and some days they are not. It comes out even.",
                    "The young ones complain about the walk to water. They have nothing worse to complain about.",
                    "An ordinary season: long walks, enough on the fire, and quiet nights."};
        std::vector<std::string> fitting;
        for (const std::string &line : pool)
            if (voice_fits(VoiceTopic::Plenty, line, *g, x.now)) fitting.push_back(line);
        if (fitting.empty()) fitting.push_back("Nothing to spare and nothing missing. A season like any other.");
        v.text = least_told(s, g->id, fitting, key >> 8);
        v.truth = "They held " + months_words(g->stores / std::max(1.0, g->population)) + " in store then, and could expect " +
                  months_words(g->food_year) + " in the year ahead" + (stored ? ": their stores were full." : ".");
        v.id = s.next_voice++;
        s.voices.push_back(std::move(v));
    }
    if (s.voices.size() > chronicles::kKept) s.voices.erase(s.voices.begin(), s.voices.end() - chronicles::kKept);

    // Troubles that are over: their misleading voices can be explained now.
    for (Voice &v : s.voices) {
        if (v.resolved) continue;
        const Problem *p = v.problem >= 0 ? s.problem(v.problem) : nullptr;
        const bool over = v.problem >= 0 ? (!p || p->stage == ProblemStage::Over)
                                         : x.now - v.years >= chronicles::kResolveYears;
        if (over) {
            v.resolved = true;
            v.resolved_years = x.now;
        }
    }
    for (RecurringVoice &voice : s.recurring_voices)
        for (Voice &v : voice.history) {
            if (v.resolved) continue;
            const Problem *p = v.problem >= 0 ? s.problem(v.problem) : nullptr;
            if (v.problem >= 0 ? (!p || p->stage == ProblemStage::Over)
                               : x.now - v.years >= chronicles::kResolveYears) {
                v.resolved = true;
                v.resolved_years = x.now;
            }
        }
    // The voice of a trouble that just stopped time goes with it.
    if (s.interrupt.years == x.now && s.interrupt.problem >= 0 && s.interrupt.voice < 0)
        for (auto it = s.voices.rbegin(); it != s.voices.rend() && it->years == x.now; ++it)
            if (it->problem == s.interrupt.problem && !it->misleading) s.interrupt.voice = it->id;
}

}  // namespace detail

}  // namespace societas
