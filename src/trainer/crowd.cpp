#include "trainer/crowd.h"
#include "game/abilities/ability_kit.h"
#include <algorithm>
#include <cmath>

namespace trainer {

namespace {
    constexpr float kRuns = 400, kStepReach = 2400, kShotReach = 4500, kEachStep = .3f;  // cm per second, cm, cm and seconds
    constexpr float kSeesMost = 9000;  // cm

    Actor actorOf(const Bot& b, int team) {
        Actor a;
        a.team = team;
        a.alive = b.alive;
        a.feet = b.j.pos;
        a.vel = b.j.vel;
        a.height = b.j.height;
        a.yaw = b.yaw;
        a.pitch = b.motion.pitch;
        a.thing = b.bare ? int(kNothing) : int(b.gun);
        return a;
    }
}

// The same three capsules for everybody.
float touches(const Vec3& o, const Vec3& way, const Vec3& feet, float height, int& region) {
    const float eye = 135 + (height - kCrouchedHeight);
    const struct { Vec3 a, b; float r; int reg; } c[] = {{feet + Vec3{0, 0, eye - 17}, feet + Vec3{0, 0, eye - 13}, 13, Head}, {feet + Vec3{0, 0, height * .5f}, feet + Vec3{0, 0, eye - 38}, 19, Body}, {feet + Vec3{0, 0, 14}, feet + Vec3{0, 0, height * .42f}, 14, Leg}};
    float least = 1e9f;
    for (const auto& q : c)
        if (const float d = capsuleRadius(o, way, q.a, q.b, q.r); d >= 0 && d < least) least = d, region = q.reg;
    return least;
}

Crowd::Crowd(const World& world, std::shared_ptr<const Ways> ways, unsigned seed) : world_(&world), ways_(std::move(ways)), rng_(seed) {
    scene_.world = world_;
    scene_.ways = ways_.get();
    scene_.actors.resize(1);
}

int Crowd::add(Member m) {
    Inside in;
    in.mind = std::make_unique<Mind>(m.person, unsigned(rng_()));
    in.mind->goal = m.goal;
    in.mind->sniper = isSniper(BotGun(std::clamp(m.gun, 0, 19)));
    in.who = std::move(m);
    members_.push_back(std::move(in));
    scene_.actors.resize(members_.size() + 1);
    scene_.actors.back().team = members_.back().who.team;
    scene_.clear.assign(scene_.actors.size() * scene_.actors.size(), 0);
    saidAt_.assign(scene_.actors.size(), -1e9);
    return int(members_.size()) - 1;
}

int Crowd::living(int team) const {
    return int(std::count_if(members_.begin(), members_.end(), [&](const Inside& m) { return m.who.team == team && (m.alive || m.comes); }));
}

void Crowd::noise(Noise::Kind kind, const Vec3& at, int actor, float reach) { next_.push_back({kind, at, actor, reach}); }

// A few pairs at a time: each one comes up 20 times a second.
void Crowd::look() {
    const size_t n = scene_.actors.size(), all = n * n;
    if (scene_.clear.size() != all) scene_.clear.assign(all, 0);
    for (size_t k = 0, some = all / 6 + 1; k < some; k++) {
        pair_ = (pair_ + 1) % all;
        const Actor &a = scene_.actors[pair_ / n], &b = scene_.actors[pair_ % n];
        unsigned char& c = scene_.clear[pair_];
        c = 0;
        if (!a.alive || !b.alive || a.team == b.team) continue;
        const Vec3 eyes = a.eyes(), d = b.feet - a.feet;
        if (dot(d, d) > kSeesMost * kSeesMost) continue;
        if (pair_ % n == 0 && unseen) continue;
        if (pair_ / n > 0 && members_[pair_ / n - 1].dazed > 0 && dot(d, d) > kDazedSees * kDazedSees) continue;
        if (world_->sees(eyes, b.head())) c |= 1;
        if (world_->sees(eyes, b.chest())) c |= 2;
    }
}

void Crowd::step(const Player& player, float yaw, float pitch, int thing, bool alive, float dt) {
    scene_.now += dt;
    Actor& me = scene_.actors[0];
    me = {0, alive, player.pos, player.vel, player.height, yaw, pitch, thing};
    const auto walks = [&](const Actor& a, float& since, int who, bool onGround) {
        const float speed = std::hypot(a.vel.x, a.vel.y);
        since = speed > kRuns && onGround && a.alive ? since + dt : std::min(since, 0.f);
        if (since < kEachStep) return;
        since = 0;
        noise(Noise::Steps, a.feet, who, kStepReach);
    };
    walks(me, playerSteps_, 0, player.onGround);
    for (size_t k = 0; k < members_.size(); k++) walks(scene_.actors[k + 1], members_[k].steps, int(k) + 1, true);
    scene_.noises = std::exchange(next_, {});
    for (size_t k = 0; k < members_.size(); k++) {
        Inside& m = members_[k];
        m.dazed = std::max(0.f, m.dazed - dt);
        const Actor& a = scene_.actors[k + 1];
        if (!glares.empty() && a.alive && m.who.team != 0 && glaredFrom(a.eyes(), a.yaw, a.pitch, glares, *world_)) m.dazed = kDazed;
    }
    look();

    // what a team says: who sees somebody tells the others, a moment later
    if (calls >= 0)
        for (size_t k = 0; k < members_.size(); k++) {
            const Inside& m = members_[k];
            if (!m.alive) continue;
            const auto who = m.mind->spots();
            if (!who || scene_.now - saidAt_[size_t(*who)] < 1.1) continue;
            saidAt_[size_t(*who)] = scene_.now;
            const Mind::Contact& c = m.mind->contacts()[size_t(*who)];
            std::uniform_real_distribution<float> u(.75f, 1.35f);
            said_.push_back({m.who.team, *who, int(k), c.at, scene_.now + double(calls * u(rng_)), scene_.now, 180});
        }
    std::erase_if(said_, [&](const Call& c) {
        if (c.due > scene_.now) return false;
        for (size_t k = 0; k < members_.size(); k++)
            if (members_[k].alive && members_[k].who.team == c.team && int(k) != c.by) members_[k].mind->told(c.who, c.at, c.off, c.when);
        return true;
    });
}

void Crowd::wake(size_t which) {
    Inside& m = members_[which];
    if (!std::exchange(m.scripted, false)) return;
    if (wakes) wakes(which);
}

void Crowd::died(size_t which) {
    if (which >= members_.size()) return;
    members_[which].alive = false;
    members_[which].comes = false;
    scene_.actors[which + 1].alive = false;
}

void Crowd::back(size_t which, const Vec3& feet, float yaw) {
    Inside& m = members_[which];
    m.who.feet = feet;
    m.who.yaw = yaw;
    m.comes = true;
    m.born = false;
    m.mind->forget();
}

BotPilot::Led Crowd::lead(size_t which, Bots& bots, const Player& player, float dt) {
    Inside& m = members_[which];
    Bot& b = bots.list[which];
    if (!std::exchange(m.born, true)) {
        m.alive = true;
        m.comes = false;
        m.shots = 0;
        b.agent = m.who.agent;
        b.body = b.agent >= 0 && size_t(b.agent) < bots.agents.size() ? std::max(0, bots.agents[size_t(b.agent)]) : 0;
        b.life = m.who.life;
        b.gun = BotGun(std::clamp(m.who.gun, 0, 19));
        b.loaded = b.gun;
        b.magazine = bots.guns_[size_t(b.gun)].magazine;
        b.wait = 0;
        b.ally = b.plain = m.who.team == 0;
        b.yaw = b.gaze = b.motion.look = b.motion.feet = m.who.yaw;
        b.before = b.motion;
    }
    b.gun = BotGun(std::clamp(m.who.gun, 0, 19));
    if (b.loaded != b.gun) {
        b.loaded = b.gun;
        b.magazine = bots.guns_[size_t(b.gun)].magazine;
    }
    const WeaponStats& gun = bots.guns_[size_t(b.gun)];
    b.wait = std::max(0.f, b.wait - dt);
    b.tFlash += dt;
    scene_.actors[which + 1] = actorOf(b, m.who.team);

    if (m.scripted && script) {
        if (const auto s = script(which)) {
            b.yaw = s->yaw;
            b.motion.pitch = s->pitch;
            b.bare = !isGun(s->thing);
            if (!b.bare) b.gun = BotGun(s->thing);
            b.zoomed = s->scoped && !b.bare;
            Player p;
            p.pos = s->feet;
            p.vel = s->vel;
            p.height = s->height;
            p.eye = s->eye();
            p.onGround = !s->inAir;
            p.groundZ = s->feet.z;
            p.peakFeet = p.pos.z;
            // it also keeps its own eyes and ears open: they are what wakes it
            (void)m.mind->think(scene_, int(which) + 1, b, gun, dt);
            return {{}, p};
        }
        wake(which);
    }
    b.bare = false;
    const Mind::Does d = m.mind->think(scene_, int(which) + 1, b, gun, dt);
    b.yaw = b.gaze = d.yaw;
    b.motion.pitch = d.pitch;
    b.zoomed = d.scopes && isSniper(b.gun);
    b.crouched = d.moves.crouch;
    b.defuses = d.uses && uses && uses(which);
    if (b.defuses) b.yaw = b.gaze = std::atan2(m.mind->goal.at.y - b.j.pos.y, m.mind->goal.at.x - b.j.pos.x);
    b.seesPlayer = m.mind->contacts().empty() ? false : m.mind->contacts()[0].seen;
    b.aware = m.mind->busy();
    if (d.reloads && b.wait <= 0 && b.magazine < gun.magazine) bots.reload(b);
    if (d.shoots && b.magazine > 0) {
        b.magazine--;
        const Actor& a = scene_.actors[which + 1];
        fire(which, bots, player, a.eyes(), d.dir, d.at);
        if (b.magazine <= 0) bots.reload(b);
    }
    Command c = d.moves;
    c.yaw = b.yaw;
    return {c, {}};
}

// Who was near tells itself from where it came, and goes for it when that is how this person is.
void Crowd::fell(size_t which, int by) {
    falls.push_back({int(which), by});
    const Vec3 at = scene_.actors[which + 1].feet, from = scene_.actors[size_t(by)].feet;
    for (size_t k = 0; k < members_.size(); k++)
        if (k != which && members_[k].alive && members_[k].who.team == members_[which].who.team && !members_[k].scripted && flatDistance(scene_.actors[k + 1].feet, at) < 2000) members_[k].mind->avenge(by, from, scene_.now);
}

void Crowd::shows(size_t which, Bots& bots, const Vec3& from, const Vec3& dir) {
    Bot& b = bots.list[which];
    noise(Noise::Shot, b.j.pos, int(which) + 1, kShotReach);
    b.tFlash = 0;
    b.nShot++;
    BotShot t;
    t.from = from;
    t.who = int(which);
    t.agent = b.agent;
    t.gun = b.gun;
    t.dir = dir;
    t.dist = 3000;
    t.blind = true;
    t.at = int(which);  // at nobody who is hurt by it here
    bots.shots.push_back(t);
}

void Crowd::kills(size_t which, Bots& bots, int by, int thing, bool head, bool wall, const Vec3& way) {
    Bot& b = bots.list[which];
    if (!b.alive) return;
    Hit h;
    h.found = true;
    h.region = head ? Head : Body;
    h.damage = b.life + 1;
    firing_ = true;
    bots.hurt(b, h, dot(way, way) > 1 ? way * (1 / std::sqrt(dot(way, way))) : Vec3{1, 0, 0});
    firing_ = false;
    bots.fells.push_back({int(which), by, isGun(thing) ? thing : int(b.gun), head, wall});
}

std::optional<Crowd::Shot> Crowd::fire(size_t which, Bots& bots, const Player& player, const Vec3& from, const Vec3& dir, int meant) {
    Bot& b = bots.list[which];
    members_[which].shots++;
    const Inside& m = members_[which];
    const WeaponStats& w = bots.guns_[size_t(b.gun)];
    noise(Noise::Shot, b.j.pos, int(which) + 1, kShotReach);
    b.tFlash = 0;
    b.nShot++;
    BotShot t;
    t.from = from;
    t.who = int(which);
    t.agent = b.agent;
    t.gun = b.gun;
    t.dir = dir;
    t.at = meant - 1;  // the player is -1
    t.dist = meant >= 0 ? std::max(1.f, std::sqrt(dot(scene_.actors[size_t(meant)].chest() - from, scene_.actors[size_t(meant)].chest() - from))) : 2000;
    t.blind = true;  // it leaves its marks on the walls

    std::map<int, Shot> damage;
    std::map<int, int> regions;
    bool through = false;
    std::uniform_real_distribution<float> u(0, 1);
    for (int k = 0; k < w.shot.pellets; k++) {
        Vec3 way = dir;
        if (w.shot.pellets > 1) {
            const float spread = curveValue(w.released.error, 0, 3) * kDegree, ang = u(rng_) * 6.2831853f, r = std::sqrt(u(rng_)) * spread, side = std::max(.01f, std::hypot(dir.x, dir.y));
            const Vec3 right{-dir.y / side, dir.x / side, 0}, up{-dir.x * dir.z / side, -dir.y * dir.z / side, side};
            way = dir + right * (std::cos(ang) * r) + up * (std::sin(ang) * r);
            way = way * (1 / std::sqrt(dot(way, way)));
        }
        float least = 1e8f;
        int who = -1, region = Body;
        const auto see = [&](int actor, const Vec3& feet, float height) {
            int reg = Body;
            if (const float d = touches(from, way, feet, height, reg); d < least) least = d, who = actor, region = reg;
        };
        if (shootsPlayer && scene_.actors[0].alive && !(friendly && m.who.team == 0)) see(0, player.pos, player.height);
        for (size_t j = 0; j < members_.size(); j++)
            if (j != which && bots.list[j].alive && !(friendly && members_[j].who.team == m.who.team)) see(int(j) + 1, bots.list[j].j.pos, bots.list[j].j.height);
        if (who < 0) continue;
        float left = 1;
        if (world_->raycast(from, from + way * least).found) {
            if (!bots.crosses) continue;
            const BulletPath path = bots.crosses(*world_, from, way, least + 1, b.gun);
            left = path.until < least ? 0 : path.left(least);
            if (left <= 0) continue;
            through = true;
        }
        Shot& s = damage[who];
        s.from = int(which) + 1;
        s.to = who;
        s.damage += w.shot.damage.at(least, region) * left;
        if (!regions.contains(who) || region == Head) regions[who] = region;
    }
    std::optional<Shot> first;
    for (auto& [who, s] : damage) {
        if (who == 0) {
            t.damage = s.damage;
            t.region = regions[who];
            t.wall = through;
            t.at = -1;
        } else {
            Bot& other = bots.list[size_t(who) - 1];
            Hit h;
            h.found = true;
            h.region = regions[who];
            h.damage = s.damage;
            other.j.tag(through ? Tag::ThroughWall : Tag::Bullet);
            firing_ = true;
            bots.hurt(other, h, dir);
            firing_ = false;
            s.killed = h.killed;
            members_[size_t(who) - 1].mind->hurtBy(int(which) + 1, b.j.pos, scene_.now);
            if (members_[size_t(who) - 1].scripted) wake(size_t(who) - 1);
            if (h.killed) fell(size_t(who) - 1, int(which) + 1);
            if (h.killed) bots.fells.push_back({who - 1, int(which), int(b.gun), h.region == Head, through});
        }
        hits.push_back(s);
        if (!first) first = s;
    }
    bots.shots.push_back(t);
    return first;
}

}
