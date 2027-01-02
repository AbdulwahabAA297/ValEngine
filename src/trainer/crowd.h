// Several people who fight each other and the player, each one with a mind of its own (mind.h). Who sees whom, what is heard and what a team says is worked
// out here; the bullets too, among bots as against the player.
#pragma once
#include "trainer/match_play.h"
#include "trainer/mind.h"
#include <functional>
#include <map>
#include <memory>

namespace trainer {

// Where a ray meets a body: the head, the chest or the legs, and how far away. 1e9: nowhere.
float touches(const Vec3& from, const Vec3& dir, const Vec3& feet, float height, int& region);

class Crowd {
public:
    struct Member {
        Person person;
        int team = 1;  // 0: the one of the player
        int gun = 13;  // as in BotGun
        float life = 150;
        int agent = -1;  // place in Bots::agents
        std::string name;
        Vec3 feet;
        float yaw = 0;
        Goal goal;
    };
    Crowd(const World& world, std::shared_ptr<const Ways> ways, unsigned seed);
    int add(Member m);  // its place, the same as in Bots::list
    size_t size() const { return members_.size(); }
    Member& member(size_t k) { return members_[k].who; }
    const Member& member(size_t k) const { return members_[k].who; }
    Mind& mind(size_t k) { return *members_[k].mind; }
    const Scene& scene() const { return scene_; }
    bool alive(size_t k) const { return members_[k].alive; }
    int living(int team) const;  // of the bots

    bool friendly = true;  // teams do not hurt themselves
    bool shootsPlayer = true;
    std::vector<Vec3> glares;  // who looks at one of these sees only what is near
    bool unseen = false;  // nobody sees the player
    float calls = 1;  // seconds until a team knows what one of them sees; below 0: they say nothing

    // Once per step, before the bots. player: where the player is, and whether it is there at all
    void step(const Player& player, float yaw, float pitch, int thing, bool alive, float dt);
    // Of the bot that Bots asks for.
    BotPilot::Led lead(size_t which, Bots& bots, const Player& player, float dt);
    void noise(Noise::Kind kind, const Vec3& at, int actor, float reach);  // actor: 0 is the player, and the bots from 1
    void playerShot(const Vec3& from) { noise(Noise::Shot, from, 0, 4500); }
    void died(size_t which);  // it is dead; Bots already knows
    void fell(size_t which, int by);  // the actor who killed it: its team takes notice
    void back(size_t which, const Vec3& feet, float yaw);  // another life, the next time Bots asks for one
    std::optional<Vec3> appear(size_t which) const { return members_[which].comes ? std::optional(members_[which].who.feet) : std::nullopt; }
    void blind(size_t which, float seconds) { members_[which].mind->blind = std::max(members_[which].mind->blind, seconds); }

    struct Shot { int from = 0, to = 0; float damage = 0; bool killed = false; };  // actors
    std::vector<Shot> hits;  // since whoever reads them emptied the list
    std::vector<std::pair<int, int>> falls;  // the same, of who died: its place, and the actor who did it
    // Somebody who does not decide yet: where it is now, and nothing else happens. Empty: its own mind.
    std::function<std::optional<Seen>(size_t which)> script;
    std::function<bool(size_t which)> uses;  // it has its hands on the spike in this step; false: it cannot
    std::function<void(size_t which)> wakes;  // it stops following the script, by itself
    int shotsOf(size_t which) const { return members_[which].shots; }  // in this life
    bool scripted(size_t which) const { return members_[which].scripted; }
    void wake(size_t which);
    void follow(size_t which) { members_[which].scripted = true; }
    // A bullet of a bot, at whoever is there. Empty: nobody was hit.
    // What a match says that happened: a bullet that only is seen and heard, and a death by another one of them (-1: by nobody of them).
    void shows(size_t which, Bots& bots, const Vec3& from, const Vec3& dir);
    void kills(size_t which, Bots& bots, int by, int thing, bool head, bool wall, const Vec3& way);
    bool firing() const { return firing_; }  // in the middle of a bullet of a bot: who dies now was not killed by the player
    std::optional<Shot> fire(size_t which, Bots& bots, const Player& player, const Vec3& from, const Vec3& dir, int meant);
private:
    struct Inside {
        Member who;
        std::unique_ptr<Mind> mind;
        bool alive = false, comes = true, scripted = false, born = false;
        float steps = 0, reload = 0, dazed = 0;
        int shots = 0;
    };
    struct Call { int team, who, by; Vec3 at; double due, when; float off; };
    void look();
    const World* world_;
    std::shared_ptr<const Ways> ways_;
    std::mt19937 rng_;
    std::vector<Inside> members_;
    Scene scene_;
    std::vector<Noise> next_;
    std::vector<Call> said_;
    std::vector<double> saidAt_;  // of each actor, by any team
    size_t pair_ = 0;
    float playerSteps_ = 0;
    bool firing_ = false;
};

}
