// Every result there is, read from the lines of results/*.jsonl: what the levels, the plan of the day, the weak places and the best scores come from. Nothing
// else keeps them, so there is nothing else to lose.
#pragma once
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace trainer {

class History {
public:
    struct Line {
        double at = 0;  // seconds of the clock on the wall since 1970
        int day() const { return int(std::floor(at / 86400)); }
        std::vector<std::pair<uint16_t, float>> numbers;  // and what is true (1) or false (0)
        std::vector<std::pair<uint16_t, uint16_t>> words;
    };
    void read(const std::filesystem::path& folder);  // all of it; slow
    bool add(std::string_view json);  // one more line. False: it is not one
    const std::vector<Line>& lines() const { return lines_; }

    static constexpr float kNone = -1e30f;
    float number(const Line& l, std::string_view key, float otherwise = kNone) const;  // null and not there are the same
    bool has(const Line& l, std::string_view key) const { return number(l, key) != kNone; }
    const std::string& word(const Line& l, std::string_view key) const;  // empty: null or not there
    bool is(const Line& l, std::string_view key, std::string_view value) const { return word(l, key) == value; }
    // Of those that say how good one is: not a second try, not slowed down, not with the guides on.
    bool counts(const Line& l) const;
private:
    uint16_t known(std::string_view s);
    int find(std::string_view s) const;
    std::vector<Line> lines_;
    std::vector<std::string> names_;
    std::unordered_map<std::string, uint16_t> ids_;
};

// "2027-01-02T21:14:05+02:00" as seconds on that clock; below 0: it is not a time.
double wallSeconds(std::string_view iso);
double wallNow();  // of this PC
int dayOf(double at);
std::string weekOf(int day);  // 2026-W53
std::string dateOf(int day);  // 2027-01-02

// How well something is known, from each time it was tried, the oldest first.
enum class Grade { Learn, Fade, Test };
inline constexpr const char* kLevelNames[]{"learn", "fade", "test"};
struct Try { int day = 0; Grade level = Grade::Learn; bool good = false; };
struct Known {
    Grade level = Grade::Learn;
    int tries = 0, good = 0;
    bool learned = false;  // it comes back after some days, each time later
    int due = 0;  // the day it comes back
    int stage = 0;  // how many times it came back and was still right
};
Known knownFrom(const std::vector<Try>& tries);

}
