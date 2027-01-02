// Ideas of where a Jett dashes and smokes, each one told by a guide and written here in other words, with its address. They only say from which part of a map
// to which other one: the exact place is found on the real map (spot_finder.h).
#pragma once
#include <string>
#include <vector>

namespace trainer {

struct Idea {
    const char *map, *side;
    const char *from, *to;  // names of areas; several ways to call it, with | between them
    const char* hides;  // the area the smoke has to hide, or empty: the one where the dash ends. "-": without a smoke
    bool updraft, out;  // out: peeks from there at the other area, and dashes back out of its sight
    const char *title, *why, *source;
};
std::vector<const Idea*> ideasFor(const std::string& map);

}
