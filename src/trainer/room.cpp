#include "trainer/room.h"

#include <cmath>

namespace trainer {

namespace {
    struct Pillar { float metres, degrees, side; };
    constexpr Pillar kPillars[]{{13, -24, 1}, {17, 14, 1}, {20, -9, -1}, {24, 25, -1}, {28, 3, 1}, {33, -17, 1}, {38, 9, -1}, {44, -4, 1}};
    struct High { float metres, degrees, tall; };
    constexpr High kHigh[]{{15, 33, 120}, {22, -33, 260}, {30, 19.5f, 400}, {40, -12.5f, 180}, {26, -39, 60}};
    Vec3 yardAt(float metres, float degrees) {
        const float a = degrees * 3.14159265f / 180;
        return {std::cos(a) * metres * 100, kYardY + std::sin(a) * metres * 100, 0};
    }
}

const std::vector<YardPlace>& yardPlaces() {
    static const std::vector<YardPlace> all = [] {
        std::vector<YardPlace> r;
        for (const Pillar& p : kPillars) {
            const Vec3 at = yardAt(p.metres, p.degrees);
            const float a = p.degrees * 3.14159265f / 180;
            const Vec3 away{std::cos(a), std::sin(a), 0}, side{-std::sin(a) * p.side, std::cos(a) * p.side, 0};
            r.push_back({at + away * 90, at + away * 90 + side * 130, false});
        }
        for (const High& h : kHigh) {
            const Vec3 at = yardAt(h.metres, h.degrees) + Vec3{0, 0, h.tall};
            r.push_back({at, at, true});
        }
        return r;
    }();
    return all;
}

std::vector<RoomBlock> roomBlocks() {
    const Vec3 floor{.3f, .32f, .35f}, wall{.5f, .52f, .55f}, cover{.62f, .5f, .36f}, crate{.25f, .46f, .52f}, mark{.36f, .39f, .42f};
    std::vector<RoomBlock> r;
    // the open floor, with lines every ten metres, which tell how far something is
    r.push_back({{{-4200, -4200, -50}, {6200, 4200, 0}}, floor});
    for (int k = 1; k <= 6; k++) r.push_back({{{float(k) * 1000 - 4, -4200, 0}, {float(k) * 1000 + 4, 4200, .6f}}, mark});
    for (const auto& [a, b] : {std::pair{Vec3{-4250, -4200, -50}, Vec3{-4200, 4200, 1200}}, std::pair{Vec3{6200, -4200, -50}, Vec3{6250, 4200, 1200}}, std::pair{Vec3{-4250, -4250, -50}, Vec3{6250, -4200, 1200}},
             std::pair{Vec3{-4250, 4200, -50}, Vec3{6250, 4250, 1200}}})
        r.push_back({{a, b}, wall});
    // the corner
    r.push_back({{{-1500, 9000, -50}, {6000, 15000, 0}}, floor});
    for (const auto& [a, b] : {std::pair{Vec3{-1550, 9000, -50}, Vec3{-1500, 15000, 900}}, std::pair{Vec3{6000, 9000, -50}, Vec3{6050, 15000, 900}}, std::pair{Vec3{-1550, 8950, -50}, Vec3{6050, 9000, 900}},
             std::pair{Vec3{-1550, 15000, -50}, Vec3{6050, 15050, 900}}})
        r.push_back({{a, b}, wall});
    r.push_back({{{600, 9000, 0}, {640, 12000, 420}}, cover});
    // something to stand behind once one is through, and something high
    r.push_back({{{1900, 12700, 0}, {2100, 12900, 120}}, crate});
    r.push_back({{{3000, 13200, 0}, {3400, 13600, 260}}, crate});
    r.push_back({{{1500, 10200, 0}, {1540, 10900, 420}}, cover});

    const auto place = [&](float y, float from, float until, float half, float tall) {
        r.push_back({{{from, y - half, -50}, {until, y + half, 0}}, floor});
        for (const auto& [a, b] : {std::pair{Vec3{from - 50, y - half, -50}, Vec3{from, y + half, tall}}, std::pair{Vec3{until, y - half, -50}, Vec3{until + 50, y + half, tall}}, std::pair{Vec3{from - 50, y - half - 50, -50}, Vec3{until + 50, y - half, tall}},
                 std::pair{Vec3{from - 50, y + half, -50}, Vec3{until + 50, y + half + 50, tall}}})
            r.push_back({{a, b}, wall});
    };
    // the rows of steps
    place(kStandY, -900, 5200, 3600, 1500);
    for (int k = 0; k < kRows; k++) {
        const Vec3 at = standRow(k);
        if (at.z > 0) r.push_back({{{at.x - 80, kStandY - 3500, 0}, {at.x + 80, kStandY + 3500, at.z}}, k % 2 ? floor : mark});
    }
    // the wall with gaps
    place(kGapsY, -400, 5400, 4200, 900);
    float y = kGapsY - 4200;
    for (int k = 0; k <= 5; k++) {
        const float until = k < 5 ? gapY(k) - kGapWide[size_t(k)] / 2 : kGapsY + 4200;
        r.push_back({{{kWallX, y, 0}, {kWallX + 40, until, 420}}, cover});
        if (k < 5) y = gapY(k) + kGapWide[size_t(k)] / 2;
    }
    // the boxes
    place(kBoxesY, -400, 6900, 3600, 900);
    for (int k = 0; k < 5; k++) {
        const float x = kBoxX[size_t(k)], m = boxY(k);
        r.push_back({{{x, m - kBoxWide / 2, 0}, {x + 80, m + kBoxWide / 2, kBoxTall}}, crate});
        r.push_back({{{x, m - kBoxWide / 2 - 130, 0}, {x + 80, m - kBoxWide / 2, 320}}, cover});
    }
    // the yard
    place(kYardY, -900, 5600, 3600, 900);
    for (int k = 0; k < 3; k++) r.push_back({{{0, coverY(k) - kCoverWide / 2, 0}, {40, coverY(k) + kCoverWide / 2, 420}}, cover});
    for (const Pillar& p : kPillars) {
        const Vec3 at = yardAt(p.metres, p.degrees);
        r.push_back({{{at.x - 30, at.y - 50, 0}, {at.x + 30, at.y + 50, 300}}, crate});
    }
    for (const High& h : kHigh) {
        const Vec3 at = yardAt(h.metres, h.degrees);
        r.push_back({{{at.x - 90, at.y - 110, 0}, {at.x + 90, at.y + 110, h.tall}}, crate});
    }
    return r;
}

World roomWorld() {
    World w;
    for (const RoomBlock& b : roomBlocks()) w.add(b.box, 0, 5);
    w.prepare();
    return w;
}

}
