// Everything the program uses of the game, read in one go and kept: once it is here, it opens without VALORANT, without the key and without the internet.
#pragma once
#include "app/map_reads.h"
#include "game/weapons/skins.h"
#include <filesystem>
#include <future>
#include <string>
#include <vector>

namespace trainer {

struct Kept {
    std::string name;
    int here = 0, all = 1;
    std::vector<std::string> args;  // of the reader; empty: it is read in another way
    bool whole() const { return here >= all; }
};

// What there is in the data folder now. It looks at hundreds of files: in the background.
std::vector<Kept> whatIsHere(const std::filesystem::path& data);

class ReadAll {
public:
    explicit ReadAll(const std::filesystem::path& data) : data_(data), reader_(data, L"everything.log") {}
    void look(double now);  // while the page is open
    const std::vector<Kept>& list() const { return list_; }
    bool looked() const { return !list_.empty(); }
    bool whole() const;
    void start(MapReads& maps);
    void stop();
    void step(MapReads& maps);  // now and then, also in another place
    bool isGoing() const { return going_; }
    std::string now() const;  // what is being read
    const std::vector<std::string>& failures() const { return failures_; }
private:
    std::filesystem::path data_;
    GameReader reader_;
    std::vector<Kept> list_, queue_;
    std::future<std::vector<Kept>> looking_;
    std::vector<std::string> failures_;
    std::string reading_;
    bool going_ = false;
    double next_ = 0;
};

// Copies the drills that come with the program to the ones of the person. None is ever replaced. How many were added, and how many were there already.
std::pair<int, int> addDrillPack(const std::filesystem::path& pack, const std::filesystem::path& drills);

// A file, for which rank or map, how many of what it needs are in it, and how many there should be.
struct Need { std::string what, of; int has = 0, wants = 0; };

// shared/trainer.txt: what the other program has to know of this one.
struct Told {
    std::string version;
    float head = 155, crouchedHead = 115;
    std::vector<std::pair<std::string, int>> limits;  // of each weapon: the speed above which its first bullet is not accurate
    std::vector<std::string> needs, maps;
};
std::string tellOf(const Told& t);

}
