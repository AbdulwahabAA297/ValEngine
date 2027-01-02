// The drills of this version in the program: weak places, one rank for each drill, more places to start from, the same round again, and the abilities of the
// enemies, in the editor and while one plays.
#include "app/app.h"
#include "trainer/drill_extra.h"
#include "trainer/rest.h"
#include <algorithm>

using namespace trainer;

namespace {
    constexpr const char* kUses[]{"Smoke", "Flash", "Recon", "Molly", "Slow"};
}

int App::rankNow() const { return drillRank >= 0 ? drillRank : int(settings.botsRank); }

// Before a drill of always begins: what its file asks for and the results say.
void App::dressDrill(DrillPlan& plan, const std::filesystem::path& file) {
    const std::string source = textOf(file.filename());
    drillRank = plan.rank;
    drillStarts.clear();
    if (!plan.also.empty()) {
        drillStarts.push_back({plan.start, plan.yaw});
        for (const DrillStart& s : plan.also) drillStarts.push_back(s);
    }
    drillLadder = plan.ladder;
    if (plan.ladder) drillRank = ladderOf(past(), source, rankNow()).rank;
    if (plan.weak) favourWeak(plan, past(), source);
}

// Of a drill with a ladder, after each round.
void App::climb() {
    if (!drillLadder || exercise() || drillFile.empty()) return;
    const int before = rankNow();
    const Ladder l = ladderOf(past(), textOf(drillFile.filename()), before);
    if (l.rank == before) return;
    notify(l.rank > before ? "Up. The next ones play like " + std::string(kRanks[size_t(l.rank)].name) + "." : "The next ones play like " + std::string(kRanks[size_t(l.rank)].name) + ".");
    drillClimbs = true;
}

// Each round of a drill may begin in another of its places.
void App::pickStart() {
    if (std::exchange(drillClimbs, false) && !drillFile.empty()) return playDrill(std::filesystem::path(drillFile));
    if (drillStarts.empty() || exercise() || training.retry) return;
    const DrillStart& s = drillStarts[test.on ? 0 : std::random_device{}() % drillStarts.size()];
    level.start = {};
    level.start.pos = s.pos + Vec3{0, 0, 1};
    level.startYaw = s.yaw;
}

// F7: the same round once more. It stays out of the normal results.
void App::retryRound() {
    if (!drill || editor || watch || rhythm || ui.menuOpen || ui.shopOpen || guides.card || aimDrill() || fullMatch()) return;
    training.retry = true;
    const Player start = level.start;
    const float side = level.startYaw;
    freshRound();
    level.start = start, level.startYaw = side;
    backToStart();
    life = kFullLife;
    resetParts();
    bots.list.clear();
    bots.shots.clear();
    bots.steps.clear();
    if (!drill->replay()) drill->playerBack();
    standAtStart();
    if (weapon.ready()) weapon.reset();
    stopRoundSounds();
    notify("The same round again. It does not count.");
}

// In the menu of the editor.
bool App::extraRows(DrillPlan& plan) {
    bool changed = false;
    kit.section("THE ENEMIES");
    std::vector<std::string> ranks{"As in the options"};
    for (const RankSkill& r : kRanks) ranks.push_back(r.name);
    int rank = plan.rank + 1;
    if (kit.dropdown("Rank of This Drill", rank, ranks)) plan.rank = rank - 1, changed = true;
    changed |= kit.onOff("Up and Down by Itself", plan.ladder, "Up a rank after winning 8 of the last 10 rounds, and down after losing 8 of them.");
    changed |= kit.onOff("My Weak Places More Often", plan.weak, "The places where you lose come up to four times as often. None of them goes away.");
    const auto under = [&]() -> std::optional<Vec3> {
        // the floor where I am looking
        const RayHit h = level.world().raycast(editor->eye, editor->eye + heading(yaw, pitch) * 9000);
        const Vec3 at = editor->eye + heading(yaw, pitch) * (9000 * (h.found ? std::max(0.f, h.t - .004f) : 0.f));
        return h.found ? rest(level.world(), at, 120, 1500) : std::nullopt;
    };
    kit.section("MORE PLACES TO START FROM");
    kit.note(plan.also.empty() ? "With more than one, each round begins in another of them." : "This drill starts from " + std::to_string(plan.also.size() + 1) + " places, another one each round.");
    const int press = kit.buttons({"ADD ONE WHERE I LOOK", "REMOVE THE LAST"}, {}, (plan.also.size() >= size_t(DrillPlan::kMostStarts) ? 1u : 0u) | (plan.also.empty() ? 2u : 0u));
    if (press == 0) {
        if (const auto at = under()) plan.also.push_back({*at, yaw}), changed = true;
        else notify("Look at the floor first.");
    }
    if (press == 1) plan.also.pop_back(), changed = true;
    kit.section("THEIR ABILITIES");
    kit.note("Each one works on the floor where you look, some seconds into the round.");
    for (size_t k = 0; k < plan.uses.size(); k++) {
        DrillUse& u = plan.uses[k];
        ImGui::PushID(int(k) + 500);
        int kind = u.kind;
        if (kit.dropdown(("Ability " + std::to_string(k + 1)).c_str(), kind, {std::begin(kUses), std::end(kUses)})) u.kind = DrillUse::Kind(kind), changed = true;
        kit.slider("Seconds Into the Round", u.from, 0, 60, 1, nullptr, nullptr, " s");
        changed |= kit.settled();
        kit.slider("More or Less", u.vary, 0, 15, 1, nullptr, "Always the same", " s");
        changed |= kit.settled();
        kit.slider("Lasts", u.lasts, 0, 30, 1, nullptr, "As in the game", " s");
        changed |= kit.settled();
        std::vector<std::string> who{"Nobody of them"};
        for (size_t i = 0; i < plan.spots.size(); i++) who.push_back("Bot " + std::to_string(i + 1));
        int spot = u.spot + 1;
        if (kit.dropdown("Who Uses It", spot, who, "It only comes while that one is alive, and he looks there.")) u.spot = spot - 1, changed = true;
        const int p = kit.buttons({"PUT IT WHERE I LOOK", "DELETE"});
        ImGui::PopID();
        if (p == 0) {
            if (const auto at = under()) u.pos = *at, changed = true;
        } else if (p == 1) {
            plan.uses.erase(plan.uses.begin() + std::ptrdiff_t(k));
            changed = true;
            break;
        }
    }
    if (kit.buttons({"ADD AN ABILITY"}, {}, plan.uses.size() >= size_t(DrillPlan::kMostUses) ? 1u : 0u) == 0) {
        if (const auto at = under()) plan.uses.push_back({DrillUse::Smoke, *at, 5, 2, 0, -1}), changed = true;
        else notify("Look at the floor where it works first.");
    }
    return changed;
}

// What the editor does not draw itself.
void App::drawPlanExtras() {
    if (!editor) return;
    for (size_t k = 0; k < editor->plan.also.size(); k++) drawHint({Hint::Floor, editor->plan.also[k].pos, {}, "start " + std::to_string(k + 2), 45});
    for (const DrillUse& u : editor->plan.uses) {
        char when[32];
        std::snprintf(when, sizeof when, ", %.0f s", double(u.from));
        drawHint({u.kind == DrillUse::Smoke ? Hint::Smoke : Hint::Danger, u.pos + Vec3{0, 0, 60}, {}, kUses[u.kind] + std::string(when), u.kind == DrillUse::Smoke ? 335.f : 60.f});
    }
}
