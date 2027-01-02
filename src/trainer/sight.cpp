#include "trainer/sight.h"
#include "trainer/rest.h"
#include "trainer/utility.h"
#include <algorithm>

namespace trainer {

std::vector<See> sightsOf(const Match& match, World& world, const std::atomic<bool>& stop) {
    constexpr int kEach = 31;  // ms
    std::vector<See> all;
    Playback play(match);
    for (int r = 0; r < int(match.rounds.size()) && !stop; r++) {
        play.open(r);
        std::array<std::array<int, kSeats>, kSeats> since;  // from when, or -1
        for (auto& a : since) a.fill(-1);
        int last = 0;
        for (int ms = 0; ms <= int(play.last()) && !stop; ms += kEach) {
            last = ms;
            world.veils = veilsAt(play.round().objects, ms);
            std::array<Seen, kSeats> now;
            for (int k = 0; k < kSeats; k++) now[size_t(k)] = play.at(k, ms);
            for (size_t a = 0; a < kSeats; a++)
                for (size_t b = 0; b < kSeats; b++) {
                    if (match.fighters[a].team == match.fighters[b].team) continue;
                    bool sees = false;
                    if (now[a].there && now[b].there) {
                        const Vec3 eyes = now[a].feet + Vec3{0, 0, now[a].eye()}, d = now[b].feet - now[a].feet;
                        if (dot(d, d) < 12000.f * 12000) sees = world.sees(eyes, now[b].feet + Vec3{0, 0, 115 + (now[b].height - kCrouchedHeight)}) || world.sees(eyes, now[b].feet + Vec3{0, 0, now[b].height * .62f});
                    }
                    int& from = since[a][b];
                    if (sees && from < 0) from = ms;
                    else if (!sees && from >= 0) all.push_back({r, int(a), int(b), std::exchange(from, -1), ms});
                }
        }
        for (size_t a = 0; a < kSeats; a++)
            for (size_t b = 0; b < kSeats; b++)
                if (since[a][b] >= 0) all.push_back({r, int(a), int(b), since[a][b], last});
    }
    world.veils.clear();
    std::stable_sort(all.begin(), all.end(), [](const See& a, const See& b) { return std::pair(a.round, a.from) < std::pair(b.round, b.from); });
    return all;
}

std::string sightText(const Match& match, const std::vector<See>& all) {
    std::string t = "sight 1\nmatch " + match.id + '\n';
    for (const See& s : all)
        t += "see " + std::to_string(match.rounds[size_t(s.round)].number) + ' ' + std::to_string(s.who + 1) + ' ' + std::to_string(s.whom + 1) + ' ' + std::to_string(s.from) + ' ' + std::to_string(s.until) + '\n';
    return t + "end " + std::to_string(all.size()) + '\n';
}

}
