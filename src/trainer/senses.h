// Trainings of what comes before the shot: hearing where somebody will come out, seeing a place for a moment and knowing who stood where, and thinking while the
// crosshair stays where it has to be.
#pragma once
#include "trainer/hold_drill.h"
#include "trainer/modes.h"
#include "trainer/route_drill.h"

namespace trainer {

// Steps behind a wall: I put the crosshair where he will come out, and it says how close it was.
class SoundDrill : public HoldDrill {
public:
    using HoldDrill::HoldDrill;
    static constexpr float kClose = 6;  // degrees
    std::string step() const override { return helps() && !first_ ? "Listen. Put the crosshair where he will come out." : ""; }
    std::vector<Hint> marks() const override;
    std::string summary() const override;
    std::vector<std::string> lines(const std::string& time, const Context& c) override;
    std::optional<float> off() const;  // degrees, once he came out
protected:
    void watch(float dt) override;
};

// A place for half a second. Then it is empty, and one clicks where each of them stood.
class LookDrill : public Exercise {
public:
    LookDrill(std::shared_ptr<const MapData> map, const World& world, std::shared_ptr<const Ways> ways, Grade grade);
    bool tellsFights() const override { return false; }
    bool endlessMagazine() const override { return true; }
    float black() const override { return played_ < kBefore && !ended() ? 1.f : 0.f; }
    const Question* asks() const override { return hidden() ? &question_ : nullptr; }
    void answers(int choice) override;
    void fired(bool first, bool moving) override;
    bool leads(size_t) const override { return true; }
    Led lead(size_t which, Bots& bots, const World& world, const Player& player, float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override;
    bool arrived(size_t which, const Bot&) override { return !there() || which >= them_.size(); }
    void adjust(BotRules& r) const override;
    Command steer(Command c) const override;
    std::vector<Hint> marks() const override;
    std::string summary() const override;
    std::vector<std::string> lines(const std::string& time, const Context& c) override;
    std::optional<std::pair<int, int>> score() const override { return std::pair{wins_, losses_}; }
    // For the tests.
    const std::vector<Vec3>& them() const { return them_; }
    bool there() const { return played_ < kBefore + seen_ || ended().has_value(); }  // they are to be seen
    bool hidden() const { return !ended() && played_ >= kBefore + seen_; }
    static constexpr float kBefore = 1.2f, kNear = 300;
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void began() override;
    void watch(float dt) override;
    float shown() const override { return 4; }
private:
    Vec3 eye() const { return me_.feet + Vec3{0, 0, me_.eye}; }
    std::shared_ptr<const MapData> map_;
    Question question_;
    std::vector<Vec3> them_;  // feet
    std::vector<Vec3> clicks_;  // directions
    float seen_ = .5f, off_ = 0, took_ = 0;  // seconds; cm
    int found_ = 0;
};

// A route, and short questions on the way, never in a fight. The crosshair has to stay at head height while one thinks.
class ThinkDrill : public RouteDrill {
public:
    ThinkDrill(Route route, const World& world, std::shared_ptr<const Ways> ways, std::optional<Grade> fixed = {}) : RouteDrill(std::move(route), "think", world, std::move(ways), {}, fixed, "training") {}
    const Question* asks() const override { return question_ ? &*question_ : nullptr; }
    void answers(int choice) override;
    void fired(bool first, bool moving) override { lastShot_ = played_, RouteDrill::fired(first, moving); }
    std::optional<float> clock() const override { return {}; }
    std::vector<std::string> lines(const std::string& time, const Context& c) override;
    std::string summary() const override;
    std::string step() const override { return said_ > played_ ? say_ : RouteDrill::step(); }
    int right() const { return right_; }
    int asked() const { return int(all_.size()); }
    int correct() const { return right_choice_; }  // for the tests
protected:
    void began() override;
    void watch(float dt) override;
private:
    void ask();
    struct One { std::string kind; bool right = false; float ms = 0; std::optional<float> height; };
    std::vector<One> all_;
    std::optional<Question> question_;
    std::string kind_, say_;
    std::vector<float> heights_;
    float lastShot_ = -9, nextAt_ = 5, askedAt_ = 0, said_ = -9;
    int right_choice_ = 0, right_ = 0;
    size_t written_ = 0;
};

// One line of the results for each question.
struct Answer { std::string asked; bool right = false; float ms = 0; std::optional<float> height, offDeg, offCm; std::optional<int> there, found; };
std::string answerLine(const std::string& time, const Context& c, const Answer& a);

}
