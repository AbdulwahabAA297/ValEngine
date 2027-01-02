// Teaches to stand still for the first bullet. Lock: the gun does not fire until one is slow enough. Show: it fires, but a bullet shot on the run does no
// damage. Test: a normal gun, and the numbers at the end. Automatic goes from one to the other by how clean the first bullets are.
#pragma once
#include <deque>

namespace trainer {

class StopTrainer {
public:
    enum Mode { Off, Lock, Show, Test, Automatic };
    static constexpr int kLast = 10, kUp = 9, kDown = 5;  // first bullets: of the last ten, with nine clean ones it goes up, and with five or fewer, down
    int level = Lock;  // of Automatic

    Mode now(Mode chosen) const { return chosen == Automatic ? Mode(level) : chosen; }
    // Whether the gun may fire. wants: the trigger is down; fast: too fast to be accurate.
    bool allows(Mode chosen, bool wants, bool fast);
    // A bullet that was shot. True: it does damage.
    bool bullet(Mode chosen, bool first, bool fast);
    int clean() const;
    int counted() const { return int(last_.size()); }
    bool changed = false;  // the level, since somebody looked
private:
    void count(Mode chosen, bool clean);
    std::deque<bool> last_;
    bool refused_ = false;  // this press of the trigger already counted
};

}
