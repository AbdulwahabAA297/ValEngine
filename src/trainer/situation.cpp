#include "trainer/situation.h"
#include <algorithm>
#include <cmath>

namespace trainer {

namespace {
    Card cardOf(const Situation& q) {
        Card c;
        c.id = "situation";
        c.title = q.title.empty() ? "A fight of a match" : q.title;
        c.advice.goal = "You are in a real fight of your match again. Win it this time.";
        c.advice.todo = {"Everybody does what they really did, until you change it", "You have the same gun, the same life and the same place", "Think first: what would have been the better peek?"};
        c.advice.avoid = "Doing the same again";
        return c;
    }
    std::string seconds(double ms) {
        char t[32];
        std::snprintf(t, sizeof t, "%.1f s", ms / 1000);
        return t;
    }
}

SituationDrill::SituationDrill(std::shared_ptr<const Match> match, int round, Situation what, std::string source, const World& world, std::shared_ptr<const Ways> ways, std::shared_ptr<const Habits> habits, int rank)
    : CrowdDrill("situation", std::move(source), cardOf(what), world, std::move(ways)), match_(std::move(match)), play_(*match_), round_(round), what_(std::move(what)), habits_(std::move(habits)), rank_(rank) {
    play_.open(round_);
    const Round& r = play_.round();
    attacks_ = match_->fighters[size_t(what_.who)].team == r.attackers;
    const int team = match_->fighters[size_t(what_.who)].team;
    // who it was with: the ones who shot each other, or else whoever they saw die
    const auto rival = [&](int seat) {
        if (seat != kNobody && match_->fighters[size_t(seat)].team != team && std::find(rivals_.begin(), rivals_.end(), seat) == rivals_.end()) rivals_.push_back(seat);
    };
    for (const Blow& b : r.blows)
        if (b.ms >= what_.from - 800 && b.ms <= what_.until + 800) {
            if (b.from == what_.who) rival(b.to);
            if (b.to == what_.who) rival(b.from);
        }
    for (const Death& d : r.deaths)
        if (d.ms >= what_.from - 800 && d.ms <= what_.until + 800) {
            if (d.victim == what_.who) {
                rival(d.killer);
                then_ = d.killer == kNobody ? "you died" : match_->fighters[size_t(d.killer)].label + " killed you after " + seconds(std::max(0, d.ms - what_.from));
            } else if (d.killer == what_.who) {
                rival(d.victim);
                if (then_.empty()) then_ = "you killed " + match_->fighters[size_t(d.victim)].label + " after " + seconds(std::max(0, d.ms - what_.from));
            }
        }
    // a little before it, and never before he was there
    double first = play_.first();
    start_ = std::max(std::max(first, 0.), double(what_.from) - double(kLead) * 1000);
    while (start_ < what_.from && !play_.at(what_.who, start_).there) start_ += 100;
    // not in the middle of a jump
    for (int k = 0; k < 30 && play_.at(what_.who, start_).inAir && start_ > first + 50; k++) start_ -= 50;
}

DrillPlan SituationDrill::draw(std::mt19937&) {
    DrillPlan p;
    p.title = card.title;
    p.map = match_->map;
    p.defense = !attacks_;
    const Seen me = play_.at(what_.who, start_);
    const auto feet = rest(world(), me.feet, 60, 120);
    p.start = feet ? *feet : me.feet;
    p.yaw = me.yaw;
    return p;
}

void SituationDrill::began() {
    acted_ = start_;
    firstShot_ = decided_ = -1;
    calm_ = 0;
    woken_.fill(1e18);
    const Seen me = play_.at(what_.who, start_);
    life_ = std::max(1.f, me.health + me.armour);
    // the gun he had: with the knife in the hands, the one he took out next
    thing_ = me.thing;
    if (!isGun(thing_)) {
        thing_ = 13;
        int before = kNothing;
        for (const Held& h : play_.round().held)
            if (h.who == what_.who && isGun(h.thing)) {
                if (h.ms <= start_) before = h.thing;
                else if (before == kNothing) { before = h.thing; break; }
            }
        if (before != kNothing) thing_ = before;
    }
    spike_.reset();
    const Round& r = play_.round();
    if (r.planted && r.plant.ms <= start_) {
        spike_.emplace(SpikeSpot{r.plant.at, r.plant.yaw * kDegree, std::max(1.f, Spike::kFuse - float(start_ - r.plant.ms) / 1000)}, true);
    }
    CrowdDrill::began();
}

// Where he goes in the next seconds, and then he holds there.
Goal SituationDrill::goalOf(int seat) const {
    Goal g;
    const double now = ms();
    const Seen here = play_.at(seat, now);
    g.at = here.feet;
    g.yaw = here.yaw;
    for (double later = 5000; later >= 1000; later -= 1000)
        if (const Seen s = play_.at(seat, now + later); s.there && !s.inAir) {
            g.at = s.feet;
            g.yaw = s.yaw;
            break;
        }
    g.leash = 1800;
    return g;
}

void SituationDrill::fill(Crowd& crowd) {
    seats_.clear();
    places_.fill(-1);
    const int mine = match_->fighters[size_t(what_.who)].team;
    for (int seat = 0; seat < kSeats; seat++) {
        if (seat == what_.who) continue;
        const Seen s = play_.at(seat, start_);
        if (!s.there) continue;
        Crowd::Member m;
        m.person = personOf(habits_.get(), rank_, rng_);
        m.team = match_->fighters[size_t(seat)].team == mine ? 0 : 1;
        m.gun = isGun(s.thing) ? s.thing : 13;
        m.life = std::max(1.f, s.health + s.armour);
        m.agent = seat;
        m.name = match_->fighters[size_t(seat)].label;
        m.feet = s.feet;
        m.yaw = s.yaw;
        m.goal = goalOf(seat);
        places_[size_t(seat)] = crowd.add(std::move(m));
        seats_.push_back(seat);
        crowd.follow(seats_.size() - 1);
    }
    crowd.script = [this](size_t k) -> std::optional<Seen> {
        const Seen s = play_.at(seats_[k], ms());
        if (s.there) return s;
        return std::nullopt;
    };
    crowd.wakes = [this](size_t k) {
        woken_[size_t(seats_[k])] = ms();
        crowd_->mind(k).goal = goalOf(seats_[k]);
        // what he had in the hands, or the gun he would have taken out
        const Seen s = play_.at(seats_[k], ms());
        if (isGun(s.thing)) crowd_->member(k).gun = s.thing;
        crowd_->mind(k).sniper = isSniper(BotGun(crowd_->member(k).gun));
    };
}

// His next fights are with somebody who is not where the file says.
bool SituationDrill::fightsSomebodyElse(int seat) const {
    const auto gone = [&](int other) {
        if (other == kNobody || other == seat) return false;
        if (other == what_.who) return true;
        const int k = places_[size_t(other)];
        return k < 0 || !crowd_->alive(size_t(k)) || !crowd_->scripted(size_t(k));
    };
    for (const Blow& b : play_.round().blows) {
        if (b.ms < ms() || b.ms > ms() + 700) continue;
        if (b.from == seat && gone(b.to)) return true;
        if (b.to == seat && gone(b.from)) return true;
    }
    return false;
}

BotPilot::Led SituationDrill::lead(size_t which, Bots& bots, const World& world, const Player& player, float dt) {
    // what happened in the file since the last step, once per step
    if (wait_ <= 0 && acted_ < ms()) {
        act(bots, acted_, ms());
        acted_ = ms();
    }
    return CrowdDrill::lead(which, bots, world, player, dt);
}

void SituationDrill::act(Bots& bots, double after, double until) {
    const Round& r = play_.round();
    Playback::between(r.shots, after, until, [&](const Shot& x) {
        const int k = places_[size_t(x.who)];
        if (k < 0 || !crowd_->scripted(size_t(k)) || !crowd_->alive(size_t(k)) || !isGun(x.thing)) return;
        const Seen s = play_.at(x.who, x.ms);
        if (!s.there) return;
        crowd_->shows(size_t(k), bots, s.feet + Vec3{0, 0, s.eye()}, x.known ? heading(x.yaw * kDegree, x.pitch * kDegree) : heading(s.yaw, s.pitch));
    });
    Playback::between(r.deaths, after, until, [&](const Death& d) {
        const int k = places_[size_t(d.victim)];
        if (k < 0 || !crowd_->alive(size_t(k)) || !crowd_->scripted(size_t(k))) return;
        const int by = d.killer == kNobody ? -1 : places_[size_t(d.killer)];
        // whoever killed him is busy with something else now, or dead: he lives
        const bool happens = d.killer == kNobody || (by >= 0 && crowd_->alive(size_t(by)) && crowd_->scripted(size_t(by)));
        if (!happens) return crowd_->wake(size_t(k));
        const Seen s = play_.at(d.victim, d.ms - 1), q = d.killer == kNobody ? s : play_.at(d.killer, d.ms);
        crowd_->kills(size_t(k), bots, by, d.thing, d.head, d.wall, s.feet - q.feet);
    });
}

void SituationDrill::watch(float dt) {
    const auto& scene = crowd_->scene();
    for (size_t k = 0; k < seats_.size(); k++) {
        if (!crowd_->alive(k) || !crowd_->scripted(k)) continue;
        const auto& known = crowd_->mind(k).contacts();
        bool wakes = false;
        for (size_t a = 0; a < known.size() && !wakes; a++) {
            const Mind::Contact& c = known[a];
            const bool follows = a > 0 && crowd_->scripted(a - 1);
            if (follows) continue;  // what happens between two who follow the file is in the file
            wakes = c.seen || (scene.now - c.known < .3 && flatDistance(c.at, scene.actors[k + 1].feet) < (a == 0 ? 1100 : 700));
        }
        if (wakes || fightsSomebodyElse(seats_[k])) crowd_->wake(k);
    }
    if (ended()) return;
    const bool won = !rivals_.empty() && std::all_of(rivals_.begin(), rivals_.end(), [&](int seat) { return places_[size_t(seat)] < 0 || !crowd_->alive(size_t(places_[size_t(seat)])); });
    bool danger = false;
    for (size_t k = 0; k < seats_.size(); k++) danger |= crowd_->alive(k) && crowd_->member(k).team != 0 && crowd_->mind(k).busy() && crowd_->mind(k).contacts().size() && crowd_->mind(k).contacts()[0].seen;
    calm_ = won && !danger ? calm_ + dt : 0;
    if (won && decided_ < 0) decided_ = ms();
    if (calm_ > 1.2f) return finish(kills_ > 0, kills_ > 0 ? "FIGHT WON" : "HE DIED WITHOUT YOU", kills_ > 0 ? "won" : "time");
    if (ms() > what_.until + 15000) finish(false, "TIME OUT", "time");
}

void SituationDrill::killed(int, bool) {}

void SituationDrill::playerDied() {
    if (decided_ < 0) decided_ = ms();
    CrowdDrill::playerDied();
}

std::optional<float> SituationDrill::clock() const {
    return std::max(0.f, 100 - float(ms()) / 1000);
}

std::vector<Prop> SituationDrill::props() const { return propsAt(play_.round().objects, ms()); }
std::span<const Object> SituationDrill::things() const { return play_.round().objects; }
// Of one of them, who is still alive or had already thrown it.
bool SituationDrill::isHostile(const Object& o) const {
    if (match_->fighters[size_t(o.who)].team == match_->fighters[size_t(what_.who)].team) return false;
    const int k = places_[size_t(o.who)];
    return o.begins() <= start_ + 200 || k < 0 || (crowd_ && crowd_->alive(size_t(k)));
}
std::vector<World::Veil> SituationDrill::veils() const { return veilsAt(play_.round().objects, ms()); }

std::string SituationDrill::summary() const {
    std::string now = !ended() ? "" : ended()->won ? "now you won it" : ended()->how == "died" ? "now you died" : "now nothing was decided";
    if (!now.empty() && decided_ >= 0 && ended()->how != "time") now += " after " + seconds(std::max(0., decided_ - what_.from));
    return (then_.empty() ? "" : "In the match " + then_ + "; ") + now + ".";
}

}
