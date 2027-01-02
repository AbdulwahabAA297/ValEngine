// The training modes: a round on a real map, with enemies in the places where people really play. What each one asks for is in its card.
#pragma once
#include "trainer/effects.h"
#include "trainer/places.h"
#include "trainer/plan_drill.h"

namespace trainer {

struct ModeInfo {
    const char *id, *title;
    enum Side { Attack, Defense, Both } side = Attack;
    bool jett = false;  // made with her abilities
};
const std::vector<ModeInfo>& modes();
const ModeInfo* modeNamed(std::string_view id);

// What is known of a map: every drill of it, and what they say together.
struct MapData {
    std::vector<DrillPlan> plans;
    KnownPlaces places;
    std::vector<SpikeSpot> spikes;
};
MapData mapData(const std::vector<std::filesystem::path>& folders, const std::string& map);

class ModeDrill : public PlanDrill {
public:
    // sidearm: my pistol, for the pistol round
    ModeDrill(const ModeInfo& mode, std::shared_ptr<const MapData> data, Team team, int sidearm, const World& world, std::shared_ptr<const Ways> ways);
    const ModeInfo& info() const { return *info_; }
    bool helps() const override { return !weekly_ && Exercise::helps(); }
    std::string step() const override;
    std::string job() const override { return job_; }
    std::optional<bool> jobDone() const override { return job_.empty() ? std::nullopt : std::optional(jobDone_); }
    std::string summary() const override;
    std::optional<int> gun() const override;
    bool knives() const override { return is("blade-storm-round"); }
    std::span<const Object> things() const override { return things_; }
    std::vector<Prop> props() const override { return propsAt(things_, double(played_) * 1000); }
    std::vector<World::Veil> veils() const override { return veilsAt(things_, double(played_) * 1000); }
    void flashed(bool caught) override { flashes_++, caught_ += caught; }
    static constexpr int kRounds = 5;  // of the one try of the day
    static constexpr int kWeekly = 20;  // of the weekly test: the same fights every week
    bool over() const override { return PlanDrill::over() && !(once_ && round_ >= kRounds) && !(weekly_ && round_ >= kWeekly); }
    bool weekly() const { return weekly_; }
    bool once() const { return once_; }
    void smokes(const std::vector<SmokeCloud>& all) override;
    void hitSomebody(int who, int region, bool killed) override;
    bool plantedByMe() const override { return mine_; }
    std::optional<float> clock() const override;
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void began() override;
    void fill(Crowd& crowd) override;
    Crowd::Member memberAt(const DrillSpot& spot) override;
    void watch(float dt) override;
    void decide(float dt) override;
    void killed(int who, bool byMe) override;
private:
    bool is(std::string_view id) const { return info_->id == id; }
    const DrillPlan* some(bool defense, bool spike);  // one of these, or null
    bool make();  // the round of this mode; false: the map has not enough for it
    std::optional<Vec3> apart(const Vec3& from, float least, float most, const std::vector<Vec3>& unseenBy);  // a place to walk from: cm on foot
    std::vector<DrillSpot> spotsNear(const Vec3& at, float most, size_t count, float least = 0);
    void facing(const Vec3& to);  // from where it starts
    void asBase(DrillPlan p);
    const ModeInfo* info_;
    std::shared_ptr<const MapData> data_;
    int sidearm_;
    const bool ladder_, once_, weekly_;
    int rungs_ = 0;  // kills, each one with another gun
    bool mine_ = true, rushes_ = false;
    std::string job_;
    bool jobDone_ = false;
    int jobKind_ = 0;
    std::vector<Object> things_;  // what they throw in this round
    int flashes_ = 0, caught_ = 0;
    // what was done in this round
    int clouds_ = 0, lastCloud_ = 0, shots_ = 0;
    double dashedAt_ = -1e9, upAt_ = -1e9, cloudAt_ = -1e9, killedAt_ = -1e9, hitAt_ = -1e9;
    bool saw_ = false, hid_ = false, went_ = false, pending_ = false;
    float flashAt_ = 0;
    std::vector<Vec3> peeks_;
    int friend_ = -1, killer_ = -1;
    double friendDied_ = -1;
    float limit_ = 0;
};

}
