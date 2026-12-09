# Kickoff: Reading the World

## Vision

Give the player a way to read a place better by spending time with it. Start with one river gauge that improves with use. The gauge reads the world; it does not change it.

## When to start

With [A Believable Landscape](a-believable-landscape.md) on `main`, build the gauge on its settled warning and HUD behavior. The first gauge does not depend on the Part 1 start-site picker.

## Build

Start from the then-current `main`. Read the existing flood forecast, warning flow, and save/load code before changing anything. Coordinate with A Believable Landscape before touching shared warning or HUD code. Do not edit either active kickoff.

- Start with a local gauge that shows rising water at one river. Show the reading on the map; put the cause and exact detail on demand, with a keyboard-accessible way to inspect it.
- Use a full observed flood season as the first upgrade rule to test. Once improved, the gauge can flag the same real risk earlier when existing simulation evidence supports it. Show why it became useful. Repeated clicks alone cannot improve the gauge.
- Keep the reading local, optional, and read-only. Preserve existing warnings and their causes. Do not pause or slow the clock, move the camera, or select a town. Do not change the forecast model to manufacture an earlier result.
- Leave further instruments, the homeland hook, and currency changes outside this first pass.

## Prove it

- Compare basic and improved readings on the same river and flood scenario. Show that the upgraded gauge surfaces the same genuine cause earlier. In a quiet comparison, it must not invent a warning.
- Verify the gauge does not interrupt time or camera control. Save and reopen a test world and confirm the local gauge retains its earned state.
- Show a new player the gauge without coaching. Check whether they can tell what it measures and what improved. Record the build, seed, save, results, and anything still unverified.
