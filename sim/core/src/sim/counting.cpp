// Technology web Phase 6: what records and money do, and loans (sim/counting.h, sim/culture.h).
#include <algorithm>
#include <cmath>
#include <vector>

#include "society_internal.h"

namespace societas {

namespace counting {

void Accounts::save(ByteWriter &w) const {
    w.put(made);
    w.put(repaid);
    w.put(defaulted);
    w.put(put_off);
    w.put(food_lent);
    w.put(food_repaid);
    w.put(food_lost);
    w.put(crafts_lost);
    w.put<uint8_t>((told_loan ? 1 : 0) | (told_default ? 2 : 0));
    w.put(static_cast<uint32_t>(debts.size()));
    for (const Debt &d : debts) {
        w.put(d.creditor);
        w.put(d.debtor);
        w.put(d.creditor_people);
        w.put(d.debtor_people);
        w.put(d.lent);
        w.put(d.owed);
        w.put(d.repaid);
        w.put(d.since_years);
        w.put(d.due_years);
        w.put(static_cast<uint8_t>(d.state));
        w.put(d.put_off);
    }
}

bool Accounts::load(ByteReader &r) {
    const auto amount = [&](double &v) { return r.get(v) && std::isfinite(v) && v >= 0.0; };
    uint8_t told = 0;
    uint32_t n = 0;
    if (!r.get(made) || !r.get(repaid) || !r.get(defaulted) || !r.get(put_off) || !amount(food_lent) || !amount(food_repaid) ||
        !amount(food_lost) || !r.get(crafts_lost) || !r.get(told) || told > 3 || !r.get(n) || n > r.remaining() / 50)
        return false;
    told_loan = (told & 1) != 0;
    told_default = (told & 2) != 0;
    debts.assign(n, Debt{});
    for (Debt &d : debts) {
        uint8_t state = 0;
        if (!r.get(d.creditor) || !r.get(d.debtor) || !r.get(d.creditor_people) || !r.get(d.debtor_people) || !amount(d.lent) ||
            !amount(d.owed) || !amount(d.repaid) || !r.get(d.since_years) || !std::isfinite(d.since_years) || !r.get(d.due_years) ||
            !std::isfinite(d.due_years) || !r.get(state) || state > kLastDebtState || !r.get(d.put_off))
            return false;
        d.state = static_cast<DebtState>(state);
    }
    return true;
}

}  // namespace counting

namespace detail {

using namespace culture;
using counting::Debt;
using counting::DebtState;

// --- What the crafts of memory do ---------------------------------------------------------------------

double record_level(const Group &g) {
    const auto &u = g.culture.use;
    return std::max({kTallyRecord * u[kTallies], kKnotRecord * u[kKnots], static_cast<double>(u[kWriting])});
}

double money_level(const Group &g) {
    return std::max(kShellMoney * g.culture.use[kShellMoneyUse], static_cast<double>(g.culture.use[kCoin]));
}

double keeper_want(const Group &g) {
    const auto &u = g.culture.use;
    return g.population * (kMemoryKeepers * u[kMemoryKeeping] + kScribes * u[kWriting] + kTeachers * u[kSchools]);
}

double teaching_strength(const Group &g) {
    const double want = keeper_want(g);
    if (want <= 0.0) return 0.0;
    const double school = g.culture.uses(kSchools) ? 1.0 : kOralTeaching;
    return school * std::clamp(g.culture.keepers / want, 0.0, 1.0);
}

// --- Credit -------------------------------------------------------------------------------------------

namespace {

std::string people_named(const Ctx &x, int32_t people) { return who(x, people); }

// Whether `from` would lend to `to`, and at what rate: kin villages on trust, strangers only where there is
// money or a written or knotted count between them, a peace, and enough of each other's speech.
bool will_lend(const Ctx &x, const Group &from, const Group &to, double &interest) {
    if (from.survival.mobile() || to.survival.mobile() || from.merged != to.merged) return false;
    if (to.culture.standing < counting::kStandingNeeded) return false;
    const People *fp = x.s.people_of(from.people);
    const bool league = from.people == to.people && fp && fp->culture.polity == Polity::League;  // on the league's word
    if (!league && !from.culture.uses(kLending)) return false;
    if (from.people == to.people) {
        interest = 0.0;
        return true;
    }
    if (money_level(from) < kUsed * kShellMoney && std::min(record_level(from), record_level(to)) < kUsed * kKnotRecord)
        return false;
    const int32_t lo = std::min(from.people, to.people), hi = std::max(from.people, to.people);
    for (const Contact &c : x.s.contacts)
        if (c.a == lo && c.b == hi) {
            if (c.war || !c.current) return false;
            interest = counting::kInterest;
            return understanding(x.s, from.people, to.people, x.now) >= 0.4;
        }
    return false;
}

void close_debt(Ctx &x, Debt &d, DebtState state) {
    d.state = state;
    d.due_years = x.now;  // when it was settled
}

void broken(Ctx &x, Debt &d, Group *from, Group *to) {
    Society &s = x.s;
    counting::Accounts &a = s.accounts;
    const double short_of = std::max(0.0, d.owed - d.repaid);
    close_debt(x, d, DebtState::Defaulted);
    ++a.defaulted;
    a.food_lost += short_of;
    if (to) to->culture.standing = std::max(0.0f, to->culture.standing - counting::kStandingBroken);
    if (d.creditor_people != d.debtor_people) {
        const int32_t lo = std::min(d.creditor_people, d.debtor_people), hi = std::max(d.creditor_people, d.debtor_people);
        for (Contact &c : s.contacts)
            if (c.a == lo && c.b == hi) {
                double &grudge = d.creditor_people == c.a ? c.culture.grudge_a : c.culture.grudge_b;
                grudge = std::min(1.0, grudge + 0.15);
                c.culture.familiar = std::max(0.0, c.culture.familiar - 0.05);
            }
    }
    if (a.told_default || !from || !to) return;
    a.told_default = true;
    RecordEntry e;
    e.years = x.now;
    e.kind = RecordKind::Culture;
    e.title = sentence(town(*to)) + " cannot repay " + town(*from);
    e.text = "Food for " + people_words(d.lent * 4.0) + " for a season went to " + town_in(*to) + ". " +
             (d.repaid > 0.0 ? "Only part of what was owed has come back." : "Nothing has come back.");
    e.cause = "No harvest left them enough to give back what they borrowed.";
    e.effect = "The lender has lost it. Nobody will soon lend to " + town_in(*to) +
               (d.creditor_people != d.debtor_people ? ", and " + people_named(x, d.creditor_people) + " remember it." : ".");
    e.has_place = true;
    e.place = x.world.grid().center(to->cell);
    e.people = to->people;
    s.add(e);
}

// After a harvest, those who owe give back what they can spare.
void settle(Ctx &x) {
    Society &s = x.s;
    counting::Accounts &a = s.accounts;
    for (Debt &d : a.debts) {
        if (d.state != DebtState::Owing || x.now < d.due_years) continue;
        Group *from = s.group(d.creditor), *to = s.group(d.debtor);
        if (!from || from->population <= 0.0) {
            // Nobody left to repay: the loan lapses, and that is no mark against the borrower.
            close_debt(x, d, DebtState::Defaulted);
            ++a.defaulted;
            a.food_lost += std::max(0.0, d.owed - d.repaid);
            continue;
        }
        if (!to || to->population <= 0.0) {
            broken(x, d, from, to);
            continue;
        }
        const double spare = std::max(0.0, to->stores - counting::kRepayKeeps * to->population);
        const double paid = move_food(*to, *from, std::min(spare, d.owed - d.repaid));
        d.repaid += paid;
        a.food_repaid += paid;
        if (d.owed - d.repaid <= 1e-6) {
            close_debt(x, d, DebtState::Repaid);
            ++a.repaid;
            to->culture.standing = std::min(1.0f, to->culture.standing + counting::kStandingPaid);
            if (People *p = s.people_of(to->people); p && d.creditor_people == d.debtor_people)
                p->culture.legitimacy = std::min(1.0, p->culture.legitimacy + 0.002);
        } else if (x.now >= d.due_years + 1.0) {
            // Custom or written law gives one more year, once.
            if (!d.put_off && (to->culture.uses(kWrittenLaw) || to->culture.uses(kMemoryKeeping))) {
                d.put_off = 1;
                d.due_years = x.now + 1.0;
                ++a.put_off;
            } else {
                broken(x, d, from, to);
            }
        }
    }
    a.debts.erase(std::remove_if(a.debts.begin(), a.debts.end(),
                                 [&](const Debt &d) { return d.state != DebtState::Owing && x.now - d.due_years > counting::kClosedKept; }),
                  a.debts.end());
}

// Villages that look short borrow from a neighbour with food to spare.
void lend(Ctx &x) {
    Society &s = x.s;
    counting::Accounts &a = s.accounts;
    if (s.links.empty() && !s.aggregates.any) return;
    std::vector<int32_t> at(static_cast<size_t>(std::max(0, s.next_group)), -1);
    for (size_t i = 0; i < s.groups.size(); ++i)
        if (s.groups[i].id >= 0 && s.groups[i].id < s.next_group) at[static_cast<size_t>(s.groups[i].id)] = static_cast<int32_t>(i);
    std::vector<uint8_t> owes(s.groups.size(), 0), lending(s.groups.size(), 0);
    auto index = [&](int32_t id) { return id >= 0 && id < s.next_group ? at[static_cast<size_t>(id)] : -1; };
    for (const Debt &d : a.debts) {
        if (d.state != DebtState::Owing) continue;
        if (const int32_t i = index(d.debtor); i >= 0) owes[static_cast<size_t>(i)] = 1;
        if (const int32_t i = index(d.creditor); i >= 0) ++lending[static_cast<size_t>(i)];
    }
    // Each short village's best lender among its links: the most to spare.
    std::vector<int32_t> lender(s.groups.size(), -1);
    std::vector<double> best(s.groups.size(), 0.0), rate(s.groups.size(), 0.0);
    const auto spare_of = [](const Group &g) {
        return g.stores - g.population * std::min(peoples::kKeepYears, 0.8 * way_store_years(g.way));
    };
    const auto is_short = [&](size_t to) {
        const Group &g = s.groups[to];
        return !owes[to] && g.food_year < counting::kShortFrom && g.econ.hungry_year;
    };
    const auto offer = [&](size_t from, size_t to, const TradeLink *l) {
        const Group &need = s.groups[to], &give = s.groups[from];
        if (from == to || !is_short(to) || lending[from] >= counting::kOpenAsLender || give.food_year < 1.0) return;
        const double spare = spare_of(give);
        double interest = 0.0;
        if (spare <= best[to] || !will_lend(x, give, need, interest) || (l && !link_closed(x, *l).empty())) return;
        lender[to] = static_cast<int32_t>(from);
        best[to] = spare;
        rate[to] = interest;
    };
    for (const TradeLink &l : s.links) {
        const int32_t ia = index(l.a), ib = index(l.b);
        if (ia < 0 || ib < 0) continue;
        offer(static_cast<size_t>(ia), static_cast<size_t>(ib), &l);
        offer(static_cast<size_t>(ib), static_cast<size_t>(ia), &l);
    }
    // Off screen there are no links between villages: a region's villages lend among themselves.
    if (s.aggregates.any) {
        std::vector<std::pair<int32_t, size_t>> away;  // region, village
        for (size_t i = 0; i < s.groups.size(); ++i)
            if (s.groups[i].merged && s.groups[i].population > 0.0) away.emplace_back(x.world.region_of(s.groups[i].cell), i);
        std::sort(away.begin(), away.end());
        for (size_t first = 0, last = 0; first < away.size(); first = last) {
            while (last < away.size() && away[last].first == away[first].first) ++last;
            // The few with the most to spare are the ones asked.
            std::vector<std::pair<double, size_t>> givers;
            for (size_t k = first; k < last; ++k) {
                const Group &g = s.groups[away[k].second];
                if (g.culture.uses(kLending) && g.food_year >= 1.0) givers.emplace_back(-spare_of(g), away[k].second);
            }
            std::sort(givers.begin(), givers.end());
            if (givers.size() > 4) givers.resize(4);
            for (size_t k = first; k < last; ++k)
                for (const auto &[spare, from] : givers) offer(from, away[k].second, nullptr);
        }
    }
    for (size_t to = 0; to < s.groups.size(); ++to) {
        if (lender[to] < 0) continue;
        const size_t from = static_cast<size_t>(lender[to]);
        if (lending[from] >= counting::kOpenAsLender) continue;
        Group &need = s.groups[to], &give = s.groups[from];
        const double spare = give.stores - give.population * std::min(peoples::kKeepYears, 0.8 * way_store_years(give.way));
        const double want = need.population * std::min(counting::kBorrowMost, counting::kShortFrom - need.food_year);
        const double amount = move_food(give, need, std::min(want, spare * counting::kLendShare));
        if (amount < 1.0) continue;  // (a sack or two isn't worth remembering)
        ++lending[from];
        Debt d;
        d.creditor = give.id;
        d.debtor = need.id;
        d.creditor_people = give.people;
        d.debtor_people = need.people;
        d.lent = amount;
        d.owed = amount * (1.0 + rate[to]);
        d.since_years = x.now;
        d.due_years = x.now + 1.0;
        a.debts.push_back(d);
        ++a.made;
        a.food_lent += amount;
        update_outlook(x, need);
        if (a.told_loan) continue;
        a.told_loan = true;
        RecordEntry e;
        e.years = x.now;
        e.kind = RecordKind::Culture;
        e.title = sentence(town(give)) + " lends food to " + town(need) + " against its harvest";
        e.text = "Food for " + people_words(amount * 4.0) + " for a season goes from " + town_in(give) + " to " + town_in(need) +
                 ", to be given back after a harvest.";
        e.cause = "The year ahead looked short at " + town_in(need) + ", and " + town_in(give) + " had food to spare.";
        e.effect = "Nothing new is made: the lender goes without until it is repaid, and loses it if it never is.";
        e.has_place = true;
        e.place = x.world.grid().center(need.cell);
        e.people = need.people;
        s.add(e);
    }
}

}  // namespace

void seasonal_credit(Ctx &x) {
    settle(x);
    lend(x);
    // A village's name for giving back heals, a little each season.
    const float heals = counting::kStandingHeals / static_cast<float>(people::kSeasons);
    for (Group &g : x.s.groups)
        g.culture.standing += std::clamp(counting::kStandingNew - g.culture.standing, -heals, heals);
}

// Keepers are trained over years, and go back to the fields in hungry ones.
void yearly_keepers(Ctx &x) {
    for (Group &g : x.s.groups) {
        GroupCulture &c = g.culture;
        const double want = keeper_want(g);
        if (g.econ.hungry_year)
            c.keepers *= static_cast<float>(1.0 - kKeepersLostHungry);
        else
            c.keepers = static_cast<float>(c.keepers + (want - c.keepers) * kApprenticeYear);
        c.keepers = std::clamp(c.keepers, 0.0f, static_cast<float>(std::max(0.0, g.population) * 0.1));
    }
}

}  // namespace detail

}  // namespace societas
