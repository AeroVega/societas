#pragma once
// The record's older pages. `Society::record` holds at most society::kMaxRecord entries, and the
// rules and the map read only those. An entry it lets go moves here instead of being lost.
//
// Nothing in the simulation reads the archive back, so it cannot change what happens. It is saved
// with the world (save version 72), and it is copied with the society into every snapshot, so the
// full pages are shared between copies and only the page being written is duplicated.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace societas {

struct RecordEntry;
class ByteWriter;
class ByteReader;

class RecordArchive {
public:
    // Two tiers. Every entry let go joins the recent pages. When those are full the oldest
    // page goes. Its turning points (`lasting`), the first of each kind still held, and any
    // entry that a kept one names as its cause move to the lasting pages; the rest is
    // forgotten and counted. When the lasting pages are full too, their oldest page goes.
    static constexpr size_t kPage = 256;
    static constexpr size_t kMaxPages = 80;
    static constexpr size_t kMaxLastingPages = 32;
    static constexpr size_t kMax = kPage * kMaxPages;
    static constexpr size_t kMaxLasting = kPage * kMaxLastingPages;
    // A war, a new people, a first meeting, an upheaval, a town reached, what the person did.
    static bool lasting(const RecordEntry &entry);

    // `live`: the record the entry is leaving, whose causes are kept like the archive's own.
    void push(const RecordEntry &entry, const std::vector<RecordEntry> *live = nullptr);
    size_t size() const { return lasting_.size() + recent_.size(); }
    uint64_t dropped() const { return dropped_; }                  // forgotten, of any sort
    uint64_t dropped_lasting() const { return dropped_lasting_; }  // of those, turning points
    void clear();
    // Entries in the order they were let go (not the order they happened: open and protected
    // entries leave late). Sort by id for the order of writing.
    template <class F> void for_each(F &&f) const {
        lasting_.for_each(f);
        recent_.for_each(f);
    }
    const RecordEntry *find(int32_t id) const;

    void save(ByteWriter &w) const;
    bool load(ByteReader &r, int32_t next_record);

private:
    using Page = std::vector<RecordEntry>;
    struct Tier {
        std::vector<std::shared_ptr<const Page>> full;
        std::shared_ptr<Page> open;

        void push(const RecordEntry &entry);
        size_t size() const;
        const RecordEntry *find(int32_t id) const;
        template <class F> void for_each(F &&f) const {
            for (const auto &page : full)
                for (const auto &e : *page) f(e);
            if (open)
                for (const auto &e : *open) f(e);
        }
    };
    void push_lasting(const RecordEntry &entry);

    Tier lasting_, recent_;
    uint64_t dropped_ = 0, dropped_lasting_ = 0;
};

}  // namespace societas
