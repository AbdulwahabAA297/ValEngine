// The plan of the day: what to train, in which order and for how long, from what I am worst at, what has to come back today and my main habit. It is a list of
// things the program can open by itself, which is also what a training session is: sessions/<name>.session, from Sightline or saved here.
#pragma once
#include "trainer/history.h"
#include "trainer/order.h"
#include "trainer/words.h"
#include <array>
#include <map>
#include <optional>
#include <random>

namespace trainer {

struct Context;  // of the results

enum class DayPart { Stopping, Aim, Holding, Preaim, Clearing, Repeek, DashSmoke, Holds, AttackRoutes, Sound, Retakes, Operator, Deathmatch, Fights, kParts };
inline constexpr size_t kDayCount = size_t(DayPart::kParts);
extern const std::array<const char*, kDayCount> kDayTitles;  // in the page
extern const std::array<const char*, kDayCount> kDayIds;  // in the files

struct PlanItem {
    std::string kind, level = "-", what;  // as in the formats: "route", "auto", "a-main.route"
    int amount = 5;
    bool minutes = true;  // or rounds
    std::string title, because;
    DayPart part = DayPart::Aim;
    bool locked = false, done = false;
    std::string result;  // what came out of it
    Order order() const;  // what the program opens
};
struct DayPlan {
    std::string title, source = "trainer", date;  // date: the day it was for
    Advice advice;
    std::vector<PlanItem> items;
    size_t at = 0;  // how far I got
    int minutes() const;
};
bool readPlan(DayPlan& plan, std::string_view text, std::string& error);  // a .session
std::string planText(const DayPlan& plan);

// Something that could be in it.
struct Choice {
    PlanItem item;
    float need = 0;  // how badly: 0 to 1
    bool due = false;  // it has to come back today
    bool fresh = true;  // never done: nothing new after two hours
};
struct DayWish {
    int minutes = 60, each = 10;
    std::array<bool, kDayCount> parts{};
    std::optional<DayPart> habit;  // the main one
    std::string habitWhy;
    bool ranked = false;  // I play ranked after it
};
DayPlan planDay(std::vector<Choice> choices, const DayWish& wish, std::mt19937& rng);
std::optional<DayPart> partOfHabit(std::string_view habit);  // which training is for it

// A plan that is being played: one thing after the other, each until its time is over and the round that goes on is finished.
class DayRun {
public:
    explicit DayRun(DayPlan plan, size_t at = 0) : plan_(std::move(plan)), at_(at) {}
    const DayPlan& plan() const { return plan_; }
    size_t at() const { return at_; }
    bool over() const { return at_ >= plan_.items.size(); }
    const PlanItem& now() const { return plan_.items[at_]; }
    void played(float seconds) { seconds_ += seconds; }
    void roundEnded() { rounds_++; }
    bool enough() const;  // the next round that ends is the last one
    float left() const;  // seconds, or rounds
    void next();  // also to skip it
    void says(std::string result) { if (!over()) plan_.items[at_].result = std::move(result); }
    bool over90() const { return !over() && now().minutes && seconds_ > float(now().amount) * 60 + 90; }  // its round never ends
    double opened = -1;  // when this one was opened; below 0: not yet
private:
    DayPlan plan_;
    size_t at_ = 0;
    float seconds_ = 0;
    int rounds_ = 0;
};

// Ready for ranked? Two minutes, next to my own normal.
struct ReadyNow { float firstBullet = 0, height = 0, side = 0; int firsts = 0, moving = 0; };  // ms and degrees
struct Ready {
    enum Verdict { Unknown, Play, WarmUp, Later } verdict = Unknown;  // Unknown: for the first five there is no normal yet
    int before = 0;  // checks it was compared with
    std::vector<std::string> why;
    std::optional<int> goodMinutes;
};
inline constexpr const char* kVerdictNames[]{"", "play", "warm_up", "later"};
// today: this is not the first one of the day, and it was not good either.
Ready readyOf(const History& all, const ReadyNow& now, int day);
std::string readyLine(const std::string& time, const Context& c, const ReadyNow& now, const Ready& r);
// After how many minutes of training in one day my fights usually get worse. Nothing: not known yet.
std::optional<int> goodMinutes(const History& all);

// The same mistake in here and in my real matches: progress/real.progress.
struct RealProgress {
    struct Value { float value = 0; int of = 0; };
    struct Block { std::string week, mode, rank, agent; int matches = 0, fights = 0; std::map<std::string, Value> shares, middles; };  // shares from 0 to 1
    std::string date, habit, habitText;
    std::vector<Block> me, players;
};
bool readProgress(RealProgress& p, std::string_view text, std::string& error);
// What the results in here say of one week, with the same names. Only what counts.
std::map<std::string, RealProgress::Block> weeksHere(const History& all);

}
