// Legendary beasts, season by season: how they move, breed and die, and what passes between them and
// people. See sim/legends.h. Nothing here reads the view, and nothing here tells the player what is so:
// the record, the voices and the stories say only what people saw, and what they made of it.
#include <algorithm>
#include <cmath>
#include <unordered_map>

#include "society_internal.h"
#include "societas/sim/legends.h"

namespace societas {

std::string choose_beast_name(const Society &s, uint64_t seed, int32_t people, int32_t population);  // names.cpp

namespace detail {

using namespace legends;

namespace {

// What people find, see and suffer, for each kind. "{at}" is the place, "{it}" their name for the animal.
struct Words {
    std::array<const char *, 6> signs;  // said by someone who found them
    const char *story;                  // what the signs become, before anyone has seen it
    const char *saw;                    // the first clear sight of it
    const char *harm;                   // a bad meeting
    const char *way;                    // how they learn to live with it
    const char *bones;                  // old bones, and what people take them for
    const char *hunt;
};

const Words &words(int kind) {
    static const Words all[kKinds] = {
        {{"There is a furrow through the dunes, as wide as four houses, and nothing at either end of it.",
          "The jars rang on the shelf last night. Nobody had touched them.",
          "The sand hummed under us at noon. The goats would not lie down.",
          "The well filled with sand between dusk and dawn. The ground shook a little, like a drum far off.",
          "The dogs sat facing the open sand all night and made no sound.",
          "We found our old trail cut through. The dune beyond it had moved, and there had been no wind."},
         "They say something lives under the open sand near {at}. It does not walk. It turns over, and the dunes go with it.",
         "Travellers near {at} saw the sand rise in a long ridge. Plates the colour of the dunes turned over in it, one after another, and went down.",
         "The sand gave way under a party crossing the open ground near {at}. Those who got clear say something turned over beneath them.",
         "They cross open sand in small parties now, walking out of step, and camp only on rock.",
         "curved plates of bone, each as long as a man, wind-worn out of old sandstone. They take them for the ribs of a buried boat.",
         ""},
        {{"The nets came up cut in rings, each as wide as a cartwheel.",
          "The sea went flat in the middle of a wind, a patch as big as a field, and it smelled of deep water.",
          "We pulled a hook as long as my arm out of the planks. No fish has such a thing.",
          "Something pale kept pace with us at night, under the keel. In the morning, nothing.",
          "The lead line came up bitten through at the hundredth fathom.",
          "The night crew put out their lamp. They will not say why."},
         "Crews out of {at} say there are arms in the deep water, flat as ribbons, that come up to a light.",
         "A crew out of {at} saw pale arms, flat as ribbons and longer than their boat, open and close under the hull by moonlight.",
         "A boat out of {at} did not come home. A crew that sailed with it tells of ribbons over the side, and then no lamp.",
         "They cross the deep water by day and in company now, and burn no lamp at night.",
         "a stone ring set with hooks, from a cliff of old sea mud. They take it for a crown.",
         ""},
        {{"Something long went over the sand flat at noon, and left a furrow you could lay a boat in.",
          "The turtles have left the lagoon, all of them, in one morning.",
          "We heard a blowing off the reef in the night, long and slow, like a bellows.",
          "There is a horn as long as my forearm stuck fast in the outrigger. No fish grows one.",
          "The shallows went dark all along the point, and then light again.",
          "We lost the fish trap and the stakes with it. The sand where they stood is smooth."},
         "They say something long lies in the warm water near {at}, and that it holds up its head to see who comes.",
         "Fishers near {at} saw a neck come up out of the shallows, higher than a mast, crowned with pale horn. It looked at them for a long time and went down.",
         "A boat out of {at} went between it and the reef. It brought its head down on them.",
         "They give it the whole bay when its neck is up, and paddle round by the reef.",
         "a line of bones like millstones, too many to carry, in a raised beach. They take them for the seats of a council.",
         "Boats out of {at} drove it onto the sand at a falling tide and killed it with spears."},
        {{"A shadow crossed the clearing at noon. When we looked up, leaves were falling, and there was nothing.",
          "The highest fruit is gone, from trees nobody can climb.",
          "All the birds stop at once. Then, after a while, they begin again.",
          "There is a skin caught in the high branches, thin as smoke and as wide as a house.",
          "The bark is worn smooth at the top of the old trees, in fours, as if by hands.",
          "The children say a leaf looked at them."},
         "They say one leaf of the old forest near {at} never falls. It goes from hill to hill and comes back to the same tree.",
         "At dawn, gatherers on a ridge near {at} saw something let go of the tallest tree and open, green and gold with the light coming through it. It crossed the whole valley without one wingbeat.",
         "Something dropped from the canopy on the fruit gatherers of {at}, all thorns and four staring eyes.",
         "They gather no fruit under the oldest trees now, and go quietly past them.",
         "a hand in the stone, with fingers longer than a spear. They take it for a weaver's.",
         "Hunters from {at} brought it down with nets from the high branches."},
        {{"There is a track in the mud by the crossing. Five toes. I can sit in it.",
          "The water heaved last night with no wind, and the reeds lay down all one way.",
          "Something calls from the marsh at dusk, so low that you feel it in your teeth.",
          "The lilies are torn open down the middle of the pool, twice as wide as a boat.",
          "All the frogs fell silent, and the water went by us.",
          "The mud bank we tied up to yesterday is not there today."},
         "They say the still water near {at} has an owner, older than the trees, and that it does not like a paddle.",
         "Fishers near {at} took it for a mud bank until it opened its mouth.",
         "A dugout was turned over on the still water near {at}. Nobody saw what did it, only the swell going away.",
         "They cross where the water runs now, never where it stands, and beat the side of the boat as they go.",
         "a flat skull as wide as a door, set round with teeth, in a bank of old clay. They take it for a gate.",
         "Spearmen from {at} waited three nights at its pool and killed it in the shallows."},
        {{"There are round holes in the snow, two and two, as deep as my waist.",
          "The young firs are stripped along one side, higher than three of us, and no deer did it.",
          "There was a white hill among the trees at evening. By noon it was gone.",
          "A wide lane runs through the forest, the trunks leaned aside and not one cut.",
          "We found a knobbed plate of horn under the snow. The children use it for a roof.",
          "Snow came sliding off something beyond the trees, long and soft, and there is no slope there."},
         "They say one of the hills in the forest near {at} walks when the snow is falling.",
         "Gatherers from {at} sheltered under a white hill in the firs until it lifted its head, looked at them mildly, and went on eating.",
         "",
         "They let it pass now, and gather their firewood along the lanes it breaks.",
         "a dome of ringed plates, big enough to shelter in, standing out of the moss. They take it for a house, and wonder who built it.",
         "Hunters from {at} drove it into a deep drift, where it sank and could not climb out."},
        {{"Something knocks in the hill. Three, and a wait, and three.",
          "The bats came out at noon, all of them, and hung in the trees.",
          "The goats will not shelter in the cave any more.",
          "There are scratches on the roof of the cave, fine as combing, where nobody could stand.",
          "We left bones at the cave mouth. In the morning they were gone, and the dust was swept in small arcs.",
          "The stream out of the hill ran pale for a day, and tapped as it ran."},
         "They say the hill near {at} is hollow, and that somebody in there is counting.",
         "Two who went into a cave near {at} after a lost goat say the wall ahead of their torch unfolded, leg after leg, quite white, and went up into the dark without once turning to the light.",
         "Something came out of the hill after dark and followed the people of {at} home.",
         "They keep fires and a watch at night now, and nobody goes out alone after dusk.",
         "a jointed leg of stone, longer than a man, in the wall of a dry cave. They take it for a root.",
         ""},
        {{"There was an island off the point at dawn. My father fished here all his life, and there is no island.",
          "The sea went green and thick, and every bird on the coast was over it.",
          "A sound came up through the boat, like a door closing in a great house.",
          "The fish ran in to the shore by themselves, away from something slow.",
          "There is weed and shell floating in the bay, torn off in sheets, and no rock out there for it to grow on.",
          "Two crews marked a skerry in the same week, a day's sail apart. Neither can find it again."},
         "They say there is an island off {at} that comes up to feed, and that it is bad manners to land on it.",
         "A crew out of {at} tied up beside a low grey island, crusted with shell, to wait out the night. At first light it breathed.",
         "A boat out of {at} was run down by something as long as a headland. Those picked out of the water say it never slowed, and never seemed to know they were there.",
         "They keep a watch for the birds now. Where the birds gather they give the island a wide berth, and follow behind it for the fish.",
         "a jaw like the ribs of a ship, in a cliff far above the sea. They take it for one, and ask who sailed so high.",
         "Boats out of {at} struck it while it slept at the surface. It took two days to die."},
        {{"The ice broke from below this morning, hole after hole, all in a line.",
          "There is open water where there was none, a long black road through the ice.",
          "Something breathed in the fog at the ice edge, long and slow, like a bellows.",
          "The seals lie all along one crack, as though they were waiting for it.",
          "A floe as big as the village was stood on end in the night.",
          "The birds came back before the thaw, and they all went to one place."},
         "They say something under the ice near {at} opens the water, and that the seals know its road.",
         "Hunters at the ice edge near {at} saw the floe rise and split. A grey head plated like old slate came up through it, looked at nothing in particular, and breathed.",
         "It came up under a boat out of {at} to open the ice, and the boat went over.",
         "They keep off the thin ice where the seals wait, and follow a day behind it for the open water.",
         "a skull as long as a hut, its brow as thick as a wall, on an old shore. They take it for a door stone.",
         "Hunters from {at} caught it in a closing lead and lanced it until it stopped. It sank two of their boats before it did."},
    };
    return all[std::clamp(kind, 0, kKinds - 1)];
}

std::string filled(std::string text, const std::string &at) {
    for (size_t i = text.find("{at}"); i != std::string::npos; i = text.find("{at}", i + at.size())) text.replace(i, 4, at);
    return text;
}

Lore *lore_of(State &st, int32_t people, int32_t population) {
    for (Lore &l : st.lore)
        if (l.people == people && l.population == population) return &l;
    return nullptr;
}

Lore &learn(State &st, int32_t people, int32_t population, int32_t kind, double now) {
    if (Lore *l = lore_of(st, people, population)) return *l;
    Lore l;
    l.people = people;
    l.population = population;
    l.kind = kind;
    l.first_years = l.last_years = static_cast<float>(now);
    st.lore.push_back(l);
    return st.lore.back();
}

void log(State &st, double now, Happening what, const Population *p, int32_t kind, int32_t beast, const Group &g, int32_t cell) {
    st.sightings.push_back({now, what, kind, p ? p->id : -1, beast, g.people, g.id, cell});
    if (st.sightings.size() > kMaxSightings) st.sightings.erase(st.sightings.begin());
}

void say(State &st, const Group &g, VoiceRole role, double weight, std::string text, std::string truth) {
    st.tellings.push_back({g.id, static_cast<int32_t>(role), weight, std::move(text), std::move(truth)});
}

VoiceRole teller(const KindRules &r, const Group &g, uint64_t key) {
    if (r.sea) return key % 3 == 0 ? VoiceRole::Trader : VoiceRole::Fisher;
    if (g.way == Way::Herding) return VoiceRole::Herder;
    if (g.way == Way::Farming) return key % 3 == 0 ? VoiceRole::Elder : key % 3 == 1 ? VoiceRole::Farmer : VoiceRole::Hunter;
    return VoiceRole::Hunter;
}

RecordEntry entry_of(Ctx &x, const Group &g, int32_t cell) {
    RecordEntry e;
    e.kind = RecordKind::Beast;
    e.years = x.now;
    e.people = g.people;
    e.has_place = true;
    // The record marks where the tellers live, not where the animal is.
    (void)cell;
    e.place = x.world.grid().center(g.cell);
    return e;
}

void name_it(Ctx &x, Lore &l) {
    if (l.name.empty()) l.name = choose_beast_name(x.s, x.world.seed(), l.people, l.population);
}

// "the Takrun"
std::string it(const Lore &l) { return "the " + l.name; }

// The story a people makes of it: a place to seek, or one to keep away from.
void make_myth(Ctx &x, Lore &l, const Group &g, bool blessed) {
    if (l.myth >= 0) return;
    const KindRules &r = rules(l.kind);
    const int32_t cell = !blessed && l.harm_cell >= 0 ? l.harm_cell : g.cell;
    BeastStory t;
    t.title = sentence(it(l)) + " of " + town(g);
    t.story = filled(blessed ? words(l.kind).saw : words(l.kind).story, town(g)) + " They call it " + it(l) + ".";
    t.effect = blessed ? "They settle near " + town(g) + ", in " + it(l) + "'s country, which they think blessed."
                       : r.sea ? "They found no new landings by that water."
                               : "They will not settle where " + it(l) + " was met.";
    t.radius_km = blessed ? myths::kBlessedKm : (r.sea ? kShunSeaKm : kShunKm) + 30.0;
    l.myth = tell_beast_story(x, l.people, blessed, x.world.grid().center(cell), t, l.record);
}

void shun(Ctx &x) {
    State &st = x.s.legends;
    std::vector<std::pair<int32_t, float>> out;
    std::vector<std::pair<int32_t, float>> done;  // (cell, days) of the places already spread
    for (const Lore &l : st.lore) {
        if (l.harms == 0 || l.harm_cell < 0 || x.now - l.harm_years > kForgetYears || !x.s.people_of(l.people)) continue;
        const KindRules &r = rules(l.kind);
        if (r.temper == Temper::Peaceful) continue;  // an accident: nobody goes the long way round for one
        const double ease = l.careful ? 0.4 : 1.0;
        const float days = static_cast<float>(1.0 + ((r.sea ? kShunSea : kShunLand) - 1.0) * ease);
        if (std::find(done.begin(), done.end(), std::make_pair(l.harm_cell, days)) != done.end()) continue;
        done.emplace_back(l.harm_cell, days);
        const double km = r.sea ? kShunSeaKm : kShunKm;
        for (const int32_t c : x.world.rings(l.harm_cell, static_cast<int>(std::ceil(km / x.world.habitats().cell_km()))))
            if ((x.world.height_m(c) <= 0.0) == r.sea && x.world.distance_km(l.harm_cell, c) <= km) out.emplace_back(c, days);
    }
    std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.first != b.first ? a.first < b.first : a.second > b.second; });
    out.erase(std::unique(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.first == b.first; }), out.end());
    if (out == st.shunned) return;
    st.shunned = std::move(out);
    x.world.set_shunned(st.shunned);
}

// --- Between them and people ---------------------------------------------------------------------------

void grow_story(Ctx &x, Lore &l, const Group &g, const Population &p) {
    if (l.stage >= Knowing::Story || l.signs < 3 || x.now - l.first_years < 4.0) return;
    l.stage = Knowing::Story;
    name_it(x, l);
    RecordEntry e = entry_of(x, g, l.cell);
    e.title = "A story of " + town(g) + ": " + it(l);
    e.text = filled(words(p.kind).story, town_in(g)) + " They call it " + it(l) + ".";
    e.cause = "People there found things they could not explain, " + std::to_string(l.signs) + " times in " +
              std::to_string(std::max(1, static_cast<int>(x.now - l.first_years))) + " years. Nobody has seen what left them.";
    e.next = "It may be a trick of the light, or something worse, or nothing at all.";
    l.record = x.s.add(e).id;
}

void meet_sign(Ctx &x, const Population &p, const Beast &b, const Group &g, uint64_t key) {
    State &st = x.s.legends;
    const KindRules &r = rules(p.kind);
    Lore &l = learn(st, g.people, p.id, p.kind, x.now);
    const double quiet = l.stage >= Knowing::Seen ? 15.0 : l.stage == Knowing::Story ? 8.0 : 1.5;
    if (l.signs > 0 && x.now - l.last_years < quiet) return;
    ++l.signs;
    l.last_years = static_cast<float>(x.now);
    l.cell = b.cell;
    l.stage = std::max(l.stage, Knowing::Signs);
    log(st, x.now, Happening::Sign, &p, p.kind, b.id, g, b.cell);
    const Words &w = words(p.kind);
    const std::vector<std::string> options(w.signs.begin(), w.signs.end());
    say(st, g, teller(r, g, key >> 7), 6.5, least_told(x.s, g.id, options, key >> 9),
        l.stage >= Knowing::Story ? "They think it was " + (l.name.empty() ? std::string("the same thing as before") : it(l)) + "."
                                  : "Nobody there knew what to make of it.");
    grow_story(x, l, g, p);
}

void tell_first_sight(Ctx &x, Lore &l, const Group &g, const Population &p, bool first_anywhere) {
    RecordEntry e = entry_of(x, g, l.cell);
    e.title = "Seen near " + town(g) + ": " + it(l);
    e.text = filled(words(p.kind).saw, town_in(g));
    e.cause = l.heard_from >= 0 ? sentence(who(x, l.heard_from)) + " had told them of such a thing. They had not believed it."
              : l.signs > 0     ? "There had been signs before: " + std::to_string(l.signs) + " that people remembered."
                                : "Nobody there had heard of such a thing.";
    e.effect = "They call it " + it(l) + ".";
    e.next = "Whether there is one of them or more, nobody can say.";
    l.record = x.s.add(e).id;
    news::Event ev;
    ev.kind = kInterruptMyth;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.group_id = g.id;
    ev.people_id = g.people;
    ev.first = first_anywhere ? news::FirstScope::World : news::FirstScope::People;
    notify_event(x, std::move(ev));
}

bool seen_by_anyone(const State &st, int32_t population) {
    return std::any_of(st.lore.begin(), st.lore.end(), [&](const Lore &l) { return l.population == population && l.sightings + l.harms > 0; });
}

void meet_sight(Ctx &x, const Population &p, const Beast &b, const Group &g, uint64_t key) {
    State &st = x.s.legends;
    const KindRules &r = rules(p.kind);
    const bool first_anywhere = !seen_by_anyone(st, p.id);
    Lore &l = learn(st, g.people, p.id, p.kind, x.now);
    if (l.sightings > 0 && x.now - l.last_years < 6.0) return;
    const bool first = l.stage < Knowing::Seen;
    const bool again = first && l.sightings > 0;  // a story had grown over it
    ++l.sightings;
    l.last_years = static_cast<float>(x.now);
    l.cell = b.cell;
    l.stage = std::max(l.stage, Knowing::Seen);
    name_it(x, l);
    log(st, x.now, Happening::Sighting, &p, p.kind, b.id, g, b.cell);
    say(st, g, teller(r, g, key >> 7), 8.5, filled(words(p.kind).saw, town(g)), "They call it " + it(l) + ".");
    if (again) {
        RecordEntry e = entry_of(x, g, b.cell);
        e.title = "Seen again near " + town(g) + ": " + it(l);
        e.text = "It had been only a story there for longer than anyone had lived. " + filled(words(p.kind).saw, town_in(g));
        e.cause_record = l.record;
        l.record = x.s.add(e).id;
    } else if (first) {
        tell_first_sight(x, l, g, p, first_anywhere);
    }
    if (r.temper == Temper::Peaceful && l.harms == 0) make_myth(x, l, g, true);  // no blessing from those it has run down
    else if (p.kind == kVeilwing) make_myth(x, l, g, false);  // one sight of it sends settlers elsewhere
    if (l.sightings >= 4 && !l.careful) {
        l.careful = true;
        l.stage = Knowing::Known;
        RecordEntry e = entry_of(x, g, b.cell);
        e.title = sentence(who(x, l.people)) + " learn the ways of " + it(l);
        e.text = words(p.kind).way;
        e.cause = "They have met it " + std::to_string(l.sightings + l.harms) + " times that they tell of.";
        e.cause_record = l.record;
        l.record = x.s.add(e).id;
    }
}

// A meeting that kills. `road`: it befell travellers from the place, not its own people at home.
bool meet_harm(Ctx &x, Population &p, const Beast &b, Group &g, uint64_t key, bool road) {
    State &st = x.s.legends;
    const KindRules &r = rules(p.kind);
    if (g.population < 40.0) return false;
    const bool first_anywhere = !seen_by_anyone(st, p.id);
    Lore &l = learn(st, g.people, p.id, p.kind, x.now);
    if (l.harms > 0 && x.now - l.harm_years < 2.0) return false;
    const double dead = std::min(1.0 + std::floor(unit(key ^ 0xDEADull) * r.harm_most), std::floor(0.04 * g.population));
    if (dead < 1.0) return false;
    g.population -= dead;
    lose_people(x.s, g, dead, 0.0);
    const bool first = l.harms == 0;
    const bool accident = r.temper == Temper::Peaceful;  // it did not mean to, and does not know
    const double since = x.now - l.harm_years;
    ++l.harms;
    l.dead += static_cast<float>(dead);
    l.harm_years = l.last_years = static_cast<float>(x.now);
    l.cell = l.harm_cell = b.cell;
    l.stage = std::max(l.stage, Knowing::Seen);
    name_it(x, l);
    log(st, x.now, Happening::Harm, &p, p.kind, b.id, g, b.cell);
    say(st, g, r.sea ? VoiceRole::Fisher : VoiceRole::Elder, 9.0, filled(words(p.kind).harm, town(g)),
        sentence(people_words(dead)) + " did not come home.");
    if (first || since > 15.0) {
        RecordEntry e = entry_of(x, g, b.cell);
        const bool under = p.kind == kRimbore;  // it comes up beneath them; the beyunga runs them down
        e.title = accident ? std::string(first ? "A boat " : "Another boat ") + (under ? "overturned off " : "run down off ") + town(g)
                  : first  ? sentence(people_words(dead)) + " lost near " + town(g)
                           : sentence(it(l)) + " again, near " + town(g);
        e.text = filled(words(p.kind).harm, town_in(g)) + " " + sentence(people_words(dead)) + (dead == 1.0 ? " was lost." : " were lost.");
        e.cause = accident ? std::string(road ? "Their way crossed the water where it was." : "They were fishing where it was.") +
                                 (under ? " It came up beneath them." : " It never turned.")
                  : road   ? "They were on the way between places, out of sight of any house."
                           : "They had gone farther out than they usually do.";
        e.cause_record = l.record;
        e.effect = accident ? under ? "They go back to its open water, for the seals are there." : "They sail that water still, for the fish are there."
                   : r.sea  ? "Boats keep away from that water. Goods go round, and take longer."
                            : "People keep away from that ground, and go round it.";
        e.next = accident ? "They call it " + it(l) + ". Nobody thinks it saw them." : "They call what did it " + it(l) + ".";
        l.record = x.s.add(e).id;
        news::Event ev;
        ev.kind = kInterruptMyth;
        ev.text = e.title;
        ev.has_place = true;
        ev.place = e.place;
        ev.people = dead;
        ev.group_id = g.id;
        ev.people_id = g.people;
        ev.first = first_anywhere ? news::FirstScope::World : first ? news::FirstScope::People : news::FirstScope::None;
        notify_event(x, std::move(ev));
    }
    if (!accident && l.harms >= (r.temper == Temper::Dangerous ? 1 : 2)) make_myth(x, l, g, false);
    if (l.harms >= kCarefulAfter && !l.careful) {
        l.careful = true;
        l.stage = Knowing::Known;
        RecordEntry e = entry_of(x, g, b.cell);
        e.title = sentence(who(x, l.people)) + " learn to live beside " + it(l);
        e.text = words(p.kind).way;
        e.cause = sentence(it(l)) + " has cost them " + people_words(l.dead) + " that they tell of.";
        e.cause_record = l.record;
        e.effect = accident ? std::string("Fewer boats are lost to it now.")
                            : "Fewer are lost now, and the ways round that " + std::string(r.sea ? "water" : "ground") + " are shorter.";
        l.record = x.s.add(e).id;
    }
    return true;
}

// Food off a body, for a place that can use only part of it (person-years).
double feed_on(SocietyWorld &, const Population &p, Group &g) {
    const double tonnes = rules(p.kind).mass_t * p.scale * p.scale * p.scale;
    const double food = std::min(tonnes * 0.4 / 0.5 * 0.3, 0.3 * g.population);
    std::array<double, economy::kKinds> parts{};
    parts[rules(p.kind).sea ? economy::kFish : economy::kWild] = 1.0;
    econ_store(g, parts, food);
    return food;
}

void strand(Ctx &x, const Population &p, const Beast &b, Group &g) {
    State &st = x.s.legends;
    const bool first_anywhere = !seen_by_anyone(st, p.id);
    Lore &l = learn(st, g.people, p.id, p.kind, x.now);
    ++l.sightings;
    l.last_years = static_cast<float>(x.now);
    l.cell = g.cell;
    l.stage = std::max(l.stage, Knowing::Seen);
    name_it(x, l);
    log(st, x.now, Happening::Stranding, &p, p.kind, b.id, g, g.cell);
    const double food = feed_on(x.world, p, g);
    RecordEntry e = entry_of(x, g, g.cell);
    e.title = "What the sea left at " + town(g);
    e.text = "The tide brought in a dead thing near " + town_in(g) + ", longer than any boat they have. They call it " + it(l) + ".";
    e.cause = "Nobody saw how it died.";
    e.cause_record = l.record;
    e.effect = "They cut what they could before it turned: food for " + people_words(std::max(1.0, food)) + " for a year.";
    e.next = "The bones are still on the shore.";
    l.record = x.s.add(e).id;
    say(st, g, VoiceRole::Mother, 9.0, "We smelled it before we saw it. The children ran along its back and it took them a long time.",
        "A dead " + l.name + " had come ashore.");
    news::Event ev;
    ev.kind = kInterruptMyth;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.group_id = g.id;
    ev.people_id = g.people;
    ev.first = first_anywhere ? news::FirstScope::World : news::FirstScope::People;
    notify_event(x, std::move(ev));
    st.remains.push_back({p.kind, g.cell, 0.0f, static_cast<float>(x.now), g.people});
}

// --- The gloamstrider's hunts ---------------------------------------------------------------------------

// A season's walk overland toward a cell. False, and it stays, where the sea or sheer distance lies between.
bool follow(Ctx &x, Beast &b, int32_t to) {
    if (b.cell == to) return true;
    SocietyWorld &world = x.world;
    const HexGrid &grid = world.grid();
    std::vector<int32_t> open{b.cell};
    std::unordered_map<int32_t, int32_t> came{{b.cell, -1}};
    for (size_t i = 0; i < open.size(); ++i) {
        const int32_t c = open[i];
        for (int e = grid.neighbor_begin(c); e < grid.neighbor_end(c); ++e) {
            const int32_t k = grid.neighbor(e);
            if (came.count(k) || world.height_m(k) <= 0.0 || world.distance_km(b.cell, k) > kTrailKm) continue;
            came.emplace(k, c);
            if (k != to) {
                open.push_back(k);
                continue;
            }
            std::vector<int32_t> way;
            for (int32_t at = to; at != b.cell; at = came.at(at)) way.push_back(at);
            const size_t steps = static_cast<size_t>(std::max(1.0, std::floor(kHuntKm / world.habitats().cell_km())));
            b.cell = way[way.size() - std::min(steps, way.size())];
            return true;
        }
    }
    return false;
}

void leave_off(Beast &b) {
    b.prey = -1;
    b.nights = b.taken = b.lost = 0;
}

// Whether a band or village is small enough for it to take on: not too many, and not a town and its fires.
bool can_take_on(const Group &g) { return g.population <= kMostPrey && g.rank < static_cast<int32_t>(SettlementLevel::Town); }

// Whether these are the only people left on the planet.
bool only_people(const Society &s, const Group &g) {
    return std::none_of(s.groups.begin(), s.groups.end(), [&](const Group &o) { return o.id != g.id && o.population > 0.0; });
}

// Whether it takes the trail of people it has found. One hunter to a band or village.
void take_trail(Ctx &x, Beast &b, const Group &g) {
    if (b.prey >= 0 || b.wounds >= 0.5f || g.population <= 0.0 || !can_take_on(g)) return;
    if (only_people(x.s, g) && g.population < people::kMinGroup + 1.0) return;  // (it would have nobody it may take)
    for (const Population &p : x.s.legends.populations)
        for (const Beast &other : p.beasts)
            if (other.prey == g.id) return;
    b.prey = g.id;
}

// `stop`: the player is told of it at once (a people's first night, and the first they kill).
void hunt_entry(Ctx &x, Lore &l, const Group &g, int32_t cell, std::string title, std::string text, std::string cause, std::string effect,
                std::string next, double dead, bool stop) {
    RecordEntry e = entry_of(x, g, cell);
    e.title = std::move(title);
    e.text = std::move(text);
    e.cause = std::move(cause);
    e.effect = std::move(effect);
    e.next = std::move(next);
    e.cause_record = l.record;
    l.record = x.s.add(e).id;
    if (!stop) return;
    news::Event ev;
    ev.kind = kInterruptMyth;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.people = dead;
    ev.group_id = g.id;
    ev.people_id = g.people;
    ev.first = news::FirstScope::People;
    notify_event(x, std::move(ev));
}

// A season of a hunt: it follows its prey, comes for them after dark, and they fight it with what they
// have. True when they have killed it.
bool stalk(Ctx &x, Population &p, Beast &b, bool &harmed) {
    State &st = x.s.legends;
    const KindRules &r = rules(p.kind);
    SocietyWorld &world = x.world;
    Group *g = x.s.group(b.prey);
    if (!g) {  // there is nobody left to follow
        leave_off(b);
        return false;
    }
    b.from = b.cell;
    if (!follow(x, b, g->cell) || world.distance_km(b.cell, g->cell) > 1.5 * world.habitats().cell_km()) {
        if (++b.lost < kLostSeasons) return false;
        Lore *l = lore_of(st, g->people, p.id);
        if (b.nights > 0 && l) {
            name_it(x, *l);
            hunt_entry(x, *l, *g, g->cell, sentence(it(*l)) + " comes no more to " + town(*g),
                       "Nobody has been taken there since. They still build up the fire at dusk, and count heads at dawn.",
                       "They are somewhere it could not follow.", "Those it did not take sleep again, a little.", "Nobody knows where it went.", 0.0, false);
        }
        leave_off(b);
        return false;
    }
    b.lost = 0;
    if (!can_take_on(*g)) {  // they have grown too many for it
        Lore *l = lore_of(st, g->people, p.id);
        if (b.nights > 0 && l) {
            name_it(x, *l);
            hunt_entry(x, *l, *g, g->cell, sentence(it(*l)) + " comes no more to " + town(*g),
                       "There are so many fires there now that nothing comes in among them.", "They have grown too many for it.",
                       "They sleep without a watch again, some of them.", "Nobody knows where it went.", 0.0, false);
        }
        leave_off(b);
        return false;
    }
    // It takes them to the last one. Only the last people on the planet are not wholly taken.
    const bool last = only_people(x.s, *g);
    const double room = last ? std::max(0.0, std::floor(g->population - people::kMinGroup)) : g->population;
    if (room <= 0.0) {
        leave_off(b);
        return false;
    }
    Lore &l = learn(st, g->people, p.id, p.kind, x.now);
    const uint64_t key = key_of(world.seed(), 0x9167ull, (static_cast<uint64_t>(p.id) << 32) | static_cast<uint64_t>(b.id),
                                static_cast<uint64_t>(x.s.season));
    const bool fire = g->survival.fire || !g->survival.mobile();
    const double walls = g->survival.mobile() ? 0.0 : g->culture.use[culture::kPalisades];
    // Fire, walls and a watch keep some of them out of its reach.
    const double guard = (fire ? 0.2 : 0.0) + 0.3 * walls + (l.careful ? 0.2 : 0.0);
    const double most = std::min(r.harm_most - 1.0, 0.1 * g->population);
    double dead = std::min(room, std::max(1.0, std::round((1.0 + unit(key) * most) * (1.0 - guard))));
    if (!last && g->population - dead < 1.0) dead = g->population;  // (no part of a person is left over)
    g->population -= dead;
    const bool none_left = g->population <= 0.0;
    lose_people(x.s, *g, dead, 0.0);
    ++b.nights;
    b.taken += static_cast<int32_t>(dead);

    // And what they do to it: more of them, fire, walls, metal and a watch. The first night takes them unawares.
    const bool iron = g->culture.uses(culture::kIronWork), bronze = g->culture.uses(culture::kBronze);
    const double arms = iron ? 1.6 : bronze ? 1.45 : g->culture.uses(culture::kCopperWork) ? 1.25 : 1.0;
    // A handful can hardly hurt it at all; nobody, not at all.
    const double numbers = none_left ? 0.0 : std::clamp(std::pow(g->population / 200.0, 0.75), 0.1, 2.0);
    const double blow = kBlow * numbers * (fire ? 1.3 : 1.0) * (1.0 + 0.5 * walls) * arms * (l.careful ? 1.3 : 1.0) *
                        (b.nights == 1 ? 0.5 : 1.0) * (0.2 + 1.6 * unit(key ^ 0xF1647ull));
    const float before = b.wounds;
    b.wounds = static_cast<float>(std::min(1.0, b.wounds + blow));

    // Each night counts as a meeting. A people hunted before know what it is, and the record tells only how
    // it ends.
    ++l.harms;
    const bool again = l.harms > b.nights;
    l.dead += static_cast<float>(dead);
    l.harm_years = l.last_years = static_cast<float>(x.now);
    l.cell = l.harm_cell = b.cell;
    l.stage = std::max(l.stage, Knowing::Seen);
    name_it(x, l);
    harmed = true;
    log(st, x.now, Happening::Night, &p, p.kind, b.id, *g, b.cell);
    const std::string lost_words = sentence(people_words(dead)) + (dead == 1.0 ? " was taken." : " were taken.");
    if (none_left) {  // there is nobody to tell of it but those who come by
        const bool all = std::none_of(x.s.groups.begin(), x.s.groups.end(), [&](const Group &o) { return o.people == g->people && o.population > 0.0; });
        hunt_entry(x, l, *g, b.cell, "Nobody is left at " + town(*g),
                   "It came night after night until there was nobody left. Those who pass that way find the hearths cold, and long scratches on the stones.",
                   "It had hunted them, and taken " + people_words(b.taken) + ".",
                   all ? "They were the last of " + who(x, g->people) + "." : "Nobody lives there now.",
                   "Nobody who saw it is alive to say what it was.", dead, true);
        leave_off(b);
        return false;
    }
    if (b.nights == 1 && !again)
        hunt_entry(x, l, *g, b.cell, sentence(people_words(dead)) + " taken in the night at " + town(*g),
                   filled(words(p.kind).harm, town_in(*g)) + " " + lost_words, "It has found where they sleep.",
                   fire ? "They build the fires high and set a watch." : "Nobody there dares to sleep.",
                   "It comes only after dark. By day there is nothing to find.", dead, true);
    make_myth(x, l, *g, false);
    if (b.wounds >= 1.0f) {
        const std::string how = iron || bronze
                                    ? "They waited behind their fires with metal in their hands. When it came in they did not run, and by morning it lay "
                                      "dead among the shelters."
                                : fire ? "They waited with fire on every side. When it came in they drove it into the flames and speared it until it stopped."
                                       : "They waited for it in the dark, all of them together, with stones and sharpened poles. By morning it was dead.";
        hunt_entry(x, l, *g, b.cell, sentence(town(*g)) + " kills " + it(l), how,
                   "It had come for them after dark, and taken " + people_words(b.taken) + ".",
                   "Nobody is taken in the night there now. They hung one of its legs where all can see it: it is longer than three people lying end to end.",
                   "Nobody knows whether there are more in the hill.", 0.0, !again);
        say(st, *g, VoiceRole::Hunter, 9.5, "It has more eyes than I have fingers on one hand. I counted them when it had stopped looking.",
            "They had killed " + it(l) + ".");
        log(st, x.now, Happening::Hunt, &p, p.kind, b.id, *g, b.cell);
        st.remains.push_back({p.kind, g->cell, 0.0f, static_cast<float>(x.now), g->people});
        ++p.died;
        ++p.hunted;
        return true;
    }
    if (b.nights >= 2) {
        l.careful = true;
        l.stage = Knowing::Known;
    }
    if (b.nights == 2 && !again)
        hunt_entry(x, l, *g, b.cell, sentence(it(l)) + " hunts the people of " + town(*g), std::string("It came again after dark. ") + words(p.kind).way,
                   "It has followed them since the first night.", "With a watch set it takes fewer of them, and they hurt it more.",
                   "It will not stop until they kill it, or it has taken the last of them.", dead, false);
    static const std::vector<std::string> nights{
        "We heard the knocking, and then there was a gap where somebody had been sleeping.",
        "We sit back to back with the sharp sticks across our knees. Nobody closes both eyes.",
        "It is out there until the sky goes grey. At dawn we count ourselves, and then we count again.",
        "We moved, and thought it was behind us. Then we heard knocking on the rocks above the new fire.",
        "Red lights beyond the fire, low down, not blinking. Then fewer of them. It had turned its head."};
    say(st, *g, VoiceRole::Elder, 9.0,
        before < 0.5f && b.wounds >= 0.5f ? std::string("We hurt it last night. A spear is gone with it, and there is a wet trail on the stones that stops at daylight.")
                                          : least_told(x.s, g->id, nights, key >> 11),
        lost_words);
    if (last && room - dead < 1.0) {  // the last people there are: it leaves some of them
        hunt_entry(x, l, *g, b.cell, "The few left of " + town(*g),
                   "It came until there were very few of them, and then, for no reason they know, it went back into the dark.",
                   sentence(people_words(b.taken)) + " had been taken, and they could not hurt it enough.",
                   sentence(people_words(g->population)) + " are left.", "They do not speak of it after sunset.", 0.0, false);
        leave_off(b);
    }
    return false;
}

// --- Their own lives ------------------------------------------------------------------------------------

struct Place {
    int32_t cell, group;
};
bool operator<(const Place &a, const Place &b) { return a.cell != b.cell ? a.cell < b.cell : a.group < b.group; }

// Ground people have taken: a settled place's own cells, and a town's surroundings. Boats of a town or
// more trouble the water at its door.
std::vector<int32_t> spoiled_cells(Ctx &x, bool sea) {
    std::vector<int32_t> out;
    const HexGrid &grid = x.world.grid();
    for (const Group &g : x.s.groups) {
        if (g.survival.mobile()) continue;
        const bool town = g.rank >= static_cast<int32_t>(SettlementLevel::Town);
        if (sea) {
            if (!town) continue;
        } else {
            if (g.population < 150.0) continue;
            out.push_back(g.cell);
            out.insert(out.end(), g.extent.begin(), g.extent.end());
            if (!town) continue;
        }
        for (int e = grid.neighbor_begin(g.cell); e < grid.neighbor_end(g.cell); ++e) out.push_back(grid.neighbor(e));
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void wander(Ctx &x, const Population &p, Beast &b, const std::vector<Place> &places) {
    const KindRules &r = rules(p.kind);
    SocietyWorld &world = x.world;
    const Habitats &hab = world.habitats();
    const HexGrid &grid = world.grid();
    b.from = b.cell;
    if (p.range.empty()) return;
    // One that has followed people out of its country goes back to its caves.
    if (p.kind == kGloamstrider && !std::binary_search(p.range.begin(), p.range.end(), b.cell)) {
        follow(x, b, p.heart);
        return;
    }
    const uint64_t year = static_cast<uint64_t>(x.s.year_index());
    const uint64_t key = key_of(world.seed(), 0x30A3ull, (static_cast<uint64_t>(p.id) << 32) | static_cast<uint64_t>(b.id), static_cast<uint64_t>(x.s.season));
    // It rests about one season in three. A year's wandering holds to one direction, more or less.
    if (unit(key) < 0.33) return;
    const uint64_t lean = key_of(world.seed(), 0x1EA2ull, (static_cast<uint64_t>(p.id) << 32) | static_cast<uint64_t>(b.id), year);
    const Vec3 toward = normalize(Vec3{unit(lean) - 0.5, unit(lean ^ 0x5ull) - 0.5, unit(lean ^ 0x9ull) - 0.5});
    const int steps = std::max(1, static_cast<int>(std::floor(r.roam_km * (0.3 + 0.7 * unit(key ^ 0xFull)) / hab.cell_km() + unit(key ^ 0xEull))));
    if (r.roam_km < hab.cell_km() && unit(key ^ 0xCull) > r.roam_km / hab.cell_km()) return;
    for (int i = 0; i < steps; ++i) {
        const Vec3 here = grid.center(b.cell);
        int32_t best = -1;
        double score = -1e9;
        for (int e = grid.neighbor_begin(b.cell); e < grid.neighbor_end(b.cell); ++e) {
            const int32_t k = grid.neighbor(e);
            if (!std::binary_search(p.range.begin(), p.range.end(), k)) continue;
            const bool peopled = !r.sea && std::binary_search(places.begin(), places.end(), Place{k, -1}, [](const Place &a, const Place &c) { return a.cell < c.cell; });
            const double v = hab.fit(world, p.kind, k) + 0.7 * dot(normalize(grid.center(k) - here), toward) +
                             0.6 * unit(key_of(key, static_cast<uint64_t>(i), static_cast<uint64_t>(k), 3)) - (peopled ? 1.2 : 0.0);
            if (v > score) {
                score = v;
                best = k;
            }
        }
        if (best < 0) return;
        b.cell = best;
    }
}

// An eruption this season: what stood close to it is gone.
void burned_out(Ctx &x, Population &p) {
    if (rules(p.kind).sea || !x.world.ground()) return;
    const GroundMap &ground = *x.world.ground();
    for (const Upheaval &u : x.s.recent_upheavals) {
        if (u.kind != UpheavalKind::Eruption || u.years < x.s.season_start_years || u.years >= x.now) continue;
        if (u.feature < 0 || static_cast<size_t>(u.feature) >= ground.volcanoes.size()) continue;
        const Volcano &v = ground.volcanoes[static_cast<size_t>(u.feature)];
        const double reach = 0.35 * v.ash_km * (u.size >= 2 ? 2.0 : 1.0);
        for (size_t i = p.beasts.size(); i-- > 0;) {
            if (x.world.distance_km(x.world.grid().center(p.beasts[i].cell), v.at) > reach) continue;
            if (unit(key_of(x.world.seed(), 0xA54ull, static_cast<uint64_t>(p.beasts[i].id), static_cast<uint64_t>(x.s.season))) > 0.6) continue;
            p.beasts.erase(p.beasts.begin() + static_cast<std::ptrdiff_t>(i));
            ++p.died;
            ++p.lost;
        }
        p.strain = std::min(1.0f, p.strain + 0.15f);
    }
}

// The last of them has died. Nothing says so: those who told of it only notice, in time, that nobody sees it.
void end_line(Ctx &x, Population &p, int32_t cell) {
    p.ended_years = x.now;
    const int32_t gone = p.hunted + p.lost;
    p.end = p.hunted * 3 >= p.peak ? End::Hunted : p.now_km2 < 0.6 * p.home_km2 || gone * 3 >= p.peak ? End::Habitat : End::Dwindled;
    p.range.clear();
    if (cell >= 0 && x.world.height_m(cell) > 0.0 && !x.world.drainage().lake[static_cast<size_t>(cell)])
        x.s.legends.remains.push_back({p.kind, cell, 0.0f, static_cast<float>(x.now), -1});
}

void live_a_year(Ctx &x, Population &p, const std::vector<int32_t> &spoiled) {
    const KindRules &r = rules(p.kind);
    SocietyWorld &world = x.world;
    const Habitats &hab = world.habitats();
    const int32_t year = x.s.year_index();
    // The land they can reach changes slowly; so do the wide seas, more slowly still.
    if ((year + p.id) % (r.sea ? 20 : 5) == 0) {
        std::vector<int32_t> from;
        for (const Beast &b : p.beasts)  // (not one that is away after people, or on its way back)
            if (p.kind != kGloamstrider || (b.prey < 0 && std::binary_search(p.range.begin(), p.range.end(), b.cell))) from.push_back(b.cell);
        if (from.empty()) from.push_back(p.heart);
        p.range = hab.reach(world, p.kind, from, r.range_km2, spoiled);
        p.now_km2 = 0.0;
        for (const int32_t c : p.range) p.now_km2 += hab.fit(world, p.kind, c) * Habitats::cell_km2(world, c);
    }
    // A bad year where most of them are: too dry for those that need water, too wet for the one that needs none, too cold for all.
    const Beast &any = p.beasts[static_cast<size_t>(unit(key_of(world.seed(), 0xBADull, static_cast<uint64_t>(p.id), static_cast<uint64_t>(year))) * static_cast<double>(p.beasts.size()))];
    double bad = 0.0;
    if (!r.sea) {
        const SeasonWeather w = world.season_weather(any.cell, year, x.s.season, x.s.season_start_years, x.now, x.s.events);
        bad = p.kind == kFurrowback ? std::clamp((w.rain - 3.0) / 3.0, 0.0, 1.0) : std::clamp((0.55 - w.rain) / 0.4, 0.0, 1.0);
        bad = std::max(bad, std::clamp((-w.warm_c - 1.5) / 2.5, 0.0, 1.0));
    }
    p.strain = static_cast<float>(std::clamp(0.75 * p.strain + 0.25 * bad, 0.0, 1.0));

    const double room = std::min(static_cast<double>(r.most), p.now_km2 / (r.home_km2 * std::pow(static_cast<double>(p.scale), 2.25)));
    const size_t n = p.beasts.size();
    const double crowd = room > 0.0 ? static_cast<double>(n) / room : 9.0;
    std::vector<Beast> young, left;
    int32_t last_cell = p.beasts.front().cell;
    for (size_t i = 0; i < n; ++i) {
        const Beast &b = p.beasts[i];
        const uint64_t key = key_of(world.seed(), 0x11FEull, (static_cast<uint64_t>(p.id) << 32) | static_cast<uint64_t>(b.id), static_cast<uint64_t>(year));
        const double age = x.now - b.born_years, old = age / r.lifespan_years;
        double risk = (0.45 + 4.0 * std::pow(old, 8.0)) / r.lifespan_years + 0.05 * p.strain;
        if (crowd > 1.0) risk += std::min(0.2, 0.12 * (crowd - 1.0));
        const bool stranded = b.prey < 0 && !std::binary_search(p.range.begin(), p.range.end(), b.cell);
        if (stranded) risk += 0.2;
        if (unit(key) < risk) {
            ++p.died;
            if (stranded || crowd > 1.6) ++p.lost;
            last_cell = b.cell;
            // Now and then the sea brings one in, where people live to find it.
            if (r.sea && unit(key ^ 0x5EAull) < 0.35) {
                Group *found = nullptr;
                double nearest = 260.0;
                for (Group &g : x.s.groups) {
                    const double km = world.distance_km(b.cell, g.cell);
                    if (km < nearest && world.land(g.cell).coast) {
                        nearest = km;
                        found = &g;
                    }
                }
                if (found) strand(x, p, b, *found);
            }
            continue;
        }
        left.push_back(b);
        if (n >= static_cast<size_t>(kLeastBreeders) && b.prey < 0 && age >= r.mature_years && old < 0.9 &&
            unit(key ^ 0xB12ull) < r.births * std::max(0.0, 1.0 - crowd) * (1.0 - p.strain)) {
            Beast child;
            child.id = p.next_beast++;
            child.cell = child.from = b.cell;
            child.born_years = static_cast<float>(x.now);
            young.push_back(child);
            ++p.born;
        }
    }
    left.insert(left.end(), young.begin(), young.end());
    p.beasts = std::move(left);
    p.peak = std::max(p.peak, static_cast<int32_t>(p.beasts.size()));
    if (p.beasts.empty()) end_line(x, p, last_cell);
}

// A rimbore takes no notice of people until they go at it for its blubber. Then it turns on their boats,
// and they do not try it again.
void turn_on_hunters(Ctx &x, const Population &p, const Beast &b, Group &g, Lore &l, uint64_t key) {
    State &st = x.s.legends;
    const double dead = std::min(2.0 + std::floor(unit(key ^ 0x1057ull) * rules(p.kind).harm_most), std::floor(0.04 * g.population));
    g.population -= dead;
    lose_people(x.s, g, dead, 0.0);
    ++l.harms;
    l.dead += static_cast<float>(dead);
    l.harm_years = l.last_years = static_cast<float>(x.now);
    l.cell = l.harm_cell = b.cell;
    l.careful = true;
    l.stage = Knowing::Known;
    name_it(x, l);
    log(st, x.now, Happening::Harm, &p, p.kind, b.id, g, b.cell);
    RecordEntry e = entry_of(x, g, b.cell);
    e.title = sentence(it(l)) + " turns on the hunters of " + town(g);
    e.text = "Hunters from " + town_in(g) + " drove their lances into it for its fat. It turned on them, and their boats went under it. " +
             sentence(people_words(dead)) + " were lost.";
    e.cause = "They wanted its blubber to see them through the winter.";
    e.cause_record = l.record;
    e.effect = "Nobody there will raise a lance to it now.";
    e.next = "It went back under the ice, and took no more notice of them than before.";
    l.record = x.s.add(e).id;
    say(st, g, VoiceRole::Hunter, 9.0, "We thought it was too slow to matter. It turned over once, and there were no boats.",
        "They had tried to kill " + it(l) + ".");
    news::Event ev;
    ev.kind = kInterruptMyth;
    ev.text = e.title;
    ev.has_place = true;
    ev.place = e.place;
    ev.people = dead;
    ev.group_id = g.id;
    ev.people_id = g.people;
    ev.first = news::FirstScope::None;
    notify_event(x, std::move(ev));
}

void hunt(Ctx &x, Population &p) {
    const KindRules &r = rules(p.kind);
    if (r.hunted <= 0.0) return;
    State &st = x.s.legends;
    for (size_t i = 0; i < x.s.groups.size() && !p.beasts.empty(); ++i) {
        Group &g = x.s.groups[i];
        if (g.population < 400.0 || (r.sea && !x.world.land(g.cell).coast)) continue;
        Lore *l = lore_of(st, g.people, p.id);
        if (!l || l->stage < Knowing::Seen) continue;
        const bool rimbore = p.kind == kRimbore;
        const bool holy = l->myth >= 0 && r.temper == Temper::Peaceful;
        if (holy && !rimbore) continue;                // they think it holy
        if (rimbore && l->careful) continue;           // they know better than to
        for (size_t b = 0; b < p.beasts.size(); ++b) {
            if (x.world.distance_km(p.beasts[b].cell, g.cell) > 0.6 * r.notice_km) continue;
            const uint64_t key = key_of(x.world.seed(), 0x4C27ull, (static_cast<uint64_t>(p.id) << 32) | static_cast<uint64_t>(p.beasts[b].id),
                                        (static_cast<uint64_t>(g.id) << 24) ^ static_cast<uint64_t>(x.s.season));
            // Few are foolish enough to try a rimbore they think a blessing, but some are.
            if (unit(key) > kHuntChance * r.hunted * (holy ? kHolyStillHunted : 1.0) * std::min(4.0, g.population / 1000.0)) continue;
            if (rimbore && unit(key ^ 0xF16Full) < kRimboreWins) {
                turn_on_hunters(x, p, p.beasts[b], g, *l, key);
                break;
            }
            const Beast dead = p.beasts[b];
            p.beasts.erase(p.beasts.begin() + static_cast<std::ptrdiff_t>(b));
            ++p.died;
            ++p.hunted;
            const double food = feed_on(x.world, p, g);
            const bool tell = l->record < 0 || x.now - l->last_years > 10.0 || p.hunted == 1;
            l->last_years = static_cast<float>(x.now);
            log(st, x.now, Happening::Hunt, &p, p.kind, dead.id, g, dead.cell);
            if (tell) {
                name_it(x, *l);
                RecordEntry e = entry_of(x, g, dead.cell);
                e.title = sentence(it(*l)) + " killed near " + town(g);
                e.text = filled(words(p.kind).hunt, town_in(g));
                e.cause = "They had seen it often enough to stop fearing it.";
                e.cause_record = l->record;
                e.effect = "It fed " + people_words(std::max(1.0, food)) + " for a year.";
                e.next = "The old people ask how many there are. Nobody knows.";
                l->record = x.s.add(e).id;
                say(st, g, VoiceRole::Hunter, 8.0, "It looked at us the whole time. Nobody has sung about it yet.", "They had killed " + it(*l) + ".");
            }
            if (p.beasts.empty()) end_line(x, p, dead.cell);
            break;
        }
    }
}

void find_bones(Ctx &x, const std::vector<Place> &places) {
    State &st = x.s.legends;
    const HexGrid &grid = x.world.grid();
    for (size_t i = 0; i < st.remains.size(); ++i) {
        if (st.remains[i].found_by >= 0) continue;
        const Remains m = st.remains[i];
        std::vector<int32_t> near{m.cell};
        for (int e = grid.neighbor_begin(m.cell); e < grid.neighbor_end(m.cell); ++e) near.push_back(grid.neighbor(e));
        for (const int32_t c : near) {
            const auto at = std::lower_bound(places.begin(), places.end(), Place{c, -1});
            if (at == places.end() || at->cell != c) continue;
            const Group *g = x.s.group(at->group);
            if (!g || unit(key_of(x.world.seed(), 0xB035ull, i, static_cast<uint64_t>(x.s.season))) > kFossilFind) continue;
            st.remains[i].found_by = g->people;
            Lore &l = learn(st, g->people, -1, m.kind, x.now);
            l.stage = std::max(l.stage, Knowing::Signs);
            l.last_years = static_cast<float>(x.now);
            l.cell = m.cell;
            log(st, x.now, Happening::Bones, nullptr, m.kind, -1, *g, m.cell);
            RecordEntry e = entry_of(x, *g, m.cell);
            const bool old = m.ago_myr > 0.0f;
            e.title = (old ? "Bones in the stone near " : "Great bones near ") + town(*g);
            e.text = "People of " + town_in(*g) + " found " + words(m.kind).bones;
            e.cause = "Nobody has seen anything alive that could have left them.";
            e.next = "They are kept in " + town(*g) + ", and shown to visitors.";
            l.record = x.s.add(e).id;
            say(st, *g, VoiceRole::Elder, 8.0, "My grandfather's grandfather was tall. But not like that.", "They had found great bones.");
            break;
        }
    }
}

// A story goes along with the goods, to peoples in touch with those who tell it.
void pass_on(Ctx &x) {
    State &st = x.s.legends;
    const size_t count = st.lore.size();
    for (size_t i = 0; i < count; ++i) {
        const Lore told = st.lore[i];
        if (told.population < 0 || told.stage < Knowing::Story || told.name.empty()) continue;
        for (const Contact &c : x.s.contacts) {
            if (!c.current || c.war || (c.a != told.people && c.b != told.people)) continue;
            const int32_t other = c.a == told.people ? c.b : c.a;
            const Group *g = x.s.group(c.a == told.people ? c.group_b : c.group_a);
            if (!g || g->people != other) continue;
            const Lore *has = lore_of(st, other, told.population);
            if (has && has->stage >= Knowing::Story) continue;
            if (unit(key_of(x.world.seed(), 0x7A1Eull, (static_cast<uint64_t>(told.population) << 32) | static_cast<uint64_t>(told.people),
                            (static_cast<uint64_t>(other) << 32) ^ static_cast<uint64_t>(x.s.season))) > kStoryTravels)
                continue;
            Lore &l = learn(st, other, told.population, told.kind, x.now);
            l.stage = Knowing::Story;
            l.heard_from = told.people;
            l.name = told.name;
            l.last_years = static_cast<float>(x.now);
            l.cell = told.cell;
            log(st, x.now, Happening::Story, st.population(told.population), told.kind, -1, *g, g->cell);
            l.record = told.record;
            // The record keeps the first time it was told abroad; after that it is simply known.
            if (std::any_of(st.lore.begin(), st.lore.end(), [&](const Lore &k) {
                    return k.population == told.population && k.people != other && k.heard_from >= 0;
                }))
                continue;
            RecordEntry e = entry_of(x, *g, g->cell);
            e.title = "A story from " + who(x, told.people) + ": " + it(l);
            e.text = "Traders bring " + town_in(*g) + " a story of " + it(l) + ", " + rules(told.kind).words + ", that " + who(x, told.people) + " tell.";
            e.cause = "It came along the way with the goods.";
            e.cause_record = told.record;
            e.next = "In " + town(*g) + " they laugh at it, and tell it again.";
            l.record = x.s.add(e).id;
            say(st, *g, VoiceRole::Trader, 7.0,
                "Over there they talk of " + it(l) + ", " + rules(told.kind).words + ". I asked to see it. They looked at me as if I were simple.",
                "Nobody in " + town(*g) + " has seen any such thing.");
        }
    }
}

// What nobody has met for longer than anyone lives becomes a story; mere signs are forgotten.
void forget(Ctx &x) {
    State &st = x.s.legends;
    for (Lore &l : st.lore) {
        if (l.population < 0 || l.stage < Knowing::Seen || x.now - l.last_years < 2.0 * kForgetYears || !x.s.people_of(l.people)) continue;
        l.stage = Knowing::Story;
        l.careful = false;
        // While another people still meets it, this is no news.
        if (std::any_of(st.lore.begin(), st.lore.end(), [&](const Lore &k) { return k.population == l.population && k.stage >= Knowing::Seen; })) continue;
        const Group *g = nullptr;
        for (const Group &k : x.s.groups)
            if (k.people == l.people && (!g || k.population > g->population)) g = &k;
        if (!g || l.name.empty()) continue;
        RecordEntry e = entry_of(x, *g, g->cell);
        e.title = sentence(it(l)) + " is only a story now";
        e.text = "Nobody living among " + who(x, l.people) + " has met " + it(l) + ", or knows anyone who has. Children play at being it.";
        e.cause = "The last anyone tells of was " + std::to_string(static_cast<int>(x.now - l.last_years)) + " years ago.";
        e.cause_record = l.record;
        e.next = "Some say it is dead. Some say it went where nobody goes. Some say there never was one.";
        l.record = x.s.add(e).id;
    }
    st.lore.erase(std::remove_if(st.lore.begin(), st.lore.end(),
                                 [&](const Lore &l) {
                                     return !x.s.people_of(l.people) ||
                                            (l.population >= 0 && l.stage == Knowing::Signs && x.now - l.last_years > kForgetYears);
                                 }),
                  st.lore.end());
}

}  // namespace

void inherit_lore(Society &s, int32_t from, int32_t to) {
    const size_t n = s.legends.lore.size();
    for (size_t i = 0; i < n; ++i) {
        if (s.legends.lore[i].people != from) continue;
        Lore l = s.legends.lore[i];
        l.people = to;
        // Their copy of the story, among those they took with them (inherit_stories).
        const auto was = std::find_if(s.myths.begin(), s.myths.end(), [&](const Myth &m) { return m.id == l.myth; });
        l.myth = -1;
        if (was != s.myths.end())
            for (const Myth &m : s.myths)
                if (m.people == to && m.kind == MythKind::Beast && m.title == was->title) l.myth = m.id;
        s.legends.lore.push_back(std::move(l));
    }
}

void seasonal_beasts(Ctx &x, bool harvest) {
    State &st = x.s.legends;
    st.tellings.clear();
    if (st.quiet() && st.lore.empty()) return;
    SocietyWorld &world = x.world;
    const HexGrid &grid = world.grid();
    const uint64_t season = static_cast<uint64_t>(x.s.season);
    std::vector<Place> places;
    places.reserve(x.s.groups.size());
    for (const Group &g : x.s.groups) places.push_back({g.cell, g.id});
    std::sort(places.begin(), places.end());
    bool harmed = false;
    for (Population &p : st.populations) {
        if (!p.living()) continue;
        const KindRules &r = rules(p.kind);
        burned_out(x, p);
        if (p.beasts.empty()) {
            end_line(x, p, p.heart);
            continue;
        }
        for (size_t i = 0; i < p.beasts.size();) {
            Beast &b = p.beasts[i];
            if (b.prey >= 0) {
                if (stalk(x, p, b, harmed)) {
                    p.beasts.erase(p.beasts.begin() + static_cast<std::ptrdiff_t>(i));
                    continue;
                }
            } else {
                b.wounds = static_cast<float>(std::max(0.0, b.wounds - kMend));
                wander(x, p, b, places);
            }
            ++i;
        }
        if (p.beasts.empty()) {  // the last of them died at their hands
            end_line(x, p, -1);
            continue;
        }
        const bool hunter = p.kind == kGloamstrider;
        // A coarse world's neighbours still meet.
        const double notice = std::max(r.notice_km, 1.6 * world.habitats().cell_km());
        const double close = std::cos(notice / world.radius_km());
        // Who lives near any of them: the whole population's circle first.
        Vec3 mid{0.0, 0.0, 0.0};
        for (const Beast &b : p.beasts) mid = mid + grid.center(b.cell);
        mid = length(mid) > 1e-6 ? normalize(mid) : grid.center(p.beasts.front().cell);
        double wide = 0.0;
        for (const Beast &b : p.beasts) wide = std::max(wide, std::acos(std::clamp(dot(mid, grid.center(b.cell)), -1.0, 1.0)));
        const double reach = wide + notice / world.radius_km();
        const double far = reach < 3.14159 ? std::cos(reach) : -1.0;
        for (size_t i = 0; i < x.s.groups.size(); ++i) {
            Group &g = x.s.groups[i];
            const Vec3 at = grid.center(g.cell);
            if (g.population <= 0.0 || dot(mid, at) < far || (r.sea && !world.land(g.cell).coast)) continue;
            const double people = std::sqrt(std::clamp(g.population / 300.0, 0.25, 4.0));
            for (Beast &b : p.beasts) {
                const double c = dot(at, grid.center(b.cell));
                if (c <= close || b.prey >= 0) continue;  // (one on a hunt has eyes only for its prey)
                const double near = 1.0 - std::acos(std::min(1.0, c)) * world.radius_km() / notice;
                const double w = near * near * people;
                const uint64_t key = key_of(world.seed(), 0x3EE7ull, (static_cast<uint64_t>(p.id) << 32) | static_cast<uint64_t>(b.id),
                                            (static_cast<uint64_t>(g.id) << 32) ^ season);
                const double u = unit(key);
                // What it runs down is a boat: a village without any is in no danger from it.
                const bool afloat = r.temper != Temper::Peaceful || !r.sea || (!g.survival.mobile() && keeps_boats(g));
                const double may = afloat ? r.harm_chance : 0.0;
                if (u >= w * (r.sign_chance + r.sight_chance + may)) continue;
                const Lore *l = lore_of(st, g.people, p.id);
                const double harm = may * (!hunter && l && l->careful ? kCareful : 1.0);  // (a watch does not stop it finding them)
                if (u < w * harm) {
                    if (hunter) take_trail(x, b, g);
                    else harmed = meet_harm(x, p, b, g, key, false) || harmed;
                }
                else if (u < w * (harm + r.sight_chance)) meet_sight(x, p, b, g, key);
                else meet_sign(x, p, b, g, key);
            }
        }
        // Those who travel for trade meet it too, once a year: where a way in use crosses the ground (or
        // water) one of them is in.
        if (!harvest || p.kind == kGloamstrider || p.kind == kVeilwing) continue;
        std::vector<std::pair<int32_t, int32_t>> haunts;  // (cell, beast's index)
        for (size_t i = 0; i < p.beasts.size(); ++i) {
            haunts.emplace_back(p.beasts[i].cell, static_cast<int32_t>(i));
            for (int e = grid.neighbor_begin(p.beasts[i].cell); e < grid.neighbor_end(p.beasts[i].cell); ++e)
                haunts.emplace_back(grid.neighbor(e), static_cast<int32_t>(i));
        }
        std::sort(haunts.begin(), haunts.end());
        for (const Route &way : x.s.routes) {
            if (!way.open || way.sent + way.sent_last <= 0.0 || way.path.empty() || (r.sea && !way.by_sea())) continue;
            int32_t met = -1;
            for (const int32_t c : way.path) {
                const auto at = std::lower_bound(haunts.begin(), haunts.end(), std::make_pair(c, -1));
                if (at != haunts.end() && at->first == c) {
                    met = at->second;
                    break;
                }
            }
            if (met < 0) continue;
            Group *g = x.s.group(way.from);
            if (!g) continue;
            const uint64_t key = key_of(world.seed(), 0x40ADull, (static_cast<uint64_t>(p.id) << 32) | static_cast<uint64_t>(way.id), season);
            const double u = unit(key);
            const Lore *l = lore_of(st, g->people, p.id);
            const double harm = 3.0 * r.harm_chance * (l && l->careful ? kCareful : 1.0), sight = 4.0 * r.sight_chance, sign = 4.0 * r.sign_chance;
            const Beast &b = p.beasts[static_cast<size_t>(met)];
            if (u < harm) harmed = meet_harm(x, p, b, *g, key, true) || harmed;
            else if (u < harm + sight) meet_sight(x, p, b, *g, key);
            else if (u < harm + sight + sign) meet_sign(x, p, b, *g, key);
        }
    }
    drop_emptied(x.s, world);  // those a gloamstrider has taken to the last
    if (harvest) {
        const bool any = std::any_of(st.populations.begin(), st.populations.end(), [](const Population &p) { return p.living(); });
        std::array<std::vector<int32_t>, 2> spoiled;
        if (any) spoiled = {spoiled_cells(x, false), spoiled_cells(x, true)};
        for (size_t i = 0; i < st.populations.size(); ++i) {
            Population &p = st.populations[i];
            if (p.living()) hunt(x, p);
            if (p.living()) live_a_year(x, p, spoiled[rules(p.kind).sea ? 1 : 0]);
        }
        find_bones(x, places);
        pass_on(x);
        forget(x);
    }
    if (harmed || harvest) shun(x);
}

}  // namespace detail

}  // namespace societas
