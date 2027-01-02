#include "trainer/drill_extra.h"
#include "game/modes/ranks.h"
#include <algorithm>
#include <cmath>
#include <deque>

namespace trainer {

void favourWeak(DrillPlan& plan, const History& all, std::string_view source) {
    constexpr float kNear = 150, kTenfold = 10;
    std::vector<int> tries(plan.spots.size()), lost(plan.spots.size());
    for (const History::Line& l : all.lines()) {
        if (!all.is(l, "kind", "fight") || !all.is(l, "source", source) || all.number(l, "retry", 0) > 0 || all.is(l, "result", "broke_off")) continue;
        const Vec3 him{all.number(l, "enemy_x", 1e9f), all.number(l, "enemy_y", 1e9f), all.number(l, "enemy_z", 1e9f)};
        int best = -1;
        float least = kNear;
        for (size_t k = 0; k < plan.spots.size(); k++)
            for (const Vec3& p : {plan.spots[k].pos, plan.spots[k].looksFrom()})
                if (const float d = std::hypot(p.x - him.x, p.y - him.y); d < least && std::fabs(p.z - him.z) < 200) least = d, best = int(k);
        if (best < 0) continue;
        tries[size_t(best)]++;
        lost[size_t(best)] += all.is(l, "result", "lost");
    }
    for (size_t k = 0; k < plan.spots.size(); k++) {
        const float bad = tries[k] ? float(lost[k]) / float(tries[k]) * std::min(1.f, float(tries[k]) / 3) : 0;
        plan.spots[k].often = int(std::lround(float(plan.spots[k].often) * kTenfold * (1 + 3 * bad)));
    }
}

Ladder ladderOf(const History& all, std::string_view source, int first) {
    Ladder now{first, 0, 0};
    std::deque<bool> last;
    for (const History::Line& l : all.lines()) {
        if (!all.is(l, "kind", "round") || !all.is(l, "mode", "drill") || !all.is(l, "source", source) || all.number(l, "retry", 0) > 0 || all.number(l, "game_speed", 100) < 100) continue;
        int rank = -1;
        for (size_t k = 0; k < kRanks.size(); k++)
            if (all.word(l, "rank") == kRanks[k].name) rank = int(k);
        if (rank < 0) continue;
        if (rank != now.rank) now.rank = rank, last.clear();
        last.push_back(all.is(l, "result", "won"));
        if (last.size() > 10) last.pop_front();
        const int won = int(std::count(last.begin(), last.end(), true));
        if (last.size() < 10) continue;
        if (won >= 8 && now.rank < int(kRanks.size()) - 1) now.rank++, last.clear();
        else if (won <= 2 && now.rank > 0) now.rank--, last.clear();
    }
    now.won = int(std::count(last.begin(), last.end(), true));
    now.lost = int(last.size()) - now.won;
    return now;
}

Advice adviceOf(const DrillPlan& plan, Advice otherwise) {
    Advice own;
    for (const std::string& n : plan.notes) {
        Words w(n);
        const std::string what = w.word();
        own.read(what, w);
    }
    if (!own.goal.empty()) otherwise.goal = own.goal;
    if (!own.todo.empty()) otherwise.todo = own.todo;
    if (!own.avoid.empty()) otherwise.avoid = own.avoid;
    return otherwise;
}

}
