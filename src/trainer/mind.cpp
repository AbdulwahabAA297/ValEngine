#include "trainer/mind.h"
#include "game/drills/instincts.h"
#include <algorithm>
#include <cmath>

namespace trainer {

namespace {
    constexpr float kView = 51 * kDegree;  // to each side of where it looks
    constexpr double kForgets = 9;  // seconds
    float turnTo(float from, float to) { return std::remainder(to - from, 6.2831853f); }
    float smooth(float t) { return t = std::clamp(t, 0.f, 1.f), t * t * (3 - 2 * t); }
}

void Mind::forget() {
    contacts_.assign(contacts_.size(), {});
    target_ = lost_ = -1;
    after_.reset();
    run_.reset();
    began_ = next_ = strafes_ = rests_ = wait_ = holds_ = blind = 0;
    hurtAt_ = foughtAt_ = looked_ = -1e9;
    comes_.reset();
    comesOf_ = -1;
    aimed_ = out_ = went_ = false;
    waits_ = -1;
}

// As often as this person does it, and not at once: then it goes for who did it.
void Mind::avenge(int who, const Vec3& at, double when) {
    told(who, at, 120, when);
    if (target_ >= 0 || goal.stays || person_.trades.empty()) return;
    const Person::Trade& t = pick(person_.trades);
    if (!t.done) return;
    after_ = Person::Next{Person::Pushes, std::clamp(t.wait * .35f, .1f, 1.2f)};
    wait_ = after_->wait;
    lost_ = who;
}

void Mind::told(int who, const Vec3& at, float off, double when) {
    if (size_t(who) >= contacts_.size()) return;
    Contact& c = contacts_[size_t(who)];
    // what it sees itself, or saw later, counts more
    if (c.seen || c.known > when) return;
    c.at = at;
    c.vel = {};
    c.off = off;
    c.known = when;
}

void Mind::hurtBy(int who, const Vec3& from, double when) {
    hurtAt_ = when;
    told(who, from, 150, when);
}

bool Mind::knows(double now, double since) const {
    return std::any_of(contacts_.begin(), contacts_.end(), [&](const Contact& c) { return now - c.known < since; });
}

std::optional<int> Mind::spots() const {
    for (size_t k = 0; k < contacts_.size(); k++)
        if (contacts_[k].seen && contacts_[k].since > .35f) return int(k);
    return {};
}

Mind::Aim Mind::lookAt(const Vec3& from, const Vec3& to) const { return {yawTo(from, to), pitchTo(from, to)}; }

void Mind::turn(Aim to, float speed, float dt) {
    const float most = speed * kDegree * dt, k = 1 - std::exp(-dt * 13);
    aim_.yaw += std::clamp(turnTo(aim_.yaw, to.yaw) * k, -most, most);
    aim_.pitch += std::clamp((to.pitch - aim_.pitch) * k, -most, most);
}

void Mind::perceive(const Scene& s, int me, const Bot& b, float dt) {
    contacts_.resize(s.actors.size());
    const Actor& own = s.actors[size_t(me)];
    for (size_t k = 0; k < contacts_.size(); k++) {
        Contact& c = contacts_[k];
        const Actor& other = s.actors[k];
        if (!s.enemies(me, int(k))) continue;
        if (!other.alive) {
            c = {};
            continue;
        }
        c.parts = blind > 0 ? 0 : s.clearTo(me, int(k));
        const Vec3 d = other.head() - own.eyes();
        const bool ahead = std::fabs(turnTo(b.yaw, std::atan2(d.y, d.x))) < kView && std::fabs(pitchTo(own.eyes(), other.head()) - b.motion.pitch) < 40 * kDegree;
        if (!c.parts || !ahead) {
            c.seen = false;
            c.since = 0;
            continue;
        }
        c.since = c.seen ? c.since + dt : 0;
        c.seen = true;
        c.at = other.feet;
        c.vel = other.vel;
        c.known = s.now;
        c.off = 0;
    }
    for (const Noise& n : s.noises) {
        if (n.who == me || !s.enemies(me, n.who) || !s.actors[size_t(n.who)].alive) continue;
        const float away = std::sqrt(dot(n.at - own.feet, n.at - own.feet));
        if (away > n.reach) continue;
        // the farther, the less one can tell from where
        const float off = 80 + away * .13f, turn = roll(0, 6.2831853f), by = off * std::sqrt(roll(0, 1));
        told(n.who, n.at + Vec3{std::cos(turn) * by, std::sin(turn) * by, 0}, off, s.now);
    }
}

// The one it was already on, or else the one that asks for the least turning.
void Mind::choose(const Scene& s, int me, const Bot& b) {
    const Actor& own = s.actors[size_t(me)];
    int best = -1;
    float least = 1e9f;
    for (size_t k = 0; k < contacts_.size(); k++) {
        if (!contacts_[k].seen) continue;
        const Vec3 head = s.actors[k].head();
        const float note = std::fabs(turnTo(b.yaw, yawTo(own.eyes(), head))) / kDegree + std::sqrt(dot(head - own.eyes(), head - own.eyes())) * .004f - (int(k) == target_ ? 30.f : 0.f);
        if (note < least) least = note, best = int(k);
    }
    if (best == target_) return;
    if (best < 0) return lost(s, me, b);
    const bool again = best == lost_ && s.now - foughtAt_ < 1.2, fighting = target_ >= 0 || again;
    target_ = best;
    after_.reset();
    run_.reset();
    const Vec3 head = s.actors[size_t(best)].head();
    const Aim to = lookAt(own.eyes(), head);
    const float away = std::sqrt(dot(head - own.eyes(), head - own.eyes())) / 100;
    const bool there = std::hypot(turnTo(aim_.yaw, to.yaw), to.pitch - aim_.pitch) < 5 * kDegree;
    first_ = person_.fightAt(away, there, rng_);
    if (sniper && !person_.longs.empty()) {
        long_ = pick(person_.longs);
        first_.reaction = long_.reaction;
        first_.side = long_.hits ? 0 : (rng_() & 1 ? 1.f : -1.f) * roll(40, 90) / std::max(100.f, away * 100) / kDegree;
        first_.height = -35 / std::max(100.f, away * 100) / kDegree;  // the chest
        first_.moving = false;
    }
    // already in a fight, the next one is no surprise
    reaction_ = first_.reaction * (fighting ? .55f : 1);
    // a reaction measured with the aim already there says nothing about turning a lot
    const float turns = std::hypot(turnTo(aim_.yaw, to.yaw), to.pitch - aim_.pitch) / kDegree;
    reaction_ += std::max(0.f, turns - (first_.aimedThere ? 5.f : 35.f)) / 420;
    began_ = 0;
    from_ = aim_;
    offset_ = {first_.side * kDegree, first_.height * kDegree};
    fired_ = ducks_ = false;
    shots_ = burst_ = 0;
    next_ = 0;
    pulls_ = rng_() & 1 ? 1.f : -1.f;
    strafes_ = rests_ = 0;
}

void Mind::fight(const Scene& s, int me, const Bot& b, const WeaponStats& gun, float dt, Does& d) {
    const Actor &own = s.actors[size_t(me)], &him = s.actors[size_t(target_)];
    const int parts = contacts_[size_t(target_)].parts;
    began_ += dt;
    foughtAt_ = s.now;
    // the hand is a little behind whoever moves, and more in who is slower
    const float behind = .25f * std::min(.8f, first_.reaction);
    const Vec3 eyes = own.eyes(), at = (parts & 1 ? him.head() : him.chest()) - Vec3{him.vel.x, him.vel.y, 0} * behind;
    const Aim right = lookAt(eyes, at);
    const float since = began_ - reaction_;
    const float away = std::max(100.f, std::sqrt(dot(at - eyes, at - eyes)));
    // where the aim ends up after the first bullet: closer and closer, and never perfectly still
    const float left = since <= 0 ? 1 : std::exp(-since / std::max(.05f, person_.settle));
    const float rest = person_.rest * kDegree;
    Aim wanted{right.yaw + offset_.yaw * left + rest * .6f * float(std::sin(s.now * 3.1 + me)) * (1 - left), right.pitch + offset_.pitch * left + rest * .5f * float(std::cos(s.now * 2.3 + me)) * (1 - left)};
    if (since < 0) {
        // a moment until the hand starts, and then it gets there when the first bullet leaves
        const float starts = reaction_ * .42f, k = smooth((began_ - starts) / std::max(.02f, reaction_ - starts));
        aim_.yaw = from_.yaw + turnTo(from_.yaw, wanted.yaw) * k;
        aim_.pitch = from_.pitch + (wanted.pitch - from_.pitch) * k;
    } else aim_ = wanted;

    const float slow = .27f * 675 * gun.speed;  // under this the first bullet is as good as standing
    const float speed = horizontalSpeed(b.j);
    d.scopes = sniper && began_ > reaction_ * .3f;
    if (b.wait <= 0 && b.magazine <= 0) d.reloads = true;
    const bool canShoot = since >= 0 && b.wait <= 0 && b.magazine > 0;
    next_ = std::max(-dt, next_ - dt);
    if (canShoot && burst_ <= 0 && next_ <= 0) {
        // the first bullet waits for the feet, in who stops to shoot
        if (!first_.moving && speed > slow && since < .35f) {
            d.moves.yaw = b.yaw;
            return;
        }
        const Person::Burst& q = person_.burstAt(int(b.gun), away / 100, rng_);
        burst_ = sniper ? 1 : std::max(1, q.bullets);
        next_ = 0;
        shots_ = 0;
        strafes_ = 0;
        rests_ = sniper ? 0 : q.pause < 0 ? .4f : q.pause;
        ducks_ = first_.crouched && rng_() % 3 != 0;
    }
    if (canShoot && burst_ > 0 && next_ <= 0) {
        // the recoil that is not held climbs and pulls to one side, and a gun that moves throws the bullet anywhere
        const float climbs = (1 - person_.control) * std::min(float(shots_) * .9f, 6.f), wide = (.2f + (speed > slow ? 3.4f * std::min(1.f, speed / 540) : 0.f) + (b.j.onGround ? 0.f : 6.f)) * std::sqrt(roll(0, 1)), turn = roll(0, 6.2831853f);
        const bool scoped = sniper && began_ > .2f;
        const float yaw = aim_.yaw + (scoped ? 0 : wide * std::cos(turn) + climbs * .85f * pulls_) * kDegree, pitch = aim_.pitch + (scoped ? 0 : wide * std::sin(turn) + climbs * .35f) * kDegree;
        d.shoots = true;
        d.dir = heading(yaw, pitch);
        d.at = target_;
        fired_ = true;
        shots_++;
        burst_--;
        next_ += (gun.automatic ? 1.f : 1.3f) / std::max(.5f, gun.shot.fireRate);
        if (burst_ <= 0) {
            next_ = sniper ? std::max(next_, .05f) : std::max(next_, rests_);
            pulls_ = rng_() & 1 ? 1.f : -1.f;
            if (!person_.strafes.empty()) {
                const Person::Strafe& q = pick(person_.strafes);
                strafes_ = q.cm;
                side_ = -side_;
                if (rng_() % 4 == 0) side_ = -side_;
            }
            if (sniper && long_.then != Person::Holds) {
                // one shot, and it is gone
                after_ = Person::Next{long_.then, std::min(long_.wait, .15f)};
                wait_ = after_->wait;
                lost_ = target_;
                target_ = -1;
                return;
            }
        }
    }
    // the feet: sideways between two bursts, and still for the next one
    d.moves.yaw = b.yaw;
    const bool shooting = burst_ > 0 && since > -.1f;
    if (ducks_ && fired_ && shooting) d.moves.crouch = true;
    const float stops = .11f;  // seconds to be slow again
    const bool free = fired_ ? !shooting && next_ > stops : first_.moving || since < -stops;
    if (free && !goal.stays && (strafes_ > 0 || (!fired_ && first_.moving))) {
        strafes_ -= speed * dt + (speed < 20 ? 60 * dt : 0.f);
        const Vec3 to = heading(b.yaw + 1.5707963f) * side_;  // to its right is yaw + 90
        const Vec3 knees = own.feet + Vec3{0, 0, 60};
        if (s.world->raycast(knees, knees + to * 90, true).found || !s.world->raycast(own.feet + to * 80 + Vec3{0, 0, 60}, own.feet + to * 80 - Vec3{0, 0, 90}, true).found) side_ = -side_, strafes_ = std::min(strafes_, 60.f);
        else d.moves.side = side_;
    }
    if (goal.crouched && goal.stays) d.moves.crouch = true;
}

// He is out of sight. What now, as this person does it.
void Mind::lost(const Scene& s, int me, const Bot&) {
    if (target_ < 0) return;
    lost_ = std::exchange(target_, -1);
    burst_ = 0;
    if (!s.actors[size_t(lost_)].alive) {
        lost_ = -1;
        return;
    }
    if (person_.nexts.empty() || goal.stays) return;
    const bool hurt = s.now - hurtAt_ < 2;
    std::vector<const Person::Next*> such;
    for (const Person::Next& n : person_.nexts)
        if (n.hurt == hurt) such.push_back(&n);
    after_ = such.empty() ? pick(person_.nexts) : *such[rng_() % such.size()];
    wait_ = std::clamp(after_->wait, .05f, 4.f);
    run_.reset();
    (void)me;
}

bool Mind::go(const Scene& s, const Bot& b, const Vec3& to, float yaw) {
    to_ = to;
    run_.reset();
    const Vec3 feet = b.j.pos;
    if (flatDistance(feet, to) < 40 && std::fabs(feet.z - to.z) < 120) return false;
    std::vector<Vec3> path;
    if (s.ways && !s.ways->empty()) path = s.ways->walk(*s.world, feet, to, 20000);
    if (path.empty()) {
        // no way that is known: straight on, when nothing is in between
        if (!inSight(*s.world, feet + Vec3{0, 0, 60}, to, 120, 60)) return false;
        path = {to};
    }
    SpikeRun run;
    if (!run.begin(std::move(path), yaw)) return false;
    run_ = std::move(run);
    return true;
}

void Mind::wander(const Scene& s, int me, const Bot& b, float dt, Does& d) {
    const Actor& own = s.actors[size_t(me)];
    const Vec3 eyes = own.eyes();
    d.moves.yaw = b.yaw;
    if (b.wait <= 0 && b.magazine < 8 && s.now - foughtAt_ > 1.2) d.reloads = true;
    // the last one it knew about, and how long ago
    int known = -1;
    for (size_t k = 0; k < contacts_.size(); k++)
        if (s.now - contacts_[k].known < kForgets && (known < 0 || contacts_[k].known > contacts_[size_t(known)].known)) known = int(k);

    if (after_) {
        wait_ -= dt;
        const Vec3 his = lost_ >= 0 ? contacts_[size_t(lost_)].at : own.feet;
        if (wait_ <= 0) {
            const Person::After what = after_->what;
            after_.reset();
            switch (what) {
            case Person::Holds: holds_ = person_.holds.empty() ? 1.5f : pick(person_.holds); break;
            case Person::Pushes:
            case Person::Repeeks: {
                // out again, until he can be seen: from the same side, or from a little farther
                const Vec3 to = what == Person::Pushes ? his : own.feet + (his - own.feet) * std::min(.5f, 220 / std::max(1.f, flatDistance(his, own.feet)));
                go(s, b, to, yawTo(own.feet, his));
                break;
            }
            case Person::Elsewhere:
            case Person::Leaves: {
                if (!s.ways || s.ways->empty()) break;
                // another place near here; to leave, one he cannot see
                const int here = s.ways->nearest(own.feet);
                if (here < 0) break;
                std::optional<Vec3> best;
                for (int tries = 0; tries < 24 && !best; tries++) {
                    int at = here;
                    for (int n = 0, most = 4 + int(rng_() % 12); n < most; n++) {
                        const auto& around = s.ways->around(at);
                        if (around.empty()) break;
                        at = around[rng_() % around.size()];
                    }
                    const Vec3 p = s.ways->at(at);
                    if (flatDistance(p, own.feet) < 200) continue;
                    const bool open = inSight(*s.world, his + Vec3{0, 0, 165}, p);
                    if (open == (what == Person::Elsewhere && tries < 12)) best = p;
                    else if (!open) best = p;
                }
                if (best) go(s, b, *best, yawTo(*best, his));
                break;
            }
            }
        }
    }

    // behind its cover, and out of it every so often: never because somebody it does not know about is in sight of it
    if (goal.opens && !after_ && !run_) {
        if (waits_ < 0) waits_ = goal.hides * roll(.6f, 1.5f);
        const bool near_ = known >= 0 && s.now - contacts_[size_t(known)].known < 2.5 && flatDistance(contacts_[size_t(known)].at, own.feet) < 1900;
        waits_ -= dt * (near_ && !out_ ? 2.6f : 1.f);
        if (waits_ <= 0) {
            out_ = !out_;
            waits_ = (out_ ? goal.shows : goal.hides) * roll(.6f, 1.5f);
            const Vec3 to = out_ ? *goal.opens : goal.at;
            SpikeRun run;
            if (run.begin({to}, goal.yaw)) run_ = std::move(run);
        }
    }

    // on its way
    if (run_) {
        if (run_->there() || run_->stuck()) {
            run_.reset();
            holds_ = goal.opens ? 1e9f : person_.holds.empty() ? 1.5f : pick(person_.holds);
        } else {
            d.moves = run_->move(b, dt);
            d.moves.walk = goal.walks && known < 0;
        }
    } else if (goal.opens) {
        d.moves.crouch = goal.crouched && !out_;
    } else if (!after_ && goal.starts > 0) {
        goal.starts -= dt;
    } else if (!after_ && !went_ && !goal.path.empty()) {
        went_ = true;
        SpikeRun run;
        if (run.begin(goal.path, goal.yaw)) run_ = std::move(run);
    } else if (!after_ && goal.kind == Goal::Spike && flatDistance(own.feet, goal.at) < 95 && std::fabs(own.feet.z - goal.at.z) < 120) {
        d.uses = true;
        d.moves.crouch = true;
    } else if (!after_ && !goal.stays) {
        holds_ -= dt;
        const float home = flatDistance(own.feet, goal.at);
        const bool back = goal.kind != Goal::Hunt && home > 60;
        if (holds_ <= 0 || (back && known < 0)) {
            if (goal.kind == Goal::Hunt) {
                // after somebody it knows about, or to anywhere
                if (known >= 0) go(s, b, contacts_[size_t(known)].at, b.yaw);
                else if (s.ways && !s.ways->empty())
                    for (int tries = 0; tries < 6; tries++) {
                        const Vec3 p = s.ways->at(int(rng_() % s.ways->size()));
                        if (flatDistance(p, own.feet) > 900 && flatDistance(p, own.feet) < 4500 && go(s, b, p, b.yaw)) break;
                    }
                if (!run_) holds_ = 1;
            } else if (back) {
                if (!go(s, b, goal.at, goal.yaw)) holds_ = 1;
            } else holds_ = person_.holds.empty() ? 2.f : pick(person_.holds), watched_++;
        }
    } else if (goal.stays && flatDistance(own.feet, goal.at) < 60) {
        holds_ -= dt;
        if (holds_ <= 0) holds_ = person_.holds.empty() ? 2.f : pick(person_.holds), watched_++;
        d.moves.crouch = goal.crouched;
    }
    if (!run_ && goal.kind == Goal::Hold && goal.crouched && flatDistance(own.feet, goal.at) < 60) d.moves.crouch = true;

    // where it looks: at where the one it knows about would show up, or ahead
    Aim to = aim_;
    float speed = 360;
    const double ago = known >= 0 ? s.now - contacts_[size_t(known)].known : 1e9;
    if (known >= 0 && (!run_ || ago < 2.5)) {
        const Contact& c = contacts_[size_t(known)];
        if (known != comesOf_ || c.known != cameFrom_) {
            // not at every step: it is a search
            const Vec3 head = c.at + Vec3{0, 0, kHeadStanding};
            comes_ = comesOut(*s.world, eyes, head);
            if (!comes_) comes_ = towards(*s.world, eyes, head);
            comesOf_ = known;
            cameFrom_ = c.known;
        }
        to = lookAt(eyes, *comes_);
        speed = 540;
        if (goal.stays || holds_ > 0) d.scopes = sniper;
    } else {
        const auto level = [&](float yaw) {
            if (s.now - looked_ > .12) level_ = headLevel(*s.world, eyes, yaw), looked_ = s.now;
            return level_;
        };
        if (run_) {
            to.yaw = run_->faces(b.j.pos);
            to.pitch = level(to.yaw);
        } else if (!goal.watch.empty()) {
            to = lookAt(eyes, goal.watch[watched_ % goal.watch.size()]);
            d.scopes = sniper;
        } else {
            to.yaw = goal.kind == Goal::Hunt ? aim_.yaw : goal.yaw;
            to.pitch = level(to.yaw);
            d.scopes = sniper;
        }
    }
    turn(to, speed, dt);
}

Mind::Does Mind::think(const Scene& s, int me, const Bot& b, const WeaponStats& gun, float dt) {
    Does d;
    if (!std::exchange(aimed_, true)) aim_ = {b.yaw, b.motion.pitch};
    blind = std::max(0.f, blind - dt);
    perceive(s, me, b, dt);
    choose(s, me, b);
    if (target_ >= 0) fight(s, me, b, gun, dt, d);
    else wander(s, me, b, dt, d);
    aim_.yaw = std::remainder(aim_.yaw, 6.2831853f);
    aim_.pitch = std::clamp(aim_.pitch, -1.5f, 1.5f);
    d.yaw = aim_.yaw;
    d.pitch = aim_.pitch;
    return d;
}

}
