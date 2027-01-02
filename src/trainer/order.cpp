#include "trainer/order.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>

namespace fs = std::filesystem;

namespace trainer {

namespace {
    struct Kind { const char *name, *folder, *extension; };
    // the kinds that are a file
    constexpr std::array<Kind, 7> kFiles{{{"match", "matches", ".match"}, {"situation", "matches", ".match"}, {"drill", "drills", ".drill"}, {"route", "routes", ".route"},
        {"session", "sessions", ".session"}, {"spots", "spots", ".spots"}, {"hold", "holds", ".holds"}}};
    // the kinds that are not: how many words each one needs, and whether the first one is a map
    struct Plain { const char* name; size_t needs; bool hasMap; };
    constexpr std::array<Plain, 10> kPlain{{{"lesson", 1, false}, {"deathmatch", 2, true}, {"aim", 1, false}, {"training", 2, true}, {"weekly", 0, false}, {"today", 0, false}, {"ready", 0, false}, {"page", 1, false}, {"do", 1, false}, {"set", 2, false}}};

    fs::path pathFrom(const std::string& utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
}

bool isPlainName(const std::string& name) {
    return !name.empty() && name.size() < 200 && name.front() != '.' && name.back() != '.' && name.back() != ' '
        && std::none_of(name.begin(), name.end(), [](char c) { return static_cast<unsigned char>(c) < 32 || std::string("\\/:*?\"<>|").find(c) != std::string::npos; });
}

std::string Order::text() const {
    std::string r = kind;
    for (const std::string& w : words) r += '\n' + w;
    return r;
}

Order orderFrom(const std::vector<std::string>& words) {
    if (words.empty()) return {};
    return {words.front(), {words.begin() + 1, words.end()}};
}

Order orderFrom(const std::string& text) {
    std::vector<std::string> words;
    for (size_t at = 0; at <= text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        words.push_back(text.substr(at, end - at));
        at = end + 1;
    }
    return orderFrom(words);
}

std::string mapIn(const fs::path& file) {
    std::ifstream f(file, std::ios::binary);
    std::string l;
    for (int n = 0; n < 200 && std::getline(f, l); n++) {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (l.starts_with("map ")) return isPlainName(l.substr(4)) ? l.substr(4) : "";
    }
    return {};
}

Target targetOf(const Order& order, const fs::path& root) {
    Target t;
    std::error_code e;
    const auto hasMap = [&](const std::string& map) { return fs::exists(root / L"data" / pathFrom(map + ".map"), e); };
    const auto settle = [&](const std::string& map) {
        t.map = map;
        t.ended = hasMap(map) ? Opened : MapNotRead;
        if (t.ended == MapNotRead) t.why = "The map " + map + " was never read from the game.";
    };
    const auto kind = std::find_if(kFiles.begin(), kFiles.end(), [&](const Kind& k) { return order.kind == k.name; });
    if (kind != kFiles.end()) {
        if (order.words.empty()) return t.why = "Without the name of the file.", t;
        std::string name = order.words.front();
        if (const size_t at = name.find('#'); at != name.npos) {
            t.item = name.substr(at + 1);
            name.resize(at);
        }
        t.more.assign(order.words.begin() + 1, order.words.end());
        if (!isPlainName(name)) return t.why = "\"" + name + "\" is not the name of a file.", t;
        t.file = root / kind->folder / pathFrom(name);
        if (t.file.extension() != kind->extension || !fs::exists(t.file, e)) return t.why = name + " is not in the folder " + kind->folder + ".", t;
        // a session goes from one map to another by itself
        if (order.kind == "session") return t.ended = Opened, t;
        const std::string map = mapIn(t.file);
        if (map.empty()) return t.why = name + " does not say its map.", t;
        settle(map);
        return t;
    }
    const auto plain = std::find_if(kPlain.begin(), kPlain.end(), [&](const Plain& p) { return order.kind == p.name; });
    if (plain == kPlain.end()) return t.why = "\"" + order.kind + "\" is not something to open.", t;
    if (order.words.size() < plain->needs) return t.why = "\"" + order.kind + "\" needs to know what.", t;
    t.more = order.words;
    if (!plain->hasMap) return t.ended = Opened, t;
    if (!isPlainName(t.more.front())) return t.why = "\"" + t.more.front() + "\" is not a map.", t;
    settle(t.more.front());
    return t;
}

std::wstring markOf(const fs::path& root) {
    // the same folder is the same mark, however it is written
    std::uint64_t h = 1469598103934665603ull;
    for (const wchar_t c : root.lexically_normal().wstring()) {
        if (c == L'\\' || c == L'/') continue;
        h = (h ^ std::uint64_t(c >= L'A' && c <= L'Z' ? c - L'A' + L'a' : c)) * 1099511628211ull;
    }
    return L"Trainer " + std::to_wstring(h);
}

}
