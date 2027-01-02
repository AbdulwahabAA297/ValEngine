#include "trainer/head_line.h"
#include "trainer/rest.h"
#include <algorithm>
#include <chrono>

namespace trainer {

namespace {
    constexpr float kBody = 43;  // from the wall to the middle of who leans on it
    constexpr float kReach = 137;  // and how far a place may be from the wall
    constexpr float kStep = 15, kStairs = 7.5f, kHalf = 45;  // of the line, to each side of a place; kStairs: where the floor is not flat
    constexpr float kSame = .97f;  // two walls that are the same one
    constexpr float kCells = 400;
}

int64_t HeadLine::cell(const Vec3& p, float each) {
    const auto of = [&](float v) { return int64_t(std::floor(v / each)) & 0x1fffff; };
    return of(p.x) << 42 | of(p.y) << 21 | of(p.z);
}

void HeadLine::begin(std::shared_ptr<const Ways> ways, float head) {
    *this = {};
    ways_ = std::move(ways);
    head_ = head;
    if (ways_) done_.assign(ways_->size(), 0);
}

int HeadLine::work(const World& world, const Vec3& near, double milliseconds) {
    if (!ways_) return 0;
    if (flatDistance(near, queuedAt_) > 300 || std::fabs(near.z - queuedAt_.z) > 250) {
        queuedAt_ = near;
        queue_.clear();
        next_ = 0;
        std::vector<std::pair<float, int>> order;
        for (size_t i = 0; i < done_.size(); i++) {
            const float far = flatDistance(ways_->at(int(i)), near);
            if (!done_[i] && far < kFar) order.emplace_back(far, int(i));
        }
        std::sort(order.begin(), order.end());
        for (const auto& q : order) queue_.push_back(q.second);
    }
    const auto start = std::chrono::steady_clock::now();
    int n = 0;
    while (next_ < queue_.size()) {
        const int i = queue_[next_++];
        if (std::exchange(done_[size_t(i)], char(1))) continue;
        if (const auto feet = rest(world, ways_->at(i), 45, 60)) stand(world, *feet, false);
        n++;
        if (std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() > milliseconds) break;
    }
    return n;
}

// Every wall next to who stands there, and what one could stand on.
void HeadLine::stand(const World& world, const Vec3& feet, bool box) {
    std::vector<Vec3> walls;
    for (int k = 0; k < 16; k++) {
        const Vec3 d = heading(float(k) * 22.5f * kDegree);
        const Vec3 from = feet + Vec3{0, 0, head_};
        const RayHit h = world.raycast(from, from + d * kReach);
        if (h.found && std::fabs(h.n.z) < .35f) {
            const float flat = std::hypot(h.n.x, h.n.y);
            const Vec3 n{h.n.x / flat, h.n.y / flat, 0};
            if (std::none_of(walls.begin(), walls.end(), [&](const Vec3& w) { return dot(w, n) > kSame; })) {
                walls.push_back(n);
                const RayHit straight = world.raycast(from, from - n * kReach);
                if (straight.found && dot(straight.n, n) > .9f) against(world, feet, from - n * (kReach * straight.t), n, box);
            }
        }
        if (box || k % 2) continue;
        // a box or a ledge: higher than a step, and low enough to get up there
        constexpr float kLow = 50, kHigh = 175;
        const RayHit low = world.raycast(feet + Vec3{0, 0, kLow}, feet + Vec3{0, 0, kLow} + d * kReach, true);
        if (!low.found || h.found) continue;
        const Vec3 over = feet + d * (kReach * low.t + kBody) + Vec3{0, 0, kHigh + 5};
        const RayHit top = world.raycast(over, over - Vec3{0, 0, kHigh + 5 - kLow}, true);
        if (!top.found || top.n.z < .7f) continue;
        const Vec3 at = over - Vec3{0, 0, (kHigh + 5 - kLow) * top.t};
        if (!tops_.insert(cell(at, 50)).second) continue;
        if (const auto up = rest(world, at, 10, 10)) stand(world, *up, true);
    }
}

void HeadLine::against(const World& world, const Vec3& feet, const Vec3& wall, const Vec3& n, bool box) {
    const Vec3 along{-n.y, n.x, 0};
    // where the head is, against the wall this far to the side; empty: nobody stands there, or the wall ended
    float floor = feet.z;
    bool isFlat = true;
    const auto head = [&](float side) -> std::optional<Vec3> {
        const Vec3 body = Vec3{wall.x, wall.y, floor} + n * kBody + along * side;
        // most floors are flat, and a few lines down are faster than a body that falls
        float z = 0;
        int flat = 0;
        for (const Vec3& off : {Vec3{}, n * 36, n * -36, along * 36, along * -36}) {
            const RayHit h = world.raycast(body + off + Vec3{0, 0, 40}, body + off - Vec3{0, 0, 60}, true);
            if (!h.found || h.n.z < .999f) break;
            const float at = body.z + 40 - 100 * h.t;
            if (flat && std::fabs(at - z) > .2f) break;
            z = at;
            flat++;
        }
        if (flat < 5) {
            isFlat = false;
            const auto there = rest(world, body, 25, 60);
            if (!there || flatDistance(*there, body) > 8) return {};
            z = there->z;
        }
        const Vec3 eyes{body.x, body.y, z + head_};
        const RayHit h = world.raycast(eyes, eyes - n * (kBody + 12));
        if (!h.found || dot(h.n, n) < .9f) return {};
        floor = z;
        return eyes - n * ((kBody + 12) * h.t - .8f);
    };
    std::vector<Vec3> line;
    if (!head(0)) return;
    // the places next to this one come to the same wall: all of them cut it at the same points
    const float step = isFlat ? kStep : kStairs, here = dot(wall, along), first = std::round(here / step) * step - here;
    for (const float way : {-1.f, 1.f}) {
        floor = feet.z;
        for (float side = way < 0 ? first : first + step; std::fabs(side) <= kHalf + step; side += way * step) {
            const auto p = head(side);
            if (!p) break;
            if (way < 0) line.insert(line.begin(), *p);
            else line.push_back(*p);
        }
    }
    const int turned = int(std::lround(std::atan2(n.y, n.x) / (15 * kDegree)));
    for (size_t i = 1; i < line.size(); i++) {
        const Vec3 middle = (line[i - 1] + line[i]) * .5f;
        if (!taken_.insert(cell({std::floor(dot(middle, along) / step), std::round(dot(middle, n) / 4), std::floor(middle.z / 50) * 32 + float(turned + 12)}, 1)).second) continue;
        cells_[cell({middle.x, middle.y, 0}, kCells)].push_back(pieces_.size());
        pieces_.push_back({line[i - 1], line[i], n, box, false});
    }
}

std::vector<size_t> HeadLine::around(const Vec3& p, float radius) const {
    std::vector<size_t> r;
    const int n = int(std::ceil(radius / kCells));
    for (int x = -n; x <= n; x++)
        for (int y = -n; y <= n; y++) {
            const auto at = cells_.find(cell({p.x + float(x) * kCells, p.y + float(y) * kCells, 0}, kCells));
            if (at == cells_.end()) continue;
            for (const size_t i : at->second)
                if (flatDistance(pieces_[i].a, p) < radius) r.push_back(i);
        }
    return r;
}

void HeadLine::look(const World& world, const Vec3& eye) {
    constexpr size_t kEach = 260;  // in each call
    if (flatDistance(eye, nearAt_) > 100 || nearOf_ != pieces_.size()) {
        near_ = around(eye, kFar);
        nearAt_ = eye;
        nearOf_ = pieces_.size();
    }
    for (size_t k = 0; k < std::min(kEach, near_.size()); k++) {
        Piece& p = pieces_[near_[turn_++ % near_.size()]];
        const Vec3 middle = (p.a + p.b) * .5f;
        p.seen = dot(eye - middle, p.n) > 0 && !world.raycast(eye, middle + p.n * 2).found;
    }
}

}
