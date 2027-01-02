#include "trainer/spots.h"
#include <algorithm>
#include <set>

namespace trainer {

const Spot* Spots::find(const std::string& id) const {
    const auto at = std::find_if(all.begin(), all.end(), [&](const Spot& s) { return s.id == id; });
    return at == all.end() ? nullptr : &*at;
}

std::string Spots::freshId() const {
    for (int n = int(all.size()) + 1;; n++)
        if (const std::string id = "s" + std::to_string(n); !find(id)) return id;
}

bool readSpots(Spots& spots, std::string_view text, std::string& error) {
    Spots r;
    bool first = true, ended = false;
    int end = -1;
    std::set<std::string> ids;
    error.clear();
    eachLine(text, [&](int n, std::string_view line) {
        if (std::exchange(first, false)) {
            error = wrongHeader(line, "spots");
            return error.empty();
        }
        Words w(line);
        const std::string_view what = w.next();
        Spot* s = r.all.empty() ? nullptr : &r.all.back();
        const auto isOf = [&](std::string_view name) { return what == name; };
        if (isOf("map")) r.map = w.rest();
        else if (isOf("spot")) {
            r.all.emplace_back();
            r.all.back().id = w.word();
            if (!isId(r.all.back().id)) error = wrongAt(n, "the id of a spot is letters and digits");
            else if (!ids.insert(r.all.back().id).second) error = wrongAt(n, "two spots have the same id");
        } else if (isOf("end")) {
            end = w.number<int>();
            ended = true;
            return false;
        } else if (!s || s->advice.read(what, w)) return error.empty();
        else if (isOf("title")) s->title = w.rest();
        else if (isOf("side")) s->side = w.word() == "defense" ? "defense" : "attack";
        else if (isOf("source")) s->source = w.rest();
        else if (isOf("from")) s->from = w.rest();
        else if (isOf("to")) s->to = w.rest();
        else if (isOf("why")) s->why = w.rest();
        else if (isOf("smoke")) {
            if (const Vec3 v = w.place(); s->smokes.size() < 2) s->smokes.push_back(v);
        } else if (isOf("dash")) s->dash = w.place();
        else if (isOf("updraft")) s->updraft = w.number<int>() > 0;
        else if (isOf("stand")) {
            s->stand = w.place();
            s->yaw = w.number<float>();
            s->pitch = w.number<float>();
        } else if (isOf("clear")) {
            if (const Vec3 v = w.place(); s->clear.size() < 5) s->clear.push_back(v);
        } else return true;
        if (error.empty() && !w.good()) error = wrongAt(n, "\"" + std::string(what) + "\" has a value missing or that is not a number");
        return error.empty();
    });
    if (first) error = "The file is empty.";
    if (error.empty() && !ended) error = "The line \"end\" is missing: the file is not whole.";
    if (error.empty() && end != int(r.all.size())) error = "It says it has " + std::to_string(end) + " spots, and has " + std::to_string(r.all.size()) + ".";
    if (error.empty() && r.map.empty()) error = "It does not say its map.";
    if (!error.empty()) return false;
    spots = std::move(r);
    return true;
}

bool loadSpots(Spots& spots, const std::filesystem::path& file, std::string& error) {
    std::string text;
    if (!readWholeFile(file, text)) return error = "The file could not be opened.", false;
    return readSpots(spots, text, error);
}

std::string spotsText(const Spots& spots) {
    std::string t = "spots 1\nmap " + spots.map + '\n';
    const auto add = [&](const std::string& what, const std::string& v) {
        if (!v.empty()) t += what + ' ' + v + '\n';
    };
    for (const Spot& s : spots.all) {
        add("spot", s.id);
        add("title", s.title);
        add("side", s.side);
        add("source", s.source);
        add("from", s.from);
        add("to", s.to);
        add("why", s.why);
        t += s.advice.lines();
        for (const Vec3& v : s.smokes) add("smoke", written(v));
        if (s.dash) add("dash", written(*s.dash));
        t += s.updraft ? "updraft 1\n" : "updraft 0\n";
        if (s.stand) add("stand", written(*s.stand) + ' ' + written(s.yaw, 2) + ' ' + written(s.pitch, 2));
        for (const Vec3& v : s.clear) add("clear", written(v));
    }
    return t + "end " + std::to_string(spots.all.size()) + '\n';
}

}
