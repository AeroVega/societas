# Technology web Phase 6: counting, credit and rule

Branch `technology-web-counting-credit-rule`, from main at 1575df52 (PR #153). Phases 1 to 5 are merged.
Scenarios and risks below were written before implementation and tuning.

## Plan

Five increments, each validated before the next.

1. **Room in the web.** A village's known practices were 32 bits with 22 used. Every mask over practices
   becomes a set sized by the web itself. Saves already name each practice after the first 14 by its id.
2. **Counting and records.** Tallies, a season calendar, knotted cords, writing, common measures.
3. **Money and credit.** Goods-money and struck coin; lending food now for repayment after a harvest.
4. **Teaching and keepers.** Keepers of memory and schools, who take people from food work.
5. **Rule.** Councils and chiefs as before, a league of councils, customary and written law, and
   legitimacy that is earned and lost.

## Scenarios, written before implementation

| # | Scenario |
| --- | --- |
| 1 | A save from the Phase 5 build loads; practices beyond bit 31 survive save and reload with their annals. |
| 2 | **Different needs, different records.** A flood-plain farming town with a seat works out tallies and writing. A herding people works out knotted cords and never writes. |
| 3 | **Knows, does not take up.** A small remote village learns of writing and struck coin and uses neither; its page says why. |
| 4 | **A calendar pays.** The same village with a calendar in use lands more at harvest and loses less to flood than without. |
| 5 | **No prerequisite, no effect.** Without tallies or keepers the calendar is not used and changes nothing. |
| 6 | **Records keep stores.** A village with tallies loses less from its store than the same village without. |
| 7 | **Credit repaid.** A hungry village borrows food from a linked village with a surplus. The food leaves one store and arrives in the other. After the harvest the debt is paid, and the food in the two stores plus what was eaten adds up. |
| 8 | **Credit defaulted.** A debtor that cannot pay defaults: nothing is made from nothing, its standing falls, the creditor's people bear a grudge, and it is refused the next loan. |
| 9 | **Teaching takes hands.** A village with keepers or a school grows less food than the same village without. |
| 10 | **Lost and found again.** A hard taught craft, unused, unwritten, in an isolated village whose keepers die is lost. The same village with writing keeps it. A lost craft can be worked out again, faster than the first time. |
| 11 | **One land, two rules.** The same ground with a history of war and tribute gives a chief; with a history of trade between villages, a league or council. |
| 12 | **Rule can be refused.** A chief who takes from hungry villages loses legitimacy and is refused; one who feeds them keeps it. |
| 13 | No invention alone creates a government; no practice is granted to the world at once. |
| 14 | Same seed, same history; a saved and reloaded world continues bit for bit; watched and unwatched worlds still develop alike. |

## Regression risks

- Labour taken by keepers, or food moved by loans, lowers population or starves creditors.
- Debts that compound, or a repayment that takes a debtor's seed and kills the village.
- Records, calendars or money that make food or goods from nothing.
- Knowledge loss that strips common skills.
- Polity churn: forms changing every few years.
- Older saves failing to load (save version 68).
- Slower simulation or larger saves.

Tuning stops after three rounds per goal.
