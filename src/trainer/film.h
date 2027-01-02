// What happened in a round of one's own, kept in the shape of a match: the viewer plays it again, in slow motion and through anybody's eyes. It only takes
// notes, 64 times a second.
#pragma once
#include "trainer/match_file.h"
#include "trainer/recorder.h"
#include <memory>

namespace trainer {

class Film {
public:
    static constexpr int kMe = -1;
    static constexpr int kMostSeats = kSeats - 1;  // of the enemies; the ones that mattered most, when there are more
    struct Body {
        Vec3 feet;
        float yaw = 0, pitch = 0, height = 196;  // radians
        bool alive = true, scoped = false, inAir = false, silent = false;
        int thing = kNothing;
        float life = 100, armour = 0;
        std::string agent;
        bool ally = false;
        int slot = -1;  // its body, as in Bot::agent
    };
    std::array<int, kSeats> slots{};  // of each seat, once it ended
    void start(std::string map, std::string agent);
    bool isGoing() const { return going_; }
    // who: as in Bots::list. Whoever is alive again after having died is somebody else.
    void step(const Body& me, const std::vector<Body>& others, float dt);
    void shot(int who, int thing, float yaw, float pitch);  // kMe: mine
    void hit(int from, int to, int thing, int region, float damage, bool wall);  // region: 0 body, 1 head, 2 leg
    void died(int who, int by, int thing, bool head, bool wall);
    void matters(int who);  // fought with me, or came into view: it stays in the film
    void spike(const Vec3& at, float yaw, bool mine, float since);  // on the ground since so long ago
    double now() const { return now_ * 1000; }  // ms
    // The seat of an enemy in a film that ended, at some moment of it. kNobody: it was left out.
    struct Who { int who = 0, seat = kNobody, from = 0, until = 0; };  // in the list of the bots, in the film, and when, in ms
    static int seatOf(const std::vector<Who>& all, int who, double ms);
    std::vector<Who> whos;  // once it ended
    std::shared_ptr<const Match> finish(bool won, const std::string& how);
private:
    struct Life {
        int who = 0;
        bool ally = false;
        std::string agent;
        std::vector<Sample> samples;
        std::vector<Held> held;
        std::vector<Health> health;
        int weight = 0, slot = -1, seat = kNobody, until = 1 << 30;
    };
    static Sample sampleOf(const Body& b, int ms);
    void note(Life& l, const Body& b, int ms);
    int lifeNow(int who) const;  // place in lives_
    std::string map_, agent_;
    Life me_;
    std::vector<Life> lives_;
    std::vector<int> now2_;  // of each enemy, its place in lives_; -1: dead
    std::vector<Shot> shots_;
    std::vector<Blow> blows_;
    std::vector<Death> deaths_;  // who: places in lives_, until the end
    Plant plant_;
    bool planted_ = false, myPlant_ = false;
    double now_ = 0;
    int last_ = -1;
    bool going_ = false;
};

}
