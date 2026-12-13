#pragma once
#include <cstdint>

namespace catmate {
enum class Phase { Idle, Focus, ShortBreak, LongBreak };

struct Preferences {
    int work = 25, shortBreak = 5, longBreak = 15, rounds = 4;
    bool sound = true;
    unsigned completed = 0;
    int volume = 60;
    bool valid() const {
        return work >= 1 && work <= 99 && shortBreak >= 1 && shortBreak <= 30 &&
               longBreak >= 1 && longBreak <= 60 && rounds >= 1 && rounds <= 8 && volume >= 0 && volume <= 100;
    }
};

class Pomodoro {
public:
    Preferences prefs;
    Phase phase = Phase::Idle;
    bool paused = false;
    unsigned inCycle = 0;
    uint64_t duration = 0;

    explicit Pomodoro(bool quick = false) : quick_(quick) {}

    uint64_t remaining(uint64_t now) const {
        if (phase == Phase::Idle) return length(Phase::Focus);
        if (paused) return held_;
        return end_ > now ? end_ - now : 0;
    }
    void toggle(uint64_t now) {
        if (phase == Phase::Idle) { enter(Phase::Focus, now); return; }
        if (paused) end_ = now + held_;
        else held_ = remaining(now);
        paused = !paused;
    }
    // True only on a naturally completed focus interval. Late UI ticks never
    // retroactively count multiple rounds the user did not experience.
    bool update(uint64_t now) {
        if (phase == Phase::Idle || paused || remaining(now)) return false;
        const bool earned = phase == Phase::Focus;
        if (earned) {
            ++prefs.completed;
            ++inCycle;
            enter(inCycle >= static_cast<unsigned>(prefs.rounds) ? Phase::LongBreak : Phase::ShortBreak, now);
        } else {
            if (phase == Phase::LongBreak) inCycle = 0;
            enter(Phase::Focus, now);
        }
        return earned;
    }
    void skip(uint64_t now) {
        if (phase == Phase::Idle) return;
        if (phase == Phase::LongBreak) inCycle = 0;
        enter(phase == Phase::Focus ? Phase::ShortBreak : Phase::Focus, now);
    }
    void reset() { phase = Phase::Idle; paused = false; inCycle = 0; duration = 0; }
private:
    bool quick_;
    uint64_t end_ = 0, held_ = 0;
    uint64_t length(Phase p) const {
        if (quick_) return p == Phase::Focus ? 10000 : (p == Phase::LongBreak ? 8000 : 5000);
        const int minutes = p == Phase::Focus ? prefs.work : (p == Phase::LongBreak ? prefs.longBreak : prefs.shortBreak);
        return static_cast<uint64_t>(minutes) * 60000;
    }
    void enter(Phase next, uint64_t now) {
        phase = next; paused = false; duration = length(next); end_ = now + duration;
    }
};
}
