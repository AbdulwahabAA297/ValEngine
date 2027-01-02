#include "trainer/history.h"
#include "trainer/words.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>

namespace trainer {

namespace {
    // Days since 1970 of a date of the calendar, and back.
    int daysFrom(int y, int m, int d) {
        const std::chrono::year_month_day date{std::chrono::year(y), std::chrono::month(unsigned(m)), std::chrono::day(unsigned(d))};
        return int(std::chrono::sys_days(date).time_since_epoch().count());
    }
    std::chrono::year_month_day dateFrom(int day) { return std::chrono::sys_days(std::chrono::days(day)); }

    // One text of JSON, from its first quote. at ends after the last one.
    bool textAt(std::string_view s, size_t& at, std::string& out) {
        out.clear();
        if (at >= s.size() || s[at] != '"') return false;
        for (at++; at < s.size(); at++) {
            if (s[at] == '"') return at++, true;
            if (s[at] != '\\') {
                out += s[at];
                continue;
            }
            if (++at >= s.size()) return false;
            if (s[at] == 'u') {
                if (at + 4 >= s.size()) return false;
                out += '?';  // none of what is looked for has one
                at += 4;
            } else out += s[at] == 'n' ? '\n' : s[at] == 't' ? '\t' : s[at];
        }
        return false;
    }
}

double wallSeconds(std::string_view s) {
    int y, mo, d, h, mi, se;
    const std::string t(s.substr(0, 19));
    if (t.size() < 19 || std::sscanf(t.c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &se) != 6 || mo < 1 || mo > 12 || d < 1 || d > 31) return -1;
    return double(daysFrom(y, mo, d)) * 86400 + h * 3600 + mi * 60 + se;
}

double wallNow() {
    const std::time_t t = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    return double(daysFrom(local.tm_year + 1900, local.tm_mon + 1, local.tm_mday)) * 86400 + local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
}

int dayOf(double at) { return int(std::floor(at / 86400)); }

// The weeks of ISO 8601: from Monday, and the first one is the one with the first Thursday.
std::string weekOf(int day) {
    const int weekday = ((day + 3) % 7 + 7) % 7;  // 0: Monday; 1970 started on a Thursday
    const int thursday = day - weekday + 3, year = int(dateFrom(thursday).year());
    char b[40];
    std::snprintf(b, sizeof b, "%04d-W%02d", year, (thursday - daysFrom(year, 1, 1)) / 7 + 1);
    return b;
}

std::string dateOf(int day) {
    const auto d = dateFrom(day);
    char b[40];
    std::snprintf(b, sizeof b, "%04d-%02u-%02u", int(d.year()), unsigned(d.month()), unsigned(d.day()));
    return b;
}

uint16_t History::known(std::string_view s) {
    const auto [at, fresh] = ids_.try_emplace(std::string(s), uint16_t(names_.size()));
    if (fresh) names_.emplace_back(s);
    return at->second;
}

int History::find(std::string_view s) const {
    const auto at = ids_.find(std::string(s));
    return at == ids_.end() ? -1 : at->second;
}

bool History::add(std::string_view s) {
    Line l;
    size_t at = s.find('{');
    if (at == s.npos || names_.size() > 60000) return false;
    std::string key, value;
    for (at++;;) {
        while (at < s.size() && (s[at] == ' ' || s[at] == ',')) at++;
        if (at < s.size() && s[at] == '}') break;
        if (!textAt(s, at, key)) return false;
        while (at < s.size() && (s[at] == ' ' || s[at] == ':')) at++;
        if (at >= s.size()) return false;
        if (s[at] == '"') {
            if (!textAt(s, at, value)) return false;
            if (key == "time") l.at = wallSeconds(value);
            // a run is never looked for, and there is one for each visit
            else if (key != "run") l.words.emplace_back(known(key), known(value));
            continue;
        }
        const size_t end = s.find_first_of(",}", at);
        if (end == s.npos) return false;
        const std::string word(s.substr(at, end - at));
        at = end;
        if (word == "true" || word == "false") l.numbers.emplace_back(known(key), word == "true" ? 1.f : 0.f);
        else if (word != "null") {
            char* stop = nullptr;
            const float v = std::strtof(word.c_str(), &stop);
            if (stop == word.c_str()) return false;
            l.numbers.emplace_back(known(key), v);
        }
    }
    if (l.at <= 0) return false;
    lines_.push_back(std::move(l));
    return true;
}

void History::read(const std::filesystem::path& folder) {
    std::error_code e;
    std::vector<std::filesystem::path> files;
    for (const auto& f : std::filesystem::directory_iterator(folder, e))
        if (f.path().extension() == L".jsonl") files.push_back(f.path());
    std::sort(files.begin(), files.end());
    for (const auto& f : files) {
        std::string text;
        if (!readWholeFile(f, text)) continue;
        // a last line without its end is not finished
        text.resize(text.rfind('\n') == text.npos ? 0 : text.rfind('\n') + 1);
        eachLine(text, [&](int, std::string_view l) { return add(l), true; });
    }
}

float History::number(const Line& l, std::string_view key, float otherwise) const {
    const int id = find(key);
    for (const auto& [k, v] : l.numbers)
        if (k == id) return v;
    return otherwise;
}

const std::string& History::word(const Line& l, std::string_view key) const {
    static const std::string none;
    const int id = find(key);
    for (const auto& [k, v] : l.words)
        if (k == id) return names_[v];
    return none;
}

bool History::counts(const Line& l) const {
    return number(l, "retry", 0) == 0 && number(l, "game_speed", 100) >= 100 && word(l, "help") != "learn";
}

// Three right in a row, and it is the next level; two wrong in a row, and it is the one before. Once the last level is right it comes back after 1, 3 and
// then every 7 days, and missing it then starts it over.
Known knownFrom(const std::vector<Try>& tries) {
    constexpr int kUp = 3, kDown = 2;
    constexpr int kDays[]{1, 3, 7};
    Known k;
    int right = 0, wrong = 0;
    for (const Try& t : tries) {
        k.tries++;
        k.good += t.good;
        if (k.learned) {
            if (t.day < k.due && t.good) continue;  // before its day it changes nothing
            if (t.good) k.stage = std::min(k.stage + 1, 2);
            else {
                k.learned = false;
                k.stage = 0;
                k.level = Grade::Fade;
                right = wrong = 0;
                continue;
            }
            k.due = t.day + kDays[k.stage];
            continue;
        }
        // one that was easier than what it is at now says nothing
        if (t.level < k.level) continue;
        right = t.good ? right + 1 : 0;
        wrong = t.good ? 0 : wrong + 1;
        if (right >= kUp) {
            right = 0;
            if (k.level == Grade::Test) {
                k.learned = true;
                k.stage = 0;
                k.due = t.day + kDays[0];
            } else k.level = Grade(int(k.level) + 1);
        } else if (wrong >= kDown && k.level != Grade::Learn) {
            wrong = 0;
            k.level = Grade(int(k.level) - 1);
        }
    }
    return k;
}

}
