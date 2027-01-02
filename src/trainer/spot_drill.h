// Practising a dash or a smoke at its place: where it lands, what it hides, and how fast the sides are cleared once one is there.
#pragma once
#include "game/abilities/ability_kit.h"
#include "trainer/exercise.h"
#include "trainer/jett_plan.h"
#include "trainer/spots.h"

namespace trainer {

struct SpotTry {
    std::optional<float> landOff, smokeOff, smokeLeft, first, second;  // cm and ms
    std::optional<int> openTo, blocks, leavesOpen;
    bool good = false;
};
std::string spotLine(const std::string& time, const Context& c, const Spot& s, const SpotTry& t, const char* level);

class SpotDrill : public Exercise {
public:
    static constexpr float kNear = 150, kFast = 600;  // cm and ms of a good one
    // spots: one or more, one after the other. places: where the others stand on this map
    SpotDrill(std::vector<Spot> spots, std::string file, const World& world, std::shared_ptr<const Ways> ways, std::vector<Vec3> places, std::map<std::string, Known> known,
        std::optional<Grade> fixed = {}, std::string mode = "spots", std::string id = {});
    bool demo = false;  // it is shown, and not played
    Puppet puppet;
    Puppet* shownBy() override { return demo ? &puppet : nullptr; }
    std::vector<Move> show() const;  // how it is done
    void adjust(BotRules& r) const override { if (demo) r.shootBack = false; }
    void fired(bool first, bool moving) override;
    const Spot& spot() const { return spots_[at_]; }
    Grade levelNow() const;
    const SpotTry& lastTry() const { return try_; }
    void clouds(const std::vector<SmokeCloud>& all);  // once per step
    bool landed() const { return landedAt_ >= 0; }
    std::string sourceNow() const { return id_.empty() ? file_ + "#" + spot().id : id_; }

    bool helps() const override { return levelNow() != Grade::Test; }
    std::string step() const override;
    std::vector<Hint> marks() const override;
    std::optional<Vec3> target() const override;
    std::vector<Vec3> places() const override { return places_; }
    std::vector<std::string> lines(const std::string& time, const Context& c) override;
    std::string summary() const override { return said_; }
    void hitSomebody(int, int, bool) override {}
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void began() override;
    void watch(float dt) override;
    float shown() const override { return 3; }
    float countdown() const override { return demo ? .6f : 1.6f; }
private:
    void end(bool died);
    std::vector<Spot> spots_;
    std::string file_, id_;  // id_: of a lesson
    std::vector<Vec3> places_;
    std::map<std::string, Known> known_;
    std::optional<Grade> fixed_;
    size_t at_ = 0;
    bool fresh_ = true;
    SpotTry try_;
    std::vector<SmokeCloud> clouds_;
    std::vector<Vec3> opened_;  // the middle of each smoke of this try
    std::vector<int> ids_;
    std::vector<Vec3> path_;  // of the dash
    bool dashing_ = false;
    float landedAt_ = -1, since_ = 0, shotAt_ = -1, dashAt_ = -1;
    bool inAir_ = false;
    std::string said_;
    int streak_ = 0;
};

}
