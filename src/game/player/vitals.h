// The life and the armor of the player are one number, which the damage takes from; this says how much of each is left.
#pragma once
#include <algorithm>

inline constexpr float kFullLife = 150;  // life and armor added

struct Vitals { float health = 100, armor = 50; };

// mended: health that came back since it was last full. The armor never does. most: what one starts with; over 100 is armor
inline Vitals vitalsOf(float life, float mended = 0, float most = kFullLife) {
    // armor absorbs 66% of the damage until its points run out
    const float left = std::max(life, 0.f), suffered = left >= most ? 0 : most - left + mended, whole = std::max(0.f, most - 100);
    const float armor = whole - std::min(whole, suffered * .66f);
    return {left - armor, armor};
}
