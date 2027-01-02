#include "trainer/preaim.h"
#include "game/drills/drill_plan.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <set>

namespace trainer {

namespace {
    constexpr size_t kMost[Entry::kStages]{8, 14, 12};
    std::string nameOf(const std::filesystem::path& f) {
        const auto n = f.filename().u8string();
        return {n.begin(), n.end()};
    }
    std::string titled(std::string s) {
        bool starts = true;
        for (char& c : s) {
            if (c == '-') c = ' ';
            if (starts) c = char(std::toupper(static_cast<unsigned char>(c)));
            starts = c == ' ';
        }
        return s;
    }
}

std::string Entry::id() const {
    std::string r;
    for (const char c : title) r += c == ' ' ? '-' : char(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

std::string Entry::source(int stage) const {
    const auto& f = files[size_t(stage)];
    return f.empty() ? "" : nameOf(f.front());
}

std::vector<Entry> entriesOf(const std::vector<std::filesystem::path>& folders, const std::string& map) {
    static constexpr struct { const char* kind; int stage; } kKinds[]{{"-common-places-from-", 0}, {"-pre-aim-from-", 1}, {"-off-angles-from-", 2}, {"-rare-corners-from-", 2}};
    std::map<std::string, Entry> all;
    std::set<std::string> seen;
    for (const auto& folder : folders) {
        std::error_code e;
        std::vector<std::filesystem::path> files;
        for (const auto& f : std::filesystem::directory_iterator(folder, e))
            if (f.path().extension() == ".drill") files.push_back(f.path());
        std::sort(files.begin(), files.end());
        for (const auto& f : files) {
            const std::string name = nameOf(f);
            if (!name.starts_with(map + "-")) continue;
            for (const auto& k : kKinds) {
                if (!name.starts_with(map + k.kind) || !seen.insert(name).second) continue;
                const size_t from = map.size() + std::string_view(k.kind).size();
                const std::string where = name.substr(from, name.size() - from - 6);
                Entry& q = all[where];
                q.title = titled(where);
                q.files[size_t(k.stage)].push_back(f);
            }
        }
    }
    std::vector<Entry> r;
    for (auto& [where, q] : all)
        if (!q.files[0].empty() || !q.files[1].empty()) r.push_back(std::move(q));
    return r;
}

std::optional<Route> preaimRoute(const Entry& e, int stage, const World& world, const Ways& ways) {
    DrillPlan all;
    std::vector<std::pair<std::string, DrillSpot>> spots;  // with an id that says which one it is
    for (size_t k = 0; k < e.files[size_t(stage)].size(); k++) {
        DrillPlan p;
        if (!loadPlan(p, e.files[size_t(stage)][k])) continue;
        for (size_t i = 0; i < p.spots.size(); i++) spots.push_back({std::string(1, char('a' + k)) + std::to_string(i + 1), p.spots[i]});
        if (all.spots.empty()) all = p;
    }
    if (spots.empty()) return {};
    std::stable_sort(spots.begin(), spots.end(), [](const auto& a, const auto& b) { return a.second.often > b.second.often; });
    all.spots.clear();
    std::vector<std::string> ids;
    for (const auto& [id, s] : spots) {
        if (all.spots.size() >= kMost[stage]) break;
        // two places next to each other are one angle
        if (std::any_of(all.spots.begin(), all.spots.end(), [&](const DrillSpot& q) { return flatDistance(q.looksFrom(), s.looksFrom()) < 160 && std::fabs(q.pos.z - s.pos.z) < 100; })) continue;
        all.spots.push_back(s);
        ids.push_back(id);
    }
    Route r = routeFrom(all, world, ways);
    if (r.angles.empty()) return {};
    for (Angle& a : r.angles)
        for (size_t k = 0; k < all.spots.size(); k++)
            if (flatDistance(all.spots[k].looksFrom(), a.enemy) < 1 && std::fabs(all.spots[k].looksFrom().z - a.enemy.z) < 1) a.id = ids[k], a.chance = 45;
    r.title = e.title + ": " + Entry::kNames[stage];
    r.advice.goal = "Have the crosshair on each head before the angle opens";
    return r;
}

float angleScore(bool opened, std::string_view aimed, float height, float side) {
    if (!opened || aimed == "skipped") return 0;
    const float off = 28 * std::max(0.f, std::fabs(height) - .3f) + 7 * std::max(0.f, std::fabs(side) - 1);
    return std::clamp(100 - off, 0.f, 100.f) * (aimed == "before" ? 1.f : .5f);
}

int stageAt(const Entry& e, int level) {
    int stage = level < 4 ? 0 : level < 7 ? 1 : 2;
    while (stage > 0 && e.files[size_t(stage)].empty()) stage--;
    while (stage < Entry::kStages - 1 && e.files[size_t(stage)].empty()) stage++;
    return stage;
}

Grade gradeAt(int level) {
    static constexpr Grade kAt[]{Grade::Learn, Grade::Learn, Grade::Fade, Grade::Test, Grade::Learn, Grade::Fade, Grade::Test, Grade::Learn, Grade::Fade, Grade::Test, Grade::Test};
    return kAt[size_t(std::clamp(level, 0, PreaimLevel::kTop))];
}

std::vector<PreaimRound> preaimRounds(const History& all) {
    std::vector<PreaimRound> r;
    // the angles of a round are written before it
    std::map<std::string, PreaimRound> open;
    for (const History::Line& l : all.lines()) {
        if (!all.is(l, "mode", "route") || all.number(l, "retry", 0) > 0 || all.number(l, "game_speed", 100) < 100) continue;
        const std::string key = all.word(l, "run") + "/" + all.word(l, "source") + "/" + std::to_string(int(all.number(l, "round", 0)));
        PreaimRound& q = open[key];
        if (all.is(l, "kind", "angle")) {
            const bool opened = all.has(l, "height_deg");
            q.score += angleScore(opened, all.word(l, "aimed"), all.number(l, "height_deg", 0), all.number(l, "side_deg", 0));
            q.angles++;
            if (opened) q.heights.push_back(all.number(l, "height_deg", 0));
        } else if (all.is(l, "kind", "round")) {
            q.source = all.word(l, "source");
            if (q.angles) q.score /= float(q.angles);
            r.push_back(std::move(q));
            open.erase(key);
        }
    }
    return r;
}

PreaimLevel preaimLevel(const Entry& e, const std::vector<PreaimRound>& rounds) {
    PreaimLevel p;
    std::deque<float> heights;
    for (const PreaimRound& r : rounds) {
        int stage = -1;
        for (int k = 0; k < Entry::kStages; k++)
            if (!e.files[size_t(k)].empty() && e.source(k) == r.source) stage = k;
        if (stage < 0) continue;
        p.times++;
        p.last = r.score;
        p.best = std::max(p.best, r.score);
        for (const float h : r.heights) {
            heights.push_back(h);
            if (heights.size() > 40) heights.pop_front();
        }
        // only what is asked for at this level, or harder, goes up
        if (p.level >= PreaimLevel::kTop || stage < stageAt(e, p.level) || r.angles < 3) continue;
        p.inARow = r.score >= PreaimLevel::needs(p.level) ? p.inARow + 1 : 0;
        if (p.inARow >= 2) p.level++, p.inARow = 0;
    }
    if (!heights.empty()) {
        std::vector<float> h(heights.begin(), heights.end());
        std::nth_element(h.begin(), h.begin() + std::ptrdiff_t(h.size() / 2), h.end());
        p.heightDeg = h[h.size() / 2];
    }
    return p;
}

float mapLevel(const std::vector<PreaimLevel>& entries) {
    if (entries.empty()) return 0;
    float sum = 0;
    for (const PreaimLevel& e : entries) sum += float(e.level);
    return sum / float(entries.size());
}

}
