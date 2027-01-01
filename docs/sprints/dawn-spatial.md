# Dawn spatial searches on dense worlds

January 1, 2027. **Review before adoption.** The combined CPU gain was 1.08?. The 1.4? sprint target remains open. Both seeds retained their exact serialized histories over these windows. We have no measurement at 1500 for this change.

## What is shared

SocietyWorld owns bounded, disposable trees of cells, double travel costs and predecessors by origin. A hit restores the same search scratch in discovery order. Search and validation never populate a people's memory. Dawn still checks today's camps, rolls the same trip and scores, and applies losses, forgetting, contact, boat capability and reports separately. Departure uses the return horizon of 30 days internally but excludes everything beyond 26 days before scoring. With positive edge costs a longer search cannot improve any shorter path. A score tie uses cell ID. Only the serial scout phase can use this cache.

A change to a road, pass or shunned cell stamps both endpoints of its incident edges. A path newly entering the old frontier must cross an edge out of an already reached cell. Checking those cells catches cost decreases outside the tree too. Full travel resets clear the index. Copies and loads start cold. Eviction never changes the result. For R reached cells a hit costs O(R) instead of a fresh O(R log R) search on this bounded-degree grid. FIFO limits step storage to 64 MiB and origins to 16,384. Per-cell stamps, containers and allocator overhead are extra.

The existing sorted home index is built lazily for each stable set of locations. Scout encounters run in group order. Kin queries retain the old distance screen and first living relative per cell, with live population and supplies. A move, founding pass or compaction separates index lifetimes. A separate append-only membership list accelerates regional lookups during parting. No new saved data, historical aggregation, altered time steps or camera input.

## Checkpoints first

On Laconia, start with the Level 8 experimental refined Dawn saves from the post-172 investigation (acaa28f2). Reloading old seed 9 can clamp invalid imported quantities. Advance one year with the accounting correction (9807a0dc) to establish the new comparison roots. On 9 at 750 and 1000 and 7 at 1000, each new root survived a zero-step reload byte for byte. One more year after reload matched two continuous years from the original input. This does not reconstruct earlier provenance.

Use MinGW GCC 16.1.0 Windows x86-64 template_release, two simulation threads, fastest setting, attention off, no phase probes or audit traces. Both sides include the accounting correction. Each process loads the identical corrected save for that seed. Measure process CPU around core stepping only, excluding loading, hashing and saving. Peak working set includes loading through the end of stepping. Runs are sequential, reference / spatial / spatial / reference per seed, five years per process from 1001 to 1006. Compare SHA-256 of the complete final saves as well as state hashes. All four outputs per seed agree. In a separate continuity check, spatial runs of six uninterrupted years from the old inputs matched both five-year reference endpoints. Those checks overlapped test compilation and are excluded from timing.

| Seed | Final communities | Final population | Reference CPU s/year | Spatial CPU s/year | Speedup | Highest peak MiB, ref ? spatial |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 7,046 | 9,179,335 | 2.372 | 2.180 | 1.09? | 913 ? 979 |
| 9 | 7,063 | 10,091,176 | 2.498 | 2.336 | 1.07? | 919 ? 996 |

The two reference CPU totals on 7 were 12.2344 and 11.4844 seconds, spatial 11.5156 and 10.2812. On 9 they were 12.4688 and 12.5156, spatial 11.5469 and 11.8125. The ranges overlap on 7. Background load varied. These are small samples. The first three-year pilot with a 96 MiB route budget and scout contacts alone yielded 1.13? and 1.06? with peaks 111 MiB higher on each seed. The second round added kin and membership indexing, skipped non-improving edges and lowered the budget. The windows differ, so these runs cannot isolate each contribution.

## Review decision

Keep the accounting fix independent. Before accepting the added memory, measure how often dispatches actually reuse paths on return, how many trees are evicted or invalidated and how much time remains in scoring and local ecology. Compare indexes alone with retaining only the selected route and destination neighborhood. Any smaller representation still needs to detect cheaper paths outside the retained route. Defer broader stress tests and behavioral changes. A five-year continuation cannot establish long-run scaling.

Raw evidence on Geminus lives under `D:\Societas Research Archive\2027-01-01-dawn-spatial-9807a0dc`. Use the archived build/bench files from the repository root. Build each revision with `scons research target=template_release platform=windows use_mingw=yes -j8`, then `py -3.12 build/bench/link.py ref` on the accounting base and the same command with `fast` on the combined source. With both archived inputs in build/dense, run `py -3.12 build/bench/pair.py fresh 5 4` using a new output label. The first pilot launcher used an unresolved executable path and failed before timing. The archived launcher resolves it.
