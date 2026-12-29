# Let Life Unfold (Sprint 5)

Started from `main` at `9e3f383e`, Windows. The Age of Life is now one film from the world as built to the first people. How it works is in [the age of life](../age-of-life.md).

## What changed

- No stop between chapters to shape the planet. A chapter's last picture is held while its explanation is read, then looked at without words for five seconds.
- One caption line in a fixed place under a stable chapter name. A line stays at least 1.2 s plus 0.33 s a word (3 s at least), in real seconds at both speeds.
- The close views' lines now show while the camera flies. Before, they were written into a card that stayed hidden until the chapter's name arrived, so most of the sea and oxygen lines were never seen.
- While paused, `Esc` or **Menu** opens the menu. The old way to it (a stop between chapters) is gone.
- Shorter chapter explanations (`eon.cpp`, `ages.cpp`). Worlds already saved keep the words they were saved with.
- The **Begin the age of life** panel no longer promises shaping along the way.

![A chapter held](let-life-unfold/chapter.jpg)

![Its forest](let-life-unfold/forest.jpg)

## Measured

The real game was driven from its title by a script outside the repository: New Game, Create planet, Begin the age of life (leaving the start to nature), to Chronicles. Seed and settings were the defaults, with saves in a folder of their own.

| Run | Click to camera moving | Film |
| --- | --- | --- |
| Normal speed, with a pause and the menu | 1.30 s | 380 s, six chapters |
| Three times speed | 1.38 s | 172 s |
| `Esc` in the second chapter | 1.32 s | the naming page 3 s later |

In the first two runs every caption stayed at least its reading time. All three ended in Chronicles with the ages' stage put away.

## Checks

The native suite (720 tests) and every smoke stage pass. The audio and flow stages ran over their usual times on this machine; with nothing else running, `main` at `9e3f383e` took 82 s and 232 s for them and this branch 82 s and 245 s. The added seconds are the new flow checks, which wait for lines to be read.

## Saves

The save format is unchanged. A world saved with changes made in an age keeps them. If such changes leave no way on, the age is put back as it was before them and the film says so.

## Limits and what is left

- Six-chapter worlds were watched through the real title. Seven chapters (with a hard age) are covered by the flow test, which skips through them.
- Whether five seconds of landscape and the reading speed feel right is for the owner to judge. They are `LifeJourney.LOOK_S` and `LifeHud.READ_S` / `WORD_S`.
- Nobody listened to the sound of the whole film. The script's live runs were muted.
- The refusal path for an old save's changes was exercised by calling it in the flow test, not by a real save that is refused.
- The tool rules for ages (`toolbox.gd`, `ages::tool_rule`) can no longer be reached by a player. They were left in place.
- The last questions before naming (herd, crossing, refuge) still ask; they come after the last chapter.
