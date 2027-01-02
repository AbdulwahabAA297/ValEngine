// What this version keeps while one trains: the recorder of the round, the reports of this visit, the stop trainer and what it shows.
#pragma once
#include "trainer/results.h"
#include "trainer/stop_trainer.h"
#include <deque>

namespace trainer {

struct Training {
    Recorder recorder;
    StopTrainer stop;
    Context context;
    std::vector<RoundReport> reports;  // of this visit, the last one at the end
    std::vector<RoundEnd> ends;
    bool starts = true;  // another round begins as soon as the countdown ends
    bool ended = false;  // and this one was already told
    bool retry = false;
    int speed = 100;  // when the round began, in % of the real one
    double endedAt = -99;
    float accurate = 148;  // accurateSpeed of the weapon in the hands
    std::string accurateOf;
    float own = 0, moving = 0;  // the error of the gun before the bullet
    double lastBullet = -99;
    struct Point { double at; float moving, own; bool fast; };
    std::deque<Point> graph;  // the last seconds
    struct Mark { double at; Vec3 where; };
    std::deque<Mark> marks;  // where the bullets shot on the run went, in Show
    std::string notice;
    int shown = 0;  // the report open in the menu, from the last one back
};

}
