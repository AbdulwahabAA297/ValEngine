#include "trainer/puppet.h"
#include <algorithm>

namespace trainer {

void Puppet::play(std::vector<Move> moves) {
    moves_ = std::move(moves);
    at_ = 0;
    since_ = 0;
    fresh_ = true;
    says_.clear();
}

Puppet::Does Puppet::step(const World& world, const Recorder::Me& me, int enemies, float dt) {
    Does d;
    d.yaw = me.yaw;
    d.pitch = me.pitch;
    if (!isPlaying()) return d;
    const Move& m = moves_[at_];
    if (fresh_) {
        began_ = enemies;
        left_ = false;
        if (!m.says.empty()) says_ = m.says;
    }
    const Vec3 eye = me.feet + Vec3{0, 0, me.eye};
    if (m.look) {
        // as a hand does it: fast at first, and slower as it gets there
        const float part = 1 - std::exp(-dt / .055f);
        d.yaw = me.yaw + std::remainder(yawTo(eye, *m.look) - me.yaw, 2 * 3.14159265f) * part;
        d.pitch = me.pitch + (pitchTo(eye, *m.look) - me.pitch) * part;
    }
    bool there = true;
    if (m.to) {
        // the keys are let go early enough to stop there
        const float far = flatDistance(me.feet, *m.to), speed = std::hypot(me.vel.x, me.vel.y);
        there = far < 14 || (far < speed * .075f && far < 60);
        if (!there) {
            const float way = yawTo(me.feet, *m.to) - d.yaw;
            d.forward = std::cos(way);
            d.side = std::sin(way);
        }
    }
    d.walk = m.walk;
    d.crouch = m.crouch;
    d.fire = m.fire;
    d.jump = m.jump && fresh_;
    d.pressed = fresh_ ? m.ability : -1;
    d.down = m.ability >= 0 && (fresh_ || m.holds) ? m.ability : -1;
    fresh_ = false;
    since_ += dt;
    left_ |= !me.onGround;
    const bool over = m.until == Move::There ? there : m.until == Move::Ground ? left_ && me.onGround : m.until == Move::Seen ? world.sees(eye, m.place) : m.until == Move::Hidden ? !world.sees(eye, m.place) : m.until == Move::Dead && enemies < began_;
    if (over || since_ >= m.seconds) {
        at_++;
        since_ = 0;
        fresh_ = true;
    }
    return d;
}

}
