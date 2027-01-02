// Hands that are not of whoever plays: they show a lesson through the same eyes, with the same rules. A list of moves, one after the other.
#pragma once
#include "trainer/recorder.h"
#include "trainer/rest.h"
#include <optional>
#include <string>
#include <vector>

namespace trainer {

struct Move {
    enum Until { Time, There, Seen, Hidden, Dead, Ground } until = Time;  // Ground: back on it, after having left it
    float seconds = 1;  // as long as it takes, or at most
    std::optional<Vec3> to, look;  // where the feet go, and what the crosshair goes to
    bool walk = false, crouch = false, fire = false, jump = false;
    int ability = -1;  // its key, pressed once; from 0: C, Q, E and X
    bool holds = false;  // the key stays down
    std::string says;
    Vec3 place;  // of Seen and Hidden: a head
};

class Puppet {
public:
    struct Does {
        float forward = 0, side = 0, yaw = 0, pitch = 0;
        bool walk = false, crouch = false, fire = false, jump = false;
        int pressed = -1, down = -1;  // keys of the abilities
    };
    void play(std::vector<Move> moves);
    bool isPlaying() const { return at_ < moves_.size(); }
    // enemies: how many are left
    Does step(const World& world, const Recorder::Me& me, int enemies, float dt);
    const std::string& says() const { return says_; }
private:
    std::vector<Move> moves_;
    size_t at_ = 0;
    float since_ = 0;
    int began_ = 0;  // enemies when this move began
    bool fresh_ = true, left_ = false;  // left_: the ground, in this move
    std::string says_;
};

}
