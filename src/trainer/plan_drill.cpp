#include "trainer/plan_drill.h"
#include "game/ui/language.h"
#include <algorithm>
#include <cmath>

namespace trainer {

namespace { constexpr int kBodies = 3; }  // of a defense: places for the ones on the floor

PlanDrill::PlanDrill(DrillPlan plan, Team team, std::string mode, std::string source, Card card, const World& world, std::shared_ptr<const Ways> ways)
    : CrowdDrill(std::move(mode), std::move(source), std::move(card), world, std::move(ways)), base_(std::move(plan)), team_(std::move(team)) {
    plan_ = base_;
    if (!ways_) ways_ = waysFor(base_, world, nullptr);
}

DrillPlace PlanDrill::place() const {
    DrillPlace p = base_.defense ? DefenseDrill::place(base_) : AttackDrill::place(base_);
    p.heals = false;
    adjust(p.bots);
    return p;
}

int PlanDrill::remaining() const {
    if (base_.defense && total_) return std::max(0, total_ - came_) + crowd_->living(1);
    if (base_.defense) return spike_ && base_.enemies ? std::max(0, base_.enemies - came_) + crowd_->living(1) : -1;
    return CrowdDrill::remaining();
}

std::optional<float> PlanDrill::clock() const {
    if (spike_) return spike_->left();
    return base_.seconds && !base_.defense ? std::max(0.f, float(base_.seconds) - played_) : played_;
}

std::optional<std::pair<int, int>> PlanDrill::score() const {
    if (base_.defense && !spike_) return std::pair{streak_, bestStreak_};
    return Exercise::score();
}

std::vector<std::pair<const char*, std::string>> PlanDrill::columns() const {
    if (base_.defense && !spike_) return {{tr("STREAK"), std::to_string(streak_)}, {tr("BEST"), std::to_string(bestStreak_)}};
    return Exercise::columns();
}

std::vector<Vec3> PlanDrill::places() const {
    std::vector<Vec3> r;
    for (const DrillSpot& s : base_.spots) r.push_back(s.looksFrom());
    return r;
}

Drill::News PlanDrill::news() const {
    News n = Exercise::news();
    if (n.text.empty() || !n.with.empty()) return n;
    if (base_.defense && !spike_) n.with = std::to_string(streak_) + (streak_ == 1 ? tr(" KILL") : tr(" KILLS"));
    else if (ended() && ended()->how == "cleared") {
        char time[32];
        std::snprintf(time, sizeof time, tr("%.1f SECONDS"), double(played_));
        n.with = isBest_ ? std::string(tr("BEST TIME: ")) + time : time;
    } else {
        const int left = crowd_ ? crowd_->living(1) : 0;
        n.with = std::to_string(left) + (left == 1 ? tr(" ENEMY LEFT") : tr(" ENEMIES LEFT"));
    }
    return n;
}

DrillPlan PlanDrill::draw(std::mt19937&) {
    // the rounds are decided here, and nobody else is there
    DrillPlan p = base_;
    p.seconds = 0;
    p.spots.clear();
    return p;
}

void PlanDrill::began() {
    last_.reset(), along_.reset();
    gap_ = 0;
    came_ = streak_ = 0;
    isBest_ = false;
    patience_ = between(2, 9);
    spike_.reset();
    if (base_.spike) spike_.emplace(*base_.spike, plantedByMe());
    drawn_.clear();
    if (!base_.defense) {
        // as the drills always did: one mark of each place, and not all of them
        std::vector<size_t> all(base_.spots.size());
        for (size_t i = 0; i < all.size(); i++) all[i] = i;
        std::shuffle(all.begin(), all.end(), rng_);
        all = base_.places(all);
        const auto [least, most] = base_.bots(all.size());
        size_t count = std::min(all.size(), size_t(std::uniform_int_distribution<int>(least, most)(rng_)));
        while (count-- && !all.empty()) {
            std::vector<double> weight;
            for (const size_t i : all) weight.push_back(double(std::max(1, base_.spots[i].often)));
            const size_t k = size_t(std::discrete_distribution<int>(weight.begin(), weight.end())(rng_));
            drawn_.push_back(all[k]);
            all.erase(all.begin() + std::ptrdiff_t(k));
        }
    }
    CrowdDrill::began();
}

Crowd::Member PlanDrill::memberAt(const DrillSpot& s) {
    Crowd::Member m;
    m.person = person();
    m.gun = s.gun < 0 ? int(rng_() % unsigned(kBotGuns)) : s.gun;
    m.life = team_.armor ? 150.f : 100.f;
    m.feet = s.pos;
    m.yaw = s.yaw;
    Goal& g = m.goal;
    g.yaw = s.yaw;
    g.crouched = s.crouched;
    g.walks = s.way == OpenWay::Walk;
    if (base_.defense) {
        // it comes along the way it was told, and holds at the end
        g.kind = Goal::Go;
        g.at = s.path.empty() ? s.pos : s.path.back();
        g.path = s.path;
        if (!s.path.empty()) m.yaw = yawTo(s.pos, s.path.front());
    } else {
        g.at = s.pos;
        g.stays = base_.still && !base_.spike && !s.opens;
        if (s.opens) {
            g.opens = s.opens;
            g.hides = m.person.holds.empty() ? 4 : std::clamp(m.person.holds[rng_() % m.person.holds.size()] * 2, 1.5f, 9.f);
        }
    }
    return m;
}

void PlanDrill::fill(Crowd& crowd) {
    crowd.shootsPlayer = team_.shoots;
    spotOf_.clear();
    if (!base_.defense) {
        for (const size_t i : drawn_) {
            auto m = memberAt(base_.spots[i]);
            m.agent = int(crowd.size());
            crowd.add(std::move(m));
            spotOf_.push_back(i);
        }
    } else
        for (int k = 0; k < base_.atOnce + kBodies; k++) {
            auto m = memberAt(base_.spots.empty() ? DrillSpot{} : base_.spots[0]);
            m.agent = k;
            const int at = crowd.add(std::move(m));
            crowd.died(size_t(at));  // nobody yet
            spotOf_.push_back(0);
        }
    deadFor_.assign(crowd.size(), 99);
}

// Out of my sight when there is a way, never where another one is, nor the same place twice in a row.
std::optional<size_t> PlanDrill::nextSpot(const Vec3& eye) {
    if (along_) return std::exchange(along_, std::nullopt);
    std::vector<size_t> good, any;
    for (size_t i = 0; i < base_.spots.size(); i++) {
        const Vec3& p = base_.spots[i].pos;
        bool taken = false;
        for (size_t k = 0; k < crowd_->size(); k++) taken |= crowd_->alive(k) && flatDistance(crowd_->scene().actors[k + 1].feet, p) < 150;
        if (taken) continue;
        any.push_back(i);
        if (world().sees(eye, p + Vec3{0, 0, 150}) || (last_ == i && base_.spots.size() > 1)) continue;
        good.push_back(i);
    }
    const auto& from = good.empty() ? any : good;
    if (from.empty()) return {};
    std::vector<double> weight;
    for (const size_t i : from) weight.push_back(double(std::max(1, base_.spots[i].often)));
    return from[size_t(std::discrete_distribution<int>(weight.begin(), weight.end())(rng_))];
}

void PlanDrill::killed(int, bool byMe) {
    if (byMe) streak_++;
}

void PlanDrill::tick(float dt) {
    CrowdDrill::tick(dt);
    if (wait_ > 0 || ended()) return;
    for (size_t k = 0; k < deadFor_.size(); k++) deadFor_[k] = crowd_->alive(k) || crowd_->appear(k) ? 0 : deadFor_[k] + dt;
}

// One of them goes to the spike, and the others come near it; another one goes when he dies.
void PlanDrill::sendToSpike(float dt) {
    if (!spike_ || spike_->state() != Spike::Planted || !spike_->ours()) return;
    patience_ -= dt;
    if (patience_ > 0) return;
    patience_ = .5f;
    std::optional<size_t> goes;
    float least = 1e9f;
    for (size_t k = 0; k < crowd_->size(); k++) {
        if (!crowd_->alive(k) || crowd_->member(k).team == 0) continue;
        if (crowd_->mind(k).goal.kind == Goal::Spike) return;
        if (const float away = flatDistance(crowd_->scene().actors[k + 1].feet, spike_->pos()); away < least) least = away, goes = k;
    }
    if (!goes) return;
    float each = 0;
    for (size_t k = 0; k < crowd_->size(); k++) {
        if (!crowd_->alive(k) || crowd_->member(k).team == 0) continue;
        Goal g;
        g.leash = 1500;
        g.starts = each;
        if (k == *goes) {
            g.kind = Goal::Spike;
            g.at = spike_->pos();
        } else {
            // somewhere around it, looking away from it
            g.kind = Goal::Go;
            const float turn = between(0, 6.2831853f);
            const Vec3 near_ = spike_->pos() + heading(turn) * between(300, 800);
            const auto feet = rest(world(), near_, 150, 200);
            g.at = feet ? *feet : spike_->pos();
            g.yaw = turn;
            each += between(0, .5f);
        }
        crowd_->mind(k).goal = g;
    }
}

void PlanDrill::watch(float dt) {
    if (base_.defense) {
        gap_ -= dt;
        const bool more = !(spike_ && base_.enemies && came_ >= base_.enemies) && !(total_ && came_ >= total_);
        if (more && gap_ <= 0 && crowd_->living(1) < base_.atOnce)
            for (size_t k = 0; k < crowd_->size(); k++) {
                if (crowd_->alive(k) || crowd_->appear(k) || deadFor_[k] < 4.3f) continue;
                const bool followed = along_.has_value();
                const auto spot = nextSpot(me_.feet + Vec3{0, 0, me_.eye});
                if (!spot) break;
                auto m = memberAt(base_.spots[*spot]);
                crowd_->member(k).gun = m.gun;
                crowd_->member(k).life = m.life;
                crowd_->member(k).person = m.person;
                crowd_->back(k, m.feet, m.yaw);
                crowd_->mind(k).become(m.person, m.goal, isSniper(BotGun(m.gun)));
                spotOf_[k] = *spot;
                deadFor_[k] = 0;
                came_++;
                last_ = spot;
                gap_ = base_.gap * between(.6f, 1.4f);
                // together, as this person's team swings
                const auto& swings = m.person.swings;
                if (base_.atOnce > 1 && !followed && !swings.empty()) {
                    const auto [many, seconds] = swings[rng_() % swings.size()];
                    std::vector<size_t> near_;
                    for (size_t i = 0; i < base_.spots.size(); i++)
                        if (i != *spot && flatDistance(base_.spots[i].pos, base_.spots[*spot].pos) < 700) near_.push_back(i);
                    if (many > 1 && !near_.empty()) along_ = near_[rng_() % near_.size()], gap_ = std::min(gap_, std::clamp(seconds, .1f, 1.2f));
                }
                break;
            }
    }
    sendToSpike(dt);
    decide(dt);
}

void PlanDrill::decide(float) {
    bestStreak_ = std::max(bestStreak_, streak_);
    if (spike_) {
        if (spike_->state() == Spike::Defused) return finish(!spike_->ours(), "SPIKE DEFUSED", "defused");
        if (spike_->state() == Spike::Exploded) return finish(spike_->ours(), "SPIKE DETONATED", "exploded");
    }
    if (base_.defense && total_ && came_ >= total_ && crowd_->living(1) == 0) return finish(true, "CLEARED", "cleared");
    if (!base_.defense && crowd_->living(1) == 0 && crowd_->size() && !(spike_ && !spike_->ours())) {
        isBest_ = best_ <= 0 || played_ < best_;
        if (isBest_) best_ = played_;
        return finish(true, "CLEARED", "cleared");
    }
    if (!base_.defense && !spike_ && base_.seconds && played_ >= float(base_.seconds)) finish(false, "TIME OUT", "time");
}

}
