// The line at the height of a head, on the walls: where the middle of the head of somebody standing against that wall would be. It follows a resting body and
// not the floor, so on stairs, ramps and boxes it is where the head really is. It is worked out a little in each frame, the nearest walls first.
#pragma once
#include "game/maps/ways.h"
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace trainer {

class HeadLine {
public:
    struct Piece {
        Vec3 a, b;  // on the wall, seen from in front of it: a to the left
        Vec3 n;  // out of the wall
        bool box = false;  // somebody on top of something
        bool seen = false;  // nothing hides it from the eyes of the last look
    };
    static constexpr float kFar = 2600;  // cm: farther than that it says nothing
    void begin(std::shared_ptr<const Ways> ways, float head = 155);
    bool begun() const { return ways_ != nullptr; }
    // milliseconds: how long it may take in this frame. Returns how many places it looked at.
    int work(const World& world, const Vec3& near, double milliseconds);
    void look(const World& world, const Vec3& eye);  // what is hidden changes as one walks: a part of them in each call
    const std::vector<Piece>& pieces() const { return pieces_; }
    std::vector<size_t> around(const Vec3& p, float radius) const;  // places of pieces()
private:
    void stand(const World& world, const Vec3& feet, bool box);
    void against(const World& world, const Vec3& feet, const Vec3& wall, const Vec3& n, bool box);
    static int64_t cell(const Vec3& p, float each);
    std::shared_ptr<const Ways> ways_;
    float head_ = 155;
    std::vector<char> done_;
    std::vector<Piece> pieces_;
    std::unordered_map<int64_t, std::vector<size_t>> cells_;
    std::unordered_set<int64_t> taken_, tops_;
    std::vector<int> queue_;
    Vec3 queuedAt_{1e9f, 0, 0};
    size_t next_ = 0;
    std::vector<size_t> near_;
    Vec3 nearAt_{1e9f, 0, 0};
    size_t turn_ = 0, nearOf_ = 0;
};

}
