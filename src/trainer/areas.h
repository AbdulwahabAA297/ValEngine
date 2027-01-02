// The names of the parts of a map, from the .areas file next to it: A Main, B Site, Mid Top.
#pragma once
#include "trainer/words.h"

namespace trainer {

struct Area {
    std::string side, name;  // side: A, B, C, Mid, the sides where a team starts, or nothing
    Vec3 middle, half;
    float yaw = 0;  // radians
    bool holds(const Vec3& p) const;
    std::string title() const;  // as people say it
};

class Areas {
public:
    bool read(std::string_view text, std::string& error);
    bool load(const std::filesystem::path& file);  // false: there is none
    bool any() const { return !all_.empty(); }
    const std::vector<Area>& all() const { return all_; }
    const Area* at(const Vec3& feet) const;  // the smallest one it is in
    std::string nameAt(const Vec3& feet) const;  // empty: it has none
    // The ones with this name, however it is written. "B Main", "b main" and "Main B" are the same.
    std::vector<const Area*> called(const std::string& name) const;
private:
    std::vector<Area> all_;
};

}
