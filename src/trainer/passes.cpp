#include "trainer/passes.h"
#include "trainer/rest.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

namespace trainer {

std::vector<Pass> passesOf(const Match& match, const Vec3& stand, const Vec3& enemy, const std::function<bool(const Vec3& eye, const Vec3& head)>& view) {
    constexpr float kNear = 320, kHigh = 130, kLooks = 40;  // cm, cm and degrees
    constexpr float kMoves = 25;  // cm in the half second before: who stands still is not passing
    std::vector<Pass> all;
    const Vec3 head = enemy + Vec3{0, 0, 155};
    for (size_t round = 0; round < match.rounds.size(); round++)
        for (size_t seat = 0; seat < match.rounds[round].tracks.size(); seat++) {
            const auto& t = match.rounds[round].tracks[seat];
            enum { Unknown, Hidden, Open } was = Unknown;  // being there from the start is not coming
            int last = -100000;
            for (size_t i = 0; i < t.size(); i += 2) {
                const Sample& s = t[i];
                const Vec3 d = s.feet - stand;
                if (std::hypot(d.x, d.y) > kNear || std::fabs(d.z) > kHigh || s.ms < 0) {
                    was = Unknown;
                    continue;
                }
                const Vec3 eye = s.feet + Vec3{0, 0, 135 + (s.height - kCrouchedHeight)};
                const auto now = !view || view(eye, head) ? Open : Hidden, before = std::exchange(was, now);
                if (now != Open || before != (view ? Hidden : Unknown) || s.ms - last < 2500) continue;
                const float off = offFrom(eye, s.yaw * kDegree, s.pitch * kDegree, head).whole();
                if (off > kLooks) continue;
                size_t back = i;
                while (back > 0 && s.ms - t[back].ms < 500) back--;
                if (flatDistance(t[back].feet, s.feet) < kMoves) continue;
                last = s.ms;
                all.push_back({int(round), int(seat), double(s.ms), off, std::hypot(d.x, d.y), match.fighters[seat].me});
            }
        }
    std::stable_sort(all.begin(), all.end(), [](const Pass& a, const Pass& b) { return a.off + a.away * .01f < b.off + b.away * .01f; });
    return all;
}

}
