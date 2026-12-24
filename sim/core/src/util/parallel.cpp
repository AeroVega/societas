#include "societas/util/parallel.h"

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace societas {

namespace {

thread_local bool tl_in_chunk = false;

// One call's work: its chunks are claimed by index, by the caller and by any
// worker, until none are left. `done` and `users` are guarded by `m`; the
// caller returns only when every chunk is done and no worker still holds the job.
struct Job {
    const std::function<void(int, int)> *fn = nullptr;
    int n = 0, chunk = 0, chunks = 0;
    std::atomic<int> next{0};
    std::mutex m;
    std::condition_variable changed;
    int done = 0;
    int users = 0;

    // Runs one chunk if any is left; false when all are claimed.
    bool run_one() {
        const int k = next.fetch_add(1);
        if (k >= chunks) return false;
        const int b = k * chunk, e = std::min(n, b + chunk);
        const bool was = tl_in_chunk;
        tl_in_chunk = true;
        (*fn)(b, e);
        tl_in_chunk = was;
        std::lock_guard<std::mutex> lock(m);
        if (++done == chunks) changed.notify_all();
        return true;
    }
};

class Pool {
public:
    explicit Pool(int threads) { resize(threads); }
    ~Pool() { stop(); }

    int threads() const { return threads_.load(); }

    void resize(int threads) {
        threads = std::clamp(threads, 1, 64);
        std::lock_guard<std::mutex> resize_lock(resize_m_);
        if (threads == threads_.load() && !workers_.empty()) return;
        stop();
        {
            std::lock_guard<std::mutex> lock(m_);
            stopping_ = false;
        }
        threads_.store(threads);
        for (int i = 1; i < threads; ++i) workers_.emplace_back([this] { work(); });
    }

    void shutdown() {
        std::lock_guard<std::mutex> resize_lock(resize_m_);
        stop();
        threads_.store(1);
    }

    void run(Job &job) {
        {
            std::lock_guard<std::mutex> lock(m_);
            jobs_.push_back(&job);
        }
        wake_.notify_all();
        while (job.run_one()) {
        }
        {
            std::lock_guard<std::mutex> lock(m_);
            jobs_.erase(std::remove(jobs_.begin(), jobs_.end(), &job), jobs_.end());
        }
        std::unique_lock<std::mutex> lock(job.m);
        job.changed.wait(lock, [&] { return job.done == job.chunks && job.users == 0; });
    }

private:
    void stop() {
        {
            std::lock_guard<std::mutex> lock(m_);
            stopping_ = true;
        }
        wake_.notify_all();
        for (auto &t : workers_) t.join();
        workers_.clear();
    }

    void work() {
        for (;;) {
            Job *job = nullptr;
            {
                std::unique_lock<std::mutex> lock(m_);
                wake_.wait(lock, [&] {
                    if (stopping_) return true;
                    for (Job *j : jobs_)
                        if (j->next.load() < j->chunks) return true;
                    return false;
                });
                if (stopping_) return;
                for (Job *j : jobs_)
                    if (j->next.load() < j->chunks) {
                        job = j;
                        // Counted while the job is still listed, so its caller
                        // (which unlists it first) waits for this worker too.
                        std::lock_guard<std::mutex> jl(j->m);
                        ++j->users;
                        break;
                    }
            }
            if (!job) continue;
            while (job->run_one()) {
            }
            std::lock_guard<std::mutex> jl(job->m);
            if (--job->users == 0) job->changed.notify_all();
        }
    }

    std::atomic<int> threads_{0};
    std::mutex resize_m_;
    std::mutex m_;
    std::condition_variable wake_;
    std::deque<Job *> jobs_;
    std::vector<std::thread> workers_;
    bool stopping_ = false;
};

int default_threads() {
    const unsigned hw = std::thread::hardware_concurrency();
    return std::clamp(static_cast<int>(hw == 0 ? 4 : hw / 2), 2, 16);
}

std::atomic<bool> g_pool_created{false};

// Never destroyed: in the game the core lives in a DLL, and a static
// destructor joining threads during the DLL's unload deadlocks on Windows'
// loader lock (Godot hung at exit). Call shutdown_parallel() from the
// GDExtension terminator before FreeLibrary unmaps the DLL.
Pool &pool() {
    static Pool *p = [] {
        Pool *created = new Pool(default_threads());
        g_pool_created.store(true, std::memory_order_release);
        return created;
    }();
    return *p;
}

}  // namespace

int parallel_threads() { return pool().threads(); }

void set_parallel_threads(int threads) { pool().resize(threads); }

void shutdown_parallel() {
    if (g_pool_created.load(std::memory_order_acquire)) pool().shutdown();
}

void parallel_for(int n, int chunks, const std::function<void(int, int)> &fn, int min_chunk) {
    if (n <= 0) return;
    chunks = std::max(1, std::min(chunks, n / std::max(1, min_chunk) + 1));
    const int size = (n + chunks - 1) / chunks;
    chunks = (n + size - 1) / size;
    if (chunks == 1 || tl_in_chunk || pool().threads() == 1) {
        for (int b = 0; b < n; b += size) fn(b, std::min(n, b + size));
        return;
    }
    Job job;
    job.fn = &fn;
    job.n = n;
    job.chunk = size;
    job.chunks = chunks;
    pool().run(job);
}

}  // namespace societas
