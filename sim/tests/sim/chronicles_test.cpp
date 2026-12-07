// Living chronicles (sprint 7): voices with causes on the land, many voices
// about the real trouble, a few that mislead and are explained afterwards,
// spoken to nobody, the same every time.
#include <algorithm>
#include <cctype>
#include <map>
#include <string>

#include "doctest/doctest.h"
#include "societas/sim/simulation.h"

using namespace societas;

namespace {

void committed(Simulation &sim, uint64_t seed = 1) {
    WorldConfig cfg;
    cfg.seed = seed;
    cfg.use_presets = true;
    cfg.grid_level = 7;
    cfg.climate_level = 5;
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
        for (const Voice &v : sim.society().voices)
            if (v.id >= next) {
                heard.push_back(v);
                next = v.id + 1;
            }
    }
    // The latest state of each voice still kept (resolved since).
    for (Voice &h : heard)
        for (const Voice &v : sim.society().voices)
            if (v.id == h.id) h = v;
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
