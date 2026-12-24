#pragma once
#include <functional>

namespace societas {

// One process-wide pool of worker threads for the simulation (technical design
// 4.2: the render thread is never starved). Sprint 12 (review A3): parallel_for
// used to start and join raw threads on every call, about 345 a second at
// geological speed, and the climate and life hard-coded 8 of them.
//
// The pool has parallel_threads() threads in all, the calling thread included,
// so parallel_threads() - 1 workers wait in the background. SimRunner sets it
// from its worker count; the default leaves half the hardware threads to Godot.
int parallel_threads();
void set_parallel_threads(int threads);
// Stops and joins the pool's worker threads (safe outside Windows' loader lock,
// e.g. from GDExtension uninitialize before the DLL is unmapped). Subsequent
// parallel_for calls run inline unless set_parallel_threads() restarts workers.
void shutdown_parallel();

// Runs fn(begin, end) over [0, n) in up to `chunks` contiguous chunks of at
// least about min_chunk items. Each chunk writes only its own range, and the
// split depends only on n, chunks and min_chunk, never on how many threads run
// it or in what order, so results never depend on scheduling. The caller runs
// chunks too and returns when all are done. A call from inside a chunk runs
// inline.
void parallel_for(int n, int chunks, const std::function<void(int, int)> &fn, int min_chunk = 4096);

}  // namespace societas
