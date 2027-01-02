#include "trainer/no_window.h"
#include "game/maps/level.h"
#include "game/rhythm/beatmap.h"
#include "trainer/match_check.h"
#include "trainer/order.h"
#include "trainer/sight.h"
#include <fstream>

namespace trainer {

// shared/check.txt: everything that is wrong, with its line, and what was measured on the map.
int checkWithoutWindow(const std::filesystem::path& root, const std::string& name, const std::string& version) {
    const Target t = targetOf({"match", {name}}, root);
    if (t.ended != Opened) return t.ended;
    std::error_code e;
    std::filesystem::create_directories(root / L"shared", e);
    std::string out = "check 1\nmatch " + name + "\nversion " + version + "\n", text, error;
    std::vector<std::string> every;
    Match match;
    bool good = readWholeFile(t.file, text);
    if (!good) out += "WRONG The file could not be opened.\n";
    else if (good = readMatch(match, text, error, &every); !good) {
        if (every.empty()) every.push_back(error);
        for (const std::string& w : every) out += "WRONG " + w + "\n";
    } else {
        Level level;
        buildLevel(level, (root / L"data" / (pathOf(t.map).wstring() + L".map")).wstring());
        good = loadLevelFile(level, error);
        if (!good) out += "WRONG The map could not be opened: " + error + "\n";
        else {
            const std::atomic<bool> stop{false};
            const Measures m = measure(match, level.world(), stop);
            for (const std::string& l : linesOf(m)) out += "# " + l + "\n";
            for (const std::string& w : wrongIn(m)) out += "WRONG On the map: " + w + "\n", good = false;
        }
    }
    out += good ? "good\n" : "";
    out += "end\n";
    const auto file = root / L"shared" / L"check.txt", fresh = root / L"shared" / L"check.tmp";
    std::ofstream f(fresh, std::ios::binary);
    f << out;
    f.close();
    if (!f) return NotOpened;
    std::filesystem::rename(fresh, file, e);
    return good && !e ? Opened : NotOpened;
}

int sightWithoutWindow(const std::filesystem::path& root, const std::string& name) {
    const Target t = targetOf({"match", {name}}, root);
    if (t.ended != Opened) return t.ended;
    std::string error;
    Match match;
    if (!loadMatch(match, t.file, error)) return NotOpened;
    Level level;
    buildLevel(level, (root / L"data" / (pathOf(t.map).wstring() + L".map")).wstring());
    if (!loadLevelFile(level, error)) return NotOpened;
    const std::atomic<bool> stop{false};
    const auto all = sightsOf(match, level.map.collision, stop);
    return saveText(std::filesystem::path(t.file).replace_extension(L".sight"), sightText(match, all)) ? Opened : NotOpened;
}

}
