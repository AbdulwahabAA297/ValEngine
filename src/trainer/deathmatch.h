// A deathmatch on any map, against people who fight each other as much as me: everybody for himself up to 40 kills or 9 minutes, or two teams of five up to 100.
// Nobody uses abilities, and everybody comes back where nobody sees him. What went wrong is told at the end, and never before.
#pragma once
#include "trainer/crowd_drill.h"
#include "trainer/modes.h"

namespace trainer {

class Deathmatch : public CrowdDrill {
public:
    struct Setup {
        bool teams = false;
        int enemies = 13, kills = 40, minutes = 9;
        std::shared_ptr<const Habits> habits;
        int rank = kGold;
        bool armor = true, shoots = true;
    };
    Deathmatch(Setup setup, std::shared_ptr<const MapData> map, const World& world, std::shared_ptr<const Ways> ways);
    DrillPlace place() const override;
    bool usesHabits() const override { return setup_.habits && setup_.habits->enough(setup_.rank); }
    bool helps() const override { return false; }
    bool replay() override { return false; }
    bool tellsRound() const override { return true; }
    bool writesRound() const override { return false; }
    std::vector<std::string> report(const std::string& time, const Context& c, const RoundReport& r) override;
    std::string summary() const override;
    std::optional<std::pair<int, int>> score() const override;
    std::vector<std::pair<const char*, std::string>> columns() const override;
    std::optional<float> clock() const override { return std::max(0.f, float(setup_.minutes) * 60 - played_); }
    int remaining() const override { return -1; }
    bool over() const override { return false; }  // one game, and then the menu or once more
    bool attacks() const override { return true; }
    float startLife() const override { return setup_.armor ? 150.f : 100.f; }
    void playerDied() override;
    std::optional<Back> comesBack() override;

    // The best first: each one's place in the crowd, or -1 for me, and his kills.
    std::vector<std::pair<int, int>> standing() const;
    int place_() const;  // mine, from 1
    int myKills() const { return mine_; }
    int myDeaths() const { return deaths_; }
    const Setup& setup() const { return setup_; }
    std::string nameOf(int which) const override { return which < 0 ? "You" : CrowdDrill::nameOf(which); }
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void fill(Crowd& crowd) override;
    void began() override;
    void watch(float dt) override;
    void killed(int who, bool byMe) override;
private:
    Vec3 somewhere();  // where nobody sees him, and far from everybody
    Setup setup_;
    std::shared_ptr<const MapData> map_;
    std::vector<Vec3> places_;
    std::vector<int> kills_of_;  // of each one in the crowd
    std::vector<float> backAt_;  // below 0: alive
    int lastAtMe_ = -1;  // who shot me last
    int mine_ = 0, deaths_ = 0, ours_ = 0, theirs_ = 0;
    float meBack_ = -1;
};

}
