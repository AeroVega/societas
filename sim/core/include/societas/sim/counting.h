#pragma once
#include <cstdint>
#include <vector>

#include "societas/util/binary_io.h"

// Technology web Phase 6 (docs/sprints/phase-6-counting-credit-rule.md): what one village owes another.
// A loan is food that leaves one store and arrives in another at once, to be paid back after a harvest.
// Nothing is created: the lender goes without until it is repaid, and loses it if it never is.
//
// Facts first:
// - Loans of grain against the harvest, recorded and settled after it, are among the oldest written
//   contracts (Mesopotamia); many peoples without writing kept them by witnesses, tallies or knots.
// - Debt that could not be paid was often put off or forgiven by custom or decree (Mesopotamian
//   clean-slate proclamations; the jubilee of Leviticus).
// Bends: one open debt a village, at most one season's shortfall, and no compounding.
namespace societas {
namespace counting {

enum class DebtState : uint8_t { Owing = 0, Repaid = 1, Defaulted = 2 };
constexpr uint8_t kLastDebtState = 2;

struct Debt {
    int32_t creditor = -1, debtor = -1;                // village ids
    int32_t creditor_people = -1, debtor_people = -1;  // as they were when it was made
    double lent = 0.0;    // food that moved then (person-years)
    double owed = 0.0;    // food to be given back
    double repaid = 0.0;  // of it, so far
    double since_years = 0.0, due_years = 0.0;
    DebtState state = DebtState::Owing;
    uint8_t put_off = 0;  // custom or law has given one more year
};

// The world's loans: the open ones, the last few closed, and totals since the first.
struct Accounts {
    std::vector<Debt> debts;
    int32_t made = 0, repaid = 0, defaulted = 0, put_off = 0;
    double food_lent = 0.0, food_repaid = 0.0, food_lost = 0.0;
    int32_t crafts_lost = 0;  // hard crafts forgotten (all villages, all told)
    bool told_loan = false, told_default = false;  // the record has told of the first of each
    void save(ByteWriter &w) const;
    bool load(ByteReader &r);
};

constexpr double kInterest = 0.1;        // more food back than went, between peoples; none between kin villages
constexpr double kShortFrom = 0.9;       // a village borrows when the year ahead feeds fewer than this
constexpr double kLendShare = 0.5;       // a lender parts with at most this share of its spare
constexpr double kBorrowMost = 0.3;      // and a borrower takes at most this many years of food a person
constexpr double kRepayKeeps = 0.6;      // years of food a person a debtor keeps back from repaying
constexpr int kOpenAsLender = 3;         // a village has at most this many open loans out
constexpr float kStandingNew = 0.5f;     // a village nobody has dealt with
constexpr float kStandingNeeded = 0.3f;  // below this nobody lends to it
constexpr float kStandingPaid = 0.15f;   // gained by paying back
constexpr float kStandingBroken = 0.4f;  // lost by not
constexpr float kStandingHeals = 0.01f;  // a year, back toward a new village's
constexpr double kClosedKept = 40.0;     // years a settled debt stays on the books for a place's page

}  // namespace counting
}  // namespace societas
