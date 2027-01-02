#include "trainer/match_file.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <unordered_map>

namespace trainer {

namespace {
    constexpr std::array<const char*, kThings> kNames{"Classic", "Shorty", "Frenzy", "Ghost", "Bandit", "Sheriff", "Stinger", "Spectre", "Bucky", "Judge", "Bulldog",
        "Guardian", "Phantom", "Vandal", "Warden", "Marshal", "Outlaw", "Operator", "Ares", "Odin", "Knife", "Ability", "Spike", "Fall", "-"};

    // The words of a line, one after the other.
    class MatchWords {
    public:
        explicit MatchWords(std::string_view line) : left_(line) {}
        std::string_view next() {
            while (!left_.empty() && left_.front() == ' ') left_.remove_prefix(1);
            const size_t end = std::min(left_.find(' '), left_.size());
            const std::string_view w = left_.substr(0, end);
            left_.remove_prefix(end);
            if (w.empty()) missing_ = true;
            return w;
        }
        std::string rest() {
            while (!left_.empty() && left_.front() == ' ') left_.remove_prefix(1);
            return std::string(std::exchange(left_, {}));
        }
        template <class T> T number() {
            const std::string_view w = next();
            T v{};
            const auto [at, e] = std::from_chars(w.data(), w.data() + w.size(), v);
            if (e != std::errc() || at != w.data() + w.size()) bad_ = true;
            if constexpr (std::is_floating_point_v<T>) bad_ |= !std::isfinite(v);
            return v;
        }
        // "-" is what the replay does not say
        float orElse(float otherwise, bool* known = nullptr) {
            MatchWords ahead = *this;
            if (ahead.next() == "-") {
                *this = ahead;
                if (known) *known = false;
                return otherwise;
            }
            if (known) *known = true;
            return number<float>();
        }
        bool good() const { return !bad_ && !missing_; }
    private:
        std::string_view left_;
        bool bad_ = false, missing_ = false;
    };

}

bool readWholeFile(const std::filesystem::path& file, std::string& text) {
    std::ifstream f(file, std::ios::binary);
    if (!f) return false;
    f.seekg(0, std::ios::end);
    const auto size = f.tellg();
    if (size < 0) return false;
    text.resize(size_t(size));
    f.seekg(0);
    f.read(text.data(), std::streamsize(text.size()));
    return bool(f);
}

namespace {
    template <class Each> void lines(std::string_view text, Each each) {
        if (text.starts_with("\xef\xbb\xbf")) text.remove_prefix(3);
        for (int n = 1; !text.empty(); n++) {
            const size_t end = std::min(text.find('\n'), text.size());
            std::string_view l = text.substr(0, end);
            if (!l.empty() && l.back() == '\r') l.remove_suffix(1);
            text.remove_prefix(std::min(end + 1, text.size()));
            if (!each(n, l)) return;
        }
    }

    // The middle of the body comes down at the same pace with the feet still on the floor, and a jump is the same: what is left under it is
    // what says where the feet are.
    void stand(std::vector<Sample>& track) {
        constexpr float kPace = (kStandingHeight - kCrouchedHeight) / (kCrouchTime * 1000);
        for (size_t i = 0; i < track.size(); i++) {
            Sample& s = track[i];
            const float wanted = s.flags & Crouched ? kCrouchedHeight : kStandingHeight;
            if (i == 0 || (s.flags & Leapt)) s.height = wanted;
            else {
                const float before = track[i - 1].height, most = kPace * float(s.ms - track[i - 1].ms);
                // the flag of this sample counts from it on: what moved until here was still what the one before asked for
                const float aim = track[i - 1].flags & Crouched ? kCrouchedHeight : kStandingHeight;
                s.height = before + std::clamp(aim - before, -most, most);
            }
        }
        constexpr float kShare = (kStandingMiddle - kCrouchedMiddle) / (kStandingHeight - kCrouchedHeight);
        for (Sample& s : track) s.feet.z -= kCrouchedMiddle + (s.height - kCrouchedHeight) * kShare;
    }

    template <class T> void inOrder(std::vector<T>& v) {
        std::stable_sort(v.begin(), v.end(), [](const T& a, const T& b) { return a.ms < b.ms; });
    }
}

const char* thingName(int thing) { return thing >= 0 && thing < kThings ? kNames[size_t(thing)] : ""; }

int thingOf(std::string_view name) {
    const auto i = std::find(kNames.begin(), kNames.end(), name);
    return i == kNames.end() ? int(kAbilityThing) : int(i - kNames.begin());
}

namespace { constexpr std::array<const char*, Object::kKinds> kKindNames{"smoke", "flash", "molly", "slow", "recon", "wall", "trap", "heal", "other"}; }

const char* kindName(Object::Kind kind) { return kKindNames[size_t(kind)]; }

Vec3 Object::place(double ms) const {
    if (path.empty() || ms <= path.front().ms) return path.empty() ? at : path.front().at;
    const auto next = std::upper_bound(path.begin(), path.end(), ms, [](double t, const Waypoint& w) { return t < w.ms; });
    if (next == path.end()) {
        // the last part of the way is not always there: it gets to its place when it starts to work
        const Waypoint& last = path.back();
        if (last.ms >= from || ms >= from) return last.ms > from ? last.at : at;
        return last.at + (at - last.at) * float((ms - last.ms) / std::max(1, from - last.ms));
    }
    const Waypoint &a = *(next - 1), &b = *next;
    return a.at + (b.at - a.at) * float((ms - a.ms) / std::max(1, b.ms - a.ms));
}

int Match::me() const {
    for (int k = 0; k < kSeats; k++)
        if (fighters[size_t(k)].me) return k;
    return kNobody;
}

bool readMatch(Match& match, std::string_view text, std::string& error, std::vector<std::string>* every) {
    Match m;
    Round* r = nullptr;
    std::vector<Sample>* track = nullptr;
    std::array<bool, kSeats> named{};
    std::unordered_map<int, size_t> ids;  // of the things of the round
    long long ended = -1;
    error.clear();
    const auto fail = [&](int line, const std::string& why) {
        const std::string what = "Line " + std::to_string(line) + ": " + why;
        if (!every || line == 1) return error = what, false;
        constexpr size_t kMost = 300;
        if (every->size() < kMost) every->push_back(what);
        return true;  // and goes on with the next line
    };
    lines(text, [&](int n, std::string_view l) {
        if (n == 1) {
            if (l == "match 1") return true;
            if (l.starts_with("match ")) return fail(n, "this match was written for a newer version of the trainer");
            return fail(n, "this is not a match file");
        }
        if (l.empty() || l.front() == '#') return true;
        if (ended >= 0) return fail(n, "there is something after the end");
        MatchWords w(l);
        if (l.front() == '-' || (l.front() >= '0' && l.front() <= '9')) {
            if (!track) return fail(n, "a position that belongs to nobody");
            Sample s;
            s.ms = w.number<int>();
            s.feet = {w.number<float>(), w.number<float>(), w.number<float>()};
            s.yaw = w.number<float>();
            s.pitch = w.number<float>();
            s.flags = static_cast<unsigned char>(w.number<int>());
            if (!w.good()) return fail(n, "a position with something missing");
            if (!track->empty() && s.ms <= track->back().ms) return fail(n, "the positions are not in order of time");
            track->push_back(s);
            m.samples++;
            return true;
        }
        const std::string_view what = w.next();
        bool seated = true;
        const auto seat = [&](bool orNobody = false) {
            const int k = w.number<int>();
            if (k == 0 && orNobody) return kNobody;
            if (k < 1 || k > kSeats) seated = false;
            return std::clamp(k - 1, 0, kSeats - 1);
        };
        if (what == "id") m.id = w.next();
        else if (what == "map") m.map = w.next();
        else if (what == "mode") m.mode = w.next();
        else if (what == "date") m.date = w.next();
        else if (what == "player") {
            const int k = seat();
            Fighter& f = m.fighters[size_t(k)];
            f.team = w.number<int>();
            f.agent = w.next();
            f.me = w.number<int>() == 1;
            f.label = w.rest();
            if (f.label.empty()) f.label = f.agent;
            if (f.team != 1 && f.team != 2) return fail(n, "a team that is not 1 or 2");
            named[size_t(k)] = true;
        } else if (what == "round") {
            m.rounds.emplace_back();
            ids.clear();
            r = &m.rounds.back();
            track = nullptr;
            r->number = w.number<int>();
            r->attackers = w.number<int>();
            r->length = w.number<int>();
            if (w.good() && r->number != int(m.rounds.size())) return fail(n, "the rounds are not in order");
            if (r->attackers != 1 && r->attackers != 2) return fail(n, "a team that is not 1 or 2");
        } else if (what == "end") ended = w.number<long long>();
        else if (!r) {
            static constexpr std::string_view kOfRounds[]{"score", "track", "won", "weapon", "life", "shot", "hit", "kill", "plant", "cast", "object", "path", "situation"};
            if (std::find(std::begin(kOfRounds), std::end(kOfRounds), what) != std::end(kOfRounds)) return fail(n, "something of a round before the first round");
            return true;  // a line of a later version
        } else if (what == "score") r->before = {w.number<int>(), w.number<int>()};
        else if (what == "won") {
            r->winner = w.number<int>();
            r->how = w.next();
        } else if (what == "track") {
            track = &r->tracks[size_t(seat())];
            if (!track->empty()) return fail(n, "the same player twice in a round");
        } else if (what == "weapon") r->held.push_back({w.number<int>(), seat(), thingOf(w.next())});
        else if (what == "life") r->health.push_back({w.number<int>(), seat(), w.number<float>(), w.number<float>()});
        else if (what == "shot") {
            Shot s{w.number<int>(), seat(), thingOf(w.next())};
            bool side = false, up = false;
            s.yaw = w.orElse(0, &side);
            s.pitch = w.orElse(0, &up);
            s.known = side && up;
            r->shots.push_back(s);
        } else if (what == "hit") {
            Blow b{w.number<int>(), seat(true), seat(), thingOf(w.next())};
            const std::string_view where = w.next();
            b.region = where == "head" ? 1 : where == "leg" ? 2 : 0;
            b.damage = w.number<float>();
            b.wall = w.number<int>() == 1;
            r->blows.push_back(b);
        } else if (what == "kill") {
            Death d{w.number<int>(), seat(true), seat(), thingOf(w.next())};
            d.head = w.number<int>() == 1;
            d.wall = w.number<int>() == 1;
            r->deaths.push_back(d);
        } else if (what == "revive") r->revives.push_back({w.number<int>(), seat()});
        else if (what == "carry") r->carries.push_back({w.number<int>(), seat(true)});
        else if (what == "plantstart") r->plantings.push_back({w.number<int>(), seat()});
        else if (what == "plant") {
            r->plant.ms = w.number<int>();
            r->plant.who = seat();
            r->plant.at = {w.number<float>(), w.number<float>(), w.number<float>()};
            r->plant.yaw = w.orElse(0);
            r->plant.site = w.next();
            r->planted = true;
        } else if (what == "defusestart" || what == "defusestop" || what == "defused")
            r->defuses.push_back({w.number<int>(), seat(), what == "defusestart" ? Defuse::Starts : what == "defusestop" ? Defuse::Stops : Defuse::Done});
        else if (what == "exploded") r->exploded = w.number<int>();
        else if (what == "cast") {
            Cast c{w.number<int>(), seat()};
            const std::string_view key = w.next();
            if (key != "C" && key != "Q" && key != "E" && key != "X") return fail(n, "an ability with a key that is not C, Q, E or X");
            c.key = key.front();
            c.name = w.rest();
            r->casts.push_back(std::move(c));
        } else if (what == "object") {
            Object o;
            o.id = w.number<int>(), o.from = w.number<int>(), o.until = w.number<int>(), o.who = seat();
            const auto kind = std::find(kKindNames.begin(), kKindNames.end(), w.next());
            o.kind = kind == kKindNames.end() ? Object::Other : Object::Kind(kind - kKindNames.begin());
            o.radius = std::max(0.f, w.orElse(0));
            o.at = {w.number<float>(), w.number<float>(), w.number<float>()};
            o.name = w.rest();
            if (w.good() && !ids.emplace(o.id, r->objects.size()).second) return fail(n, "two things with the same number in a round");
            r->objects.push_back(std::move(o));
        } else if (what == "path") {
            const int id = w.number<int>();
            const Waypoint q{w.number<int>(), {w.number<float>(), w.number<float>(), w.number<float>()}};
            if (const auto i = ids.find(id); i != ids.end()) r->objects[i->second].path.push_back(q);
            else if (w.good()) return fail(n, "a place of something that is not there");
        } else if (what == "situation") {
            Situation q;
            q.id = w.next();
            q.from = w.number<int>(), q.until = w.number<int>(), q.who = seat();
            q.mine = w.next() == "me";
            q.title = w.rest();
            r->situations.push_back(std::move(q));
        }
        // anything else is of a later version
        if (!seated) return fail(n, "a player that is not from 1 to 10");
        if (!w.good()) return fail(n, "\"" + std::string(what) + "\" with something missing");
        return true;
    });
    if (!error.empty()) return false;
    if (every && !every->empty()) return error = every->front(), false;
    if (ended < 0) return error = "The file is not whole: its last line is missing.", false;
    if (size_t(ended) != m.samples)
        return error = "The file is not whole: it has " + std::to_string(m.samples) + " positions and should have " + std::to_string(ended) + ".", false;
    if (m.map.empty() || m.rounds.empty()) return error = "The file has no map or no rounds.", false;
    if (std::find(named.begin(), named.end(), false) != named.end()) return error = "The file does not say who all ten players are.", false;
    if (m.map.find_first_of("/\\:.") != m.map.npos) return error = "The name of the map is not right.", false;  // it becomes the name of a file
    for (Round& q : m.rounds) {
        for (auto& t : q.tracks) stand(t);
        inOrder(q.shots), inOrder(q.blows), inOrder(q.deaths), inOrder(q.revives), inOrder(q.carries), inOrder(q.plantings), inOrder(q.held), inOrder(q.health), inOrder(q.defuses), inOrder(q.casts);
        for (Object& o : q.objects) inOrder(o.path);
        std::stable_sort(q.objects.begin(), q.objects.end(), [](const Object& a, const Object& b) { return a.begins() < b.begins(); });
    }
    match = std::move(m);
    return true;
}

bool loadMatch(Match& match, const std::filesystem::path& file, std::string& error) {
    std::string text;
    if (!readWholeFile(file, text)) return error = "The file could not be opened.", false;
    return readMatch(match, text, error);
}

MatchHead headOf(std::string_view text) {
    MatchHead h;
    lines(text, [&](int n, std::string_view l) {
        if (n == 1) {
            if (l == "match 1") return true;
            h.error = l.starts_with("match ") ? "written for a newer version of the trainer" : "not a match file";
            return false;
        }
        // almost all of the file is positions
        if (l.empty() || l.front() == '-' || (l.front() >= '0' && l.front() <= '9')) return true;
        MatchWords w(l);
        const std::string_view what = w.next();
        if (what == "id") h.id = w.next();
        else if (what == "map") h.map = w.next();
        else if (what == "mode") h.mode = w.next();
        else if (what == "date") h.date = w.next();
        else if (what == "player") {
            w.next(), w.next();
            const std::string agent(w.next());
            if (w.next() == "1") h.agent = agent;
        } else if (what == "round") h.rounds++;
        else if (what == "won") {
            if (const int team = w.number<int>(); team == 1 || team == 2) h.score[size_t(team - 1)]++;
        } else if (what == "end") h.whole = true;
        return true;
    });
    if (h.error.empty() && !h.whole) h.error = "not whole: its last line is missing";
    if (h.map.find_first_of("/\\:.") != h.map.npos || h.map.empty()) {
        if (h.error.empty()) h.error = "without a map";
        h.map.clear();
    }
    return h;
}

std::string matchText(const Match& m) {
    std::string t = "match 1\nid " + m.id + "\nmap " + m.map + "\nmode " + m.mode + "\ndate " + m.date + '\n';
    char b[160];
    const auto add = [&](const char* how, auto... v) {
        std::snprintf(b, sizeof b, how, v...);
        t += b;
    };
    for (size_t k = 0; k < m.fighters.size(); k++) {
        const Fighter& f = m.fighters[k];
        t += "player " + std::to_string(k + 1) + ' ' + std::to_string(f.team) + ' ' + f.agent + (f.me ? " 1 " : " 0 ") + f.label + '\n';
    }
    size_t samples = 0;
    for (const Round& r : m.rounds) {
        add("round %d %d %d\nscore %d %d\n", r.number, r.attackers, r.length, r.before[0], r.before[1]);
        for (const Held& h : r.held) add("weapon %d %d %s\n", h.ms, h.who + 1, thingName(h.thing));
        for (const Health& h : r.health) add("life %d %d %.0f %.0f\n", h.ms, h.who + 1, double(h.health), double(h.armour));
        for (size_t k = 0; k < r.tracks.size(); k++) {
            if (r.tracks[k].empty()) continue;
            add("track %d\n", int(k) + 1);
            // whoever reads it works out the height of the body from the flags, and takes the feet from there
            std::vector<Sample> as = r.tracks[k];
            for (Sample& s : as) s.feet.z = 0;
            stand(as);
            for (size_t i = 0; i < as.size(); i++, samples++) {
                const Sample& s = r.tracks[k][i];
                add("%d %.1f %.1f %.1f %.2f %.2f %d\n", s.ms, double(s.feet.x), double(s.feet.y), double(s.feet.z - as[i].feet.z), double(s.yaw), double(s.pitch), int(s.flags));
            }
        }
        for (const Shot& s : r.shots) {
            if (s.known) add("shot %d %d %s %.2f %.2f\n", s.ms, s.who + 1, thingName(s.thing), double(s.yaw), double(s.pitch));
            else add("shot %d %d %s - -\n", s.ms, s.who + 1, thingName(s.thing));
        }
        static constexpr const char* kWhere[]{"body", "head", "leg"};
        for (const Blow& h : r.blows) add("hit %d %d %d %s %s %.0f %d\n", h.ms, h.from + 1, h.to + 1, thingName(h.thing), kWhere[std::clamp(h.region, 0, 2)], double(h.damage), int(h.wall));
        for (const Death& d : r.deaths) add("kill %d %d %d %s %d %d\n", d.ms, d.killer + 1, d.victim + 1, thingName(d.thing), int(d.head), int(d.wall));
        for (const trainer::Mark& k : r.revives) add("revive %d %d\n", k.ms, k.who + 1);
        for (const trainer::Mark& k : r.carries) add("carry %d %d\n", k.ms, k.who + 1);
        for (const trainer::Mark& k : r.plantings) add("plantstart %d %d\n", k.ms, k.who + 1);
        if (r.planted) add("plant %d %d %.1f %.1f %.1f %.2f %s\n", r.plant.ms, r.plant.who + 1, double(r.plant.at.x), double(r.plant.at.y), double(r.plant.at.z), double(r.plant.yaw), r.plant.site.c_str());
        for (const Defuse& d : r.defuses) add("%s %d %d\n", d.what == Defuse::Starts ? "defusestart" : d.what == Defuse::Stops ? "defusestop" : "defused", d.ms, d.who + 1);
        if (r.exploded >= 0) add("exploded %d\n", r.exploded);
        for (const Cast& c : r.casts) add("cast %d %d %c ", c.ms, c.who + 1, c.key), t += c.name + '\n';
        for (const Object& o : r.objects) {
            add("object %d %d %d %d %s ", o.id, o.from, o.until, o.who + 1, kindName(o.kind));
            o.radius > 0 ? add("%.0f", double(o.radius)) : void(t += '-');
            add(" %.1f %.1f %.1f ", double(o.at.x), double(o.at.y), double(o.at.z)), t += o.name + '\n';
            for (const Waypoint& q : o.path) add("path %d %d %.1f %.1f %.1f\n", o.id, q.ms, double(q.at.x), double(q.at.y), double(q.at.z));
        }
        for (const Situation& q : r.situations)
            if (!q.mine) t += "situation " + q.id + ' ' + std::to_string(q.from) + ' ' + std::to_string(q.until) + ' ' + std::to_string(q.who + 1) + " sightline " + q.title + '\n';
        if (r.winner) t += "won " + std::to_string(r.winner) + ' ' + (r.how.empty() ? "elimination" : r.how) + '\n';
    }
    return t + "end " + std::to_string(samples) + '\n';
}

std::string Marks::nextId() const {
    int most = 0;
    for (const One& o : all)
        if (o.what.id.size() > 1 && o.what.id.front() == 'M') most = std::max(most, std::atoi(o.what.id.c_str() + 1));
    return "M" + std::to_string(most + 1);
}

bool readMarks(Marks& marks, std::string_view text, std::string& error) {
    Marks m;
    error.clear();
    lines(text, [&](int n, std::string_view l) {
        const auto fail = [&](const char* why) { return error = "Line " + std::to_string(n) + ": " + why, false; };
        if (n == 1) return l == "marks 1" || fail("this is not a file of marks");
        if (l.empty() || l.front() == '#') return true;
        MatchWords w(l);
        const std::string_view what = w.next();
        if (what == "match") m.match = w.next();
        else if (what == "mark") {
            Marks::One o;
            o.round = w.number<int>();
            o.what.id = w.next();
            o.what.from = w.number<int>(), o.what.until = w.number<int>(), o.what.who = w.number<int>() - 1;
            o.what.mine = w.next() == "me";
            o.what.title = w.rest();
            if (!w.good() || o.what.who < 0 || o.what.who >= kSeats) return fail("a mark with something missing");
            m.all.push_back(std::move(o));
        }
        return true;
    });
    if (!error.empty()) return false;
    marks = std::move(m);
    return true;
}

std::string marksText(const Marks& m) {
    std::string t = "marks 1\nmatch " + m.match + '\n';
    for (const Marks::One& o : m.all)
        t += "mark " + std::to_string(o.round) + ' ' + o.what.id + ' ' + std::to_string(o.what.from) + ' ' + std::to_string(o.what.until) + ' '
            + std::to_string(o.what.who + 1) + " me " + o.what.title + '\n';
    return t;
}

void addMarks(Match& m, const Marks& marks) {
    for (Round& r : m.rounds) std::erase_if(r.situations, [](const Situation& q) { return q.mine; });
    if (marks.match != m.id) return;
    for (const Marks::One& o : marks.all)
        if (o.round >= 1 && size_t(o.round) <= m.rounds.size()) m.rounds[size_t(o.round) - 1].situations.push_back(o.what);
}

MatchHead matchHead(const std::filesystem::path& file) {
    std::string text;
    if (readWholeFile(file, text)) return headOf(text);
    MatchHead h;
    h.error = "could not be opened";
    return h;
}

}
