// A training in which several people fight, with their own minds (crowd.h): a situation of a real match, a deathmatch, a whole round.
#pragma once
#include "trainer/crowd.h"
#include "trainer/exercise.h"
#include "trainer/utility.h"

namespace trainer {

class CrowdDrill : public Exercise {
public:
    using Exercise::Exercise;
    const Crowd* crowd() const { return crowd_.get(); }
    // What an ability of mine does to their eyes: who looks at one of these sees only what is near, and nobody sees me.
    void hides(const std::vector<Vec3>& glares, bool unseen) {
        if (crowd_) crowd_->glares = glares, crowd_->unseen = unseen;
    }
    DrillPlace place() const override;
    bool leads(size_t which) const override { return crowd_ && which < crowd_->size(); }
    Led lead(size_t which, Bots& bots, const World& world, const Player& player, float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>&, const Vec3&) override { return crowd_ && which < crowd_->size() ? crowd_->appear(which) : std::nullopt; }
    void adjust(BotRules& r) const override;
    void heard(const Vec3& from) override { if (crowd_) crowd_->playerShot(from); }
    void noise(const Vec3& at) override { if (crowd_) crowd_->noise(Noise::Utility, at, 0, 2500); }
    void died(size_t which) override;
    void hitSomebody(int who, int region, bool killed) override;
    void tick(float dt) override;
    void playerDied() override;
    void playerBack() override;
    int remaining() const override { return crowd_ ? crowd_->living(1) : 0; }

    virtual std::string nameOf(int which) const { return crowd_ && size_t(which) < crowd_->size() ? crowd_->member(size_t(which)).name : ""; }
    // I died and the round goes on: where I come back, when it is time.
    struct Back { Vec3 feet; float yaw = 0; };
    virtual std::optional<Back> comesBack() { return {}; }
    virtual bool usesHabits() const { return false; }  // they are real people, from the file of habits
    virtual float startLife() const { return 150; }
    Spike* spike() override { return spike_ ? &*spike_ : nullptr; }
protected:
    virtual void fill(Crowd& crowd) = 0;  // who is there, for the round that begins
    virtual void killed(int /*who*/, bool /*byMe*/) {}
    void began() override;
    std::unique_ptr<Crowd> crowd_;
    bool there_ = true;  // I am alive
private:
    bool stepped_ = false;
};

}
