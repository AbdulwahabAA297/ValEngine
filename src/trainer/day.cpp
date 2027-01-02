#include "trainer/day.h"
#include "trainer/words.h"

namespace trainer {

std::string Mine::placeOf(const std::string& map, const Vec3& feet) const {
    const auto i = areas.find(map);
    return i == areas.end() ? "" : i->second.nameAt(feet);
}

std::shared_ptr<const Mine> readMine(const std::vector<std::filesystem::path>& matches, const std::filesystem::path& data, const std::vector<std::filesystem::path>& drills, const std::vector<std::string>& maps) {
    auto r = std::make_shared<Mine>();
    for (const std::string& map : maps) {
        Areas a;
        const std::filesystem::path name(std::u8string(map.begin(), map.end()));
        if (a.load((data / name).replace_extension(L".areas"))) r->areas[map] = std::move(a);
        r->entries[map] = entriesOf(drills, map);
    }
    for (const auto& f : matches) {
        Match m;
        std::string error;
        if (loadMatch(m, f, error)) r->all.add(m);
        else r->bad.push_back(f.stem().string());
    }
    r->weak = weakPlaces(r->all);
    r->habits = habitsOf(r->all);
    return r;
}

}
