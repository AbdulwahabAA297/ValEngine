// The text files of this version: one thing per line, a word that says what it is and then its values (docs/TRAINER.md). Reading and writing them is the same
// for all of them, and here it is.
#pragma once
#include "engine/physics/collision.h"
#include <charconv>
#include <cmath>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace trainer {

// The words of a line, one after the other.
class Words {
public:
    explicit Words(std::string_view line) : left_(line) {}
    std::string_view next() {
        while (!left_.empty() && left_.front() == ' ') left_.remove_prefix(1);
        const size_t end = std::min(left_.find(' '), left_.size());
        const std::string_view w = left_.substr(0, end);
        left_.remove_prefix(end);
        if (w.empty()) bad_ = true;
        return w;
    }
    std::string word() { return std::string(next()); }
    std::string rest() {  // the text until the end of the line
        while (!left_.empty() && left_.front() == ' ') left_.remove_prefix(1);
        std::string r(left_);
        left_ = {};
        return r;
    }
    bool more() const { return left_.find_first_not_of(' ') != left_.npos; }
    template <class T> T number() {
        const std::string_view w = next();
        T v{};
        const auto [at, e] = std::from_chars(w.data(), w.data() + w.size(), v);
        if (e != std::errc() || at != w.data() + w.size()) bad_ = true;
        if constexpr (std::is_floating_point_v<T>) bad_ |= !std::isfinite(v);
        return v;
    }
    Vec3 place() {
        Vec3 v;
        v.x = number<float>();
        v.y = number<float>();
        v.z = number<float>();
        // no map is that big: another number in its place
        if (std::fabs(v.x) > 1e6f || std::fabs(v.y) > 1e6f || std::fabs(v.z) > 1e6f) bad_ = true;
        return v;
    }
    bool flag() { return number<int>() == 1; }
    bool good() const { return !bad_; }
private:
    std::string_view left_;
    bool bad_ = false;
};

// Each line with its number, without the empty ones and the ones that start with #. each: false stops it.
template <class Each> void eachLine(std::string_view text, Each each) {
    if (text.starts_with("\xef\xbb\xbf")) text.remove_prefix(3);
    for (int n = 1; !text.empty(); n++) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view l = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.remove_suffix(1);
        if (l.empty() || l.front() == '#') continue;
        if (!each(n, l)) return;
    }
}

// The first line: the name of the format and its version. Empty: it is right. Otherwise why it cannot be read.
std::string wrongHeader(std::string_view line, std::string_view name, int newest = 1);

std::string written(float v, int decimals = 1);
std::string written(const Vec3& v);
inline std::string wrongAt(int line, const std::string& why) { return "line " + std::to_string(line) + ": " + why; }

// Letters, digits, - and _: a name that fits every file system and every line of the formats.
std::string fileNameFor(const std::string& title);
bool isId(std::string_view s);  // letters and digits

bool readWholeFile(const std::filesystem::path& file, std::string& text);
bool saveText(const std::filesystem::path& file, const std::string& text);  // whole or not at all

// What tells whoever plays what to do: "goal", "todo" and "avoid", in any file.
struct Advice {
    static constexpr size_t kLongest = 160;
    std::string goal, avoid;
    std::vector<std::string> todo;  // up to three, in order
    bool any() const { return !goal.empty() || !avoid.empty() || !todo.empty(); }
    bool read(std::string_view what, Words& w);  // false: the line is about something else
    std::string lines() const;
    bool operator==(const Advice&) const = default;
};

}
