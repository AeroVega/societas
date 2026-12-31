# Research questions and scorecards

Planned, not started. It builds on the [research station](../research-station.md), commissioned on Tachi on December 30, 2026.

**Goal:** the owner asks a question about the game, the station runs it over several worlds, and a short scorecard answers it with the evidence beside it.

## Work

1. **Choose the first two or three questions with the owner.** Examples: how much do 200-year populations and settlement counts differ across seeds; which practices do most worlds never reach, and by which year; did a named change move either. Each question names its measurements, seeds, horizon and what would count as a different answer, before any run.
2. **Keep questions durably on Laconia.** A question is a validated file that expands into ordinary work units, so the queue, retries and results stay as they are. Its ID names one content for ever, as a work unit's does.
3. **Drain the queue with one command,** one job at a time. It stops at the first thermal stop, guard refusal or unreachable worker, and retries nothing by itself.
4. **Write a comparative scorecard:** for each measurement the median, range and number of worlds, two arms side by side on the same seeds and machine, and the failed or missing jobs named. It states when the difference is smaller than the spread between seeds. It recommends no change.
5. **Back up the queue,** or say plainly where its only copy is.

## Limits

- The same commissioned envelope: two threads, one processor's quota, 1 GiB, 120 s a job, the guard on. A question that needs more waits for the owner.
- Folding@home stops and starts stay the owner's, by hand.
- Comparing two versions of the game needs both runners on Tachi, each from a `main` build or a CI run started by hand on a branch. The worker holds one runner today; keeping one per commit, checked by hash, is part of this sprint.
- Results within one comparison come from one machine. The 0.8% gap between Windows and Linux is not a game difference.
- No broad balance changes, no automatic optimizer, no background service.

## Done when

The owner reads one scorecard from real Tachi runs and can say what it answers and what it does not.
