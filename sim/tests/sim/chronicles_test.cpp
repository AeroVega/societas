// Living chronicles (sprint 7): voices with causes on the land, many voices
// about the real trouble, a few that mislead and are explained afterwards,
// spoken to nobody, the same every time.
#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

void committed(Simulation &sim, uint64_t seed = 1, int circulation = Climate::kLatestCirculation) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
    cfg.circulation = circulation;
    std::string error;
    REQUIRE(sim.create(cfg, error));
    sim.apply(Command::of(CommandType::Commit));
    REQUIRE(sim.locked());
    sim.apply(Command::set_attention(static_cast<int32_t>(Attention::Never)));
    sim.apply(Command::set_speed(society::kLastSpeedIndex));
    sim.apply(Command::set_paused(false));
}

// Runs on, keeping every voice heard (the society keeps only the latest).
void listen(Simulation &sim, double years, std::vector<Voice> &heard) {
    const double end = sim.time_years() + years;
    int32_t next = heard.empty() ? 0 : heard.back().id + 1;
    while (sim.time_years() < end) {
        if (sim.paused()) sim.apply(Command::set_paused(false));
        sim.step();
        for (const Voice &v : sim.society().voices) {
            if (v.id >= next) {
                heard.push_back(v);
                next = v.id + 1;
                continue;
            }
            // As it stands now (a voice is kept only a while: note it resolved while it is).
            const auto at = std::lower_bound(heard.begin(), heard.end(), v.id,
                                             [](const Voice &h, int32_t id) { return h.id < id; });
            if (at != heard.end() && at->id == v.id) *at = v;
        }
    }
}

std::string lower(std::string s) {
    for (char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool has_word(const std::string &text, const std::string &word) {
    const std::string t = " " + lower(text) + " ";
    for (const char *sep : {" ", ",", ".", ":", ";", "!", "?", "'"})
        for (const char *after : {" ", ",", ".", ":", ";", "!", "?", "'"})
            if (t.find(std::string(sep) + word + after) != std::string::npos) return true;
    return false;
}

}  // namespace

TEST_CASE("the chronicles speak of real troubles: many voices about each, a few that mislead and are explained after") {
    Simulation sim;
    committed(sim);
    std::vector<Voice> heard;
    listen(sim, 400.0, heard);
    REQUIRE(heard.size() > 50);
    // Every voice has a speaker, a place and a cause behind it.
    int misleading = 0, about_troubles = 0;
    std::map<int32_t, int> true_by_problem, wrong_by_problem;
    for (const Voice &v : heard) {
        CHECK(!v.text.empty());
        CHECK(!v.speaker.empty());
        CHECK(!v.truth.empty());
        if (v.problem >= 0) {
            ++about_troubles;
            (v.misleading ? wrong_by_problem : true_by_problem)[v.problem]++;
        }
        misleading += v.misleading ? 1 : 0;
    }
    MESSAGE(heard.size() << " voices in 400 years, " << about_troubles << " about troubles, " << misleading << " misleading");
    CHECK(misleading > 0);
    CHECK(misleading * 5 < static_cast<int>(heard.size()));
    // A wrong voice is never alone: others spoke truly of the same trouble first.
    for (const auto &[problem, wrong] : wrong_by_problem) {
        CHECK(true_by_problem[problem] >= 1);
        CHECK(true_by_problem[problem] >= wrong);
    }
    // Sprint 12 (review section 4): first in time, not only in the 400 years'
    // count: before each misleading voice, more true voices on its trouble
    // had already spoken than misleading ones.
    for (size_t i = 0; i < heard.size(); ++i) {
        const Voice &v = heard[i];
        if (!v.misleading || v.problem < 0) continue;
        int truer = 0, wronger = 0;
        for (size_t j = 0; j < heard.size(); ++j) {
            const Voice &u = heard[j];
            if (u.problem != v.problem || u.id == v.id || u.years > v.years || (u.years == v.years && u.id > v.id)) continue;
            (u.misleading ? wronger : truer)++;
        }
        INFO("misleading voice " << v.id << " at " << v.years);
        CHECK(truer >= 1);
        CHECK(truer > wronger);
    }
    // Once its trouble is over, a wrong voice can be explained.
    int explained = 0;
    for (const Voice &v : heard)
        if (v.misleading && v.resolved) {
            ++explained;
            CHECK(v.truth != v.text);
        }
    CHECK(explained > 0);
    // At most a few new voices a season (and an elder's memory in calm times).
    std::map<int64_t, int> per_season;
    for (const Voice &v : heard) per_season[static_cast<int64_t>(std::llround(v.years * 4.0))]++;
    for (const auto &[season, n] : per_season) CHECK(n <= chronicles::kPerSeason + 1);
}

TEST_CASE("nobody speaks to the player: no prayers, no one addressed, no god") {
    Simulation sim;
    committed(sim, 3);
    sim.apply(Command::rain(sim.species().plain));
    std::vector<Voice> heard;
    listen(sim, 300.0, heard);
    REQUIRE(!heard.empty());
    for (const Voice &v : heard)
        for (const char *w : {"you", "your", "god", "gods", "pray", "prayed", "prayer", "worship", "lord", "spirit", "spirits"})
            CHECK_MESSAGE(!has_word(v.text, w), v.text);
    for (const Myth &m : sim.society().myths)
        for (const char *w : {"you", "god", "gods", "pray", "worship"}) {
            CHECK_MESSAGE(!has_word(m.story, w), m.story);
            CHECK_MESSAGE(!has_word(m.title, w), m.title);
        }
}

TEST_CASE("the same seed and the same commands give the same voices") {
    Simulation a, b;
    committed(a, 2);
    committed(b, 2);
    std::vector<Voice> ha, hb;
    listen(a, 150.0, ha);
    listen(b, 150.0, hb);
    REQUIRE(ha.size() == hb.size());
    for (size_t i = 0; i < ha.size(); ++i) {
        CHECK(ha[i].text == hb[i].text);
        CHECK(ha[i].speaker == hb[i].speaker);
        CHECK(ha[i].misleading == hb[i].misleading);
    }
    CHECK(a.state_hash() == b.state_hash());
}

TEST_CASE("recurring roles follow river landing cells and granary practice") {
    Society s;
    Group g;
    g.cell = 12;
    g.culture.use[culture::kGranaries] = 1.0f;
    s.groups.push_back(g);
    Route r;
    r.open = true;
    r.path = {2, 3, 4, 5, 6};
    r.modes = {TravelMode::River, TravelMode::River, TravelMode::Land, TravelMode::River};
    s.routes.push_back(r);
    s.routes.push_back(r); // Multiple goods share a landing.
    const std::vector<RecurringVoiceKey> expected = {
        {2, RecurringRole::RiverLanding}, {4, RecurringRole::RiverLanding},
        {5, RecurringRole::RiverLanding}, {6, RecurringRole::RiverLanding}, {12, RecurringRole::Granary}};
    CHECK(recurring_voice_roles(s) == expected);
    s.routes[0].open = false;
    s.routes[1].open = false;
    s.groups[0].culture.use[culture::kGranaries] = 0.0f;
    CHECK(recurring_voice_roles(s).empty());
}

TEST_CASE("recurring voice history survives a society save and reopen") {
    Society original;
    RecurringVoice voice;
    voice.key = {12, RecurringRole::Granary};
    voice.label = "The granary at the plain";
    Voice word;
    word.id = 4;
    word.years = 25.0;
    word.speaker = voice.label;
    word.text = "The stores are holding through the season.";
    word.truth = "The stores were full.";
    voice.history.push_back(word);
    voice.changes.push_back({30.0, "The practice ended."});
    original.recurring_voices.push_back(voice);
    ByteWriter writer;
    original.save(writer);
    ByteReader reader(writer.bytes().data(), writer.bytes().size());
    Society reopened;
    REQUIRE(reopened.load(reader, 100));
    REQUIRE(reader.at_end());
    REQUIRE(reopened.recurring_voices.size() == 1);
    CHECK(reopened.recurring_voices[0].key == voice.key);
    REQUIRE(reopened.recurring_voices[0].history.size() == 1);
    CHECK(reopened.recurring_voices[0].history[0].text == word.text);
    REQUIRE(reopened.recurring_voices[0].changes.size() == 1);
    CHECK(reopened.recurring_voices[0].changes[0].text == "The practice ended.");
}

TEST_CASE("recurring voices appear in a running world") {
    Simulation sim;
    committed(sim, 2, Climate::kLatitudeBands);  // pinned to a history on the first circulation
    std::vector<Voice> heard;
    listen(sim, 400.0, heard);
    MESSAGE("recurring roles: " << sim.society().recurring_voices.size());
    int wrong = 0, explained = 0;
    for (const auto &role : sim.society().recurring_voices)
        for (const Voice &word : role.history) {
            if (word.misleading) ++wrong;
            if (word.misleading && word.resolved && !word.truth.empty()) ++explained;
        }
    MESSAGE(wrong << " misleading recurring words, " << explained << " explained");
    CHECK_FALSE(sim.society().recurring_voices.empty());
    CHECK(wrong > 0);
    CHECK(explained > 0);
}


TEST_CASE("voices: repeated trouble at one place produces distinct quotes") {
    Simulation sim;
    committed(sim, 1);
    std::vector<Voice> heard;
    listen(sim, 120.0, heard);
    // Group voices by place (group id) and verify no place repeats the exact same text back-to-back
    // and that multiple voices at one place have high textual variety.
    std::map<int32_t, std::vector<std::string>> by_group;
    for (const Voice &v : sim.society().voices) by_group[v.group].push_back(v.text);
    int checked_places = 0;
    for (const auto &[gid, texts] : by_group) {
        if (texts.size() < 2) continue;
        ++checked_places;
        for (size_t i = 1; i < texts.size(); ++i) CHECK(texts[i] != texts[i - 1]);
    }
    CHECK(checked_places >= 1);
}

TEST_CASE("recurring voices: write walkthrough save" * doctest::skip()) {
    Simulation sim;
    committed(sim);
    std::vector<Voice> heard;
    listen(sim, 400.0, heard);
    const auto it = std::find_if(sim.society().recurring_voices.begin(), sim.society().recurring_voices.end(),
                                 [](const RecurringVoice &v) { return v.active; });
    REQUIRE(it != sim.society().recurring_voices.end());
    sim.apply(Command::set_paused(true));
    const auto bytes = sim.save();
    std::ofstream file("build/voices_y400.societas", std::ios::binary);
    file.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    REQUIRE(file.good());
    MESSAGE("seed 1, year 400, cell " << it->key.cell << ", " << it->label);
}

TEST_CASE("voices fit the way their speakers live, and remember nothing that hasn't had time to happen") {
    // The December 27 playtest: a band of foragers in its first year spoke of two harvests and cattle.
    Group band;
    band.way = Way::Foraging;
    band.tamed = 0;
    band.survival.home = Home::Camp;
    band.well_seasons = 3;
    const char *harvests = "Two full harvests in a row and the cattle came fat off the hills. Long may it hold.";
    CHECK_FALSE(voice_fits(VoiceTopic::Plenty, harvests, band, 1.0));
    CHECK_FALSE(voice_fits(VoiceTopic::Hunger, "The children are thin. We have eaten the seed grain.", band, 50.0));
    CHECK(voice_fits(VoiceTopic::Plenty, "There is more here than we can gather. Nobody goes to sleep hungry.", band, 1.0));
    Group village = band;
    village.way = Way::Farming;
    village.tamed = living::kFoodAndHerds;
    village.survival.home = Home::Village;
    CHECK_FALSE(voice_fits(VoiceTopic::Plenty, harvests, village, 1.0));
    village.well_seasons = 12;
    CHECK(voice_fits(VoiceTopic::Plenty, harvests, village, 30.0));
    village.tamed = living::kFood;
    CHECK_FALSE(voice_fits(VoiceTopic::Plenty, harvests, village, 30.0));

    // And in running worlds, from the first season on.
    int foraging = 0;
    for (const uint64_t seed : {1, 3}) {
        Simulation sim;
        committed(sim, seed);
        int32_t next = 0;
        while (sim.era_years() < 60.0) {
            if (sim.paused()) sim.apply(Command::set_paused(false));
            sim.step();
            for (const Voice &v : sim.society().voices) {
                if (v.id < next) continue;
                next = v.id + 1;
                const Group *g = sim.society().group(v.group);
                // Stories, finds and first practices have their own words (myths, legends, culture).
                if (!g || v.misleading || v.topic == VoiceTopic::Myth || v.topic == VoiceTopic::Beast) continue;
                foraging += g->way == Way::Foraging;
                if (v.topic != VoiceTopic::Plenty) continue;
                CAPTURE(v.text);
                CHECK(voice_fits(v.topic, v.text, *g, v.years));
            }
        }
    }
    CHECK(foraging > 0);
}
