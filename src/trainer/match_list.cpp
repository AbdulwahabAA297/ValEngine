#include "trainer/stage.h"
#include <algorithm>

namespace trainer {

void MatchList::poll(const std::filesystem::path& folder, double now) {
    if (reading_.valid()) {
        if (reading_.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
        std::tie(rows_, cache_) = reading_.get();
        looked_ = true;
        next_ = now + 2;
        return;
    }
    if (now < next_) return;
    reading_ = std::async(std::launch::async, [folder, cache = cache_] {
        std::vector<Row> rows;
        Cache seen;
        std::error_code e;
        for (const auto& f : std::filesystem::directory_iterator(folder, e)) {
            if (f.path().extension() != ".match") continue;
            std::error_code bad;
            Known k{f.file_size(bad), f.last_write_time(bad), {}};
            if (bad) continue;
            const auto old = cache.find(f.path());
            k.head = old != cache.end() && old->second.size == k.size && old->second.time == k.time ? old->second.head : matchHead(f.path());
            rows.push_back({f.path(), k.head});
            seen[f.path()] = std::move(k);
        }
        std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
            return a.head.date != b.head.date ? a.head.date > b.head.date : a.file < b.file;
        });
        return std::pair{std::move(rows), std::move(seen)};
    });
}

}
