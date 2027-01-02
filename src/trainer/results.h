// The results, as lines of JSON that are only ever added: results/2027-01.jsonl. Flat objects, and null for what did not apply or could not be measured.
#pragma once
#include "trainer/angles.h"
#include "trainer/recorder.h"
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace trainer {

// What goes in every line. An empty text is null.
struct Context {
    std::string run, session, map, mode, source;
    int round = 1;
    bool retry = false;
    std::string rank;
    bool habits = false;
    std::string weapon, ammo = "match", abilities = "off";
    std::optional<int> burstLimit;
    std::string stopTrainer, weekly, plan, help = "play";
    int gameSpeed = 100;
    std::string agent;
};

struct RoundEnd {
    bool won = false;
    std::string ended;  // cleared, died, time, defused, exploded, decided, walked or left
    int bots = 0;
    std::string job;
    std::optional<bool> jobDone;
};

// One line of JSON, put together a key at a time.
class JsonLine {
public:
    JsonLine& text(const char* key, const std::string& value);  // empty: null
    JsonLine& number(const char* key, double value, int decimals = 0);
    JsonLine& number(const char* key, const std::optional<float>& value, int decimals = 0);
    JsonLine& number(const char* key, const std::optional<int>& value);
    JsonLine& yes(const char* key, bool value);
    JsonLine& yes(const char* key, const std::optional<bool>& value);
    JsonLine& null(const char* key);
    std::string done() const { return "{" + all_ + "}"; }
private:
    JsonLine& raw(const char* key, const std::string& value);
    std::string all_;
};

JsonLine lineFor(const char* kind, const std::string& time, const Context& c);  // with the keys that every line has
std::string fightLine(const std::string& time, const Context& c, const Fight& f);
std::string roundLine(const std::string& time, const Context& c, const RoundReport& r, const RoundEnd& e);

std::string angleLine(const std::string& time, const Context& c, const AnglePlace& p, const AngleTry& t, const char* level, const std::optional<float>& seenBeforeShot = {},
    const std::optional<bool>& stopped = {}, const std::optional<bool>& backToCover = {});

std::string timeNow();   // 2027-01-02T21:14:05+02:00
std::string newRun();    // the id of a visit
// Adds the lines to the file of the month in which the time is. False: they could not be written.
bool addResults(const std::filesystem::path& folder, const std::string& time, const std::vector<std::string>& lines);

// The report of a round in words, for the screen: one text for each fight, the good things too.
std::string fightText(const Fight& f);
const char* gunOf(int gun);  // the name of a weapon by its place in BotGun; empty for none

}
