// One fight of a real match, played again from my place: everybody does what they really did until what I do changes it, and from there on each one plays by
// itself, as a person of that rank.
#pragma once
#include "trainer/crowd_drill.h"
#include "trainer/match_file.h"

namespace trainer {

class SituationDrill : public CrowdDrill {
public:
    // round: its place in the list. habits: null, or not enough of them, gives people made up from the rank
    SituationDrill(std::shared_ptr<const Match> match, int round, Situation what, std::string source, const World& world, std::shared_ptr<const Ways> ways, std::shared_ptr<const Habits> habits, int rank);
    static constexpr float kLead = 4;  // seconds before the fight begins

    std::vector<Prop> props() const override;
    std::vector<World::Veil> veils() const override;
    std::span<const Object> things() const override;
    double thingsMs() const override { return ms(); }
    bool isHostile(const Object& o) const override;
    std::string summary() const override;
    std::string step() const override { return {}; }
    bool usesHabits() const override { return habits_ && habits_->enough(rank_); }
    bool attacks() const override { return attacks_; }
    std::optional<float> clock() const override;
    float startLife() const override { return life_; }
    int thing() const { return thing_; }  // what I had in the hands
    std::optional<int> gun() const override { return thing_; }
    const Match& match() const { return *match_; }
    double ms() const { return start_ + double(std::max(0.f, played_)) * 1000; }
    bool follows(int which) const { return crowd_ && crowd_->scripted(size_t(which)); }
    void playerDied() override;
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void began() override;
    void fill(Crowd& crowd) override;
    void watch(float dt) override;
    void killed(int who, bool byMe) override;
private:
    void act(Bots& bots, double after, double until);
    Goal goalOf(int seat) const;  // what he was about to do
    bool fightsSomebodyElse(int seat) const;  // in the file, with somebody who is not following it any more
    Led lead(size_t which, Bots& bots, const World& world, const Player& player, float dt) override;
    std::shared_ptr<const Match> match_;
    Playback play_;
    const int round_;
    const Situation what_;
    std::shared_ptr<const Habits> habits_;
    const int rank_;
    double start_ = 0, acted_ = 0;
    std::vector<int> seats_;  // of each one in the crowd
    std::vector<int> rivals_;  // the seats the fight was with
    std::array<int, kSeats> places_{};  // the other way round; -1: it is me, or not there
    std::array<double, kSeats> woken_{};
    bool attacks_ = false, before_ = true;
    float life_ = 150, calm_ = 0;
    int thing_ = 13, hisKills_ = 0;
    std::string then_;  // what happened in the match
    double firstShot_ = -1, decided_ = -1;
};

}
