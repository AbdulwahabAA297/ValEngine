#include "trainer/stop_trainer.h"
#include <algorithm>

namespace trainer {

int StopTrainer::clean() const { return int(std::count(last_.begin(), last_.end(), true)); }

void StopTrainer::count(Mode chosen, bool clean) {
    last_.push_back(clean);
    if (last_.size() > kLast) last_.pop_front();
    if (chosen != Automatic || last_.size() < kLast) return;
    const int good = this->clean(), before = level;
    if (good >= kUp) level = std::min(level + 1, int(Test));
    else if (good <= kDown) level = std::max(level - 1, int(Lock));
    if (level == before) return;
    changed = true;
    last_.clear();
}

bool StopTrainer::allows(Mode chosen, bool wants, bool fast) {
    if (!wants) return refused_ = false, true;
    if (now(chosen) != Lock || !fast) return true;
    if (!refused_) count(chosen, false);  // the mistake was made, although the gun stopped it
    refused_ = true;
    return false;
}

bool StopTrainer::bullet(Mode chosen, bool first, bool fast) {
    const Mode m = now(chosen);
    if (m == Off) return true;
    if (first && !refused_) count(chosen, !fast);
    return m != Show || !fast;
}

}
