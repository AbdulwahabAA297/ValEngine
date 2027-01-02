#include "trainer/viewer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>

namespace trainer {

namespace {
    constexpr float kFollows = 1.5f;  // seconds looking at the floor before going on with somebody alive
    constexpr double kLead = 2500;  // ms before a moment
    constexpr double kStepMs = 1000. / 128;
}

Viewer::Viewer(Match m, std::string f) : match(std::move(m)), file(std::move(f)), play(match) {
    open(0);
    look(match.me() == kNobody ? 0 : match.me());
}

void Viewer::open(int round) {
    play.open(round);
    seek(play.first());
}

void Viewer::seek(double to) {
    ms = std::clamp(to, play.first(), play.last());
    jumped = true;
    stopped = false;
    until_ = -1;
    gone_ = 0;
}

void Viewer::look(int who) {
    seat = std::clamp(who, 0, kSeats - 1);
    flies = false;
    gone_ = 0;
}

void Viewer::fly(const Vec3& from, float towards, float high) {
    flies = true;
    eye = from;
    yaw = towards;
    pitch = high;
}

Vec3 Viewer::eyeOf(int who) const {
    const Seen s = play.at(who, ms);
    if (s.there) return s.feet + Vec3{0, 0, s.eye()};
    const auto& t = play.round().tracks[size_t(who)];
    if (t.empty()) return {};
    const size_t i = Playback::firstAfter(t, ms);
    return t[i ? i - 1 : 0].feet + Vec3{0, 0, 60};
}

int Viewer::nextAlive(int from, int way, bool sameTeam) const {
    for (int k = 1; k <= kSeats; k++) {
        const int who = ((from + way * k) % kSeats + kSeats) % kSeats;
        if (sameTeam && match.fighters[size_t(who)].team != match.fighters[size_t(from)].team) continue;
        if (play.at(who, ms).there) return who;
    }
    return kNobody;
}

void Viewer::show(const Moment& m, const World& world) {
    play.open(m.round);
    seek(m.ms - kLead);
    moment = m;
    seen = false;
    until_ = m.ms;
    paused = false;
    speed = kNormal;
    seat = m.seat;
    flies = false;
    if (!m.outside) return;
    // from where it will be when it stops, from one side and a little over it
    const Seen s = play.at(m.seat, m.ms);
    const Vec3 feet = s.there ? s.feet : play.round().planted ? play.round().plant.at : Vec3{};
    const Lookout l = lookout(world, feet + Vec3{0, 0, 80}, 430, s.yaw + 2.2f);
    fly(l.eye, l.yaw, l.pitch);
}

void Viewer::update(const Input& in, const World&) {
    if (in.pause) paused = stopped ? false : !paused, stopped = false;
    if (in.faster) speed = std::min(speed + 1, int(std::size(kSpeeds)) - 1);
    if (in.slower) speed = std::max(speed - 1, 0);
    if (in.nextRound || in.previousRound) {
        moment.reset();
        // in the middle of a round, back goes to its start first
        const bool restarts = in.previousRound && ms > play.first() + 3000;
        open(play.index() + (in.nextRound ? 1 : restarts ? 0 : -1));
    }
    if (in.back || in.on) {
        const double to = ms + (in.on ? kSkip : -kSkip);
        seek(to);
    }
    if (in.free) {
        if (flies) look(seat);
        else {
            const Seen s = play.at(seat, ms);
            fly(eyeOf(seat), s.there ? s.yaw : in.yaw, s.there ? s.pitch : 0);
        }
    } else if (flies) {
        yaw = in.yaw;
        pitch = in.pitch;
        const float cp = std::cos(pitch), n = std::sqrt(in.forward * in.forward + in.side * in.side + in.up * in.up);
        if (n > 0) {
            const Vec3 way = Vec3{std::cos(yaw) * cp, std::sin(yaw) * cp, std::sin(pitch)} * in.forward + Vec3{-std::sin(yaw), std::cos(yaw), 0} * in.side + Vec3{0, 0, in.up};
            eye = eye + way * ((in.fast ? 2600.f : 900.f) * in.dt / std::max(1.f, n));
        }
    }
    if (in.seat != kNobody) look(in.seat);
    if (in.nextSeat || in.previousSeat)
        if (const int who = nextAlive(seat, in.nextSeat ? 1 : -1, false); who != kNobody) look(who);

    if (!paused) {
        const double before = ms;
        ms = std::min(ms + double(in.dt) * 1000 * double(kSpeeds[speed]), play.last());
        if (until_ >= 0 && before < until_ && ms >= until_) {
            ms = until_;
            until_ = -1;
            paused = stopped = seen = true;
        } else if (ms >= play.last()) {
            // stays at the end of the last round, and the others go on by themselves
            if (play.index() + 1 < int(match.rounds.size()) && !moment) open(play.index() + 1);
            else paused = true;
        }
    }
    if (flies || play.at(seat, ms).there) gone_ = 0;
    else if ((gone_ += paused ? 0 : in.dt) > kFollows && !moment) {
        if (int who = nextAlive(seat, 1, true); who != kNobody) look(who);
        else if (who = nextAlive(seat, 1, false); who != kNobody) look(who);
    }
}

void SpikeReplay::advance(const Playback& play, double ms) {
    const Round& r = play.round();
    if (!r.planted) return;
    for (; at_ + kStepMs <= ms; at_ += kStepMs) {
        const double now = at_ + kStepMs;
        if (!spike_) {
            if (now < r.plant.ms) continue;
            spike_.emplace(SpikeSpot{r.plant.at, r.plant.yaw * 3.14159265f / 180, Spike::kFuse}, true);
            continue;
        }
        // who has it in its hands, and once the file says it is done it goes on until it is done here too
        int who = play.spike(now).who;
        for (const Defuse& d : r.defuses)
            if (d.what == Defuse::Done && d.ms <= now) who = d.who;
        if (who != kNobody) spike_->hold(who);
        spike_->step(1.f / 128);
    }
}

void SpikeReplay::set(const Playback& play, double ms) {
    spike_.reset();
    at_ = play.round().planted ? std::min(ms, double(play.round().plant.ms) - 50) : ms;
    advance(play, ms);
}

void SpikeReplay::step(const Playback& play, double ms) { advance(play, ms); }

Lookout lookout(const World& world, const Vec3& target, float away, float yaw) {
    Lookout best;
    float most = -1;
    for (int k = 0; k < 24; k++) {
        // one side, the other, and each time a little farther from what was asked
        const float a = yaw + float((k + 1) / 2) * (k & 1 ? 1.f : -1.f) * 3.14159265f / 12;
        const Vec3 way{std::cos(a) * .9f, std::sin(a) * .9f, .42f};
        const RayHit h = world.raycast(target, target + way * (away + 20));
        const float free = h.found ? std::max(0.f, (away + 20) * h.t - 20) : away;
        if (free <= most + 20) continue;
        most = free;
        best.eye = target + way * free;
        if (free >= away) break;
    }
    const Vec3 d = target - best.eye;
    best.yaw = std::atan2(d.y, d.x);
    best.pitch = std::atan2(d.z, std::hypot(d.x, d.y));
    return best;
}

bool sameName(std::string_view a, std::string_view b) {
    const auto plain = [](std::string_view s) {
        std::string r;
        for (const char c : s)
            if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z')) r += c;
            else if (c >= 'A' && c <= 'Z') r += char(c - 'A' + 'a');
        return r;
    };
    return plain(a) == plain(b);
}

std::string clockText(double ms) {
    const int s = int(std::max(0., ms) / 1000);
    char t[24];
    std::snprintf(t, sizeof t, "%d:%02d", s / 60, s % 60);
    return t;
}

}
