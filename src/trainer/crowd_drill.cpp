#include "trainer/crowd_drill.h"
#include <algorithm>

namespace trainer {

DrillPlace CrowdDrill::place() const {
    DrillPlace p = Exercise::place();
    adjust(p.bots);
    return p;
}

void CrowdDrill::adjust(BotRules& r) const {
    r.living = crowd_ ? std::max(1, int(crowd_->size())) : 10;
    r.respawn = 0;
    r.shootBack = true;
    r.hears = false;  // the crowd has its own ears
    r.corpse = 4;
}

void CrowdDrill::began() {
    there_ = true;
    stepped_ = false;
    crowd_ = std::make_unique<Crowd>(*world_, ways_, unsigned(rng_()));
    crowd_->uses = [this](size_t which) {
        // the ones it belongs to defuse it: mine the enemies, theirs my teammates
        if (!spike_ || spike_->state() != Spike::Planted || (crowd_->member(which).team == 0) == spike_->ours()) return false;
        spike_->hold(int(which));
        return true;
    };
    fill(*crowd_);
}

void CrowdDrill::playerBack() {
    Exercise::playerBack();
}

void CrowdDrill::playerDied() {
    there_ = false;
    Exercise::playerDied();
}

void CrowdDrill::tick(float dt) {
    stepped_ = false;
    Exercise::tick(dt);
    if (wait_ > 0 || !spike_) return;
    const int holder = spike_->holder();
    spike_->step(dt);
    // who begins to defuse is heard
    if (spike_->holder() != holder && spike_->holder() != Spike::kNobody) crowd_->noise(Noise::Spike, spike_->pos(), spike_->holder() + 1, 2600);
}

BotPilot::Led CrowdDrill::lead(size_t which, Bots& bots, const World&, const Player& player, float dt) {
    const bool waits = wait_ > 0;
    if (!std::exchange(stepped_, true) && !waits) crowd_->step(player, me_.yaw, me_.pitch, 13, there_, dt);
    if (waits) {
        // everybody in its place, without a thought
        Led l = crowd_->lead(which, bots, player, 0);
        Bot& b = bots.list[which];
        Player p = l.there ? *l.there : b.j;
        p.vel = {};
        return {{}, p};
    }
    return crowd_->lead(which, bots, player, dt);
}

void CrowdDrill::died(size_t which) {
    if (!crowd_) return;
    const bool byMe = !crowd_->firing() && !(spike_ && spike_->state() == Spike::Exploded);
    if (byMe) crowd_->fell(which, 0);
    crowd_->died(which);
    if (byMe && crowd_->member(which).team != 0) kills_++;
    killed(int(which), byMe);
}

void CrowdDrill::hitSomebody(int who, int, bool killed) {
    if (!crowd_ || who < 0 || size_t(who) >= crowd_->size() || killed) return;
    crowd_->mind(size_t(who)).hurtBy(0, me_.feet, crowd_->scene().now);
    crowd_->wake(size_t(who));
}

}
