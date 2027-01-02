// Walking a route: an angle after the other, and sometimes somebody is there. What counts is where the crosshair was when each angle came into view.
#pragma once
#include "trainer/angles.h"
#include "trainer/exercise.h"
#include "trainer/match_play.h"
#include "trainer/route.h"
#include "trainer/spots.h"

namespace trainer {

class RouteDrill : public Exercise {
public:
    // levels: of each angle; fixed: the same one for all of them
    RouteDrill(Route route, std::string source, const World& world, std::shared_ptr<const Ways> ways, std::map<std::string, Known> known, std::optional<Grade> fixed = {}, std::string mode = "route");
    const Route& route() const { return route_; }
    const AngleWatch& angles() const { return watch_; }
    AngleWatch& angles() { return watch_; }
    Grade levelOf(size_t angle) const;
    std::optional<size_t> next() const { return watch_.next(); }

    bool helps() const override;
    std::string step() const override;
    std::vector<Hint> marks() const override;
    std::optional<Vec3> target() const override;
    std::vector<Vec3> places() const override;
    std::vector<std::string> lines(const std::string& time, const Context& c) override;
    std::string summary() const override;
    std::vector<std::pair<const char*, std::string>> columns() const override;
    std::vector<Prop> props() const override;
    // Of the whole way of a real player: who took it, running ahead of me as he did, and the spots for the smoke and the dash on it.
    void runsAhead(std::shared_ptr<const Match> match, int round, int seat);
    void knows(const std::vector<Spot>& spots);
    bool chance = true;  // false: nobody is ever there, to learn the way first
protected:
    DrillPlan draw(std::mt19937& rng) override;
    void began() override;
    void watch(float dt) override;
private:
    Vec3 startOf() const;
    const Spot* spotNow() const;  // the one to do now, after the angle it belongs to
    std::shared_ptr<const Match> match_;
    std::optional<Playback> ghost_;
    int seat_ = 0;
    double ghostFrom_ = 0;  // ms
    std::vector<Spot> spots_;
    std::vector<double> doneAt_;  // of each angle, seconds of the round
    int clouds_ = 0;
    bool dashed_ = false;
    Route route_;
    std::map<std::string, Known> known_;
    std::optional<Grade> fixed_;
    AngleWatch watch_;
    std::vector<char> there_;  // somebody is at this angle, this time
    Vec3 start_;
    float waits_ = 0;  // seconds since every angle was seen and somebody is still alive
    int goodRounds_ = 0, lastGood_ = 0;
};

}
