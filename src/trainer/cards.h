// What to do in each training, in words: shown before it starts. The texts are of whoever asked for them.
#pragma once
#include "trainer/words.h"

namespace trainer {

struct Card {
    std::string id, title;
    Advice advice;
    std::string because;  // why it is in the plan of today
};
const Card* findCard(std::string_view id);  // null: there is none
Card cardFor(std::string_view id, const std::string& title, const Advice& own = {});  // own: what the file says, which goes before

// Of a drill made in the editor, from what it is.
struct DrillFacts { bool defense = false, spike = false; std::string site; int seconds = 0, atOnce = 3; };
Advice adviceFor(const DrillFacts& f);

}
