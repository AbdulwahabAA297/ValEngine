// A training with rounds of its own. The enemies are those of a drill, drawn again for each round; when a round begins and ends, what counts and what it says
// is of each kind of training: a class derived from this one. Only rules: no video, sound or window.
#pragma once
#include "game/abilities/ability_kit.h"
#include "game/drills/attack_drill.h"
#include "game/drills/defense_drill.h"
#include "trainer/cards.h"
#include "trainer/history.h"
#include "trainer/puppet.h"
#include "trainer/results.h"
#include "trainer/utility.h"
#include <map>
#include <span>

namespace trainer {

// What the places of a training look like to whoever draws them.
struct Hint {
    enum Kind { Head, Floor, Danger, Clear, Smoke, Path } kind = Head;
    Vec3 at, to;  // to: of a Path
    std::string text;
    float size = 12;  // cm
};

class Exercise : public Drill {
public:
    Exercise(std::string mode, std::string source, Card card, const World& world, std::shared_ptr<const Ways> ways)
        : mode(std::move(mode)), source(std::move(source)), card(std::move(card)), world_(&world), ways_(std::move(ways)) {}
    const std::string mode, source;  // as in the results
    const Card card;
    Grade level = Grade::Learn;
    bool counts = true;  // false: nothing of it is written

    struct Ended { bool won = false; std::string text, with, how; };  // how: as in the results
    const std::optional<Ended>& ended() const { return ended_; }
    const DrillPlan& plan() const { return plan_; }  // of this round
    float played() const { return played_; }
    int round() const { return round_; }

    virtual DrillPlace place() const;  // for the program, before the first round
    virtual bool helps() const { return level != Grade::Test; }  // the guides may show
    virtual std::string step() const { return {}; }  // one short line on what to do now
    virtual std::vector<Hint> marks() const { return {}; }  // what is shown in the world now
    virtual void adjust(BotRules&) const {}
    virtual std::vector<Vec3> places() const;  // where somebody could stand, feet
    virtual std::optional<Vec3> target() const { return {}; }  // where the crosshair should be now, when that is told
    virtual std::vector<std::string> lines(const std::string&, const Context&) { return {}; }  // of the results, besides the fights and the round
    virtual std::string job() const { return {}; }
    virtual std::optional<bool> jobDone() const { return {}; }
    virtual bool tellsFights() const { return true; }
    virtual bool tellsRound() const { return true; }
    virtual bool writesRound() const { return tellsRound(); }  // its line "round"; otherwise it writes its own
    virtual std::vector<std::string> report(const std::string&, const Context&, const RoundReport&) { return {}; }  // more lines, with what the recorder saw
    virtual bool endlessMagazine() const { return false; }
    virtual bool mayFire() const { return true; }
    virtual bool wantsDash() const { return false; }  // it comes back by itself
    virtual float black() const { return 0; }  // how dark the screen is
    virtual std::optional<float> rhythm() const { return {}; }  // a ring around the crosshair, from 1 to 0
    virtual Puppet* shownBy() { return nullptr; }  // who plays instead, while it is being shown
    virtual std::vector<Prop> props() const { return {}; }  // simple shapes in the world: abilities, and who shows the way
    virtual std::vector<World::Veil> veils() const { return {}; }  // and the smokes that hide
    // The abilities of the enemies, which do to me what they do (effects.h), and the time they are in.
    virtual std::span<const Object> things() const { return {}; }
    virtual double thingsMs() const { return double(played_) * 1000; }
    virtual bool isHostile(const Object&) const { return true; }
    virtual void flashed(bool /*caught*/) {}  // one went off in sight of me
    virtual bool knives() const { return false; }  // her ultimate is ready when the round begins
    virtual void smokes(const std::vector<SmokeCloud>&) {}  // mine, once per step
    // Something it asks while one plays: answered with the keys 1, 2 and 3, or with R when it has no choices.
    struct Question { std::string text; std::vector<std::string> choices; };
    virtual const Question* asks() const { return nullptr; }
    virtual void answers(int /*choice*/) {}  // from 0; below 0: R
    virtual bool isDrill() const { return false; }  // one of the drills of always, with other bots: it shows and says what they do
    virtual std::optional<int> gun() const { return {}; }  // the one it gives, as in BotGun; nothing: the ones I carry
    virtual std::string summary() const { return {}; }  // the first line between two rounds, in place of the usual one

    // what the program tells it
    void see(const Recorder::Me& me) { me_ = me, sees_ = true; }  // once per step
    virtual void fired(bool /*first*/, bool /*moving*/) {}
    virtual void damaged(int /*who*/, int /*region*/, float /*damage*/) {}  // before the next one
    virtual void hitSomebody(int /*who*/, int /*region*/, bool /*killed*/) {}

    void reset(unsigned seed) override;
    void playerDied() override;
    void playerBack() override { begin(); }
    bool replay() override { rng_ = before_, round_ -= round_ > 0, begin(); return true; }
    Command steer(Command c) const override;
    void confine(Player& p) override { if (bots_) bots_->confine(p); }
    void heard(const Vec3& from) override { if (bots_) bots_->heard(from); }
    void noise(const Vec3& at) override { if (bots_) bots_->noise(at); }
    int number() const override { return kills_; }
    std::vector<std::pair<const char*, std::string>> columns() const override;
    bool over() const override { return ended_ && sinceEnd_ > shown(); }
    bool attacks() const override { return !plan_.defense; }
    bool holds() const override { return wait_ > 0; }
    std::optional<std::pair<int, int>> score() const override { return std::pair{wins_, losses_}; }
    std::optional<float> clock() const override;
    int remaining() const override { return bots_ ? bots_->remaining() : 0; }
    News news() const override;
    Spike* spike() override { return bots_ ? bots_->spike() : nullptr; }

    void tick(float dt) override;
    std::optional<Vec3> appear(size_t which, const std::vector<Bot>& list, const Vec3& eye) override { return bots_ ? bots_->appear(which, list, eye) : std::nullopt; }
    void prepare(size_t which, Bot& b, float dt) override { if (bots_) bots_->prepare(which, b, dt); }
    Command drive(size_t which, const Bot& b, float dt) override { return bots_ ? bots_->drive(which, b, dt) : Command{}; }
    bool arrived(size_t which, const Bot& b) override { return bots_ && bots_->arrived(which, b); }
    void died(size_t which) override;
protected:
    virtual DrillPlan draw(std::mt19937& rng) = 0;  // where one starts and who is where, this time
    virtual void began() {}
    virtual void watch(float) {}  // once per step, after the countdown and until the end
    virtual float shown() const { return 2.4f; }  // seconds between the end of a round and the next one
    virtual float countdown() const { return kCountdown; }
    void finish(Ended e);
    void finish(bool won, const char* text, const char* how, std::string with = {}) { finish(Ended{won, text, std::move(with), how}); }
    bool botsEnded() const;  // the rules of the drill say that it is over
    float between(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng_); }
    const World& world() const { return *world_; }

    const World* world_;
    std::shared_ptr<const Ways> ways_;
    std::unique_ptr<Drill> bots_;
    std::mt19937 rng_{1}, before_{1};  // before_: when this round began
    DrillPlan plan_;
    Recorder::Me me_;
    bool sees_ = false;  // me_ is of this round
    float played_ = 0, sinceEnd_ = 0;
    int round_ = 0, kills_ = 0, wins_ = 0, losses_ = 0;
private:
    void begin();
    std::optional<Ended> ended_;
};

// How well each thing of a mode is known, from how its rounds ended: by source and map, "duels@Ascent". In the places to hold, by their job.
std::map<std::string, Known> roundLevels(const History& all, std::string_view mode);
// The levels of something, from the results: source and the id inside it ("" for the whole of it). key: the word that says which ("angle"), or nothing.
std::map<std::string, Known> levelsOf(const History& all, std::string_view kind, std::string_view source, std::string_view key);

}
