// What can be changed without building the program again: the words of every card, the aim scenarios and the sets. It is plain text. What comes with the program
// is assets/content/trainer.content; a file in the folder "content" adds to it, or takes the place of what has the same name, and without that file everything is
// as it was.
//
//   content 1
//   title Longer waits
//   scenario long-wait
//   like long-wait
//   waits_most 15 30
//
// like: it starts as that one, and only says what is different. A card says title, goal, todo (up to three) and avoid. A set says title and has. A guide has the name
// of a map, and lines of what Jett does there on attack and on defense. "pool" has the
// ranked maps of now, by the names of their files.
#pragma once
#include "trainer/aim.h"
#include "trainer/cards.h"

namespace trainer {

// What good players of Jett do on a map, in words.
struct MapGuide { std::string map; std::vector<std::string> attack, defense; };
struct Content {
    std::vector<MapGuide> guides;
    std::vector<Card> cards;
    std::vector<Scenario> scenarios;
    std::vector<AimSet> sets;
    std::vector<std::string> pool;  // the ranked maps of now, by the names of their files
    std::string title;  // of the last file
    std::vector<std::string> changed;  // by the last file: "scenario long-wait"
};
bool readContent(Content& into, std::string_view text, std::string& error);  // false: nothing of it was used
const Content& content();
void useContent(Content c);

// The one of the program, and over it every file of the folder, by name. Each file that is wrong is left out, and says why.
struct ContentFile { std::filesystem::path file; std::string title, error; std::vector<std::string> changed; };
std::vector<ContentFile> loadContent(std::string_view own, const std::filesystem::path& folder);

}
