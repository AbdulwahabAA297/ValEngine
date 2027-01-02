// What goes on from one map to another while the program is open: the training of today that is running, and what my own matches say, worked out once in the
// background.
#pragma once
#include "trainer/areas.h"
#include "trainer/preaim.h"
#include "trainer/today.h"
#include "trainer/weak.h"
#include <future>
#include <memory>

namespace trainer {

struct Mine {
    MyMatches all;
    std::vector<Weak> weak;
    std::vector<MyHabit> habits;
    std::map<std::string, Areas> areas;  // the names of the places of each map
    std::map<std::string, std::vector<Entry>> entries;  // the ways in of each map, to preaim
    std::vector<std::string> bad;  // the matches that could not be read
    std::string placeOf(const std::string& map, const Vec3& feet) const;  // its name, or nothing
};
// The newest matches of the folder, up to so many. Slow: in the background.
std::shared_ptr<const Mine> readMine(const std::vector<std::filesystem::path>& matches, const std::filesystem::path& data, const std::vector<std::filesystem::path>& drills, const std::vector<std::string>& maps);

struct Day {
    std::optional<DayRun> run;
    bool goes = false;  // it opens one thing after the other
    bool opening = false;  // the next one was asked for, and its map may still be loading
    DayPlan plan;  // the one on the page
    std::string started;  // the order that is being played now
    double breakUntil = 0;  // on the clock of the wall; 0: no break
    int failed = 0;  // in a row
    std::vector<std::filesystem::path> of;  // the matches that were read
    std::shared_future<std::shared_ptr<const Mine>> mine, before;  // before: while it is read again
    size_t lineFrom = 0;  // the results of the one that is being played begin here
    bool asked = false;  // the one of before was looked for
};

}
