#include "trainer/modes.h"
#include <algorithm>
#include <cmath>

namespace trainer {

const std::vector<ModeInfo>& modes() {
    static const std::vector<ModeInfo> all{
        {"duels", "Duels"}, {"post-plant", "Post-plant"}, {"quickfire", "Quickfire"}, {"repeek", "Repeek"}, {"retake", "Retake", ModeInfo::Both}, {"clutch", "Clutch", ModeInfo::Both}, {"entry", "Entry", ModeInfo::Attack, true},
        {"trade", "Trade"}, {"blitz", "Blitz", ModeInfo::Defense}, {"defender", "Defender", ModeInfo::Defense}, {"waves", "Waves", ModeInfo::Defense}, {"angle-holding", "Angle holding", ModeInfo::Defense}, {"pistol", "Pistol round", ModeInfo::Both}, {"eco-round", "Their eco round", ModeInfo::Both},
        {"beat-operator", "Beat the Operator", ModeInfo::Attack, true}, {"first-kill", "First kill of the round", ModeInfo::Both}, {"blade-storm-round", "Blade Storm round", ModeInfo::Attack, true}, {"kit-rounds", "Kit rounds", ModeInfo::Attack, true}, {"gun-ladder", "Gun ladder", ModeInfo::Both}, {"one-try", "One try", ModeInfo::Both},
        {"sound", "Steps behind a wall", ModeInfo::Both}, {"quick-look", "Quick look", ModeInfo::Both}, {"think", "Think while you aim", ModeInfo::Attack}, {"updraft", "Where to updraft", ModeInfo::Attack, true}, {"flash-turn", "Turn from the flash", ModeInfo::Attack}, {"weekly", "Weekly test", ModeInfo::Both}};
    return all;
}

const ModeInfo* modeNamed(std::string_view id) {
    const auto i = std::find_if(modes().begin(), modes().end(), [&](const ModeInfo& m) { return id == m.id; });
    return i == modes().end() ? nullptr : &*i;
}

MapData mapData(const std::vector<std::filesystem::path>& folders, const std::string& map) {
    MapData d;
    for (const auto& folder : folders)
        for (const SavedDrill& s : savedDrills(folder, map)) {
            DrillPlan p;
            if (!loadPlan(p, s.file) || p.spots.empty()) continue;
            if (p.spike && std::none_of(d.spikes.begin(), d.spikes.end(), [&](const SpikeSpot& q) { return flatDistance(q.pos, p.spike->pos) < 60; })) d.spikes.push_back(*p.spike);
            d.plans.push_back(std::move(p));
        }
    d.places = placesFrom(folders, map);
    return d;
}

namespace {
    constexpr const char* kKit[]{"Smoke after the first kill", "Dash right after the first kill", "Updraft before the first shot", "Dash into your own smoke"};
    // from the cheapest to the most expensive, and the knife of nobody
    constexpr int kLadder[]{0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 11, 15, 12, 13, 14, 18, 19, 16, 17};
    constexpr const char* kTries[]{"duels", "retake", "defender", "entry", "clutch"};  // of the one try of the day
    constexpr const char* kOperator[]{"Show a shoulder so that he shoots, then peek", "Smoke him off and get close", "Dash past him"};
}

ModeDrill::ModeDrill(const ModeInfo& mode, std::shared_ptr<const MapData> data, Team team, int sidearm, const World& world, std::shared_ptr<const Ways> ways)
    : PlanDrill(DrillPlan{}, std::move(team), "training", mode.id, cardFor(mode.id, mode.title), world, std::move(ways)), info_(&mode), data_(std::move(data)), sidearm_(sidearm), ladder_(std::string_view(mode.id) == "gun-ladder"), once_(std::string_view(mode.id) == "one-try"), weekly_(std::string_view(mode.id) == "weekly") {}

std::optional<int> ModeDrill::gun() const {
    if (ladder_) return kLadder[size_t(std::min<int>(rungs_, int(std::size(kLadder)) - 1))];
    return is("pistol") ? std::optional(sidearm_) : std::nullopt;
}

const DrillPlan* ModeDrill::some(bool defense, bool spike) {
    std::vector<const DrillPlan*> all;
    for (const DrillPlan& p : data_->plans)
        if (p.defense == defense && p.spike.has_value() == spike) all.push_back(&p);
    return all.empty() ? nullptr : all[rng_() % all.size()];
}

std::optional<Vec3> ModeDrill::apart(const Vec3& from, float least, float most, const std::vector<Vec3>& unseenBy) {
    if (!ways_ || ways_->empty()) return {};
    const int here = ways_->nearest(from);
    if (here < 0) return {};
    std::optional<Vec3> seen;
    for (int tries = 0; tries < 220; tries++) {
        const int at = int(rng_() % ways_->size());
        const Vec3 p = ways_->at(at);
        const float straight = flatDistance(p, from);
        if (straight > most || straight < least * .45f) continue;
        const bool open = std::any_of(unseenBy.begin(), unseenBy.end(), [&](const Vec3& q) { return inSight(world(), q + Vec3{0, 0, 175}, p); });
        if (open && seen) continue;
        const auto route = ways_->route(at, here, most);
        if (route.empty() || ways_->length(route) < least) continue;
        const auto feet = rest(world(), p, 40, 120);
        if (!feet) continue;
        if (!open) return feet;
        seen = feet;
    }
    return seen;
}

std::vector<DrillSpot> ModeDrill::spotsNear(const Vec3& at, float most, size_t count, float least) {
    std::vector<DrillSpot> all;
    for (const DrillPlan& p : data_->plans) {
        if (p.defense) continue;
        for (const DrillSpot& s : p.spots)
            if (const float away = flatDistance(s.looksFrom(), at); away < most && away > least && std::fabs(s.pos.z - at.z) < 900) all.push_back(s);
    }
    std::shuffle(all.begin(), all.end(), rng_);
    std::vector<DrillSpot> r;
    for (const DrillSpot& s : all) {
        if (r.size() >= count) break;
        if (std::none_of(r.begin(), r.end(), [&](const DrillSpot& q) { return flatDistance(q.looksFrom(), s.looksFrom()) < 280; })) r.push_back(s);
    }
    return r;
}

void ModeDrill::facing(const Vec3& to) {
    Vec3 first = to;
    if (ways_ && !ways_->empty())
        if (const auto way = ways_->walk(world(), base_.start, to, 9000); !way.empty())
            for (const Vec3& p : way)
                if (flatDistance(p, base_.start) > 150) {
                    first = p;
                    break;
                }
    base_.yaw = yawTo(base_.start, first);
}

void ModeDrill::asBase(DrillPlan p) {
    base_ = std::move(p);
    base_.few = base_.many = 100;
    base_.title = info_->title;
}

bool ModeDrill::make() {
    mine_ = true;
    total_ = 0;
    limit_ = 0;
    rushes_ = false;
    job_.clear();
    things_.clear();
    flashes_ = caught_ = 0;
    const auto pick = [&](size_t least, size_t most) { return least + rng_() % (most - least + 1); };
    const auto trim = [&](DrillPlan& p, size_t count) {
        std::shuffle(p.spots.begin(), p.spots.end(), rng_);
        std::vector<DrillSpot> r;
        for (const DrillSpot& s : p.spots)
            if (r.size() < count && std::none_of(r.begin(), r.end(), [&](const DrillSpot& q) { return DrillPlan::samePlace(q, s); })) r.push_back(s);
        p.spots = std::move(r);
    };
    const auto attack = [&](size_t least, size_t most) {
        const DrillPlan* p = some(false, false);
        if (!p) return false;
        DrillPlan q = *p;
        trim(q, pick(least, most));
        asBase(std::move(q));
        return !base_.spots.empty();
    };
    const auto defense = [&](int atOnce, float gap, int total) {
        const DrillPlan* p = some(true, false);
        if (!p) return false;
        asBase(*p);
        base_.atOnce = atOnce;
        base_.gap = gap;
        total_ = total;
        return true;
    };
    // around a spike that is already down
    const auto around = [&](bool mine, size_t least, size_t most) {
        if (data_->spikes.empty()) return false;
        SpikeSpot s = data_->spikes[rng_() % data_->spikes.size()];
        DrillPlan p;
        s.seconds = between(32, 42);
        p.spike = s;
        // who comes to defuse it starts away from it, and who keeps it is next to it
        p.spots = mine ? spotsNear(s.pos, 5200, pick(least, most), 1700) : spotsNear(s.pos, 2300, pick(least, most));
        if (p.spots.empty()) return false;
        std::vector<Vec3> them;
        for (const DrillSpot& q : p.spots) them.push_back(q.looksFrom());
        const auto start = mine ? apart(s.pos, 300, 1700, them) : apart(s.pos, 2300, 4800, them);
        if (!start) return false;
        p.start = *start;
        asBase(std::move(p));
        mine_ = mine;
        facing(s.pos);
        return true;
    };
    // somebody in a real place, and I a walk away
    const auto against = [&](float least, float most) {
        std::vector<const DrillSpot*> all;
        for (const DrillPlan& p : data_->plans)
            if (!p.defense && !p.spike)
                for (const DrillSpot& s : p.spots) all.push_back(&s);
        if (all.empty()) return false;
        for (int tries = 0; tries < 12; tries++) {
            DrillPlan p;
            p.spots = {*all[rng_() % all.size()]};
            const Vec3 at = p.spots[0].looksFrom();
            const auto start = apart(at, least, most, {at});
            if (!start) continue;
            p.start = *start;
            p.seconds = 30;
            asBase(std::move(p));
            facing(at);
            return true;
        }
        return false;
    };

    if (is("duels")) return against(900, 2700);
    if (is("post-plant")) return around(true, 2, 4);
    if (is("retake")) return around(false, 2, 4);
    if (is("clutch")) return rng_() % 2 ? around(rng_() % 2 == 0, 2, 5) : attack(2, 5);
    if (is("quickfire")) return limit_ = 45, defense(1, .35f, 0);
    if (is("blitz")) return defense(5, .3f, 5);
    if (is("defender")) {
        if (!defense(2, 5, 5)) return false;
        // they come with a smoke and a flash, each one somewhere on a way of theirs
        const Vec3 eyes = base_.start + Vec3{0, 0, 175};
        for (const auto& [kind, when] : {std::pair{DrillUse::Smoke, between(2, 5)}, std::pair{DrillUse::Flash, between(4, 12)}}) {
            const DrillSpot& s = base_.spots[rng_() % base_.spots.size()];
            std::optional<Vec3> at;
            for (const Vec3& p : s.path)
                if (const float d = flatDistance(p, base_.start); !at && d > 450 && d < 2600 && world().sees(eyes, p + Vec3{0, 0, 170})) at = p;
            if (at) things_.push_back(thing(kind, *at, s.pos + Vec3{0, 0, 150}, double(when) * 1000, 0, int(things_.size()) + 1, 0));
        }
        return true;
    }
    if (is("waves")) return defense(3, .8f, 0);
    if (is("entry")) return attack(3, 4) && (base_.seconds = 25, job_ = "Smoke or dash on your way in", true);
    if (is("pistol")) return rng_() % 2 ? attack(4, 5) : defense(3, 1.5f, 5);
    if (is("eco-round")) return rushes_ = rng_() % 2, rushes_ ? defense(5, .25f, 5) : attack(5, 5);
    if (is("blade-storm-round")) return attack(3, 4);
    if (is("first-kill")) return rng_() % 2 ? attack(4, 5) : defense(3, 1.2f, 0);
    if (is("kit-rounds")) {
        jobKind_ = int(rng_() % std::size(kKit));
        return attack(3, 4) && (job_ = kKit[jobKind_], true);
    }
    if (is("flash-turn")) {
        // somebody who comes with his own flash, which opens where I see it
        for (int tries = 0; tries < 30; tries++) {
            if (!against(800, 2600)) return false;
            const Vec3 his = base_.spots[0].looksFrom(), eyes = base_.start + Vec3{0, 0, 175};
            const auto way = ways_->walk(world(), his, base_.start, 9000);
            std::optional<Vec3> at;
            for (size_t k = 0; k < way.size() && !at; k++)
                if (const float d = flatDistance(way[k], base_.start); d > 350 && d < 1800 && world().sees(eyes, way[k] + Vec3{0, 0, 170})) at = way[k];
            if (!at) continue;
            flashAt_ = between(1.6f, 4);
            things_ = {thing(DrillUse::Flash, *at, his + Vec3{0, 0, 150}, double(flashAt_) * 1000, 0, 1, 0)};
            base_.yaw = yawTo(base_.start, *at);
            base_.seconds = 25;
            peeks_ = way;
            return true;
        }
        return false;
    }
    if (is("trade")) {
        if (!against(1200, 3200)) return false;
        return true;
    }
    if (is("repeek")) {
        // somebody who already looks at the corner I stand behind
        for (int tries = 0; tries < 30; tries++) {
            if (!against(700, 2400)) return false;
            const Vec3 his = base_.spots[0].looksFrom();
            const auto way = ways_->walk(world(), base_.start, his, 9000);
            Vec3 before = base_.start;
            for (const Vec3& to : way) {
                const float leg = flatDistance(before, to);
                for (float d = 0; d < leg; d += 30) {
                    const Vec3 p = before + (to - before) * (d / std::max(1.f, leg));
                    if (!inSight(world(), his + Vec3{0, 0, 175}, p)) continue;
                    const Vec3 back = before + (to - before) * (std::max(0.f, d - 130) / std::max(1.f, leg));
                    const auto feet = rest(world(), back, 60, 120);
                    if (!feet || inSight(world(), his + Vec3{0, 0, 175}, *feet) || flatDistance(p, his) < 500) break;
                    base_.start = *feet;
                    base_.yaw = yawTo(*feet, p);
                    base_.spots[0].pos = his;
                    base_.spots[0].opens.reset();
                    base_.spots[0].yaw = yawTo(his, p);
                    base_.still = true;
                    return true;
                }
                before = to;
            }
        }
        return false;
    }
    if (is("beat-operator")) {
        jobKind_ = int(rng_() % std::size(kOperator));
        job_ = kOperator[jobKind_];
        // a long line, and he already has the scope on it
        for (int tries = 0; tries < 16; tries++) {
            if (!against(1800, 5000)) return false;
            DrillSpot& s = base_.spots[0];
            s.pos = s.looksFrom();
            s.opens.reset();
            s.gun = 17;
            const Vec3 eyes = s.pos + Vec3{0, 0, 165};
            const RayHit h = world().raycast(eyes, eyes + heading(s.yaw) * 6000);
            if (!h.found || h.t * 6000 > 2400) break;
        }
        base_.still = true;
        base_.seconds = 35;
        return true;
    }
    return against(900, 2700);
}

DrillPlan ModeDrill::draw(std::mt19937& rng) {
    if (ladder_) info_ = modeNamed("duels");
    if (once_) info_ = modeNamed(kTries[size_t(std::clamp(round_ - 1, 0, kRounds - 1))]);
    if (weekly_) {
        // the same fight for the same round, in every week
        rng_.seed(20270104u + unsigned(round_) * 7919u);
        info_ = modeNamed(round_ % 4 == 0 ? "repeek" : "duels");
    }
    for (int k = 0; k < 6; k++)
        if (make()) break;
    return PlanDrill::draw(rng);
}

void ModeDrill::began() {
    jobDone_ = false;
    clouds_ = shots_ = 0;
    dashedAt_ = upAt_ = cloudAt_ = killedAt_ = hitAt_ = -1e9;
    saw_ = hid_ = went_ = pending_ = false;
    friend_ = killer_ = -1;
    friendDied_ = -1;
    PlanDrill::began();
}

Crowd::Member ModeDrill::memberAt(const DrillSpot& s) {
    Crowd::Member m = PlanDrill::memberAt(s);
    if (is("pistol")) {
        static constexpr int kPistols[]{0, 3, 3, 5, 2, 0};
        m.gun = kPistols[rng_() % std::size(kPistols)];
        m.life = m.gun == 0 ? 125.f : 100.f;
    } else if (is("eco-round")) {
        static constexpr int kCheap[]{0, 1, 5, 8, 3, 9, 0};
        m.gun = kCheap[rng_() % std::size(kCheap)];
        m.life = rng_() % 2 ? 125.f : 100.f;
    } else if (is("beat-operator")) {
        m.gun = 17;
        m.goal.watch.clear();
    } else if (is("flash-turn")) {
        // out a moment after it
        m.goal.opens.reset();
        m.goal.kind = Goal::Go;
        m.goal.path = peeks_;
        m.goal.at = peeks_.empty() ? m.feet : peeks_.back();
        m.goal.starts = std::max(.1f, flashAt_ - .35f);
    } else if (is("duels") && rng_() % 100 < 35) {
        // he comes, instead of waiting
        m.goal.opens.reset();
        m.goal.kind = Goal::Hunt;
    }
    return m;
}

void ModeDrill::fill(Crowd& crowd) {
    PlanDrill::fill(crowd);
    if (!is("trade") || base_.spots.empty()) return;
    // one of mine goes in first, by the way I would go
    Crowd::Member m;
    m.person = person();
    m.team = 0;
    m.name = "Teammate";
    m.agent = int(crowd.size());
    const Vec3 his = base_.spots[0].looksFrom();
    std::vector<Vec3> way = ways_ ? ways_->walk(world(), base_.start, his, 9000) : std::vector<Vec3>{};
    if (way.empty()) way = {his};
    const Vec3 d = way.front() - base_.start;
    const auto ahead = rest(world(), base_.start + d * std::min(.8f, 260 / std::max(1.f, flatDistance(way.front(), base_.start))), 60, 120);
    m.feet = ahead ? *ahead : base_.start;
    m.yaw = yawTo(m.feet, way.front());
    m.life = 100;
    m.goal.kind = Goal::Go;
    m.goal.path = way;
    m.goal.at = his;
    m.goal.starts = .6f;
    friend_ = crowd.add(std::move(m));
    spotOf_.push_back(0);
    deadFor_.push_back(99);
}

void ModeDrill::smokes(const std::vector<SmokeCloud>& all) {
    for (const SmokeCloud& c : all)
        if (c.id > lastCloud_) lastCloud_ = c.id, clouds_++, cloudAt_ = played_;
}

void ModeDrill::hitSomebody(int who, int region, bool killed) {
    if (!shots_++) hitAt_ = played_;
    PlanDrill::hitSomebody(who, region, killed);
}

void ModeDrill::killed(int who, bool byMe) {
    PlanDrill::killed(who, byMe);
    if (ladder_ && byMe) rungs_++;
    if (who == friend_) {
        friendDied_ = played_;
        killer_ = -1;
        // whoever it was that saw him last
        for (size_t k = 0; k < crowd_->size(); k++)
            if (crowd_->member(k).team != 0 && crowd_->alive(k)) killer_ = int(k);
    } else if (byMe && killedAt_ < 0) killedAt_ = played_;
}

void ModeDrill::watch(float dt) {
    if (me_.dashing) dashedAt_ = played_;
    if (me_.updrafting) upAt_ = played_;
    // whether I saw him, went back and came again
    bool open = false, sees = false;
    for (size_t k = 0; k < crowd_->size(); k++) {
        if (!crowd_->alive(k) || crowd_->member(k).team == 0) continue;
        open |= crowd_->scene().clearTo(0, int(k) + 1) > 0;
        sees |= crowd_->scene().clearTo(int(k) + 1, 0) > 0;
    }
    if (open) {
        if (hid_) went_ = true;
        saw_ = true;
    } else if (saw_) hid_ = true;
    (void)sees;
    PlanDrill::watch(dt);
}

void ModeDrill::decide(float dt) {
    if (is("trade") && friend_ >= 0) {
        const bool his = crowd_->alive(size_t(friend_)) || crowd_->appear(size_t(friend_)).has_value();
        const int left = crowd_->living(1);
        if (friendDied_ < 0 && his && left == 0) return finish(true, kills_ ? "CLEARED" : "HE DID IT ALONE", "cleared");
        if (friendDied_ >= 0 && left == 0) {
            jobDone_ = played_ - friendDied_ <= 2;
            return finish(jobDone_, jobDone_ ? "TRADED" : "TOO LATE", jobDone_ ? "cleared" : "time");
        }
        if (friendDied_ >= 0 && played_ - friendDied_ > 6) return finish(false, "NOT TRADED", "time");
        if (played_ > 40) finish(false, "TIME OUT", "time");
        return;
    }
    if (is("first-kill")) {
        if (kills_ > 0) return finish(true, "FIRST KILL", "decided");
        if (played_ > 45) return finish(false, "NOBODY DIED", "time");
    }
    if (is("repeek") && crowd_->living(1) == 0) {
        job_ = "Peek, go back, swing again";
        jobDone_ = went_;
        return finish(true, went_ ? "REPEEKED" : "KILLED ON THE FIRST PEEK", "cleared");
    }
    if (is("kit-rounds") && !job_.empty()) {
        const bool first = killedAt_ >= 0;
        switch (jobKind_) {
        case 0: jobDone_ |= first && cloudAt_ > killedAt_; break;
        case 1: jobDone_ |= first && dashedAt_ > killedAt_ && dashedAt_ - killedAt_ < 1.6; break;
        case 2: jobDone_ |= upAt_ >= 0 && (hitAt_ < 0 || upAt_ < hitAt_); break;
        default: jobDone_ |= clouds_ > 0 && dashedAt_ > cloudAt_ && dashedAt_ - cloudAt_ < 2.5; break;
        }
        if (crowd_->living(1) == 0) {
            // the smoke after the last kill still counts for a moment
            if (!jobDone_ && !pending_) pending_ = true, limit_ = played_ + 2.5f;
            if (jobDone_ || played_ > limit_) return finish(jobDone_, jobDone_ ? "JOB DONE" : "CLEARED, BUT NOT THE JOB", jobDone_ ? "cleared" : "time");
            return;
        }
    }
    if (is("entry")) jobDone_ |= clouds_ > 0 || dashedAt_ >= 0;
    if (is("beat-operator") && crowd_->size()) {
        // he shot, and I am still alive
        const bool shot = crowd_->shotsOf(0) > 0;
        jobDone_ |= jobKind_ == 0 ? shot && killedAt_ < 0 : jobKind_ == 1 ? clouds_ > 0 : dashedAt_ >= 0;
    }
    if (limit_ > 0 && !pending_ && played_ > limit_) {
        bestStreak_ = std::max(bestStreak_, streak_);
        return finish(true, "TIME", "decided");
    }
    PlanDrill::decide(dt);
}

std::optional<float> ModeDrill::clock() const {
    if (limit_ > 0 && !pending_) return std::max(0.f, limit_ - played_);
    return PlanDrill::clock();
}

std::string ModeDrill::step() const {
    if (!job_.empty() && !ended()) return job_ + (jobDone_ ? ".  Done." : ".");
    if (!helps() || ended()) return {};
    if (is("trade")) return friendDied_ >= 0 ? "Now! He is still aiming there." : "Stay right behind him.";
    if (is("flash-turn")) return flashes_ + caught_ == 0 && played_ < flashAt_ + .05f ? "He throws a flash. Turn away from it." : "Turn back at once: he comes with it.";
    if (is("repeek")) return !saw_ ? "Peek for a moment and find him." : !hid_ ? "Back behind the wall." : "Swing again, and wider.";
    if (is("retake") || (spike_ && !spike_->ours())) return crowd_ && crowd_->living(1) ? "One side first, then the other." : "All of them are dead. Defuse it.";
    if (spike_) return "Do not let them defuse it. Time is on your side.";
    return {};
}

std::string ModeDrill::summary() const {
    if (!ended()) return {};
    if (ladder_) return rungs_ >= int(std::size(kLadder)) ? "The whole ladder." : std::string("Next: ") + thingName(kLadder[size_t(rungs_)]) + ", " + std::to_string(rungs_ + 1) + " of " + std::to_string(std::size(kLadder)) + ".";
    if (weekly_ && round_ >= kWeekly) return std::to_string(wins_) + " of " + std::to_string(round_) + " won. That was the test of this week. It is in PROGRESS, next to the ones before.";
    if (weekly_) return std::to_string(wins_) + " of " + std::to_string(round_) + " won, and " + std::to_string(kWeekly - round_) + " to go.";
    if (once_) return std::to_string(wins_) + " of " + std::to_string(round_) + " won" + (round_ >= kRounds ? ". That was your try of today. The next one is tomorrow." : ", and " + std::to_string(kRounds - round_) + " to go.");
    if (!job_.empty()) return job_ + (jobDone_ ? ": done." : ": not done.");
    if (is("flash-turn")) return caught_ ? "The flash caught you. Turn until it is behind you, and back." : flashes_ ? "You did not see the flash. Good." : "";
    if (is("trade") && friendDied_ >= 0) {
        char t[64];
        std::snprintf(t, sizeof t, "%.1f s after he died.", std::max(0., double(played_) - friendDied_));
        return t;
    }
    return {};
}

}
