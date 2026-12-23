// The age of life (sim/ages.h) as the view reads it: its chapters, where the
// journey stands, which tools the chapter allows, and what a change would do.
#include "sim_core.h"

#include "societas/sim/ages.h"
#include "societas/sim/eon.h"

using namespace godot;
using namespace societas_bindings;
namespace core = societas;

namespace {
String text(const std::string &s) { return String::utf8(s.c_str()); }
}  // namespace

void SimCore::begin_ages() { runner_->push(core::Command::of(core::CommandType::BeginAges)); }

// `stage` is the chapter the world stands at: a request made twice moves it once.
void SimCore::advance_age(int stage, bool to_the_end) {
    core::Command c = core::Command::of(core::CommandType::AdvanceAge);
    c.act = stage;
    c.flag = to_the_end;
    runner_->push(c);
}

void SimCore::restore_age() { runner_->push(core::Command::of(core::CommandType::RestoreAge)); }

PackedByteArray SimCore::get_texture_survival() const {
    PackedByteArray out;
    if (!held_->texture_survival) return out;
    out.resize(static_cast<int64_t>(held_->texture_survival->size()));
    std::copy(held_->texture_survival->begin(), held_->texture_survival->end(), out.ptrw());
    return out;
}
int64_t SimCore::get_texture_survival_key() const { return static_cast<int64_t>(held_->texture_survival_key); }

Array SimCore::chapters_array(const std::vector<core::Chapter> &chapters) {
    Array out;
    for (const core::Chapter &c : chapters) {
        Dictionary e;
        e["id"] = core::chapter_id(c.kind);
        e["kind"] = static_cast<int>(c.kind);
        e["years"] = c.years;
        e["place"] = to_godot(c.place);
        e["from"] = to_godot(c.from);
        e["to"] = to_godot(c.to);
        e["planet_scale"] = c.planet_scale;
        e["habitat"] = c.habitat;
        e["detail"] = c.detail;
        e["amount"] = c.amount;
        e["share"] = c.share;
        e["ice_share"] = c.ice_share;
        e["title"] = text(c.title);
        e["where"] = text(c.where);
        e["cause"] = text(c.cause);
        out.push_back(e);
    }
    return out;
}

Dictionary SimCore::journey_state(const core::Snapshot &s) const {
    const core::Snapshot::AgesView &j = s.journey;
    Dictionary d;
    const core::ChapterKind at = s.chapters[static_cast<size_t>(j.stage)].kind;
    d["stage"] = j.stage;
    d["id"] = core::chapter_id(at);
    d["edits"] = j.edits;
    d["shaped"] = j.shaped;
    d["settling"] = j.settling;
    d["can_restore"] = j.has_checkpoint && j.edits > 0;
    d["refusal"] = text(j.refusal);
    d["note"] = text(j.note);
    d["green_share"] = j.green_share;
    Dictionary tools;
    for (int i = 0; i < core::kAgeToolCount; ++i) {
        const auto tool = static_cast<core::AgeTool>(i);
        const core::ToolRule rule = core::ages::tool_rule(at, tool);
        Dictionary e;
        e["allowed"] = rule.allowed;
        e["limit"] = rule.limit;
        e["text"] = text(rule.text);
        tools[core::age_tool_id(tool)] = e;
    }
    d["tools"] = tools;
    d["outlook_behind"] = j.outlook_behind;
    if (j.outlook) {
        const core::AgesOutlook &o = *j.outlook;
        Dictionary e;
        e["ready"] = o.ready;
        e["valid"] = o.valid;
        e["reason"] = text(o.reason);
        e["note"] = text(o.note);
        e["green_before"] = o.green_before;
        e["green_share"] = o.green_share;
        PackedStringArray changes;
        for (const std::string &c : o.changes) changes.push_back(text(c));
        e["changes"] = changes;
        e["chapters"] = chapters_array(o.chapters);
        d["outlook"] = e;
    }
    return d;
}
