#pragma once
// Shared by the society's modules (society.cpp, peoples.cpp, and sprint 7's
// chronicles, river tool and myths): the running context of a season and the
// small helpers they all use. Not a public header.
#include <cstdint>
#include <string>
#include <vector>

#include "societas/sim/society.h"
#include "societas/util/binary_io.h"

namespace societas::detail {

struct Ctx {
    Society &s;
    SocietyWorld &world;
    Species &species;
    ClockRequest req;
    double now = 0.0;  // the moment being written about
};

// Words.
std::string pct(double share);
std::string sentence(std::string s);
void tell(std::string &story, const std::string &more);
std::string people_words(double n);
std::string months_words(double food_year);
std::string who(const Species &sp);
std::string who(const Ctx &x, int32_t people);  // "the Tavi"

// Seeded numbers: the same inputs give the same number, everywhere.
uint64_t key_of(uint64_t seed, uint64_t a, uint64_t b, uint64_t c);
double unit(uint64_t key);

// Saves.
void put_vec(ByteWriter &w, const Vec3 &v);
bool get_vec(ByteReader &r, Vec3 &v);
bool get_finite(ByteReader &r, double &v);
bool get_bool(ByteReader &r, bool &v);
void put_ids(ByteWriter &w, const std::vector<int32_t> &v);
bool get_ids(ByteReader &r, std::vector<int32_t> &v);

// Telling the player.
void notify(Ctx &x, int kind, const std::string &text, bool has_place, const Vec3 &place, int32_t problem);
void award(Ctx &x, uint32_t bit, const std::string &why, const Vec3 *place);

// The people on the land.
double normal_food(SocietyWorld &world, const Group &g);
double crowding(SocietyWorld &world, const Group &g);
bool occupied(const Society &s, int cell);
// Every group's cell, sorted; and whether a cell or its neighbours hold a
// group (new groups settle only on land no group's district touches).
std::vector<int32_t> group_cells(const Society &s);
bool claimed(const std::vector<int32_t> &sorted_cells, const HexGrid &grid, int cell);
Way way_for(const Society &s, const LandYield &y);
bool can_found(const Group &from, double share);
Group &found_group(Ctx &x, Group &from, int cell, double share, double now);
void firsts_for(Ctx &x, const Group &g);
void update_outlook(Ctx &x, Group &g);
void refresh_outlooks(Ctx &x);
// How much a people's stories draw them to a cell (more than 1) or keep
// them away (less than 1) (sprint 7, myths.cpp).
double story_pull(const Society &s, const SocietyWorld &world, int32_t people, int cell);
// A new people takes its parent's stories with it.
void inherit_stories(Society &s, int32_t from_people, int32_t to_people);

// Sprint 7 (peoples.cpp): once a year, the routes, the peoples and their
// contacts; every season, trade and raids; pioneers at the harvest.
void yearly_peoples(Ctx &x);
void seasonal_contact(Ctx &x);
void send_pioneers(Ctx &x);
double spoil_per_year(const Society &s, const Group &g);
// Sprint 7 (chronicles.cpp): a few voices a season.
void seasonal_voices(Ctx &x);

}  // namespace societas::detail
