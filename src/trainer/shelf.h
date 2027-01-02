// The files of one kind in their folder, each one read only when it changes.
#pragma once
#include "trainer/words.h"
#include <algorithm>
#include <functional>
#include <map>

namespace trainer {

template <class T> class Shelf {
public:
    struct Item {
        std::filesystem::path file;
        std::string name;  // of the file, as the results write it
        T thing;
        std::string error;  // why it cannot be used; then thing is empty
    };
    using Load = std::function<bool(T&, const std::filesystem::path&, std::string&)>;
    void poll(const std::filesystem::path& folder, const wchar_t* extension, double now, const Load& load) {
        if (now < next_) return;
        next_ = now + 1.5;
        std::error_code e;
        std::map<std::filesystem::path, Known> found;
        for (const auto& f : std::filesystem::directory_iterator(folder, e)) {
            if (f.path().extension() != extension) continue;
            const auto time = f.last_write_time(e);
            const auto had = known_.find(f.path());
            if (had != known_.end() && had->second.time == time) {
                found.insert(known_.extract(had));
                continue;
            }
            Known k;
            k.time = time;
            k.item.file = f.path();
            const auto name = f.path().filename().u8string();
            k.item.name.assign(name.begin(), name.end());
            if (!load(k.item.thing, f.path(), k.item.error)) k.item.thing = {};
            found.emplace(f.path(), std::move(k));
        }
        known_ = std::move(found);
        items_.clear();
        for (const auto& [file, k] : known_) items_.push_back(&k.item);
    }
    void soon() { next_ = 0; }
    const std::vector<const Item*>& items() const { return items_; }
private:
    struct Known { Item item; std::filesystem::file_time_type time; };
    std::map<std::filesystem::path, Known> known_;
    std::vector<const Item*> items_;
    double next_ = 0;
};

}
