// What the program shows and keeps for the trainings of this version, while one place is open.
#pragma once
#include "trainer/angles.h"
#include "trainer/exercise.h"
#include "trainer/film.h"
#include "trainer/head_line.h"
#include "trainer/history.h"
#include "trainer/passes.h"
#include "trainer/pixels.h"
#include "trainer/route.h"
#include "trainer/shelf.h"
#include <array>
#include <deque>
#include <future>
#include <memory>

namespace trainer {

struct Guides {
    HeadLine line;
    NextAngle next;
    std::array<bool, 256> down{};  // the keys of this version, in the last frame
    // the card that says what to do: nothing moves until it is closed
    std::optional<Card> card;
    bool cardWaits = false;  // the keys that were down when it came have to be let go first
    // the routes of the folder, and the one being made
    Shelf<Route> routes;
    std::optional<Route> draft;
    std::filesystem::path draftFile;
    // my marks
    std::vector<Pixel> pixels;
    std::string pixelsOf;  // the map they are of
    // the last rounds, to see them again: one for each report
    Film film;
    struct Kept { std::shared_ptr<const Match> match; std::vector<Film::Who> whos; std::array<int, kSeats> slots{}; };
    std::deque<Kept> films;
    // somebody else at the angle one is learning, or oneself: looked for in the background
    struct Ghost { std::shared_ptr<const Match> match; Pass pass; std::string from; };
    std::future<Ghost> ghost;
    // worked out from the results, and again only when there are more of them
    struct Worked { size_t from = 0; std::map<std::string, Known> levels; };
    std::map<std::string, Worked> levels;
    std::map<std::string, std::pair<int, int>> passes;  // of each lesson: right and tries
    size_t passesFrom = 0;
    std::string notice;
    double noticeAt = -99;
};

}
