// What is opened from outside, and the copy of everything.
#include "trainer/full_copy.h"
#include "trainer/order.h"
#include <cstdio>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using namespace trainer;

namespace {
    int failures = 0;
    void check(bool ok, const char* what) {
        if (!ok) {
            std::printf("FAIL %s\n", what);
            failures++;
        }
    }
    void write(const fs::path& file, const std::string& text) {
        fs::create_directories(file.parent_path());
        std::ofstream(file, std::ios::binary) << text;
    }
    std::string read(const fs::path& file) {
        std::stringstream s;
        s << std::ifstream(file, std::ios::binary).rdbuf();
        return s.str();
    }

    void orders(const fs::path& root) {
        write(root / "data/Ascent.map", "x");
        write(root / "matches/a1.match", "match 1\nid a1\nmap Ascent\n");
        write(root / "matches/b2.match", "match 1\r\nmap Triad\r\n");
        write(root / "matches/c3.match", "match 1\nmap ../../evil\n");
        write(root / "drills/retake.drill", "drill 1\ntitle map of mine\nmap Ascent\n");
        write(root / "sessions/tuesday.session", "session 1\n");
        write(root / "spots/Ascent.spots", "spots 1\nmap Ascent\n");
        const auto open = [&](std::vector<std::string> words) { return targetOf(orderFrom(words), root); };
        const Target match = open({"match", "a1.match", "12", "51000"});
        check(match.ended == Opened && match.map == "Ascent" && match.file.filename() == "a1.match" && match.more == std::vector<std::string>{"12", "51000"}, "a match, at its round and time");
        const Target situation = open({"situation", "a1.match#S1"});
        check(situation.ended == Opened && situation.item == "S1" && situation.file.filename() == "a1.match", "one of its situations");
        check(open({"match", "b2.match"}).ended == MapNotRead && !open({"match", "b2.match"}).why.empty(), "a map that was never read");
        check(open({"match", "none.match"}).ended == NotOpened && open({"match"}).ended == NotOpened && open({"drill", "a1.match"}).ended == NotOpened, "what is not there");
        check(open({"match", "c3.match"}).ended == NotOpened, "a file whose map is a way out of the folder");
        for (const char* bad : {"../matches/a1.match", "C:\\a1.match", "matches/a1.match", "..", "", "a1.match "}) check(open({"match", bad}).ended == NotOpened, "only a name, never a path");
        check(open({"drill", "retake.drill"}).map == "Ascent" && open({"session", "tuesday.session"}).ended == Opened && open({"spots", "Ascent.spots#s1"}).item == "s1", "a drill, a session and the spots");
        check(open({"today", "60"}).ended == Opened && open({"today"}).ended == Opened && open({"ready"}).ended == Opened && open({"lesson"}).ended == NotOpened, "the day, and a lesson without its name");
        check(open({"deathmatch", "Ascent", "free"}).ended == Opened && open({"training", "Triad", "retake"}).ended == MapNotRead && open({"deathmatch", "..", "free"}).ended == NotOpened, "the modes of a map");
        check(open({"everything"}).ended == NotOpened && open({}).ended == NotOpened, "something that is not a kind");
        const Order o = orderFrom(std::vector<std::string>{"match", "my match.match", "3"});
        check(orderFrom(o.text()).words == o.words && orderFrom(o.text()).kind == "match", "it goes in one text to a program that is open");
        check(markOf(L"C:/Games/Trainer") == markOf(L"c:/games/trainer/") && markOf(L"C:/Games/Trainer") != markOf(L"C:/Games/ValEngine"), "one mark for each folder");
    }

    void copies(const fs::path& folder) {
        const fs::path from = folder / fs::path(u8"مدرب Trainer"), into = folder / "other drive";
        fs::create_directories(into);
        for (const char* f : {"ValEngine.exe", "play/ValEngine.exe", "play/settings.ini", "play/source/source.zip", "data/Ascent.map", "data/skins/a.weapon", ".env", "local/valorant.usmap", "matches/a.match",
                 "results/2027-01.jsonl", "drills/a.drill"}) write(from / f, f);
        for (const char* f : {"play/update/package.zip", "play/next/app/a", "play/previous/app/a", "data/read.log", "data/Triad.map.parcial"}) write(from / f, "no");
        FullCopy c;
        c.run(from, into, "copy");
        const FullCopy::View v = c.view();
        check(v.isDone && v.error.empty() && !v.isGoing && v.done == v.total && v.total > 0, "the copy ends");
        bool all = true, none = false;
        for (const char* f : {"ValEngine.exe", "play/settings.ini", "play/source/source.zip", "data/skins/a.weapon", ".env", "local/valorant.usmap", "matches/a.match", "results/2027-01.jsonl"}) all &= read(into / "copy" / f) == f;
        for (const char* f : {"play/update", "play/next", "play/previous", "data/read.log", "data/Triad.map.parcial"}) none |= fs::exists(into / "copy" / f);
        check(all, "with the program, its code, what was read and what is of the person");
        check(!none, "and without what is only passing");
        check(fs::exists(into / "copy" / "HOW TO USE THIS COPY.txt"), "and it says how to use it");
        c.run(from, into, "copy");
        check(!c.view().isDone && !c.view().error.empty() && read(into / "copy/.env") == ".env", "it never goes over another copy");
        c.run(from, from / "data", "copy");
        check(!c.view().isDone && !fs::exists(from / "data/copy"), "nor inside itself");
    }
}

int main() {
    const fs::path folder = fs::temp_directory_path() / "trainer_files_tests";
    std::error_code e;
    fs::remove_all(folder, e);
    orders(folder / "root");
    copies(folder / "copies");
    fs::remove_all(folder, e);
    std::printf(failures ? "%d failures\n" : "All good\n", failures);
    return failures;
}
