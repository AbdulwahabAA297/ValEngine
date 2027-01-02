// The lessons: the program shows how it is done, through the same eyes; then one practises, and then comes the test. Each one looks at one thing only, and
// says after each try whether that was right.
#pragma once
#include "trainer/angles.h"
#include "trainer/exercise.h"
#include "trainer/puppet.h"

namespace trainer {

enum class Part { Demo, Practice, Test };
inline constexpr const char* kPartNames[]{"demo", "practice", "test"};

struct LessonInfo {
    const char *id, *title, *what;  // what: one sentence, for the list
};
const std::vector<LessonInfo>& lessons();  // the ones of the corner

class LessonDrill : public Exercise {
public:
    static constexpr int kTries = 5, kPasses = 4;  // of the test
    LessonDrill(std::string id, Part stage, const World& world);
    const Part stage;
    Puppet puppet;  // plays during the demo
    bool shows() const { return stage == Part::Demo; }
    Puppet* shownBy() override { return shows() ? &puppet : nullptr; }
    bool passed() const { return done_ >= kTries && right_ >= kPasses; }
    bool finished() const { return stage == Part::Test && done_ >= kTries; }

    bool helps() const override { return stage != Part::Test; }
    std::string step() const override;
    std::vector<Hint> marks() const override;
    std::optional<Vec3> target() const override;
    std::vector<Vec3> places() const override;
    std::string summary() const override { return said_; }
    void adjust(BotRules& r) const override;
    std::vector<std::pair<const char*, std::string>> columns() const override;
    void fired(bool first, bool moving) override;
    void playerDied() override;
    std::vector<Move> show() const;  // how it is done, this time
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void began() override;
    void watch(float dt) override;
    float shown() const override { return shows() ? 1.5f : 3.2f; }
    float countdown() const override { return shows() ? 1.f : 1.6f; }
private:
    enum Kind { Slice, Jiggle, Shoulder, Wide, Repeek, Stop, Isolate } kind_;
    void tell(bool good, std::string why);
    bool sees(size_t i) const;  // him, from my eyes
    bool seen(size_t i) const;  // some of me, from his eyes
    const World* room_;
    AngleWatch watch_;
    std::vector<Vec3> them_;  // who is there, feet
    std::string said_;
    int done_ = 0, right_ = 0;
    // of this try
    int shots_ = 0, movingFirst_ = 0, firsts_ = 0, most_ = 0, peeks_ = 0;
    float openFor_ = 0, hiddenFor_ = 0, longest_ = 0, top_ = 0, out_ = 0;
    Vec3 opened_, firstOpened_;
    bool open_ = false, aimedAgain_ = false, sawHim_ = false;
};

}
