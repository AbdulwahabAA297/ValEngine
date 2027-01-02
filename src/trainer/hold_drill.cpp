#include "trainer/hold_drill.h"
#include <algorithm>
#include <cmath>

namespace trainer {

HoldDrill::HoldDrill(std::vector<Hold> holds, std::string file, const World& world, std::shared_ptr<const Ways> ways, std::vector<Vec3> attackers, PlanDrill::Team team, std::map<std::string, Known> known, std::optional<Grade> fixed, Way way)
    : CrowdDrill(way ? "training" : "hold", way == Sound ? "sound" : way ? "angle-holding" : file + (holds.size() == 1 ? "#" + holds[0].id : ""), way == Sound ? cardFor("sound", "") : way ? cardFor("angle-holding", "") : cardFor("hold", holds.size() == 1 ? holds[0].title : "Places to hold", holds.size() == 1 ? holds[0].advice : Advice{}), world, std::move(ways)), way_(way), holds_(std::move(holds)),
      attackers_(std::move(attackers)), team_(std::move(team)), known_(std::move(known)), fixed_(fixed), angles_(way != Job) {}

DrillPlan HoldDrill::draw(std::mt19937& rng) {
    lastBefore_ = last_;
    // another one each time, and the ones that are not known yet more often
    std::vector<double> weight;
    for (size_t k = 0; k < holds_.size(); k++) {
        const auto i = known_.find(holds_[k].id);
        const Grade g = i == known_.end() ? Grade::Learn : i->second.level;
        weight.push_back(k == last_ && holds_.size() > 1 ? 0 : g == Grade::Learn ? 3 : g == Grade::Fade ? 2 : 1);
    }
    at_ = last_ = size_t(std::discrete_distribution<int>(weight.begin(), weight.end())(rng));
    const auto i = known_.find(hold().id);
    level = fixed_ ? *fixed_ : i == known_.end() ? Grade::Learn : i->second.level;
    if (!facts_.contains(at_)) facts_[at_] = factsOf(hold(), world(), ways_.get(), attackers_);
    DrillPlan p;
    p.title = hold().title;
    p.defense = hold().side != "attack";
    p.start = hold().stand;
    p.yaw = hold().yaw * kDegree;
    return p;
}

void HoldDrill::began() {
    shot_ = left_ = dashed_ = two_ = false;
    since_ = hidden_ = longest_ = 0;
    twice_ = 0;
    first_.reset();
    shownAt_ = -1;
    CrowdDrill::began();
}

std::optional<std::vector<Vec3>> HoldDrill::wayIn(const Vec3& through) {
    if (!ways_ || ways_->empty()) return {};
    const Vec3 eyes = hold().stand + Vec3{0, 0, 175};
    int at = ways_->nearest(through);
    if (at < 0) return {};
    // back from there, away from the place, until nobody at it can see
    std::optional<Vec3> from;
    for (int tries = 0; tries < 10 && !from; tries++) {
        int now = at;
        for (int n = 0; n < 40; n++) {
            const auto& around = ways_->around(now);
            if (around.empty()) break;
            int best = around[rng_() % around.size()];
            for (int k = 0; k < 3; k++)
                if (const int q = around[rng_() % around.size()]; flatDistance(ways_->at(q), hold().stand) > flatDistance(ways_->at(best), hold().stand)) best = q;
            now = best;
            const Vec3 p = ways_->at(now);
            if (n > 4 && flatDistance(p, through) > 350 && !inSight(world(), eyes, p) && !inSight(world(), eyes, p, 196, 190)) {
                from = p;
                break;
            }
        }
    }
    if (!from) return {};
    std::vector<Vec3> path{*from};
    const auto add = [&](const Vec3& to) {
        const auto part = ways_->walk(world(), path.back(), to, 9000);
        if (part.empty()) path.push_back(to);
        else path.insert(path.end(), part.begin(), part.end());
    };
    add(through);
    // and on, towards the place
    const Vec3 d = hold().stand - through;
    const float far_ = flatDistance(hold().stand, through);
    if (const auto feet = rest(world(), through + d * std::clamp(1 - 500 / std::max(1.f, far_), 0.f, .8f), 120, 200)) add(*feet);
    return path;
}

void HoldDrill::fill(Crowd& crowd) {
    const Hold& h = hold();
    crowd.shootsPlayer = team_.shoots;
    std::vector<Vec3> in = h.watch;
    if (in.empty()) for (const size_t k : facts_[at_].seenFrom) if (in.size() < 5) in.push_back(attackers_[k]);
    // sometimes nobody comes: who leaves too soon gives the place away
    nobody_ = in.empty() || (way_ != Sound && rng_() % 100 < 12);
    if (nobody_) return;
    const int many = way_ == Sound ? 1 : 1 + int(rng_() % 3 == 0) + int(rng_() % 5 == 0);
    const float when = way_ == Sound ? between(1, 4) : angles_ ? between(kLeast, kMost) : between(1.5f, 9);
    for (int k = 0; k < many; k++) {
        std::vector<double> weight;
        for (size_t i = 0; i < in.size(); i++) weight.push_back(way_ == Sound ? 1. : 1. / double(i + 1));
        const Vec3 through = in[size_t(std::discrete_distribution<int>(weight.begin(), weight.end())(rng_))];
        const auto way = wayIn(through);
        if (!way) continue;
        Crowd::Member m;
        m.person = personOf(team_.habits.get(), team_.rank, rng_);
        m.life = team_.armor ? 150.f : 100.f;
        m.agent = k;
        m.feet = way->front();
        m.goal.kind = Goal::Go;
        m.goal.path = {way->begin() + 1, way->end()};
        m.goal.at = way->back();
        m.goal.yaw = yawTo(way->back(), h.stand);
        m.goal.starts = when + float(k) * between(.2f, 1.1f);
        m.yaw = way->size() > 1 ? yawTo(way->front(), (*way)[1]) : m.goal.yaw;
        crowd.add(std::move(m));
    }
    nobody_ = crowd.size() == 0;
}

void HoldDrill::hitSomebody(int who, int region, bool killed) {
    CrowdDrill::hitSomebody(who, region, killed);
    shot_ = true;
}

void HoldDrill::fired(bool first, bool moving) {
    if (!first_ || first_->reaction > 0 || !first) return;
    first_->reaction = std::max(1.f, (played_ - shownAt_) * 1000);
    first_->moving = moving;
    // the hand went to him, instead of waiting for him
    first_->flicked = std::fabs(std::remainder(me_.yaw - yawThen_, 6.2831853f)) / kDegree > 2.5f;
}

void HoldDrill::watch(float dt) {
    if (!first_ && !nobody_)
        for (size_t k = 0; k < crowd_->size(); k++) {
            if (!crowd_->alive(k) || !crowd_->scene().clearTo(0, int(k) + 1)) continue;
            const Actor& a = crowd_->scene().actors[k + 1];
            const Off o = offFrom(me_.feet + Vec3{0, 0, me_.eye}, me_.yaw, me_.pitch, a.head());
            first_ = Shown{-o.side, -o.height, std::tan(std::fabs(o.side) * kDegree) * flatDistance(a.feet, me_.feet), 0, false, false};
            shownAt_ = played_;
            yawThen_ = me_.yaw;
            break;
        }
    const Hold& h = hold();
    const float away = flatDistance(me_.feet, h.stand);
    if (nobody_) {
        if (away > 500) return finish(false, "YOU LEFT TOO SOON", "walked");
        if (played_ > (angles_ ? kMost : 12)) return finish(true, "NOBODY CAME", "decided");
        return;
    }
    int seeing = 0;
    for (size_t k = 0; k < crowd_->size(); k++) seeing += crowd_->alive(k) && crowd_->scene().clearTo(int(k) + 1, 0) > 0;
    if (seeing >= 2 && !std::exchange(two_, true)) twice_++;
    if (seeing < 2) two_ = false;
    if (std::hypot(me_.vel.x, me_.vel.y) > 900) dashed_ = true;
    if (!shot_) {
        if (played_ > 45) finish(false, "TIME OUT", "time");
        return;
    }
    since_ += dt;
    if (angles_) {
        left_ = true;
        if (crowd_->living(1) == 0) finish(true, "HELD", "cleared");
        else if (since_ > 8) finish(kills_ > 0, kills_ > 0 ? "HELD" : "HE GOT AWAY", "decided");
        return;
    }
    if (away < 200) longest_ = since_;
    hidden_ = seeing == 0 && away > 200 ? hidden_ + dt : 0;
    if (hidden_ > .8f) {
        left_ = true;
        return finish(true, "HELD AND OUT", "decided");
    }
    if (crowd_->living(1) == 0) {
        left_ = true;
        return finish(true, "ALL OF THEM", "cleared");
    }
    if (since_ > 9) finish(false, "YOU STAYED TOO LONG", "time");
}

std::string HoldDrill::step() const {
    if (!helps()) return {};
    if (angles_) return "Hold the red marks, at head height, a little off the edge.";
    return shot_ ? hold().dash ? "Now leave, with the dash." : "Now leave. Out of sight of every red mark." : "Hold. They come from the red marks.";
}

std::vector<Hint> HoldDrill::marks() const {
    std::vector<Hint> r;
    if (!helps()) return r;
    const Hold& h = hold();
    const auto f = facts_.find(at_);
    if (level == Grade::Learn) {
        r.push_back({Hint::Floor, h.stand, {}, h.title, 45});
        for (const Vec3& v : h.watch) r.push_back({Hint::Danger, v + Vec3{0, 0, kHeadStanding}, {}, "", 14});
        // the ones near it that cannot see it
        int shown = 0;
        for (size_t k = 0; f != facts_.end() && k < attackers_.size() && shown < 8; k++)
            if (std::find(f->second.seenFrom.begin(), f->second.seenFrom.end(), k) == f->second.seenFrom.end() && flatDistance(attackers_[k], h.stand) < 2200) r.push_back({Hint::Clear, attackers_[k] + Vec3{0, 0, kHeadStanding}, {}, "", 12}), shown++;
    } else if (level == Grade::Fade && !h.watch.empty()) r.push_back({Hint::Danger, h.watch[0] + Vec3{0, 0, kHeadStanding}, {}, "", 14});
    const std::optional<Vec3> out = h.leave ? h.leave : f != facts_.end() ? f->second.out : std::nullopt;
    if (out && (level == Grade::Learn || shot_)) r.push_back({Hint::Path, h.stand, *out, h.dash ? "dash" : "out", 12});
    return r;
}

std::string HoldDrill::summary() const {
    std::string s;
    if (!ended()) return s;
    if (nobody_) return ended()->won ? "Nobody came this time, and you waited. Good." : "Nobody had come yet. Who leaves first gives the place away.";
    char t[200];
    if (angles_) {
        if (!first_) return s;
        const Shown& q = *first_;
        const std::string where = q.cm < 45 && std::fabs(q.height) < .8f ? "he came right to your crosshair" : "your crosshair was " + std::to_string(int(std::lround(q.cm))) + " cm to the " + (q.side > 0 ? "right" : "left") + " of him" + (std::fabs(q.height) < .8f ? "" : q.height < 0 ? " and too low" : " and too high");
        if (q.reaction <= 0) return "When he came out, " + where + ".";
        std::snprintf(t, sizeof t, "%d ms. When he came out, ", int(std::lround(q.reaction)));
        s = t + where + ".";
        if (q.moving) s += " You were moving.";
        else if (q.flicked) s += " You went after him. Let him come to it.";
        return s;
    }
    if (shot_ && longest_ > 1.5f) {
        std::snprintf(t, sizeof t, "You stayed %.1f s in the same place after the first hit. ", double(longest_));
        s += t;
    }
    if (twice_) s += "Two of them could see you at once. ";
    if (hold().dash && shot_ && !dashed_ && !ended()->won) s += "You never used your dash to get out. ";
    return s.empty() && ended()->won ? "One shot, and out." : s;
}

}
