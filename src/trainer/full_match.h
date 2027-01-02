// A whole match against five (or fewer): each round is one of a real match, played by the same people in the same places at the same times, until they see me,
// hear me or lose somebody. From there on each one plays by himself, as a person of that rank, and the team chooses what real teams chose at that point.
#pragma once
#include "trainer/crowd_drill.h"
#include "trainer/real_rounds.h"
#include <functional>

namespace trainer {

// My money. What is bought before a round can be given back until it begins.
struct Purse {
    static constexpr int kMost = 9000, kSmoke = 200, kUpdraft = 150, kSmokes = 2, kUpdrafts = 1;
    int credits = 800, lost = 0;  // lost: rounds in a row
    int rifle = kNothing, pistol = 0, armor = 0;  // pistol: the Classic is free; armor: 0, 25 or 50
    int smokes = 0, updrafts = 0;
    int costOf(int thing) const;  // less what comes back for the one it takes the place of
    bool buy(int thing);
    bool shield(int points);
    bool abilities();  // all that are missing; what the money allows
    void best(bool spendsAll);  // what a good player buys with this money
    void opens();  // it is time to buy: what I have is mine, and cannot be given back
    void ends(bool won, bool lives, int kills, bool spike);  // spike: I planted it or defused it
    static int afterLosing(int lost) { return lost <= 0 ? 1900 : lost == 1 ? 2400 : 2900; }
private:
    std::array<int, 2> paid_{};  // in this buy time: the big one and the pistol
    int paidArmor_ = 0;
};

class FullMatch : public CrowdDrill {
public:
    bool replay() override { return false; }
    static constexpr float kPlant = 4, kBuys = 20, kRound = 100;  // seconds
    static constexpr int kWins = 13;
    struct Setup {
        int enemies = 5, mates = 0;
        bool attacksFirst = false;
        std::shared_ptr<const Match> again;  // the same match, round by round, against the same team
        std::shared_ptr<const Habits> habits;
        int rank = kGold;
        bool shoots = true;
        std::function<std::optional<bool>(const Vec3&)> site;  // whether the spike can be planted here; nothing: nobody knows, so near where others planted
    };
    FullMatch(std::shared_ptr<RealRounds> rounds, Setup setup, const World& world, std::shared_ptr<const Ways> ways);

    void reset(unsigned seed) override;
    DrillPlace place() const override;
    bool usesHabits() const override { return setup_.habits && setup_.habits->enough(setup_.rank); }
    bool attacks() const override { return attacks_; }
    bool helps() const override { return false; }
    bool over() const override { return !matchOver() && CrowdDrill::over(); }
    std::optional<std::pair<int, int>> score() const override { return std::pair{mine_, theirs_}; }
    std::vector<std::pair<const char*, std::string>> columns() const override;
    std::optional<float> clock() const override { return spike_ ? spike_->left() : std::max(0.f, kRound - played_); }
    float startLife() const override { return 100.f + float(purse.armor); }
    std::vector<Prop> props() const override { return propsAt(seen_, ms()); }
    std::vector<World::Veil> veils() const override { return veilsAt(seen_, ms()); }
    std::span<const Object> things() const override { return seen_; }
    double thingsMs() const override { return ms(); }
    bool isHostile(const Object& o) const override { const int k = places_[size_t(o.who)]; return k >= 0 && crowd_ && crowd_->member(size_t(k)).team == 1; }
    std::string summary() const override;
    std::string step() const override;
    std::string job() const override { return story_.empty() ? "" : story_.back().from; }
    std::optional<bool> jobDone() const override { return ended() ? std::optional(ended()->won) : std::nullopt; }
    void playerDied() override;
    void skips();  // I am dead, and do not wait for my team
    bool canSkip() const { return !there_ && !ended(); }

    Purse purse;
    bool buys() const { return wait_ > 0 && !matchOver(); }
    void ready() { wait_ = std::min(wait_, 3.f); }
    bool lastOfHalf() const { return number_ == kHalf || mine_ == kWins - 1 || theirs_ == kWins - 1 || number_ == 2 * kHalf; }
    bool mustBuy() const { return firstOfHalf_; }  // a new half: everything is gone
    bool lives() const { return lives_; }  // I did not die in the last round
    void startsAt(int step);  // while buying: the place of another one of them, forwards or backwards
    int placeNumber() const { return startAt_ + 1; }
    int placesToStart() const { return int(starts_.size()); }

    // The spike in my hands.
    bool canPlant(const Vec3& feet) const;
    void plants(bool holds) { iPlant_ = holds; }  // once per step
    float planted() const { return myPlant_ / kPlant; }  // from 0 to 1
    bool carries() const { return carrier_ == kMe; }
    std::optional<Vec3> dropped() const { return carrier_ == kFloor ? std::optional(dropped_) : std::nullopt; }

    bool matchOver() const { return mine_ >= kWins || theirs_ >= kWins || (setup_.again && number_ >= int(setup_.again->rounds.size()) && ended()); }
    bool matchWon() const { return mine_ > theirs_; }
    int number() const override { return kills_; }
    int roundNumber() const { return number_; }
    const Setup& setup() const { return setup_; }

    // What happened in each round.
    struct Told {
        int number = 1;
        bool won = false, attacked = false;  // attacked: I did
        std::string how, from, site;  // from: "a7f3c21e#7", the match and the round it was; site: where they went, or where I did
        Vec3 me;  // where I was when it ended for me
        std::optional<Vec3> by;  // where who killed me was
        Vec3 way;  // where most of them were, a little before we met
        bool met = false;
        int kills = 0;
    };
    const std::vector<Told>& story() const { return story_; }

    // For the tests.
    double ms() const { return double(std::max(0.f, played_)) * 1000; }
    const RealTeam* real() const { return real_; }
    int seatOf(size_t which) const { return seats_[which]; }
    RealRounds::Choice choice() const { return choice_; }
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void began() override;
    void fill(Crowd& crowd) override;
    void watch(float dt) override;
    void killed(int who, bool byMe) override;
    void tick(float dt) override;
    float countdown() const override { return firstOfHalf_ ? kBuys + 5 : kBuys; }
    float shown() const override { return 5; }
    Led lead(size_t which, Bots& bots, const World& world, const Player& player, float dt) override;
private:
    static constexpr int kMe = -1, kFloor = -2, kOut = -3;  // who has the spike, when it is none of them; kOut: it is planted
    struct Money { int credits = 800, lost = 0; int spends(bool all) const; };  // of the other team, for each one of them
    void act(Bots& bots, double after, double until);
    void wakeUps();
    void alarm(const Vec3& where);  // the defenders know where the attack is
    void choose();  // what the attackers do now
    void sendAttackers();
    void sendDefenders(float dt);
    void sendToSpike(float dt);
    void spikes(float dt);
    void remembers();
    void looks();
    void decide();
    void orders(size_t k);
    void goTo(size_t k, const RealPlace& place, float starts = 0);
    std::optional<RealPlace> freePlace(const std::vector<RealPlace>& all, size_t forWho) const;
    bool livesIn(int team) const;
    int attackers() const { return attacks_ ? 0 : 1; }  // as the teams of the crowd
    Vec3 feetOf(size_t k) const { return crowd_->scene().actors[k + 1].feet; }

    std::shared_ptr<RealRounds> rounds_;
    const Setup setup_;
    const RealTeam* real_ = nullptr;
    std::optional<Playback> play_;
    Money theirMoney_;
    int number_ = 0, mine_ = 0, theirs_ = 0;
    bool attacks_ = false, firstOfHalf_ = true, lives_ = false;
    std::vector<int> starts_;  // seats of the other team of that round: where I can start
    int startAt_ = 0;
    // this round
    std::vector<int> seats_;
    std::array<int, kSeats> places_{};  // the other way round
    std::vector<char> told_;  // of each one: what it knows of my places
    std::vector<Object> seen_;  // the abilities there have been
    size_t objects_ = 0;
    double acted_ = 0, chose_ = -1e9, waitsUntil_ = -1;
    int contact_ = 0;
    int carrier_ = kFloor;
    Vec3 dropped_, plantAt_;
    std::string site_;
    int planting_ = kFloor;
    float theirPlant_ = 0, myPlant_ = 0, think_ = 0, toSpike_ = 0;
    bool iPlant_ = false, iPlanted_ = false, iDefused_ = false, alarm_ = false, met_ = false;
    std::optional<Vec3> diedAt_, by_;
    std::optional<bool> skipped_;
    std::string alarmSite_;
    std::vector<std::pair<size_t, double>> comes_;  // who goes to help, and when
    RealRounds::Choice choice_ = RealRounds::GoOn;
    // what they learned about me: where I killed somebody, in each half
    struct Kill { Vec3 from; int number; bool attacked; };
    std::vector<Kill> kills0_;
    std::vector<Vec3> known_;
    enum Answer { Nothing, Smokes, Expects, Avoids } answer_ = Nothing;
    std::vector<char> smoked_;
    std::vector<Told> story_;
};

}
