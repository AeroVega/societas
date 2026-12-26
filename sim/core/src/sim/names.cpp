// Names of a place's own (sim/peoples.h, choose_place_name): each people's way of speaking,
// drawn from its parent people's, and a check that no place in the world, living or
// remembered, has the name already.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>

#include "societas/util/rng.h"
#include "society_internal.h"

namespace societas {

using namespace detail;

namespace {

constexpr const char *kOnsets[] = {"b", "d", "g", "h", "k", "l", "m", "n", "p", "r", "s", "t", "v", "z", "j", "f", "y", "w",
                                   "sh", "th", "ch", "br", "dr", "gr", "kr", "tr", "st", "sk", "kh", "ts", "bl", "gl", "sl", "sw"};
constexpr const char *kVowels[] = {"a", "e", "i", "o", "u", "a", "e", "i", "o", "ai", "au", "ei", "ia", "oa", "ue"};
constexpr const char *kMiddles[] = {"nd", "nt", "rk", "rn", "ld", "lk", "mb", "st", "sk", "rr", "ll", "nn", "ng", "shk", "rt", "zd", "lm", "rv"};
constexpr const char *kCodas[] = {"n", "r", "s", "l", "k", "m", "sh", "t", "th", "nd", "rn", "sk", "x", "v", "d", "ng"};
// How a people ends the name of a place, as "-ham" or "-grad" do.
constexpr const char *kEndings[] = {"ar", "en", "ona", "ica", "um", "eth", "ur", "ila", "oth", "ava", "ek", "im", "ora", "ash", "und", "ovi", "esh", "ali", "ost", "una"};

// The sounds a people uses. Indices into the tables above.
struct Speech {
    int onsets[10], vowels[6], middles[4], codas[6], endings[4];
    int open = 40;     // of 100 names, those that end on a vowel
    int middle = 25;   // of 100 joins between syllables, those with two consonants
    int ending = 30;   // of 100 names, those with one of its place endings
};

template <size_t N, size_t M>
void draw(int (&into)[N], const char *const (&)[M], uint64_t &st) {
    static_assert(N <= M, "more sounds than there are");
    for (size_t i = 0; i < N; ++i) {
        int k = 0;
        do k = static_cast<int>(splitmix64(st) % M);
        while (std::find(into, into + i, k) != into + i);
        into[i] = k;
    }
}

template <size_t N, size_t M>
void drift(int (&of)[N], const char *const (&)[M], uint64_t &st) {
    const int k = static_cast<int>(splitmix64(st) % M);
    const size_t at = splitmix64(st) % N;
    if (std::find(of, of + N, k) == of + N) of[at] = k;
}

Speech first_speech(uint64_t seed) {
    Speech s{};
    uint64_t st = hash64(seed ^ 0x5BEEC4A11ull);
    draw(s.onsets, kOnsets, st);
    draw(s.vowels, kVowels, st);
    draw(s.middles, kMiddles, st);
    draw(s.codas, kCodas, st);
    draw(s.endings, kEndings, st);
    s.open = 25 + static_cast<int>(splitmix64(st) % 40);
    s.middle = 10 + static_cast<int>(splitmix64(st) % 35);
    s.ending = 15 + static_cast<int>(splitmix64(st) % 35);
    return s;
}

// A people that left another speaks as it did but for a few sounds: about a quarter of them, so
// that its places still sound related, and those of a people twice removed less so.
Speech speech_of(const Society &s, uint64_t seed, int32_t people) {
    std::vector<int32_t> line;  // from this people up to the first
    for (int32_t id = people; id >= 0 && line.size() < 64;) {
        line.push_back(id);
        const People *p = s.people_of(id);
        id = p ? p->parent : -1;
    }
    Speech speech = first_speech(seed);
    if (line.empty()) return speech;
    line.pop_back();  // the first people speak the first speech
    for (auto id = line.rbegin(); id != line.rend(); ++id) {
        uint64_t st = hash64(seed ^ (0xD1A1EC7ull + static_cast<uint64_t>(*id)) * 0x9E3779B97F4A7C15ull);
        for (int i = 0; i < 3; ++i) drift(speech.onsets, kOnsets, st);
        for (int i = 0; i < 2; ++i) drift(speech.vowels, kVowels, st);
        drift(speech.middles, kMiddles, st);
        drift(speech.codas, kCodas, st);
        for (int i = 0; i < 2; ++i) drift(speech.endings, kEndings, st);
        speech.open = std::clamp(speech.open + static_cast<int>(splitmix64(st) % 21) - 10, 15, 75);
        speech.ending = std::clamp(speech.ending + static_cast<int>(splitmix64(st) % 21) - 10, 10, 60);
    }
    return speech;
}

bool vowel(char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u'; }

std::string capital(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return s;
}

constexpr size_t kLongest = 9;  // letters in a word of a name

std::string say_once(const Speech &sp, uint64_t &st) {
    const auto below = [&](int percent) { return static_cast<int>(splitmix64(st) % 100) < percent; };
    const int syllables = 1 + (below(78) ? 1 : 0) + (below(28) ? 1 : 0);
    std::string out;
    for (int i = 0; i < syllables; ++i) {
        if (i > 0 && below(sp.middle)) out += kMiddles[sp.middles[splitmix64(st) % 4]];
        else if (i > 0 || !below(12)) out += kOnsets[sp.onsets[splitmix64(st) % 10]];
        out += kVowels[sp.vowels[splitmix64(st) % 6]];
    }
    if (below(sp.ending) || syllables == 1) {
        const std::string end = kEndings[sp.endings[splitmix64(st) % 4]];
        if (vowel(out.back()) && vowel(end[0])) out += kCodas[sp.codas[splitmix64(st) % 6]];
        out += end;
    } else if (!below(sp.open)) {
        out += kCodas[sp.codas[splitmix64(st) % 6]];
    }
    // Three of a letter, or a tangle of consonants, is no name.
    for (size_t i = 2; i < out.size(); ++i)
        if (out[i] == out[i - 1] && out[i] == out[i - 2]) out.erase(i--, 1);
    return capital(out);
}

std::string say(const Speech &sp, uint64_t key) {
    uint64_t st = hash64(key);
    std::string out;
    do out = say_once(sp, st);
    while (out.size() > kLongest);
    return out;
}

// "Paika" of "New Paika", "Upper Paika" or "Paika Ford": what a name is built on.
std::string root_of(const std::string &name) {
    std::string out = name;
    for (const char *before : {"New ", "Upper ", "Lower ", "High "})
        if (out.rfind(before, 0) == 0) out = out.substr(std::string(before).size());
    const size_t space = out.rfind(' ');
    return space == std::string::npos ? out : out.substr(0, space);
}

}  // namespace

uint64_t NameBook::print(const std::string &name) {
    std::string low = name;
    for (char &c : low) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    uint64_t h = 1469598103934665603ull;
    fnv1a(h, low.data(), low.size());
    return h;
}

std::string choose_place_name(const Society &s, SocietyWorld &world, const Group &g, const Group *parent) {
    const uint64_t seed = world.seed();
    uint64_t st = hash64(seed ^ (0x91ACE00000000ull + static_cast<uint64_t>(g.id)) * 0x9E3779B97F4A7C15ull);
    const Speech speech = speech_of(s, seed, g.people);
    const std::string region = region_name(seed, world.grid().center(g.cell), &s.names);
    const auto free = [&](const std::string &name) {
        if (name.empty() || name.size() < 3 || name == region || s.names.used.count(NameBook::print(name))) return false;
        return std::none_of(s.peoples.begin(), s.peoples.end(), [&](const People &p) { return p.name == name; });
    };
    // About one in four is named after something: where they came from, the land, or who led them.
    if (splitmix64(st) % 100 < 26) {
        const LandYield &y = world.land(g.cell);
        const std::string from = parent && !parent->name.empty() ? root_of(parent->name) : std::string();
        const std::string leader = capital(person_name(seed, hash64(st ^ 0x1EADull)));
        const std::string word = say(speech, splitmix64(st));
        const double rise_m = parent ? world.height_m(g.cell) - world.height_m(parent->cell) : 0.0;
        std::vector<std::string> forms;
        if (!from.empty()) {
            forms.push_back("New " + from);
            if (y.river && std::fabs(rise_m) > 40.0 && world.distance_km(g.cell, parent->cell) < 150.0)
                forms.push_back((rise_m > 0.0 ? "Upper " : "Lower ") + from);
        }
        if (y.river) forms.insert(forms.end(), {word + " Ford", leader + "'s Ford"});
        if (y.coast) forms.insert(forms.end(), {word + " Haven", leader + "'s Landing"});
        if (y.lake_shore) forms.push_back(word + " Mere");
        if (world.height_m(g.cell) > 900.0) forms.insert(forms.end(), {"High " + word, word + " Hill"});
        forms.push_back(leader + (splitmix64(st) % 2 ? "'s Hearth" : "'s Rest"));
        const size_t first = splitmix64(st) % forms.size();
        for (size_t i = 0; i < forms.size(); ++i)
            if (const std::string &name = forms[(first + i) % forms.size()]; free(name)) return name;
    }
    for (int tries = 0; tries < 400; ++tries)
        if (const std::string name = say(speech, splitmix64(st)); free(name)) return name;
    // A world with every short name taken: two words, which can't run out.
    for (;;)
        if (const std::string name = say(speech, splitmix64(st)) + " " + say(speech, splitmix64(st)); free(name)) return name;
}

std::string choose_people_name(const Society &s, uint64_t seed, int32_t id) {
    const Speech speech = speech_of(s, seed, id);
    uint64_t st = hash64(seed ^ (0x9E0000ull + static_cast<uint64_t>(id)) * 0x9E3779B97F4A7C15ull);
    std::string name;
    for (int tries = 0; tries < 400; ++tries) {
        name = say(speech, splitmix64(st));
        if (name.size() >= 4 && !s.names.used.count(NameBook::print(name)) &&
            std::none_of(s.peoples.begin(), s.peoples.end(), [&](const People &p) { return p.name == name; }))
            break;
    }
    return name;
}

// What a people calls an animal nobody can account for: a word of their own speech.
std::string choose_beast_name(const Society &s, uint64_t seed, int32_t people, int32_t population) {
    const Speech speech = speech_of(s, seed, people);
    uint64_t st = hash64(seed ^ (0xBEA57000ull + static_cast<uint64_t>(population) * 977u + static_cast<uint64_t>(people)) * 0x9E3779B97F4A7C15ull);
    std::string name;
    for (int tries = 0; tries < 400; ++tries) {
        name = say(speech, splitmix64(st));
        if (name.size() >= 4 && !s.names.used.count(NameBook::print(name)) &&
            std::none_of(s.peoples.begin(), s.peoples.end(), [&](const People &p) { return p.name == name; }) &&
            std::none_of(s.legends.lore.begin(), s.legends.lore.end(), [&](const legends::Lore &l) { return l.name == name; }))
            break;
    }
    return name;
}

void name_places(Society &s, SocietyWorld &world) {
    for (const Group &g : s.groups)
        if (!g.name.empty()) s.names.used.insert(NameBook::print(g.name));
    for (Group &g : s.groups) {
        if (!g.name.empty()) continue;
        g.name = choose_place_name(s, world, g, s.group(g.parent));
        s.names.used.insert(NameBook::print(g.name));
    }
}

}  // namespace societas
