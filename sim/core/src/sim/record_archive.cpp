#include "societas/sim/record_archive.h"

#include <unordered_set>

#include "societas/sim/society.h"

namespace societas {

bool RecordArchive::lasting(const RecordEntry &e) {
    switch (e.kind) {
        case RecordKind::Arrival:
        case RecordKind::Named:
        case RecordKind::People:
        case RecordKind::Contact:
        case RecordKind::War:
        case RecordKind::Upheaval:
        case RecordKind::Beast:
        case RecordKind::Intervention:
        case RecordKind::River:
        case RecordKind::Harvest:
        case RecordKind::Ground:     return true;
        // A town reached or a role taken states why; a village joining one does not.
        case RecordKind::Settlement: return !e.cause.empty();
        default:                     return false;
    }
}

void RecordArchive::Tier::push(const RecordEntry &entry) {
    // A copy of this society may share the open page: it keeps what it had.
    if (!open)
        open = std::make_shared<Page>();
    else if (open.use_count() > 1)
        open = std::make_shared<Page>(*open);
    open->push_back(entry);
    if (open->size() < kPage) return;
    full.push_back(std::move(open));
    open.reset();
}

size_t RecordArchive::Tier::size() const {
    size_t n = open ? open->size() : 0;
    for (const auto &page : full) n += page->size();
    return n;
}

const RecordEntry *RecordArchive::Tier::find(int32_t id) const {
    for (const auto &page : full)
        for (const RecordEntry &e : *page)
            if (e.id == id) return &e;
    if (open)
        for (const RecordEntry &e : *open)
            if (e.id == id) return &e;
    return nullptr;
}

void RecordArchive::push_lasting(const RecordEntry &entry) {
    lasting_.push(entry);
    if (lasting_.full.size() <= kMaxLastingPages) return;
    dropped_ += lasting_.full.front()->size();
    dropped_lasting_ += lasting_.full.front()->size();
    lasting_.full.erase(lasting_.full.begin());
}

void RecordArchive::push(const RecordEntry &entry, const std::vector<RecordEntry> *live) {
    recent_.push(entry);
    if (recent_.full.size() <= kMaxPages) return;
    const std::shared_ptr<const Page> oldest = recent_.full.front();
    recent_.full.erase(recent_.full.begin());
    // A cause is older than what cites it, so whatever cites one of these is here, in a later page or in
    // the record.
    std::unordered_set<int32_t> cited;
    const auto cites = [&](const RecordEntry &e) {
        if (e.cause_record >= 0) cited.insert(e.cause_record);
    };
    for (const RecordEntry &e : *oldest) cites(e);
    recent_.for_each(cites);
    lasting_.for_each(cites);
    if (live)
        for (const RecordEntry &e : *live) cites(e);
    uint64_t kinds = 0;
    const auto bit = [](const RecordEntry &e) { return uint64_t{1} << static_cast<int>(e.kind); };
    lasting_.for_each([&](const RecordEntry &e) { kinds |= bit(e); });
    for (const RecordEntry &e : *oldest) {
        if (lasting(e) || !(kinds & bit(e)) || cited.count(e.id)) {
            kinds |= bit(e);
            push_lasting(e);
        }
        else
            ++dropped_;
    }
}

void RecordArchive::clear() {
    lasting_ = Tier();
    recent_ = Tier();
    dropped_ = dropped_lasting_ = 0;
}

const RecordEntry *RecordArchive::find(int32_t id) const {
    if (const RecordEntry *e = recent_.find(id)) return e;
    return lasting_.find(id);
}

void RecordArchive::save(ByteWriter &w) const {
    w.put(dropped_);
    w.put(dropped_lasting_);
    for (const Tier *tier : {&lasting_, &recent_}) {
        w.put(static_cast<uint32_t>(tier->size()));
        tier->for_each([&](const RecordEntry &e) { e.save(w); });
    }
}

bool RecordArchive::load(ByteReader &r, int32_t next_record) {
    clear();
    if (!r.get(dropped_) || !r.get(dropped_lasting_) || dropped_lasting_ > dropped_) return false;
    for (Tier *tier : {&lasting_, &recent_}) {
        uint32_t n = 0;
        const size_t most = (tier == &lasting_ ? kMaxLasting : kMax) + kPage;
        if (!r.get(n) || n > most) return false;
        for (uint32_t i = 0; i < n; ++i) {
            RecordEntry e;
            if (!e.load(r) || e.id < 0 || e.id >= next_record) return false;
            tier->push(e);
        }
    }
    return true;
}

}  // namespace societas
