#include "trainer/aim_drill.h"
#include "game/ui/language.h"
#include "trainer/room.h"
#include <algorithm>
#include <cmath>

namespace trainer {

namespace {
    using S = Scenario;
    constexpr float kRuns = 540, kGravity = 1500, kPastWall = 110;  // cm per second with a rifle; cm behind the front of the wall

    Card cardOf(const Scenario& s) {
        Card c = cardFor(s.id, s.title);
        if (c.advice.goal.empty()) {
            const std::string t = std::to_string(int(s.seconds)) + " seconds. ";
            c.advice.goal = t + (s.counts == S::TimeOn ? "What counts is how long you stay on him." : s.counts == S::Hurt ? "What counts is the damage you do." : s.counts == S::KillsByAccuracy ? "Kills count, and every miss lowers them." : s.heads ? "Kills count, and only heads kill." : "Kills count.");
        }
        return c;
    }
    float middle(std::vector<float> v) {
        std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(v.size() / 2), v.end());
        return v[v.size() / 2];
    }
    std::string whole(float x) { return std::to_string(int(std::lround(x))); }
    float angleTo(const Vec3& eye, const Vec3& a, const Vec3& b) {
        const Vec3 p = a - eye, q = b - eye;
        return std::acos(std::clamp(dot(p, q) / std::sqrt(std::max(1.f, dot(p, p) * dot(q, q))), -1.f, 1.f)) / kDegree;
    }
}

// Worked out from the numbers of the game: until the error of one bullet is almost gone.
float settles(int gun) {
    switch (gun) {
        case 3: return .3f;    // Ghost
        case 5: return .5f;    // Sheriff
        case 11: return .36f;  // Guardian
        case 12: return .34f;  // Phantom
        default: return .38f;  // Vandal
    }
}

AimDrill::AimDrill(Scenario s, Choices c, const World& world, std::shared_ptr<const Ways> ways)
    : Exercise("aim", c.file.empty() ? s.id : c.file, cardOf(s), world, std::move(ways)), scenario(std::move(s)), choices(std::move(c)), gun_(scenario.gun) {
    plan_.title = card.title;
    plan_.start = scenario.floor == S::Stand ? Vec3{0, kStandY, 0} : Vec3{};
}

// The ones in which reloading is part of it have the magazine of the gun.
bool AimDrill::endlessMagazine() const { return scenario.flow != S::Transfer && !(scenario.counts == S::Hurt && !scenario.burst && scenario.still); }

std::optional<float> AimDrill::rhythm() const {
    if (scenario.flow != S::Timing || choices.level > 3) return {};
    return std::clamp(1 - (played_ - lastShot_) / settles(gun_), 0.f, 1.f);
}

void AimDrill::adjust(BotRules& r) const {
    r.living = int(kSlots);
    r.respawn = 0;
    r.corpse = .45f;
    r.shootBack = r.hears = false;
    r.armor = true;
}

std::vector<std::pair<const char*, std::string>> AimDrill::columns() const {
    const int hits = result.head + result.body + result.leg;
    return {{"POINTS", whole(points())}, {tr("KILLS"), std::to_string(result.kills)}, {"HITS", result.bullets ? whole(100.f * float(hits) / float(result.bullets)) + "%" : "-"}, {"LEVEL", std::to_string(choices.level)}};
}

float AimDrill::points() const {
    const float hits = float(result.head + result.body + result.leg);
    switch (scenario.counts) {
        case S::TimeOn: return result.onMs / 10;
        case S::Hurt: return result.hurt;
        case S::KillsByAccuracy: return result.bullets ? 100 * float(result.kills) * std::min(1.f, hits / float(result.bullets)) : 0;
        default:
            // with a number to reach, what counts is how many in a minute
            if (scenario.until) return 100 * float(result.kills) * 60 / std::max(10.f, played_);
            return std::max(0.f, 100 * float(result.kills) + result.extra);
    }
}

// ---- where

DrillPlan AimDrill::draw(std::mt19937& rng) {
    DrillPlan p;
    p.title = card.title;
    p.map = "Room";
    p.seconds = 0;
    gap_ = std::clamp(choices.level - 1, 0, 4);
    switch (scenario.floor) {
        case S::Stand: p.start = {0, kStandY, 0}; break;
        case S::Gaps:
            if (scenario.sides > 1) gap_ = std::min(gap_, 1);
            p.start = {std::max(-300.f, kWallX - at(scenario.near_) * 100), gapY(gap_), 0};
            break;
        case S::Boxes: p.start = {0, boxY(gap_), 0}; break;
        case S::Yard: p.start = {-75, coverY(1), 0}; break;
        case S::OnMap: {
            peeks_.clear();
            if (!choices.map || !ways_ || ways_->empty()) break;
            p.map = choices.map->plans.empty() ? "" : choices.map->plans.front().map;
            const auto& stands = choices.map->places.defenders;
            // where people come past, and a step away from it, out of sight
            for (int tries = 0; tries < 40 && peeks_.size() < 4 && !stands.empty(); tries++) {
                peeks_.clear();
                const Vec3 feet = stands[rng() % stands.size()], eyes = feet + Vec3{0, 0, 175};
                for (int k = 0; k < 400 && peeks_.size() < 8; k++) {
                    const int i = int(rng() % ways_->size());
                    const Vec3 out = ways_->at(i);
                    const float away = flatDistance(out, feet);
                    if (away < at(scenario.near_) * 100 || away > at(scenario.far_) * 100 || !inSight(world(), eyes, out)) continue;
                    if (std::any_of(peeks_.begin(), peeks_.end(), [&](const Peek& q) { return flatDistance(q.out, out) < 250; })) continue;
                    for (const int j : ways_->around(i))
                        for (const int h : ways_->around(j))
                            if (const Vec3 hide = ways_->at(h); peeks_.empty() || peeks_.back().out.x != out.x || peeks_.back().out.y != out.y)
                                if (flatDistance(hide, out) > 60 && !inSight(world(), eyes, hide)) peeks_.push_back({hide, out});
                }
                p.start = feet;
            }
            if (!peeks_.empty()) p.yaw = yawTo(p.start, peeks_.front().out);
            break;
        }
        default: break;
    }
    start_ = p.start;
    startYaw_ = p.yaw;
    return p;
}

void AimDrill::began() {
    targets_.assign(kSlots, {});
    for (Target& t : targets_) t.since = 9;
    result = {};
    again_ = false;
    myLife_ = 150;
    deaths_ = burst_ = left_ = 0;
    bulletsLeft_ = 5;
    lastShot_ = lastKill_ = lastMiss_ = blackUntil_ = sayUntil_ = shotAt_ = -9;
    nextAt_ = 0;
    say_.clear(), step_.clear();
    pending_ = hitNow_ = firstNow_ = false;
    last_.reset();
    killFeet_ = start_;
    gun_ = scenario.gun;
    person_ = personOf(nullptr, choices.rank, rng_);
    used_ = choices.strafes && choices.strafes->enough(choices.rank) ? "real" : "own";
    act_ = S::Nobody;
    dir_ = rng_() & 1 ? 1.f : -1.f;
    waiting_ = true;
    counted_ = false;
    waitFor_ = between(at(scenario.waitsLeast), at(scenario.waitsMost));
    yaws_.clear();
    place_ = wall_ = shooter_ = -1;
    coveredFor_ = 0;
    out_ = dashed_ = false;
}

int AimDrill::living() const { return int(std::count_if(targets_.begin(), targets_.end(), [](const Target& t) { return t.here && t.alive; })); }

AimDrill::Target* AimDrill::put(const Vec3& feet, S::Move move) {
    for (Target& t : targets_) {
        if (t.here || t.since < .6f) continue;
        t = {};
        t.here = t.alive = true;
        t.body.pos = feet;
        t.body.onGround = true;
        t.body.groundZ = t.body.peakFeet = feet.z;
        t.home = feet;
        t.move = move;
        t.life = scenario.life;
        t.side = rng_() & 1 ? 1.f : -1.f;
        t.yaw = yawTo(feet, me_.feet);
        t.gun = scenario.gun == 17 ? 13 : scenario.gun;
        t.wait = between(0, .3f);
        return &t;
    }
    return nullptr;
}

// Out of the way of the others, and with "closer" right next to the last one.
std::optional<Vec3> AimDrill::somewhere(const Vec3* near_) {
    const Vec3 eyes = eye();
    const float closer = at(scenario.closer), least = at(scenario.near_), most = at(scenario.far_), spread = at(scenario.spread);
    for (int tries = 0; tries < 120; tries++) {
        const float metres = between(least, most), turn = (scenario.flow == S::Around ? between(-180, 180) : between(-spread, spread)) * kDegree;
        Vec3 p;
        if (scenario.floor == S::Stand) {
            const int row = std::clamp(int((metres * 100 - 1400) / 160), 0, kRows - 1);
            p = standRow(row);
            p.y += std::tan(turn) * (p.x - me_.feet.x) + (me_.feet.y - kStandY);
            if (std::fabs(p.y - kStandY) > 3300) continue;
        } else {
            p = me_.feet + heading((scenario.flow == S::Around ? 0 : startYaw_) + turn) * (metres * 100);
            p.z = start_.z;
            if (p.x < -4050 || p.x > 6050 || std::fabs(p.y) > 4050) continue;
        }
        const Vec3 head = p + Vec3{0, 0, kHeadStanding};
        bool free = true;
        for (const Target& t : targets_)
            if (t.here && t.alive) free &= flatDistance(t.body.pos, p) > 90 && angleTo(eyes, t.head(), head) > 1.5f;
        if (!free) continue;
        if (near_ && closer > 0 && tries < 100) {
            const float off = angleTo(eyes, *near_, head);
            if (off > closer || off < .8f) continue;
        }
        return p;
    }
    return std::nullopt;
}

// ---- how they move

void AimDrill::strafes(Target& t, float dt) {
    const Vec3 to = me_.feet - t.body.pos;
    const float yaw = std::atan2(to.y, to.x);
    const bool real = used_ == "real";
    if (real) {
        const auto& all = choices.strafes->ranks[size_t(choices.rank)];
        const auto still = [](const StrafePath& p, size_t k) {
            const auto &a = p.all[k ? k - 1 : 0], &b = p.all[std::min(k + 1, p.all.size() - 1)];
            return std::hypot(b.right - a.right, b.forward - a.forward) < float(b.ms - a.ms) * .08f;
        };
        if (!t.path) {
            const StrafePath& p = all[rng_() % all.size()];
            t.path = &p;
            t.at = 0;
            while (t.at + 2 < p.all.size() && !still(p, t.at)) t.at++;
            if (t.at + 2 >= p.all.size()) t.at = 0;
            t.pathMs = float(p.all[t.at].ms);
            t.pathFrom = t.body.pos;
            t.pathRight = {-std::sin(yaw), std::cos(yaw), 0};
            t.mirror = 1;
            // never farther and farther from where it began
            const float ends = (p.all.back().right - p.all[t.at].right), off = dot(t.body.pos - t.home, t.pathRight);
            if (std::fabs(off + ends) > std::fabs(off - ends)) t.mirror = -1;
            t.to = {p.all[t.at].right, p.all[t.at].forward, 0};
        }
        const auto& s = t.path->all;
        t.pathMs += dt * 1000;
        const size_t before = t.at;
        while (t.at + 1 < s.size() && float(s[t.at + 1].ms) <= t.pathMs) t.at++;
        int shots = 0;
        for (size_t k = before + 1; k <= t.at; k++) shots += s[k].shots;
        if (shots && choices.shootsBack) shootMe(t, between(0, 1) < .18f + .07f * float(choices.level) ? 40.f : -1.f);
        if (t.at + 1 >= s.size()) {
            t.path = nullptr;
            t.body.vel = {};
            return;
        }
        const auto &a = s[t.at], &b = s[t.at + 1];
        const float k = std::clamp((t.pathMs - float(a.ms)) / std::max(1.f, float(b.ms - a.ms)), 0.f, 1.f);
        const float right = (a.right + (b.right - a.right) * k - t.to.x) * t.mirror, forward = a.forward + (b.forward - a.forward) * k - t.to.y;
        Vec3 p = t.pathFrom + t.pathRight * right + Vec3{t.pathRight.y, -t.pathRight.x, 0} * forward;
        p.z = t.home.z;
        t.body.vel = (p - t.body.pos) * (1 / dt);
        t.body.pos = p;
        t.crouched = a.crouched;
    } else {
        Command c;
        c.yaw = yaw;
        if (t.wait > 0) {
            t.wait -= dt;
            if (t.wait <= 0) {
                const auto& s = person_.strafes.empty() ? Person::Strafe{} : person_.strafes[rng_() % person_.strafes.size()];
                t.run = std::clamp(s.cm, 30.f, 260.f) / kRuns + .09f;
                t.side = -t.side;
                // back towards where it began when it is too far
                const Vec3 right{-std::sin(yaw), std::cos(yaw), 0};
                if (const float off = dot(t.body.pos - t.home, right); std::fabs(off) > 260) t.side = off > 0 ? -1.f : 1.f;
                if (rng_() % 9 == 0) t.side = -t.side;
                t.crouched = false;
            }
        } else if (t.run > 0) {
            t.run -= dt;
            c.side = t.side;
            if (t.run <= 0) {
                const auto& s = person_.strafes.empty() ? Person::Strafe{} : person_.strafes[rng_() % person_.strafes.size()];
                t.wait = std::clamp(s.rest, .02f, .6f);
                t.crouched = between(0, 1) < (scenario.heads ? .4f : .1f);
                if (t.crouched) t.wait = std::max(t.wait, .3f);
                if (choices.shootsBack && t.since > .5f) shootMe(t, between(0, 1) < .18f + .07f * float(choices.level) ? 40.f : -1.f);
            }
        } else t.wait = .02f;
        c.crouch = t.crouched;
        MovementSettings mov;
        mov.weaponFactor = .8f * at(scenario.pace);
        stepMovement(t.body, c, mov, world(), dt);
        t.yaw = yaw;
        return;
    }
    const float high = t.crouched ? kCrouchedHeight : kStandingHeight, step = (kStandingHeight - kCrouchedHeight) / kCrouchTime * dt;
    t.body.height += std::clamp(high - t.body.height, -step, step);
    t.body.eye = 135 + (t.body.height - kCrouchedHeight);
    t.yaw = yaw;
}

void AimDrill::moves(Target& t, float dt) {
    t.since += dt;
    const Vec3 to = me_.feet - t.body.pos;
    const float away = std::max(1.f, std::hypot(to.x, to.y)), yaw = std::atan2(to.y, to.x), pace = at(scenario.pace);
    const Vec3 right{-to.y / away, to.x / away, 0}, ahead{to.x / away, to.y / away, 0};
    t.pitch = std::atan2(me_.feet.z + me_.eye - t.head().z, away);
    const auto goes = [&](const Vec3& v) {
        t.body.vel = v;
        t.body.pos = t.body.pos + v * dt;
    };
    const auto walks = [&](const Vec3& way, float factor) {
        Command c;
        c.yaw = std::atan2(way.y, way.x);
        c.forward = 1;
        MovementSettings mov;
        mov.weaponFactor = .8f * factor;
        stepMovement(t.body, c, mov, world(), dt);
        t.yaw = c.yaw;
    };
    switch (t.move) {
        case S::Still:
            t.body.vel = {};
            if (!(scenario.flow == S::Shooter && !t.aims)) t.yaw = yaw;
            break;
        case S::Strafes: strafes(t, dt); break;
        case S::Drifts: {
            t.wait -= dt;
            const float off = dot(t.body.pos - t.home, right);
            if (t.wait <= 0 || std::fabs(off) > 330) t.side = std::fabs(off) > 330 ? (off > 0 ? -1.f : 1.f) : -t.side, t.wait = between(.7f, 2.2f);
            goes(right * (t.side * kRuns * pace));
            t.yaw = yaw;
            break;
        }
        case S::Bounces: {
            // up from the floor, and another way without a warning
            t.wait -= dt;
            if (t.body.pos.z <= t.home.z + 1 && t.way.z <= 0) {
                t.way.z = between(560, 860);
                t.side = rng_() & 1 ? 1.f : -1.f;
            }
            if (t.wait <= 0) t.side = -t.side, t.wait = between(.35f, 1.3f), t.run = between(.5f, 1.2f);
            if (const float off = dot(t.body.pos - t.home, right); std::fabs(off) > 420) t.side = off > 0 ? -1.f : 1.f;
            t.way.z -= kGravity * dt;
            goes(right * (t.side * 520 * pace * t.run) + Vec3{0, 0, t.way.z});
            t.body.pos.z = std::max(t.body.pos.z, t.home.z);
            t.body.onGround = false;
            t.yaw = yaw;
            break;
        }
        case S::Crosses:
            goes(t.way * (kRuns * pace));
            t.yaw = std::atan2(t.way.y, t.way.x);
            if (dot(t.body.pos - t.to, t.way) > 0) leaves(t), result.missed++;
            break;
        case S::Comes: {
            t.wait -= dt;
            if (t.wait <= 0) t.side = -t.side, t.wait = between(.3f, .9f);
            walks(ahead + right * (t.side * .5f), pace);
            if (away < 170) leaves(t), hurtMe(999, t.knife ? "He got to you with the knife" : "He got to you");
            break;
        }
        case S::Flees:
            if (!t.hit) {
                t.body.vel = {};
                t.yaw = yaw;
                break;
            }
            t.wait -= dt;
            if (t.stage == 0 || t.wait <= 0) {
                t.stage = 1;
                const float turn = (rng_() & 1 ? 1.f : -1.f) * between(50, 150) * kDegree;
                t.way = heading(yaw + turn);
                t.wait = between(.5f, 1.1f);
            }
            walks(t.way, pace);
            break;
        case S::Dashes:
            t.wait -= dt;
            if (t.wait <= 0) {
                t.stage = (t.stage + 1) % 3;
                t.wait = t.stage == 0 ? between(.4f, .9f) : t.stage == 1 ? between(.28f, .42f) : between(.3f, .5f) / pace;
                const float off = dot(t.body.pos - t.home, right);
                t.side = std::fabs(off) > 400 ? (off > 0 ? -1.f : 1.f) : rng_() & 1 ? 1.f : -1.f;
                t.way = right * t.side + ahead * (away > 900 ? between(-.1f, .55f) : -.3f);
                t.way = t.way * (1 / std::sqrt(dot(t.way, t.way)));
            }
            if (t.stage == 0) walks(t.way, pace);
            else if (t.stage == 1) goes(t.way * (1250 * pace));
            else t.body.vel = {}, t.yaw = yaw;
            break;
        default: break;
    }
}

// ---- what happens to me and to them

bool AimDrill::seesMe(const Target& t) const {
    const Vec3 eyes = t.body.pos + Vec3{0, 0, t.body.eye};
    return world().sees(eyes, eye()) || world().sees(eyes, me_.feet + Vec3{0, 0, me_.height * .6f});
}

bool AimDrill::seen(const Target& t) const {
    const Vec3 side{-std::sin(me_.yaw) * 20, std::cos(me_.yaw) * 20, 0}, chest = t.body.pos + Vec3{0, 0, t.body.height * .68f};
    return world().sees(eye(), t.head()) || world().sees(eye(), chest + side) || world().sees(eye(), chest - side);
}

int AimDrill::on(const Target& t) const {
    int region = 0;
    const float d = touches(eye(), look(), t.body.pos, t.body.height, region);
    if (d > 1e8f || world().raycast(eye(), eye() + look() * d).found) return 0;
    return 1 + region;
}

void AimDrill::shootMe(Target& t, float damage) {
    t.shoots = damage;
    if (damage > 0) hurtMe(damage, "He shot you");
}

void AimDrill::hurtMe(float damage, const char* why) {
    myLife_ -= damage;
    if (myLife_ > 0) return;
    myLife_ = 150;
    deaths_++;
    result.deaths++;
    says(std::string(why) + ".");
}

void AimDrill::kill(Target& t, float worth) {
    result.kills++;
    result.extra += (worth - 1) * 100;
    lastKill_ = played_;
    last_ = t.head();
    killFeet_ = me_.feet;
    nextAt_ = played_ + .12f;
}

void AimDrill::damaged(int who, int region, float damage) {
    if (who < 0 || size_t(who) >= targets_.size()) return;
    Target& t = targets_[size_t(who)];
    result.hurt += damage;
    if (!scenario.heads || region == Head) t.life -= damage;
    t.hit = true;
}

void AimDrill::hitSomebody(int, int region, bool) {
    (region == Head ? result.head : region == Leg ? result.leg : result.body)++;
    hitNow_ = true;
}

void AimDrill::fired(bool first, bool moving) {
    if (ended()) return;
    const float before = played_ - lastShot_;
    if (scenario.burst && before >= scenario.rests) burst_ = 0;
    burst_++;
    result.bullets++;
    result.moving += moving;
    if (first) {
        result.firsts++;
        result.firstsMoving += moving;
        // the key was already let go, and the shot came before he had stopped
        const float speed = std::hypot(me_.vel.x, me_.vel.y);
        if (moving && speed < killedFrom_ - 20) result.early++;
        // to the nearest one that could be meant
        std::optional<Off> best;
        for (const Target& t : targets_)
            if (t.here && t.alive && seen(t))
                if (const Off o = offFrom(eye(), me_.yaw, me_.pitch, t.head()); std::hypot(o.side, o.height) < 15 && (!best || std::hypot(o.side, o.height) < std::hypot(best->side, best->height))) best = o;
        if (best) result.firstHeights.push_back(-best->height), result.firstSides.push_back(std::fabs(best->side));
    }
    if (scenario.gun == 17 && me_.scope < .95f && gun_ == 17) result.scoping++;
    firstNow_ = first;
    pending_ = true;
    hitNow_ = false;
    lastShot_ = played_;
    shotAt_ = played_;
    if (scenario.flow == S::Five) bulletsLeft_--;
    if (scenario.flow == S::Timing) out_ = before < settles(gun_) * .92f;  // too soon after the one before
    if (scenario.flow == S::NewAngle || scenario.flow == S::Five) {
        int nearest = 0;
        for (int k = 1; k < 3; k++)
            if (std::fabs(coverY(k) - me_.feet.y) < std::fabs(coverY(nearest) - me_.feet.y)) nearest = k;
        out_ = nearest == wall_;
        left_ = nearest;
    }
    if (scenario.flow == S::Leave && living()) left_ = 1;  // hit or miss, now out of sight
    for (Target& t : targets_)
        if (t.here && t.alive && t.shownAt >= 0 && !t.shot) {
            t.shot = true;
            result.reactions.push_back((played_ - t.shownAt) * 1000);
            // the hand went after him, instead of waiting for him
            if (scenario.flow == S::Hold && !yaws_.empty() && std::fabs(std::remainder(me_.yaw - yaws_.front(), 6.2831853f)) * flatDistance(t.body.pos, me_.feet) > 45) result.flicks++;
        }
}

void AimDrill::died(size_t which) {
    if (which >= targets_.size() || !targets_[which].here) return;
    Target& t = targets_[which];
    t.alive = t.here = false;
    t.since = 0;
    hitNow_ = true;
    if (ended()) return;
    float worth = 1;
    switch (scenario.flow) {
        case S::Shooter:
            if (int(which) != shooter_) worth = 0, says("He wasn't the one aiming at you.");
            else shooter_ = -1;
            break;
        case S::Timing:
            if (out_) worth = 0, says("Too soon. Wait until the gun has settled.");
            break;
        case S::StopTap:
            if (flatDistance(me_.feet, killFeet_) < 80) worth = 0, says("Strafe to another place first.");
            break;
        case S::Knives:
            if (me_.onGround) worth = .5f, says("In the air it counts double.");
            break;
        case S::NewAngle:
            if (out_) worth = 0, says("From another wall. He knows this one.");
            wall_ = left_;
            break;
        case S::Leave: worth = .5f; break;  // and the other half for leaving
        case S::DashShot:
            if (t.role == 1 && !dashed_) worth = 0, says("Dash between the two shots.");
            break;
        case S::Hold:
            if (act_ == S::Shoulder || act_ == S::Jump) worth = 1;
            break;
        default: break;
    }
    kill(t, worth);
}

std::optional<Vec3> AimDrill::appear(size_t which, const std::vector<Bot>&, const Vec3&) {
    if (which >= targets_.size() || !targets_[which].here) return std::nullopt;
    return targets_[which].body.pos;
}

BotPilot::Led AimDrill::lead(size_t which, Bots& bots, const World&, const Player&, float) {
    Target& t = targets_[which];
    Bot& b = bots.list[which];
    t.fresh = false;
    b.gun = BotGun(std::clamp(t.gun, 0, 19));
    b.loaded = b.gun;
    b.bare = t.knife;
    b.yaw = b.gaze = t.yaw;
    b.motion.pitch = t.pitch;
    b.zoomed = t.aims && isSniper(b.gun);
    b.crouched = t.crouched;
    // only heads count: a body lives on, whatever hits it
    const bool endless = scenario.counts == S::Hurt || scenario.beam || (scenario.heads && on(t) != 1 + int(Head));
    b.life = endless ? 1e6f : std::max(1.f, t.life);
    if (std::exchange(t.drops, false)) {
        bots.drop(b, Body, look());
        t.here = t.alive = false;
        t.since = 0;
        return {{}, t.body};
    }
    if (t.shoots != 0) {
        const Vec3 from = t.body.pos + Vec3{0, 0, t.body.eye};
        Vec3 to = me_.feet + Vec3{0, 0, me_.height * .7f} - from;
        if (t.shoots < 0) to = to + Vec3{0, 0, 60} + Vec3{-to.y, to.x, 0} * .03f;
        BotShot s;
        s.from = from;
        s.dist = std::sqrt(dot(to, to));
        s.dir = to * (1 / std::max(1.f, s.dist));
        s.who = int(which);
        s.agent = b.agent;
        s.gun = b.gun;
        s.blind = true;
        bots.shots.push_back(s);  // what it does to me is counted here, and the run goes on
        b.tFlash = 0;
        b.nShot++;
        t.shoots = 0;
    }
    return {{}, t.body};
}

// ---- the kinds of run

void AimDrill::watch(float dt) {
    yaws_.push_back(me_.yaw);
    if (yaws_.size() > 26) yaws_.erase(yaws_.begin());
    killedFrom_ = std::max(killedFrom_ * .97f, std::hypot(me_.vel.x, me_.vel.y));  // how fast I was a moment ago
    for (Target& t : targets_)
        if (t.here) moves(t, dt);
        else t.since += dt;
    if (std::exchange(pending_, false) && !hitNow_) {
        if (choices.guard && played_ - lastMiss_ < .35f) blackUntil_ = played_ + .6f, result.guards++;
        lastMiss_ = played_;
        if (scenario.flow == S::Hold || scenario.flow == S::Quick) {
            const Target* him = nullptr;
            for (const Target& t : targets_)
                if (t.here && t.shownAt >= 0) him = &t;
            if (!him) {
                result.tooEarly++;
                says("Nobody was there.");
            } else {
                if (act_ == S::Shoulder || act_ == S::Jump) result.baits++, result.extra -= 50, says("That was only a bait.");
                // the side of him on which the bullet went by
                const Vec3 to = him->body.pos - eye();
                const float off = std::remainder(std::atan2(to.y, to.x) - me_.yaw, 6.2831853f) * (him->body.vel.y * std::cos(me_.yaw) - him->body.vel.x * std::sin(me_.yaw) >= 0 ? 1.f : -1.f);
                (off < 0 ? result.tooEarly : result.tooLate)++;
            }
        }
    }
    step_.clear();
    switch (scenario.flow) {
        case S::Hold: holdEvent(dt); break;
        case S::Peek:
        case S::NewAngle:
        case S::Five:
        case S::Quick:
        case S::Duel:
        case S::Leave:
        case S::Swap: yard(dt); break;
        case S::DashShot: dashShot(dt); break;
        default:
            if (scenario.floor == S::OnMap) mapPeeks(dt);
            else pool(dt);
    }
    if (scenario.beam) beams(dt);
    if (ended()) return;
    if (scenario.until && result.kills >= scenario.until) return finish(Ended{good() >= 1, std::to_string(scenario.until) + " KILLS", {}, "cleared"});
    if (played_ >= scenario.seconds) finish(good() >= 1, good() >= 1 ? "WELL DONE" : "TIME", "time");
}

void AimDrill::pool(float dt) {
    const S::Flow flow = scenario.flow;
    const int wanted = flow == S::Transfer ? 2 : std::max(1, int(std::lround(at(scenario.alive))));
    const float shows = at(scenario.shows);
    for (size_t k = 0; k < targets_.size(); k++) {
        Target& t = targets_[k];
        if (!t.here) continue;
        if (flow == S::Shooter) {
            if (int(k) != shooter_ || played_ - t.shownAt < shows) continue;
            shootMe(t, 150);
            shooter_ = -1;
            nextAt_ = played_ + .5f;
        } else if (flow == S::Behind) {
            if (t.stage == 0) {
                // some steps towards me, which one hears
                Command c;
                c.yaw = yawTo(t.body.pos, me_.feet);
                c.forward = 1;
                stepMovement(t.body, c, {}, world(), dt);
                t.yaw = c.yaw;
                if (t.since > .55f) t.stage = 1, t.move = S::Strafes, t.home = t.body.pos;
            }
            if (t.since > shows + .55f) shootMe(t, 150), leaves(t), result.missed++;
        } else if (shows > 0 && t.since > shows && !t.knife) {
            if (flow == S::Around) shootMe(t, between(0, 1) < .2f + .06f * float(choices.level) ? 40.f : -1.f), t.since = shows * .5f;
            else leaves(t), result.missed++;
        }
    }
    if (flow == S::Timing) {
        static constexpr int kGuns[]{13, 12, 11, 5, 3};
        const int now = kGuns[std::min(4, int(played_ / scenario.seconds * 5))];
        if (now != gun_) gun_ = now, says(std::string("Now the ") + thingName(now) + ".");
    }
    if (played_ < nextAt_) return;
    if (flow == S::Shooter && shooter_ < 0 && living() == wanted) {
        // another one of them turns to me
        std::vector<int> all;
        for (size_t k = 0; k < targets_.size(); k++)
            if (targets_[k].here) all.push_back(int(k));
        shooter_ = all[rng_() % all.size()];
        Target& t = targets_[size_t(shooter_)];
        t.aims = true;
        t.shownAt = played_;
        t.shot = false;
        return;
    }
    if (flow == S::Return) {
        // only for who came back to the middle
        const Vec3 rests = eye() + heading(startYaw_) * 2000;
        if (living()) return;
        step_ = "Back to the middle";
        if (angleTo(eye(), eye() + look() * 1000, rests) > 2.5f || played_ - lastKill_ < .2f) return;
    }
    if (flow == S::Transfer && living()) return;
    if (flow == S::Behind) {
        if (living()) return;
        if (waiting_) waiting_ = false, waitFor_ = played_ + between(.7f, 2.4f);
        if (played_ < waitFor_) return;
        waiting_ = true;
        const float turn = me_.yaw + 3.14159f + between(-.9f, .9f);
        Vec3 p = me_.feet + heading(turn) * (between(at(scenario.near_), at(scenario.far_)) * 100);
        p = {std::clamp(p.x, -4000.f, 6000.f), std::clamp(p.y, -4000.f, 4000.f), start_.z};
        if (Target* t = put(p, S::Still)) t->shownAt = played_;
        return;
    }
    for (int guard = 0; living() < wanted && guard < 12; guard++) {
        if (scenario.move == S::Crosses) {
            const float metres = between(at(scenario.near_), at(scenario.far_)) * 100, side = rng_() & 1 ? 1.f : -1.f, half = std::min(1500.f, metres * .8f);
            Target* t = put(me_.feet + Vec3{metres, -half * side, 0}, S::Crosses);
            if (!t) return;
            t->way = {0, side, 0};
            t->to = t->body.pos + Vec3{0, 2 * half * side, 0};
            t->shownAt = played_;
            nextAt_ = played_ + between(.3f, 1.1f);
            return;
        }
        const auto p = somewhere(last_ ? &*last_ : nullptr);
        if (!p) return;
        Target* t = put(*p, flow == S::Shooter || flow == S::Timing || flow == S::Return ? S::Still : scenario.move);
        if (!t) return;
        t->shownAt = flow == S::Shooter ? -1.f : played_;
        if (scenario.move == S::Bounces && rng_() % 3 == 0) t->body.pos.z += 420, t->way.z = -1;  // from above
        if (flow == S::Shooter) t->yaw += (rng_() & 1 ? 1.f : -1.f) * between(.7f, 2.2f);
        if (flow == S::Around && rng_() % 6 == 0) t->knife = true, t->move = S::Comes;
        if (flow == S::Dodge) t->to = me_.feet;
        if (flow == S::Transfer) {
            const Vec3 d = *p - me_.feet;
            const float away = std::max(1.f, std::hypot(d.x, d.y));
            if (Target* u = put(*p + Vec3{-d.y / away, d.x / away, 0} * (between(110, 170) * (rng_() & 1 ? 1.f : -1.f)), scenario.move)) u->shownAt = played_;
            return;
        }
    }
}

// Staying on him, without a bullet.
void AimDrill::beams(float dt) {
    for (Target& t : targets_) {
        if (!t.here || !t.alive) continue;
        const bool is = on(t) > 0;
        const Vec3 to = t.body.pos - me_.feet;
        const float away = std::max(1.f, std::hypot(to.x, to.y));
        const Vec3 right{-to.y / away, to.x / away, 0};
        if (scenario.flow == S::Switch) {
            const float needs = .6f + .1f * float(choices.level);
            t.on = is ? t.on + dt : std::max(0.f, t.on - dt * .5f);
            if (is) result.onMs += dt * 1000;
            if (t.on >= needs) t.drops = true, t.alive = false, kill(t);
            continue;
        }
        if (scenario.flow == S::Opposite) {
            const float his = dot(t.body.vel, right), mine = dot(me_.vel, right);
            if (std::fabs(his) > 120 && his * mine > 0 && std::fabs(mine) > 120) {
                t.seesMe += dt;
                if (t.seesMe > .28f) {
                    step_ = "Go the other way";
                    continue;
                }
            } else t.seesMe = 0;
        }
        if (scenario.flow == S::Dodge) {
            // where he aims goes after me, as fast as a person turns
            const Vec3 off = me_.feet - t.to;
            const float d = std::hypot(off.x, off.y), goes = (300.f + 45 * float(choices.level)) * dt;
            t.to = d <= goes ? me_.feet : t.to + off * (goes / d);
            t.on = d < 38 ? t.on + dt : std::max(0.f, t.on - dt);
            if (t.on > .3f) t.on = 0, shootMe(t, 40), step_ = "Change side";
        }
        if (is) result.onMs += dt * 1000;
    }
}

// ---- holding: somebody comes past an edge, or not

void AimDrill::startAct() {
    waiting_ = false;
    counted_ = false;
    act_ = S::Act(std::discrete_distribution<int>(scenario.acts.begin(), scenario.acts.end())(rng_));
    if (scenario.sides > 1) dir_ = rng_() & 1 ? 1.f : -1.f;
    const bool boxes = scenario.floor == S::Boxes;
    if (boxes) dir_ = 1;
    const float half = boxes ? kBoxWide / 2 : kGapWide[size_t(gap_)] / 2, middle = boxes ? boxY(gap_) : gapY(gap_), x = boxes ? kBoxX[size_t(gap_)] + 150 : kWallX + kPastWall;
    edgeY_ = middle - half * dir_;
    turnsAt_ = act_ == S::Shoulder ? between(18, 28) : act_ == S::Jump ? between(60, 90) : act_ == S::TurnBack ? between(70, 120) : between(55, std::min(150.f, half * 2 - 30));
    waitFor_ = act_ == S::Nobody ? played_ + between(1.5f, 3) : 0;
    if (act_ == S::Nobody) return;
    for (int k = 0; k < scenario.together; k++) {
        Target* t = put({x, edgeY_ - 78 * dir_, 0}, S::kMoves);
        if (!t) continue;
        t->role = k;
        t->wait = k ? between(.12f, .55f) * float(k) : 0;  // after the first one
        t->yaw = yawTo(t->body.pos, me_.feet);
    }
}

void AimDrill::holdEvent(float dt) {
    if (waiting_) {
        waitFor_ -= dt;
        if (waitFor_ <= 0) startAct();
        return;
    }
    const auto over = [&] {
        waiting_ = true;
        aimAt_ = 0;
        waitFor_ = between(at(scenario.waitsLeast), at(scenario.waitsMost));
        act_ = S::Nobody;
    };
    if (act_ == S::Nobody) {
        if (played_ > waitFor_) over();
        return;
    }
    const float half = scenario.floor == S::Boxes ? kBoxWide / 2 : kGapWide[size_t(gap_)] / 2, pace = at(scenario.pace);
    bool anybody = false;
    for (Target& t : targets_) {
        if (!t.here) continue;
        anybody = true;
        if (t.wait > 0) {
            t.wait -= dt;
            continue;
        }
        const float at_ = (t.body.pos.y - edgeY_) * dir_, turns = turnsAt_ + 75 * float(t.role);
        const float fast = kRuns * pace * (act_ == S::Walk ? .5f : act_ == S::Low ? .6f : 1.f);
        // stage 0 comes, 1 stays, 2 goes back
        float wanted = 0;
        const bool crosses = act_ == S::Run || act_ == S::Walk;
        if (t.stage == 0) {
            wanted = fast;
            if (!crosses && at_ >= turns) t.stage = act_ == S::StepOut || act_ == S::Low ? 1 : 2, t.run = 0;
            if (crosses && at_ > 2 * half + 80) {
                leaves(t), t.since = 0, result.missed++;
                continue;
            }
        } else if (t.stage == 1) {
            t.run += dt;
            if (t.run > at(scenario.shows)) {
                // he came to fight, and he was faster
                if (seesMe(t)) shootMe(t, 150);
                result.missed++;
                t.stage = 2;
            }
        } else {
            wanted = -fast;
            if (at_ < -75) {
                leaves(t), t.since = 0;
                continue;
            }
        }
        const float now = t.body.vel.y * dir_, step = 3400 * dt, next = now + std::clamp(wanted - now, -step, step);
        t.body.vel = {0, next * dir_, 0};
        t.body.pos.y += next * dir_ * dt;
        if (act_ == S::Jump) {
            // one jump, out and back
            t.seesMe += dt;
            const float z = std::max(0.f, 480 * t.seesMe - .5f * 1420 * t.seesMe * t.seesMe);
            t.body.vel.z = (z - t.body.pos.z) / dt;
            t.body.pos.z = z;
            t.body.onGround = z <= 0;
        }
        t.crouched = act_ == S::Low;
        t.body.height = t.crouched ? kCrouchedHeight : kStandingHeight;
        t.body.eye = 135 + (t.body.height - kCrouchedHeight);
        t.yaw = crosses ? std::atan2(dir_, 0.f) : yawTo(t.body.pos, me_.feet);
        if (t.shownAt < 0 && seen(t)) {
            t.shownAt = played_;
            if (!std::exchange(counted_, true)) {
                // where the crosshair was waiting for him
                const Vec3 d = look();
                if (d.x > .2f) {
                    const Vec3 hit = eye() + d * ((t.body.pos.x - eye().x) / d.x);
                    result.edges.push_back(std::clamp((hit.y - edgeY_) * dir_, -400.f, 900.f));
                    result.heights.push_back(hit.z - t.head().z);
                }
            }
        }
        // how far past the edge somebody like this one is when I click
        if (t.shot && aimAt_ <= 0) {
            aimAt_ = 1;
            const float mine = result.reactions.empty() ? 250 : result.reactions.back(), own = mine / 1000 * std::max(150.f, std::fabs(next));
            if (!result.edges.empty() && act_ != S::Shoulder && act_ != S::Jump && mine < 1200)
                says("You took " + whole(mine) + " ms. Your place is " + whole(std::min(own, 2 * half - 20)) + " cm off the edge" + (act_ == S::Walk ? " for somebody who walks" : "") + ". You held " + whole(result.edges.back()) + ".", 2.6f);
        }
    }
    if (!anybody) over();
}

// ---- the yard: cover of my own, and places where they can be

Vec3 AimDrill::yardSide(int place) const { return yardPlaces()[size_t(place)].out; }

int AimDrill::yardPick(bool high, int notThis) {
    std::vector<int> good, any;
    const auto& all = yardPlaces();
    const float least = at(scenario.near_) * 100 - 100, most = at(scenario.far_) * 100 + 200;
    for (int k = 0; k < int(all.size()); k++) {
        if (all[size_t(k)].high != high || k == notThis) continue;
        any.push_back(k);
        const float away = flatDistance(all[size_t(k)].out, {0, kYardY, 0});
        if (away > least && away < most) good.push_back(k);
    }
    const auto& from = good.empty() ? any : good;
    return from[rng_() % from.size()];
}

bool AimDrill::covered() const {
    const Vec3 head = eye(), chest = me_.feet + Vec3{0, 0, me_.height * .6f};
    for (const YardPlace& p : yardPlaces()) {
        const Vec3 his = p.out + Vec3{0, 0, 175};
        if (world().sees(his, head) || world().sees(his, chest)) return false;
    }
    return true;
}

void AimDrill::yard(float dt) {
    const S::Flow flow = scenario.flow;
    const bool hidden = covered();
    coveredFor_ = hidden ? coveredFor_ + dt : 0;
    const float shows = at(scenario.shows) * (flow == S::Five ? 1 - .07f * float(result.kills) : 1.f);
    const bool comes = flow == S::Quick || flow == S::Leave || flow == S::Swap;  // they step out while I look
    if (flow == S::Leave && left_ == 1) {
        // the shot was made: now out of sight
        step_ = "Out of sight";
        if (hidden) {
            left_ = 0;
            result.extra += 50;
            for (Target& t : targets_)
                if (t.here) leaves(t), t.since = 0;
            nextAt_ = played_ + between(.5f, 1.2f);
        } else if (played_ - shotAt_ > shows) {
            left_ = 0;
            for (Target& t : targets_)
                if (t.here) leaves(t), t.since = 0;
            hurtMe(999, "You stayed too long");
            nextAt_ = played_ + 1;
        }
        return;
    }
    for (Target& t : targets_) {
        if (!t.here) continue;
        if (t.shownAt < 0 && seen(t)) t.shownAt = played_;
        if (comes) {
            const auto& p = yardPlaces()[size_t(t.role)];
            const Vec3 to = (t.stage == 2 ? p.hidden : p.out) - t.body.pos;
            const float left = std::hypot(to.x, to.y), step = kRuns * std::max(.8f, at(scenario.pace)) * dt;
            if (left > step) {
                t.body.vel = to * (step / dt / left);
                t.body.pos = t.body.pos + to * (step / left);
            } else {
                t.body.vel = {};
                if (t.stage == 0) t.stage = 1, t.run = 0;
                if (t.stage == 2) {
                    leaves(t), t.since = 0;
                    nextAt_ = played_ + between(.5f, 1.4f);
                    continue;
                }
            }
            if (t.stage == 1) {
                t.run += dt;
                const float waits = flow == S::Quick ? shows : flow == S::Swap ? 1.9f - .12f * float(choices.level) : 1.7f;
                if (t.run > waits) {
                    if (seesMe(t)) shootMe(t, 150);
                    result.missed++;
                    t.stage = 2;
                }
            }
            continue;
        }
        // the ones who wait for me: how long they have seen me
        const bool sees = seesMe(t);
        t.seesMe = sees ? t.seesMe + dt : 0;
        if (flow == S::Duel) {
            t.wait -= dt;
            if (!sees) {
                t.stage = between(0, 1) < .11f * float(choices.level - 1) ? 1 : 0;  // he does not fall for the next one
                continue;
            }
            if (t.wait > 0 || t.seesMe < (t.stage ? std::max(.6f, shows) : shows)) continue;
            const bool quick = std::hypot(me_.vel.x, me_.vel.y) > 150 && t.seesMe < shows + .1f;
            shootMe(t, quick ? -1.f : 150.f);
            if (quick) says("He shot. Now: 1.7 seconds.", 1.5f);
            t.wait = 1.7f;
            t.seesMe = 0;
        } else {
            int nearest = 0;
            for (int k = 1; k < 3; k++)
                if (std::fabs(coverY(k) - me_.feet.y) < std::fabs(coverY(nearest) - me_.feet.y)) nearest = k;
            const float waits = flow == S::NewAngle && nearest == wall_ ? .3f : shows;
            if (t.seesMe > waits) {
                shootMe(t, 150);
                result.missed++;
                leaves(t), t.since = 0;
            }
        }
    }
    if (flow == S::Five) {
        if (deaths_ > 0) return finish(false, "YOU DIED", "died");
        if (result.kills >= 5) return finish(true, "FIVE WITH FIVE", "cleared");
        if (bulletsLeft_ <= 0 && played_ - lastShot_ > .4f) return finish(result.kills >= 4, "NO BULLETS LEFT", "time");
    }
    // never before the next bullet of an Operator could be ready
    const bool bolt = scenario.gun == 17 && flow != S::Swap && played_ - lastShot_ < 1.3f;
    if (living() || played_ < nextAt_ || bolt) {
        if (flow == S::Swap && living() == 1 && left_ == 1 && played_ - shotAt_ > at(scenario.shows)) {
            // the second one, at another place
            left_ = 2;
            place_ = yardPick(false, place_);
            if (Target* t = put(yardPlaces()[size_t(place_)].hidden, S::kMoves)) t->role = place_;
        } else if (flow == S::Swap && left_ == 0 && played_ - shotAt_ < .1f) left_ = 1;
        return;
    }
    if (flow == S::Swap && left_ != 2 && played_ - shotAt_ < 3 && result.bullets && place_ >= 0) {
        if (played_ - shotAt_ <= at(scenario.shows)) return;
        left_ = 2;
        place_ = yardPick(false, place_);
        if (Target* t = put(yardPlaces()[size_t(place_)].hidden, S::kMoves)) t->role = place_;
        return;
    }
    if (!comes) {
        if (coveredFor_ < .35f) return void(step_ = flow == S::NewAngle ? "Behind another wall" : "Back behind the wall");
    } else if (flow == S::Swap && played_ - lastKill_ < .8f) return;
    place_ = yardPick(scenario.high && rng_() % 2, place_);
    const auto& p = yardPlaces()[size_t(place_)];
    Target* t = put(comes ? p.hidden : p.out, comes ? S::kMoves : S::Still);
    if (!t) return;
    t->role = place_;
    left_ = flow == S::Swap ? 0 : left_;
    if (flow == S::Swap) shotAt_ = -9;
    if (flow == S::Duel) t->gun = 17, t->aims = true;
}

// Shoot, dash, land, and the one who comes after me.
void AimDrill::dashShot(float) {
    if (std::hypot(me_.vel.x, me_.vel.y) > 850) dashed_ = true;
    const float shows = at(scenario.shows);
    for (Target& t : targets_)
        if (t.here && t.role == 1 && t.since > shows) {
            shootMe(t, 150);
            leaves(t), t.since = 0;
            result.missed++;
            left_ = 0;
            nextAt_ = played_ + 1;
        }
    if (left_ == 0) {
        if (!living() && played_ > nextAt_) {
            dashed_ = false;
            if (const auto p = somewhere(nullptr))
                if (Target* t = put(*p, S::Strafes)) t->shownAt = played_, killFeet_ = *p;
            last_.reset();
        }
        if (result.bullets && played_ - shotAt_ < .05f && shotAt_ > 0) left_ = 1;
        return;
    }
    if (left_ == 1) {
        step_ = dashed_ ? "" : "Dash";
        if (played_ - shotAt_ < .3f) return;
        // where the first one was, or a little to the side of it
        Vec3 from = last_ ? *last_ : killFeet_;
        from.z = start_.z;
        for (Target& t : targets_)
            if (t.here) from = t.body.pos, leaves(t), t.since = 0;
        if (Target* t = put(from + Vec3{0, between(-150, 150), 0}, S::Comes)) t->role = 1, t->shownAt = played_;
        left_ = 2;
        return;
    }
    if (!living()) left_ = 0, nextAt_ = played_ + .8f;
}

// On a real map: they come into sight where one can walk, and go back.
void AimDrill::mapPeeks(float dt) {
    if (peeks_.empty()) return finish(false, "NOT ENOUGH PLACES ON THIS MAP", "time");
    for (Target& t : targets_) {
        if (!t.here) continue;
        const Peek& p = peeks_[size_t(t.role)];
        const Vec3 to = (t.stage == 2 ? p.hide : p.out) - t.body.pos;
        Command c;
        c.yaw = yawTo(t.body.pos, me_.feet);
        const float left = std::hypot(to.x, to.y), way = std::atan2(to.y, to.x) - c.yaw;
        if (t.stage != 1 && left > 18) c.forward = std::cos(way), c.side = std::sin(way);
        stepMovement(t.body, c, {}, world(), dt);
        t.yaw = c.yaw;
        if (t.shownAt < 0 && seen(t)) t.shownAt = played_;
        if (t.stage == 0 && (left <= 18 || t.since > 1.5f)) t.stage = 1, t.run = 0;
        if (t.stage == 1 && (t.run += dt) > at(scenario.shows)) {
            if (seesMe(t)) shootMe(t, 60);
            t.stage = 2;
            t.since = 0;
        }
        if (t.stage == 2 && (left <= 18 || t.since > 1.5f)) leaves(t), t.since = 0, result.missed++, nextAt_ = played_ + between(.1f, .7f);
    }
    if (played_ < nextAt_ || living() >= std::max(1, int(std::lround(at(scenario.alive))))) return;
    for (int tries = 0; tries < 10; tries++) {
        const int k = int(rng_() % peeks_.size());
        if (k == place_ || std::any_of(targets_.begin(), targets_.end(), [&](const Target& t) { return t.here && t.role == k; })) continue;
        place_ = k;
        if (Target* t = put(peeks_[size_t(k)].hide, S::kMoves)) t->role = k;
        nextAt_ = played_ + between(.2f, 1);
        return;
    }
}

// ---- what it shows and says

std::vector<Hint> AimDrill::marks() const {
    std::vector<Hint> r;
    if (!helps() || ended()) return r;
    if (scenario.flow == S::Hold && scenario.sides == 1) {
        const bool boxes = scenario.floor == S::Boxes;
        const float mine = reaction().value_or(.25f), dir = boxes ? 1.f : dir_, half = boxes ? kBoxWide / 2 : kGapWide[size_t(gap_)] / 2, middle = boxes ? boxY(gap_) : gapY(gap_);
        const float off = std::min(mine * kRuns * at(scenario.pace), 2 * half - 30);
        r.push_back({Hint::Head, {boxes ? kBoxX[size_t(gap_)] + 150 : kWallX + kPastWall, middle - half * dir + off * dir, scenario.gun == 17 && !boxes ? 125.f : kHeadStanding}, {}, "Hold here", 10});
    }
    return r;
}

std::vector<Prop> AimDrill::props() const {
    std::vector<Prop> r;
    if (scenario.flow == S::Return) {
        Prop p;
        p.at = start_ + Vec3{0, 0, 175} + heading(startYaw_) * 2000;
        p.radius = 7;
        p.color = 0x22ddaa;
        p.glows = true;
        r.push_back(p);
    }
    return r;
}

std::optional<float> AimDrill::reaction() const {
    std::vector<float> good;
    for (const float x : result.reactions)
        if (x > 90 && x < 1500) good.push_back(x);
    return good.size() < 2 ? std::nullopt : std::optional(middle(good) / 1000);
}

std::optional<float> AimDrill::edge() const { return result.edges.empty() ? std::nullopt : std::optional(middle(result.edges)); }

std::string AimDrill::advice() const {
    const Result& r = result;
    const int hits = r.head + r.body + r.leg;
    const auto of = [](int n, int all) { return std::to_string(n) + " of " + std::to_string(all); };
    if (!r.bullets && !scenario.beam) return "You did not shoot.";
    if (r.firsts >= 6 && r.firstsMoving * 4 > r.firsts && !scenario.still) return "You were still moving on " + of(r.firstsMoving, r.firsts) + " first bullets. Let go of the key, wait one beat, then click.";
    if (scenario.flow == S::Hold) {
        if (r.baits >= 2) return "You shot at a bait " + std::to_string(r.baits) + " times. A shoulder or a jump is not him coming out.";
        if (r.scoping >= 3) return "The scope was not open yet on " + of(r.scoping, r.bullets) + " shots. Scope in before he comes, and stay in.";
        const auto own = reaction(), held = edge();
        if (own && held) {
            const float place = *own * kRuns * at(scenario.pace);
            if (*held < place * .55f) return "You held " + whole(*held) + " cm off the edge. With your " + whole(*own * 1000) + " ms, hold about " + whole(place) + ", so he walks into it.";
            if (*held > place * 1.7f + 30) return "You held " + whole(*held) + " cm off the edge, which is too far. About " + whole(place) + " is yours.";
        }
        if (r.heights.size() >= 3)
            if (const float h = middle(r.heights); std::fabs(h) > 22 && scenario.gun != 17) return std::string("Your crosshair waited ") + whole(std::fabs(h)) + " cm too " + (h < 0 ? "low" : "high") + ". Keep it where his head will be.";
        if (r.flicks * 2 > int(r.reactions.size()) && r.flicks > 2) return "You moved to him " + of(r.flicks, int(r.reactions.size())) + " times. Hold farther off the edge and let him come to the crosshair.";
        if (r.tooEarly > r.tooLate + 2) return "You clicked too early " + std::to_string(r.tooEarly) + " times. Wait until he touches the crosshair.";
        if (r.tooLate > r.tooEarly + 2) return "He was already past it " + std::to_string(r.tooLate) + " times. Hold a little farther off the edge.";
    }
    if (r.deaths >= 3) return scenario.flow == S::Pool && scenario.move == S::Comes ? "They reached you " + std::to_string(r.deaths) + " times. Always the closest one first." : "You were shot " + std::to_string(r.deaths) + " times. Be out for less time, and have the crosshair there before you step out.";
    if (scenario.beam) return good() >= 1 ? "You stayed on him. The next level is harder." : "Look at him, not at your crosshair, and turn when he turns.";
    if (r.bullets >= 10 && hits * 5 < r.bullets * 2) return std::to_string(r.bullets - hits) + " of " + std::to_string(r.bullets) + " bullets missed. Go slower until half of them hit, and then faster.";
    return good() >= 1 ? "Good. The next level is harder." : good() < .5f ? "Hard one. The next time it starts one level lower." : "Close. Once more at this level.";
}

std::string AimDrill::summary() const { return ended() ? advice() : std::string(); }

std::vector<std::string> AimDrill::lines(const std::string& time, const Context& given) {
    Context c = given;
    if (scenario.floor != S::OnMap) c.map.clear();
    const bool strafing = scenario.move == S::Strafes;
    c.rank = strafing ? kRanks[size_t(choices.rank)].name : "";
    c.habits = false;
    c.ammo = endlessMagazine() ? "magazine" : "reserve";
    c.weapon = thingName(scenario.gun);
    c.help = helps() ? "learn" : c.help == "test" ? "test" : "play";
    JsonLine l = lineFor("aim", time, c);
    const Result& r = result;
    const bool dies = scenario.counts == S::Kills || scenario.counts == S::KillsByAccuracy, op = scenario.gun == 17;
    const auto many = [](bool is, int n) { return is ? std::optional(n) : std::nullopt; };
    l.text("strafes", strafing ? used_ : "").yes("shoots_back", choices.shootsBack).yes("finished", true).number("seconds", double(std::min(played_, scenario.seconds)), 1).number("score", double(points()));
    l.number("bullets", r.bullets).number("moving_bullets", r.moving).number("first_bullets", r.firsts).number("first_bullets_moving", r.firstsMoving).number("clicked_early", r.early);
    l.number("hits_head", r.head).number("hits_body", r.body).number("hits_leg", r.leg).number("kills", many(dies, r.kills)).number("deaths", many(dies, r.deaths));
    l.number("on_target_ms", many(scenario.beam, int(r.onMs))).number("aim_level", choices.level).number("guard", many(choices.guard, r.guards));
    const auto own = reaction();
    l.number("reaction_ms", own ? std::optional(*own * 1000) : std::nullopt);
    l.number("shot_early", many(op, r.tooEarly)).number("shot_late", many(op, r.tooLate)).number("shot_scoping", many(op, r.scoping)).number("edge_cm", edge(), 1);
    return {l.done()};
}

}
