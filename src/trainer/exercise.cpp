#include "trainer/exercise.h"
#include "game/ui/language.h"
#include <algorithm>

namespace trainer {

DrillPlace Exercise::place() const {
    DrillPlace p = AttackDrill::place(plan_);
    p.bots.living = DrillPlan::kMostBots;
    return p;
}

std::vector<Vec3> Exercise::places() const {
    std::vector<Vec3> r;
    for (const DrillSpot& s : plan_.spots) r.push_back(s.looksFrom());
    return r;
}

void Exercise::reset(unsigned seed) {
    rng_.seed(seed);
    wins_ = losses_ = kills_ = round_ = 0;
    begin();
}

void Exercise::begin() {
    before_ = rng_;
    round_++;
    ended_.reset();
    played_ = sinceEnd_ = 0;
    kills_ = 0;
    sees_ = false;
    plan_ = draw(rng_);
    if (!plan_.spots.empty()) {
        if (plan_.defense) bots_ = std::make_unique<DefenseDrill>(plan_, *world_, ways_);
        else bots_ = std::make_unique<AttackDrill>(plan_, *world_, ways_);
        bots_->reset(rng_());
    } else bots_.reset();
    wait_ = countdown();
    began();
}

void Exercise::finish(Ended e) {
    if (ended_) return;
    (e.won ? wins_ : losses_)++;
    ended_ = std::move(e);
    sinceEnd_ = 0;
}

void Exercise::playerDied() {
    if (bots_) bots_->playerDied();
    finish(false, "YOU DIED", "died");
}

bool Exercise::botsEnded() const { return bots_ && !bots_->news().text.empty(); }

Command Exercise::steer(Command c) const {
    if (!holds()) return c;
    c.forward = c.side = 0;
    c.jump = false;
    return c;
}

std::vector<std::pair<const char*, std::string>> Exercise::columns() const {
    return {{tr("CLEARED"), std::to_string(wins_)}, {tr("LOST"), std::to_string(losses_)}};
}

std::optional<float> Exercise::clock() const {
    if (bots_ && plan_.spike) return bots_->clock();
    return plan_.seconds ? std::max(0.f, float(plan_.seconds) - played_) : played_;
}

Drill::News Exercise::news() const {
    if (!ended_) return {};
    return {ended_->text, ended_->with, ended_->won, sinceEnd_, std::max(0.f, shown() - sinceEnd_)};
}

void Exercise::died(size_t which) {
    kills_++;
    if (bots_) bots_->died(which);
}

// The countdown of the drill behind is the same one: both of them get to zero in the same step.
void Exercise::tick(float dt) {
    if (wait_ > 0) {
        wait_ = std::max(0.f, wait_ - dt);
        if (bots_ && bots_->wait() > wait_) bots_->tick(dt);
        return;
    }
    if (bots_) bots_->tick(dt);
    if (ended_) {
        sinceEnd_ += dt;
        return;
    }
    played_ += dt;
    watch(dt);
    if (!ended_ && plan_.seconds && !plan_.spike && played_ >= float(plan_.seconds)) finish(false, "TIME OUT", "time");
}

std::map<std::string, Known> roundLevels(const History& all, std::string_view mode) {
    std::map<std::string, std::vector<Try>> tries;
    for (const History::Line& l : all.lines()) {
        if (!all.is(l, "kind", "round") || !all.is(l, "mode", mode) || all.number(l, "retry", 0) > 0 || all.number(l, "game_speed", 100) < 100) continue;
        const std::string& job = all.word(l, "job");
        auto& t = tries[(mode == "hold" ? job : all.word(l, "source")) + "@" + all.word(l, "map")];
        // the lines do not say the level: it is the one of the tries before
        const Grade level = t.empty() ? Grade::Learn : knownFrom(t).level;
        t.push_back({l.day(), level, all.is(l, "result", "won")});
    }
    std::map<std::string, Known> r;
    for (const auto& [id, t] : tries) r[id] = knownFrom(t);
    return r;
}

std::map<std::string, Known> levelsOf(const History& all, std::string_view kind, std::string_view source, std::string_view key) {
    std::map<std::string, std::vector<Try>> tries;
    for (const History::Line& l : all.lines()) {
        if (!all.is(l, "kind", kind) || !all.is(l, "source", source) || all.number(l, "retry", 0) > 0 || all.number(l, "game_speed", 100) < 100) continue;
        const std::string& level = all.word(l, "level");
        Try t{l.day(), level == "test" ? Grade::Test : level == "fade" ? Grade::Fade : Grade::Learn, all.number(l, "good", 0) > 0};
        tries[key.empty() ? "" : all.word(l, key)].push_back(t);
    }
    std::map<std::string, Known> r;
    for (const auto& [id, t] : tries) r[id] = knownFrom(t);
    return r;
}

}
