#include "trainer/cards.h"
#include <algorithm>

namespace trainer {

Card cardFor(std::string_view id, const std::string& title, const Advice& own) {
    Card c;
    if (const Card* known = findCard(id)) c = *known;
    c.id = id;
    if (!title.empty()) c.title = title;
    if (!own.goal.empty()) c.advice.goal = own.goal;
    if (!own.todo.empty()) c.advice.todo = own.todo;
    if (!own.avoid.empty()) c.advice.avoid = own.avoid;
    return c;
}

Advice adviceFor(const DrillFacts& f) {
    Advice a;
    const std::string where = f.site.empty() ? "" : " on " + f.site, at = f.site.empty() ? "the place" : f.site;
    if (f.defense && f.spike) {
        a.goal = "Their spike is down" + where + ".";
        a.todo = {"Get to it and hold 4 for 7 seconds to defuse it"};
        a.avoid = "Defusing before you know where they are";
    } else if (f.defense) {
        a.goal = "Hold this place. They keep coming, up to " + std::to_string(f.atOnce) + " at a time.";
        a.todo = {"Stay alive as long as you can"};
        a.avoid = "Standing where two of them can see you";
    } else if (f.spike) {
        a.goal = "Your spike is down" + where + ".";
        a.todo = {"Don't let them defuse it", "You win if it explodes or everybody is dead"};
        a.avoid = "Looking for a fight you don't need";
    } else {
        a.goal = "Clear " + at + (f.seconds ? " in " + std::to_string(f.seconds) + " seconds." : ".");
        a.todo = {"Crosshair first, then step out", "You win when everybody is dead"};
        a.avoid = "Opening two angles with one step";
    }
    return a;
}

}
