#include "trainer/route_drill.h"
#include "trainer/jett_plan.h"
#include <algorithm>
#include <queue>

namespace trainer {

RouteDrill::RouteDrill(Route route, std::string source, const World& world, std::shared_ptr<const Ways> ways, std::map<std::string, Known> known, std::optional<Grade> fixed, std::string mode)
    : Exercise(mode, std::move(source), mode == "training" ? cardFor("think", "") : cardFor(route.attack ? "attack-route" : "route", route.title, route.advice), world, std::move(ways)), route_(std::move(route)),
      known_(std::move(known)), fixed_(fixed) {
    start_ = startOf();
    plan_ = draw(rng_);
}

Grade RouteDrill::levelOf(size_t angle) const {
    if (fixed_) return *fixed_;
    const auto at = known_.find(route_.angles[angle].id);
    return at == known_.end() ? Grade::Learn : at->second.level;
}

// Before the first angle can be seen: the nearest place to where one stands for it from which it is hidden.
Vec3 RouteDrill::startOf() const {
    const Angle& first = route_.angles.front();
    if (!first.walk.empty()) return first.walk.front();
    constexpr float kMost = 900, kLeast = 180;
    if (!ways_ || ways_->empty()) return first.stand;
    const int from = ways_->nearest(first.stand);
    if (from < 0) return first.stand;
    const auto hidden = [&](const Vec3& feet) {
        const Vec3 eye = feet + Vec3{0, 0, 175};
        return std::none_of(route_.angles.begin(), route_.angles.end(), [&](const Angle& a) { return inSight(world(), eye, a.enemy, a.crouched ? 156.f : 196.f, a.crouched ? 115.f : 155.f); });
    };
    std::map<int, float> length{{from, 0.f}};
    std::priority_queue<std::pair<float, int>, std::vector<std::pair<float, int>>, std::greater<>> todo;
    todo.push({0, from});
    while (!todo.empty()) {
        const auto [d, at] = todo.top();
        todo.pop();
        if (d > length[at]) continue;
        if (d >= kLeast && hidden(ways_->at(at)))
            if (const auto feet = rest(world(), ways_->at(at), 45, 60)) return *feet;
        for (const int to : ways_->around(at)) {
            const float more = d + flatDistance(ways_->at(at), ways_->at(to));
            if (more > kMost || (length.contains(to) && length[to] <= more)) continue;
            length[to] = more;
            todo.push({more, to});
        }
    }
    return first.stand;
}

DrillPlan RouteDrill::draw(std::mt19937& rng) {
    DrillPlan p;
    p.title = route_.title;
    p.map = route_.map;
    p.start = start_;
    const Angle& first = route_.angles.front();
    p.yaw = flatDistance(start_, first.stand) > 50 ? yawTo(start_, first.stand) : yawTo(start_, first.enemy);
    p.seconds = 0;
    p.still = true;  // they stay at their angle: here one learns where to aim, and not where they may run to
    p.few = p.many = 100;
    there_.assign(route_.angles.size(), 0);
    for (size_t i = 0; i < route_.angles.size(); i++) {
        const Angle& a = route_.angles[i];
        if (!chance || int(rng() % 100) >= a.chance) continue;
        // from where one comes: it waits looking at it
        there_[i] = 1;
        DrillSpot s;
        s.pos = a.enemy;
        s.yaw = yawTo(a.enemy, a.stand);
        s.gun = a.weapon;
        s.crouched = a.crouched;
        p.spots.push_back(s);
    }
    return p;
}

void RouteDrill::began() {
    std::vector<AnglePlace> places;
    for (size_t i = 0; i < route_.angles.size(); i++) {
        const Angle& a = route_.angles[i];
        places.push_back({a.id, a.callout, a.enemy, a.crouched, there_[i] != 0});
    }
    watch_.start(std::move(places));
    doneAt_.assign(route_.angles.size(), -1);
    waits_ = 0;
}

void RouteDrill::watch(float dt) {
    constexpr float kThere = 220, kGives = 12;  // cm and seconds
    if (!sees_) return;
    watch_.step(world(), me_, dt);
    for (size_t i = 0; i < doneAt_.size(); i++)
        if (doneAt_[i] < 0 && watch_.done(i)) doneAt_[i] = played_;
    // at the end of the way, what was never in view was left out
    const Angle& last = route_.angles.back();
    if (watch_.done(route_.angles.size() - 1) && flatDistance(me_.feet, last.stand) < kThere)
        for (size_t i = 0; i < route_.angles.size(); i++) watch_.skip(i);
    if (!watch_.allDone()) return;
    int good = 0;
    for (const AngleTry& t : watch_.tries()) good += t.good;
    const std::string with = std::to_string(good) + " OF " + std::to_string(watch_.tries().size()) + " ANGLES RIGHT";
    if (remaining() == 0) {
        goodRounds_ += good == int(watch_.tries().size());
        lastGood_ = good;
        finish(true, "CLEARED", "walked", with);
    } else if ((waits_ += dt) > kGives) finish(false, "ONE LEFT BEHIND", "time", with);
}

void RouteDrill::runsAhead(std::shared_ptr<const Match> match, int round, int seat) {
    if (!match || seat < 0 || seat >= kSeats) return;
    match_ = std::move(match);
    ghost_.emplace(*match_);
    ghost_->open(round);
    seat_ = seat;
    // from the moment he was nearest to where I start
    float least = 1e9f;
    for (const Sample& s : ghost_->round().tracks[size_t(seat)])
        if (const float d = flatDistance(s.feet, start_) + std::fabs(s.feet.z - start_.z); s.ms >= 0 && d < least) least = d, ghostFrom_ = s.ms;
}

void RouteDrill::knows(const std::vector<Spot>& spots) {
    for (const Spot& s : spots)
        if (s.whole() && std::any_of(route_.angles.begin(), route_.angles.end(), [&](const Angle& a) { return a.spot == s.id; })) spots_.push_back(s);
}

const Spot* RouteDrill::spotNow() const {
    constexpr double kFor = 7;  // seconds
    for (size_t i = doneAt_.size(); i-- > 0;)
        if (doneAt_[i] >= 0 && played_ - doneAt_[i] < kFor && !route_.angles[i].spot.empty())
            for (const Spot& s : spots_)
                if (s.id == route_.angles[i].spot) return &s;
    return nullptr;
}

std::vector<Prop> RouteDrill::props() const {
    std::vector<Prop> r;
    if (!ghost_ || ended() || !helps()) return r;
    constexpr double kAhead = 1300;  // ms
    const Seen s = ghost_->at(seat_, ghostFrom_ + (wait_ > 0 ? 0 : double(played_) * 1000 + kAhead));
    if (s.there) addFigure(r, s.feet, s.height, s.yaw, s.pitch, 0x3affb0);
    return r;
}

bool RouteDrill::helps() const {
    for (size_t i = 0; i < route_.angles.size(); i++)
        if (levelOf(i) != Grade::Test) return true;
    return false;
}

std::string RouteDrill::step() const {
    if (const Spot* s = spotNow(); s && helps()) return s->dash && !s->smokes.empty() ? "Now the smoke, and dash into it." : s->dash ? "Now dash." : "Now the smoke.";
    const auto n = next();
    if (!n && route_.after && helps()) return "You are in. Now to the place for after the plant.";
    if (!n || levelOf(*n) != Grade::Learn) return {};
    const std::string& where = route_.angles[*n].callout;
    return (where.empty() ? std::string("Next angle") : where) + ": put the crosshair on the marker, at head height. Then step out.";
}

std::vector<Hint> RouteDrill::marks() const {
    std::vector<Hint> r;
    if (const Spot* s = spotNow(); s && helps()) {
        for (const Vec3& c : s->smokes) r.push_back({Hint::Smoke, c, {}, "smoke", JettPlan::kSmokeRadius});
        if (s->dash) r.push_back({Hint::Floor, *s->dash, {}, "dash to here", 55});
    }
    const auto n = next();
    if (!n && route_.after && helps()) r.push_back({Hint::Floor, route_.after->feet, {}, "after the plant", 55});
    if (!n) return r;
    const Angle& a = route_.angles[*n];
    if (levelOf(*n) == Grade::Learn) {
        r.push_back({Hint::Head, watch_.head(*n), {}, a.callout, 12});
        // the way: from where one is to where one stands for it
        r.push_back({Hint::Floor, a.stand, {}, {}, 40});
    }
    for (size_t i = 0; i < watch_.tries().size(); i++) {
        // a moment after it opened, where it was: one sees how far off one was
        const AngleTry& t = watch_.tries()[i];
        if (t.opened && !t.done && levelOf(i) == Grade::Fade) r.push_back({Hint::Head, watch_.head(i), {}, route_.angles[i].callout, 12});
    }
    return r;
}

std::optional<Vec3> RouteDrill::target() const {
    const auto n = next();
    if (!n || levelOf(*n) != Grade::Learn) return {};
    return watch_.head(*n);
}

std::vector<Vec3> RouteDrill::places() const {
    std::vector<Vec3> r;
    for (const Angle& a : route_.angles) r.push_back(a.enemy);
    return r;
}

std::vector<std::string> RouteDrill::lines(const std::string& time, const Context& c) {
    std::vector<std::string> r;
    for (const size_t i : watch_.takeDone()) r.push_back(angleLine(time, c, watch_.places()[i], watch_.tries()[i], kLevelNames[size_t(levelOf(i))]));
    // the level of each one changes only between two rounds
    return r;
}

std::string RouteDrill::summary() const {
    int good = 0, before = 0, all = 0;
    float height = 0;
    for (const AngleTry& t : watch_.tries()) {
        if (!t.done) continue;
        all++;
        good += t.good;
        before += t.aimed == Aimed::Before;
        height += t.heightCm;
    }
    if (!all) return {};
    const int high = int(std::lround(height / float(all)));
    std::string r = std::to_string(good) + " of " + std::to_string(all) + " angles right, " + std::to_string(before) + " aimed before they opened.";
    if (std::abs(high) > 8) r += " On average " + std::to_string(std::abs(high)) + (high > 0 ? " cm over the head." : " cm under the head.");
    return r;
}

std::vector<std::pair<const char*, std::string>> RouteDrill::columns() const {
    auto r = Exercise::columns();
    r.push_back({"RIGHT", std::to_string(lastGood_) + "/" + std::to_string(route_.angles.size())});
    return r;
}

}
