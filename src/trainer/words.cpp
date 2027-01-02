#include "trainer/words.h"
#include "engine/core/safe_file.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>

namespace trainer {

std::string wrongHeader(std::string_view line, std::string_view name, int newest) {
    Words w(line);
    if (w.next() != name) return "it does not start with \"" + std::string(name) + " " + std::to_string(newest) + "\"";
    const int version = w.number<int>();
    if (!w.good() || version < 1) return "its first line has no version";
    if (version > newest) return "it is of a newer version (" + std::to_string(version) + "): update the trainer";
    return {};
}

std::string written(float v, int decimals) {
    char b[48];
    std::snprintf(b, sizeof b, "%.*f", decimals, double(v));
    // never "-0.0"
    if (b[0] == '-' && std::string_view(b + 1).find_first_not_of("0.") == std::string_view::npos) return b + 1;
    return b;
}

std::string written(const Vec3& v) { return written(v.x) + ' ' + written(v.y) + ' ' + written(v.z); }

std::string fileNameFor(const std::string& title) {
    std::string r;
    for (const char c : title) {
        const auto u = static_cast<unsigned char>(c);
        if (u < 128 && std::isalnum(u)) r += char(std::tolower(u));
        else if (!r.empty() && r.back() != '-') r += '-';
        if (r.size() >= 60) break;
    }
    while (!r.empty() && r.back() == '-') r.pop_back();
    return r.empty() ? "new" : r;
}

bool isId(std::string_view s) {
    return !s.empty() && s.size() <= 40 && std::all_of(s.begin(), s.end(), [](char c) { return static_cast<unsigned char>(c) < 128 && std::isalnum(static_cast<unsigned char>(c)); });
}

bool saveText(const std::filesystem::path& file, const std::string& text) {
    std::error_code e;
    std::filesystem::create_directories(file.parent_path(), e);
    std::filesystem::path fresh = file;
    fresh += L".tmp";
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out.write(text.data(), std::streamsize(text.size()));
        out.close();
        if (!out) return false;
    }
    return settleFile(fresh, file);
}

bool Advice::read(std::string_view what, Words& w) {
    if (what != "goal" && what != "todo" && what != "avoid") return false;
    std::string t = w.rest().substr(0, kLongest);
    if (what == "goal") goal = std::move(t);
    else if (what == "avoid") avoid = std::move(t);
    else if (todo.size() < 3 && !t.empty()) todo.push_back(std::move(t));
    return true;
}

std::string Advice::lines() const {
    std::string r;
    if (!goal.empty()) r += "goal " + goal + '\n';
    for (const std::string& t : todo) r += "todo " + t + '\n';
    if (!avoid.empty()) r += "avoid " + avoid + '\n';
    return r;
}

}
