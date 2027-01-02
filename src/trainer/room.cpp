#include "trainer/room.h"

namespace trainer {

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
    return r;
}

World roomWorld() {
    World w;
    for (const RoomBlock& b : roomBlocks()) w.add(b.box, 0, 5);
    w.prepare();
    return w;
}

}
