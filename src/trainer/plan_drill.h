// A drill of the editor, or of the pack, in which the enemies have minds of their own: they only act on what they see, hear or are told, each one shoots and moves
// as one real person, they come out together, and go for whoever killed one of theirs. Used when there are enough habits of the rank; without them the drills
// keep the bots they always had. The training modes are made of it too.
#pragma once
#include "trainer/crowd_drill.h"

namespace trainer {

class PlanDrill : public CrowdDrill {
public:
    struct Team {
        std::shared_ptr<const Habits> habits;
        int rank = kGold;
        bool armor = true;
        bool shoots = true;
    };
    PlanDrill(DrillPlan plan, Team team, std::string mode, std::string source, Card card, const World& world, std::shared_ptr<const Ways> ways);

    bool usesHabits() const override { return team_.habits && team_.habits->enough(team_.rank); }
    bool isDrill() const override { return mode == "drill"; }
    bool helps() const override { return !isDrill() && Exercise::helps(); }
    DrillPlace place() const override;
    int remaining() const override;
    std::optional<float> clock() const override;
    std::vector<std::pair<const char*, std::string>> columns() const override;
    std::optional<std::pair<int, int>> score() const override;
    std::vector<Vec3> places() const override;
    News news() const override;
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void began() override;
    void fill(Crowd& crowd) override;
    void watch(float dt) override;
    void killed(int who, bool byMe) override;
    void tick(float dt) override;
    float shown() const override { return ended() && ended()->how == "exploded" ? 6.2f : kShownTime; }
    static constexpr float kShownTime = 2.4f;

    // For the modes: how the round goes, when it is not the one of a drill.
    virtual Crowd::Member memberAt(const DrillSpot& spot);
    virtual void decide(float dt);  // whether it is over
    std::optional<size_t> nextSpot(const Vec3& eye);  // of a defense: where the next one comes from
    void sendToSpike(float dt);
    Person person() { return personOf(team_.habits.get(), team_.rank, rng_); }
    virtual bool plantedByMe() const { return !base_.defense; }
    DrillPlan base_;  // the whole drill; plan_ is the round
    int total_ = 0;  // of a defense without a spike: how many come; 0: they never stop
    Team team_;
    std::vector<size_t> drawn_;  // the spots of this round, in the order of the crowd
    std::vector<size_t> spotOf_;  // of each place in the crowd
    std::vector<float> deadFor_;
    std::optional<size_t> last_, along_;
    float gap_ = 0, patience_ = 5, best_ = 0;
    int came_ = 0, streak_ = 0, bestStreak_ = 0;
    bool isBest_ = false;
};

}
