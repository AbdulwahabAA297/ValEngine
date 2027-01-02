#include "trainer/areas.h"
#include <algorithm>
#include <cctype>

namespace trainer {

bool Area::holds(const Vec3& p) const {
    const Vec3 d = p - middle;
    const float x = d.x * std::cos(yaw) + d.y * std::sin(yaw), y = d.y * std::cos(yaw) - d.x * std::sin(yaw);
    return std::fabs(x) <= half.x && std::fabs(y) <= half.y && std::fabs(d.z) <= half.z;
}

std::string Area::title() const {
    if (side.empty()) return name;
    if (name.empty()) return side.size() == 1 ? side + " Site" : side;
    return name.starts_with(side + " ") ? name : side + " " + name;
}

bool Areas::read(std::string_view text, std::string& error) {
    std::vector<Area> r;
    bool first = true;
    error.clear();
    eachLine(text, [&](int n, std::string_view line) {
        if (std::exchange(first, false)) {
            error = wrongHeader(line, "areas");
            return error.empty();
        }
        Words w(line);
        if (w.next() != "area") return true;
        Area a;
        a.middle = w.place();
        a.yaw = w.number<float>() * 3.14159265f / 180;
        a.half = w.place();
        a.side = w.word();
        a.name = w.rest();
        if (a.side == "-") a.side.clear();
        // as the enum of the game writes them
        if (a.side == "AttackerSide" || a.side == "Attacker") a.side = "Attackers";
        if (a.side == "DefenderSide" || a.side == "Defender") a.side = "Defenders";
        if (!w.good()) return error = wrongAt(n, "a place with something missing"), false;
        r.push_back(std::move(a));
        return true;
    });
    if (!error.empty()) return false;
    all_ = std::move(r);
    return true;
}

bool Areas::load(const std::filesystem::path& file) {
    std::string text, error;
    return readWholeFile(file, text) && read(text, error);
}

const Area* Areas::at(const Vec3& feet) const {
    const Vec3 p = feet + Vec3{0, 0, 90};
    const Area* best = nullptr;
    float least = 1e30f;
    for (const Area& a : all_)
        if (const float size = a.half.x * a.half.y * a.half.z; size < least && a.holds(p)) best = &a, least = size;
    return best;
}

std::string Areas::nameAt(const Vec3& feet) const {
    const Area* a = at(feet);
    return a ? a->title() : std::string();
}

std::vector<const Area*> Areas::called(const std::string& name) const {
    const auto words = [](const std::string& s) {
        std::vector<std::string> r(1);
        for (const char c : s) {
            if (std::isalnum(static_cast<unsigned char>(c))) r.back() += char(std::tolower(static_cast<unsigned char>(c)));
            else if (!r.back().empty()) r.emplace_back();
        }
        if (r.back().empty()) r.pop_back();
        std::sort(r.begin(), r.end());
        return r;
    };
    std::vector<const Area*> r;
    const auto wanted = words(name);
    for (const Area& a : all_)
        if (words(a.title()) == wanted) r.push_back(&a);
    return r;
}

}
