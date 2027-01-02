#include "trainer/aim.h"
#include "game/modes/ranks.h"
#include "trainer/match_file.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace trainer {

namespace {
    using S = Scenario;
    constexpr const char* kMoves[S::kMoves]{"still", "strafe", "drift", "bounce", "cross", "come", "flee", "dash"};
    constexpr const char* kCounts[]{"time", "damage", "kills", "kills_by_accuracy"};
    constexpr const char* kFloors[S::kFloors]{"open", "stand", "gaps", "boxes", "yard", "map"};
    constexpr const char* kFlows[S::kFlows]{"pool", "return", "around", "transfer", "shooter", "timing", "behind", "opposite", "dodge", "stop_tap", "hold", "peek", "quick", "duel", "leave", "swap", "dash_shot", "new_angle", "five", "knives", "switch"};
    constexpr const char* kActNames[S::kActs]{"run", "turn", "step", "walk", "low", "shoulder", "jump", "nobody"};
}

const char* moveName(Scenario::Move m) { return kMoves[size_t(m)]; }

bool scenarioLine(Scenario& s, const std::string& what, Words& w, std::string& why) {
    const auto fail = [&](const char* t) { return why = t, false; };
    const auto range = [&](Range& r, float least, float most) {
        r.from = w.number<float>();
        r.to = w.more() ? w.number<float>() : r.from;
        r.from = std::clamp(r.from, least, most), r.to = std::clamp(r.to, least, most);
    };
    const auto named = [&](const auto& names, const std::string& name) {
        const auto i = std::find(std::begin(names), std::end(names), name);
        return i == std::end(names) ? -1 : int(i - std::begin(names));
    };
    int k = 0;
    if (what == "title") s.title = w.rest().substr(0, 60);
    else if (what == "makers") s.makers = w.rest().substr(0, 300);
    else if (what == "move") {
        if ((k = named(kMoves, w.word())) < 0) return fail("a way to move nobody knows");
        s.move = S::Move(k);
    } else if (what == "floor") {
        if ((k = named(kFloors, w.word())) < 0) return fail("a room nobody knows");
        s.floor = S::Floor(k);
    } else if (what == "flow") {
        if ((k = named(kFlows, w.word())) < 0) return fail("a kind of run nobody knows");
        s.flow = S::Flow(k);
    } else if (what == "counts") {
        if ((k = named(kCounts, w.word())) < 0) return fail("nothing counts like that");
        s.counts = S::Counts(k);
        s.beam = s.counts == S::TimeOn;
    } else if (what == "gun") {
        s.gun = thingOf(w.rest());
        if (!isGun(s.gun)) return fail("a weapon nobody knows");
    } else if (what == "acts") {
        s.acts.fill(0);
        while (w.more()) {
            if ((k = named(kActNames, w.word())) < 0) return fail("a way to come nobody knows");
            s.acts[size_t(k)] = std::clamp(w.number<float>(), 0.f, 100.f);
        }
    } else if (what == "seconds") s.seconds = std::clamp(w.number<float>(), 10.f, 600.f);
    else if (what == "enemies") range(s.alive, 1, 10);
    else if (what == "near") range(s.near_, 3, 60);
    else if (what == "far") range(s.far_, 3, 60);
    else if (what == "spread") range(s.spread, 0, 180);
    else if (what == "pace") range(s.pace, .05f, 2);
    else if (what == "shows") range(s.shows, 0, 20);
    else if (what == "closer") range(s.closer, 0, 40);
    else if (what == "waits_least") range(s.waitsLeast, 0, 120);
    else if (what == "waits_most") range(s.waitsMost, 0, 120);
    else if (what == "sides") s.sides = std::clamp(w.number<int>(), 1, 2);
    else if (what == "together") s.together = std::clamp(w.number<int>(), 1, 3);
    else if (what == "life") s.life = std::clamp(w.number<float>(), 1.f, 1000.f);
    else if (what == "par") s.par = std::clamp(w.number<float>(), 0.f, 10000.f);
    else if (what == "burst") s.burst = std::clamp(w.number<int>(), 0, 100), s.rests = std::clamp(w.number<float>(), 0.f, 5.f);
    else if (what == "heads") s.heads = w.flag();
    else if (what == "still") s.still = w.flag();
    else if (what == "high") s.high = w.flag();
    else if (what == "until") s.until = std::clamp(w.number<int>(), 0, 1000);
    else if (what == "beam") s.beam = w.flag();
    else return true;  // of a later version
    return w.good() || fail("a value is missing or is not a number");
}

void settleScenario(Scenario& s) {
    if (s.near_.from > s.far_.from) std::swap(s.near_.from, s.far_.from);
    if (s.near_.to > s.far_.to) std::swap(s.near_.to, s.far_.to);
    if (s.waitsLeast.from > s.waitsMost.from) std::swap(s.waitsLeast.from, s.waitsMost.from);
    if (s.waitsLeast.to > s.waitsMost.to) std::swap(s.waitsLeast.to, s.waitsMost.to);
    if (s.flow == S::Pool && s.spread.from >= 100) s.flow = S::Around;
    if (std::all_of(s.acts.begin(), s.acts.end(), [](float x) { return x <= 0; })) s.acts[S::Run] = 1;
    if (s.title.empty()) s.title = s.id.empty() ? "My scenario" : s.id;
}

std::string scenarioLines(const Scenario& s) {
    std::ostringstream t;
    t.precision(4);
    const Scenario none;
    const auto range = [&](const char* name, const Range& r, const Range& usual) {
        if (r.from == usual.from && r.to == usual.to) return;
        t << name << ' ' << r.from;
        if (r.to != r.from) t << ' ' << r.to;
        t << '\n';
    };
    t << "title " << s.title << '\n';
    if (!s.makers.empty()) t << "makers " << s.makers << '\n';
    if (s.floor != none.floor) t << "floor " << kFloors[size_t(s.floor)] << '\n';
    if (s.flow != none.flow) t << "flow " << kFlows[size_t(s.flow)] << '\n';
    t << "move " << kMoves[size_t(s.move)] << "\ncounts " << kCounts[size_t(s.counts)] << "\ngun " << thingName(s.gun) << "\nseconds " << s.seconds << '\n';
    range("enemies", s.alive, none.alive);
    t << "near " << s.near_.from << ' ' << s.near_.to << "\nfar " << s.far_.from << ' ' << s.far_.to << '\n';
    range("spread", s.spread, none.spread);
    range("pace", s.pace, none.pace);
    range("shows", s.shows, none.shows);
    range("closer", s.closer, none.closer);
    if (s.flow == S::Hold) {
        range("waits_least", s.waitsLeast, {-1, -1});
        range("waits_most", s.waitsMost, {-1, -1});
        t << "acts";
        for (size_t k = 0; k < s.acts.size(); k++)
            if (s.acts[k] > 0) t << ' ' << kActNames[k] << ' ' << s.acts[k];
        t << '\n';
        if (s.sides > 1) t << "sides " << s.sides << '\n';
        if (s.together > 1) t << "together " << s.together << '\n';
    }
    if (s.burst) t << "burst " << s.burst << ' ' << s.rests << '\n';
    if (s.life != none.life) t << "life " << s.life << '\n';
    if (s.heads) t << "heads 1\n";
    if (s.still) t << "still 1\n";
    if (s.high) t << "high 1\n";
    if (s.until) t << "until " << s.until << '\n';
    if (s.beam && s.counts != S::TimeOn) t << "beam 1\n";
    t << "par " << s.par << '\n';
    return t.str();
}

bool readScenario(Scenario& into, std::string_view text, std::string& error) {
    Scenario s;
    s.mine = true;
    s.par = 0;
    error.clear();
    eachLine(text, [&](int n, std::string_view l) {
        const auto fail = [&](const std::string& why) { return error = "Line " + std::to_string(n) + ": " + why, false; };
        if (n == 1) {
            const std::string wrong = wrongHeader(l, "scenario");
            return wrong.empty() || fail(wrong);
        }
        if (l.empty() || l.front() == '#') return true;
        Words w(l);
        const std::string what = w.word();
        std::string why;
        return scenarioLine(s, what, w, why) || fail(why);
    });
    if (!error.empty()) return false;
    settleScenario(s);
    into = std::move(s);
    return true;
}

std::string scenarioText(const Scenario& s) { return "scenario 1\n" + scenarioLines(s); }

int nextLevel(int level, float good) { return std::clamp(level + (good >= 1 ? 1 : good < .5f ? -1 : 0), 1, kAimLevels); }

AimScores aimScores(const History& all, std::string_view source, bool shootsBack, std::optional<int> level) {
    AimScores r;
    std::vector<std::pair<int, float>> runs;
    const Scenario* known = scenarioNamed(source);
    for (const History::Line& l : all.lines()) {
        if (!all.is(l, "kind", "aim") || !all.is(l, "source", source) || all.number(l, "finished", 0) <= 0 || !all.counts(l) || (all.number(l, "shoots_back", 0) > 0) != shootsBack) continue;
        runs.push_back({std::clamp(int(all.number(l, "aim_level", 1)), 1, kAimLevels), all.number(l, "score", 0)});
    }
    r.runs = int(runs.size());
    if (!runs.empty()) r.level = nextLevel(runs.back().first, known && known->par > 0 ? runs.back().second / (known->par * 100) : .7f);
    if (level) r.level = *level;
    for (const auto& [l, score] : runs) {
        r.levels.push_back(l);
        if (l != r.level) continue;
        r.best = std::max(r.best, score);
        r.last.push_back(score);
    }
    if (r.last.size() > 20) r.last.erase(r.last.begin(), r.last.end() - 20);
    for (const float x : r.last) r.mean += x / float(r.last.size());
    return r;
}

bool readStrafes(Strafes& into, std::string_view text, std::string& error) {
    Strafes s;
    std::vector<StrafePath>* rank = nullptr;
    long long fights = 0, ended = -1;
    error.clear();
    eachLine(text, [&](int n, std::string_view l) {
        const auto fail = [&](const std::string& why) { return error = "Line " + std::to_string(n) + ": " + why, false; };
        if (n == 1) {
            const std::string wrong = wrongHeader(l, "strafes");
            return wrong.empty() || fail(wrong);
        }
        if (l.empty() || l.front() == '#') return true;
        if (ended >= 0) return fail("there is something after the end");
        Words w(l);
        if (l.front() == '-' || (l.front() >= '0' && l.front() <= '9')) {
            if (!rank || rank->empty()) return fail("a sample before the first fight");
            StrafePath::At a;
            a.ms = w.number<int>(), a.right = w.number<float>(), a.forward = w.number<float>();
            a.crouched = w.flag();
            a.shots = w.number<int>();
            auto& all = rank->back().all;
            if (!w.good() || std::fabs(a.right) > 5000 || std::fabs(a.forward) > 5000) return fail("a value is missing or is not a number");
            if (!all.empty() && a.ms <= all.back().ms) return fail("the time does not go forward");
            all.push_back(a);
            return true;
        }
        const std::string what = w.word();
        if (what == "date") s.date = w.word();
        else if (what == "end") ended = w.number<long long>();
        else if (what == "rank") {
            const std::string name = w.word();
            const auto i = std::find_if(kRanks.begin(), kRanks.end(), [&](const RankSkill& k) { return name == k.name; });
            if (i == kRanks.end()) return fail("a rank nobody knows");
            rank = &s.ranks[size_t(i - kRanks.begin())];
            return true;
        } else if (what == "fight") {
            if (!rank) return fail("a fight before the first rank");
            StrafePath p;
            p.thing = thingOf(w.word());
            p.away = w.number<float>();
            rank->push_back(std::move(p));
            fights++;
        } else return true;
        return w.good() || fail("a value is missing or is not a number");
    });
    if (!error.empty()) return false;
    if (ended < 0) return error = "the file is not whole: its last line is missing", false;
    if (ended != fights) return error = "it says " + std::to_string(ended) + " fights and has " + std::to_string(fights), false;
    for (auto& r : s.ranks) std::erase_if(r, [](const StrafePath& p) { return p.all.size() < 4 || p.all.back().ms < 500; });
    into = std::move(s);
    return true;
}

}
