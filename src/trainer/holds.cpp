#include "trainer/holds.h"
#include "trainer/rest.h"
#include <algorithm>
#include <set>

namespace trainer {

const Hold* Holds::find(const std::string& id) const {
    const auto i = std::find_if(all.begin(), all.end(), [&](const Hold& h) { return h.id == id; });
    return i == all.end() ? nullptr : &*i;
}

std::string Holds::freshId() const {
    for (int k = int(all.size()) + 1;; k++)
        if (const std::string id = "h" + std::to_string(k); !find(id)) return id;
}

bool readHolds(Holds& holds, std::string_view text, std::string& error) {
    Holds r;
    bool first = true, ended = false;
    int end = -1;
    std::set<std::string> ids;
    error.clear();
    eachLine(text, [&](int n, std::string_view line) {
        if (std::exchange(first, false)) {
            error = wrongHeader(line, "holds");
            return error.empty();
        }
        const auto wrong = [&](const std::string& why) { return error = "Line " + std::to_string(n) + ": " + why, false; };
        Words w(line);
        const std::string what = w.word();
        Hold* h = r.all.empty() ? nullptr : &r.all.back();
        if (what == "map") r.map = w.rest();
        else if (what == "hold") {
            r.all.emplace_back();
            r.all.back().id = w.word();
            if (!isId(r.all.back().id)) return wrong("the id of a place is letters and digits");
            if (!ids.insert(r.all.back().id).second) return wrong("two places have the same id");
        } else if (what == "end") {
            end = w.number<int>();
            ended = true;
            return false;
        } else if (!h || h->advice.read(what, w)) return true;
        else if (what == "title") h->title = w.rest();
        else if (what == "side") h->side = w.word() == "attack" ? "attack" : "defense";
        else if (what == "site") h->site = w.rest();
        else if (what == "source") h->source = w.rest();
        else if (what == "why") h->why = w.rest();
        else if (what == "stand") {
            h->stand = w.place();
            h->yaw = w.number<float>();
            h->pitch = w.number<float>();
        } else if (what == "crouched") h->crouched = w.flag();
        else if (what == "gun") h->sniper = w.word() == "Operator";
        else if (what == "watch") {
            if (const Vec3 v = w.place(); h->watch.size() < 5) h->watch.push_back(v);
        } else if (what == "leave") h->leave = w.place();
        else if (what == "dash") h->dash = w.flag();
        else if (what == "used") h->used = {w.number<int>(), w.number<int>(), w.number<int>()};
        else if (what == "ended") h->ended = {w.number<int>(), w.number<int>(), w.number<int>()};
        else if (what == "mine") h->mine = std::array<int, 3>{w.number<int>(), w.number<int>(), w.number<int>()};
        else return true;
        return w.good() || wrong("\"" + what + "\" has a value missing or that is not a number");
    });
    if (first) error = "The file is empty.";
    if (error.empty() && !ended) error = "The line \"end\" is missing: the file is not whole.";
    if (error.empty() && end != int(r.all.size())) error = "It says it has " + std::to_string(end) + " places, and has " + std::to_string(r.all.size()) + ".";
    if (error.empty() && r.map.empty()) error = "It does not say its map.";
    if (!error.empty()) return false;
    holds = std::move(r);
    return true;
}

bool loadHolds(Holds& holds, const std::filesystem::path& file, std::string& error) {
    std::string text;
    if (!readWholeFile(file, text)) return error = "The file could not be opened.", false;
    return readHolds(holds, text, error);
}

std::string holdsText(const Holds& holds) {
    std::string t = "holds 1\nmap " + holds.map + '\n';
    const auto add = [&](const char* name, const std::string& v) { t += std::string(name) + ' ' + v + '\n'; };
    const auto three = [](const std::array<int, 3>& v) { return std::to_string(v[0]) + ' ' + std::to_string(v[1]) + ' ' + std::to_string(v[2]); };
    for (const Hold& h : holds.all) {
        add("hold", h.id);
        if (!h.title.empty()) add("title", h.title);
        add("side", h.side);
        if (!h.site.empty()) add("site", h.site);
        add("source", h.source);
        add("stand", written(h.stand) + ' ' + written(h.yaw, 2) + ' ' + written(h.pitch, 2));
        add("crouched", h.crouched ? "1" : "0");
        add("gun", h.sniper ? "Operator" : "any");
        for (const Vec3& v : h.watch) add("watch", written(v));
        if (h.leave) add("leave", written(*h.leave));
        add("dash", h.dash ? "1" : "0");
        add("used", three(h.used));
        add("ended", three(h.ended));
        if (h.mine) add("mine", three(*h.mine));
        if (!h.why.empty()) add("why", h.why);
        t += h.advice.lines();
    }
    return t + "end " + std::to_string(holds.all.size()) + '\n';
}

HoldFacts factsOf(const Hold& h, const World& world, const Ways* ways, const std::vector<Vec3>& attackers) {
    HoldFacts f;
    const Exposure e = exposure(world, h.stand, attackers);
    f.seenFrom = e.seen;
    f.angles = e.angles;
    const auto open = [&](const Vec3& feet) {
        return std::any_of(f.seenFrom.begin(), f.seenFrom.end(), [&](size_t k) { return inSight(world, attackers[k] + Vec3{0, 0, 175}, feet); });
    };
    // a second of running, by the floor of the map
    if (f.seenFrom.empty()) f.quickOut = true;
    else if (ways && !ways->empty()) {
        constexpr float kSecond = 520;
        const int here = ways->nearest(h.stand);
        std::vector<std::pair<int, float>> line{{here, 0.f}};
        std::set<int> seen{here};
        for (size_t i = 0; here >= 0 && i < line.size() && line.size() < 400 && !f.quickOut; i++) {
            const auto [at, walked] = line[i];
            for (const int to : ways->around(at)) {
                const float far_ = walked + flatDistance(ways->at(at), ways->at(to));
                if (far_ > kSecond || !seen.insert(to).second) continue;
                if (!open(ways->at(to))) {
                    f.quickOut = true;
                    f.out = ways->at(to);
                    break;
                }
                line.push_back({to, far_});
            }
        }
    }
    static const JettPlan jett;
    Player p;
    p.pos = h.stand + Vec3{0, 0, 1};
    p.onGround = true;
    if (!f.seenFrom.empty())
        for (int k = 0; k < 8 && !f.dashOut; k++) {
            Command c;
            c.yaw = h.yaw * kDegree + float(k) * .7853982f;
            c.forward = 1;
            const DashPlan d = jett.dash(world, p, c, {});
            if (d.falls || d.length < 300 || open(d.land)) continue;
            f.dashOut = true;
            if (!f.out) f.out = d.land;
        }
    f.note = 3 - std::fabs(float(f.angles) - 1.2f) * 1.1f + (f.quickOut ? 1.5f : 0) + (f.dashOut ? 1 : 0) + std::min(2.f, float(h.used[1]) * .4f) + (h.dash ? .5f : 0);
    // nobody can come into view at all: there is nothing to do there
    if (f.seenFrom.empty()) f.note = -5;
    return f;
}

Holds holdsFrom(const std::vector<DrillPlan>& plans, const World& world, const Ways* ways, const Areas& areas, const KnownPlaces& places, size_t each) {
    Holds r;
    struct Found { Hold hold; float note = 0; };
    std::map<std::string, std::vector<Found>> bySite;
    for (const DrillPlan& p : plans) {
        // who attacks meets defenders. After a plant, who comes to take it back meets attackers
        const bool after = p.defense && p.spike;
        if (p.defense && !p.spike) continue;
        if (!p.defense && p.spike) continue;  // there they come back to the site, and hold nothing
        for (const DrillSpot& s : p.spots) {
            Hold h;
            h.side = after ? "attack" : "defense";
            h.site = p.site;
            h.source = "pro";
            h.stand = s.looksFrom();
            h.yaw = s.yaw / kDegree;
            h.crouched = s.crouched;
            h.sniper = s.gun == 17;
            auto& all = bySite[h.side + h.site];
            if (std::any_of(all.begin(), all.end(), [&](const Found& q) { return flatDistance(q.hold.stand, h.stand) < 250 && std::fabs(q.hold.stand.z - h.stand.z) < 150; })) continue;
            const auto feet = rest(world, h.stand, 40, 120);
            if (!feet) continue;
            h.stand = *feet;
            const auto& who = after ? places.defenders : places.attackers;
            const HoldFacts f = factsOf(h, world, ways, who);
            if (f.note < 0) continue;
            // the nearest ones of each way to look
            std::vector<size_t> seen = f.seenFrom;
            std::sort(seen.begin(), seen.end(), [&](size_t a, size_t b) { return flatDistance(who[a], h.stand) < flatDistance(who[b], h.stand); });
            for (const size_t k : seen) {
                const float yaw = yawTo(h.stand, who[k]);
                if (h.watch.size() < 5 && std::none_of(h.watch.begin(), h.watch.end(), [&](const Vec3& v) { return std::fabs(std::remainder(yawTo(h.stand, v) - yaw, 6.2831853f)) < 14 * kDegree; })) h.watch.push_back(who[k]);
            }
            h.leave = f.out;
            h.dash = f.dashOut && !f.quickOut;
            all.push_back({std::move(h), f.note});
        }
    }
    for (auto& [key, all] : bySite) {
        std::stable_sort(all.begin(), all.end(), [](const Found& a, const Found& b) { return a.note > b.note; });
        std::vector<Hold> chosen;
        for (const Found& f : all) {
            if (chosen.size() >= each || r.all.size() >= Holds::kMost) break;
            if (std::any_of(chosen.begin(), chosen.end(), [&](const Hold& q) { return flatDistance(q.stand, f.hold.stand) < 450; })) continue;
            Hold h = f.hold;
            h.id = "p" + std::to_string(r.all.size() + 1);
            const std::string name = areas.nameAt(h.stand);
            h.title = name.empty() ? (h.site.empty() ? "Place " : h.site + " ") + std::to_string(chosen.size() + 1) : name + (std::any_of(chosen.begin(), chosen.end(), [&](const Hold& q) { return q.title == name; }) ? ", " + std::to_string(chosen.size() + 1) : "");
            h.why = std::string("Professionals stand here. ") + (h.watch.size() == 1 ? "Only one way can see you" : std::to_string(h.watch.size()) + " ways can see you") + (h.leave ? h.dash ? ", and a dash takes you out of it." : ", and you are out of sight within a second." : ", and there is no quick way out.");
            chosen.push_back(h);
            r.all.push_back(std::move(h));
        }
    }
    return r;
}

}
