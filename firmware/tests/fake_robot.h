// A robot for the tests of the neck: two servos, a button and a screen, put
// together as in mosaicochan.cc.
#pragma once

#include "fake_scs.h"
#include "servo_neck.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <utility>
#include <vector>

using Neck = ServoNeckT<FakeScs>;

// The button. A finger comes and goes at any microsecond, also in the middle of a step, and
// the chip counts it every time.
class FakeButton {
public:
    // From this time on, and after so many other readings, the task that reads the button loses its
    // turn for so long: before it reads the level, between that and the count, or after both.
    struct Pause {
        int64_t from_us = INT64_MAX;
        int readings = 0;
        int before_ms = 0;
        int between_ms = 0;
        int after_ms = 0;
        std::function<void()> meanwhile = nullptr;  // in the middle of it
    };
    Pause pause;
    // The counter stops at this time, or there is none.
    int64_t counts_until_us = INT64_MAX;
    bool has_counter = true;
    int missed = 0;  // the finger has come or gone so often before the counter started
    bool flutters = false;  // it changes faster than anybody can read it
    // The level in the next readings, whatever the finger does. Nothing counts that.
    std::deque<bool> says;

    void Press() { Plan(fake_now_us(), true); }
    void Release() { Plan(fake_now_us(), false); }
    // The same at a later time. It replaces what was planned for after that.
    void Plan(int64_t at_us, bool down) {
        edges_us_.erase(std::lower_bound(edges_us_.begin(), edges_us_.end(), at_us),
                        edges_us_.end());
        if (IsOdd(edges_us_.size()) != down) {
            edges_us_.push_back(at_us);
        }
    }
    Neck::Button Read() {
        const bool waits = fake_now_us() >= pause.from_us && pause.readings-- == 0;
        const Pause now = waits ? std::exchange(pause, {}) : Pause{};
        Wait(now.before_ms, now);
        flutter_ += flutters || IsOdd(flutter_);  // it ends as it was
        bool down = IsOdd(Edges(fake_now_us()) + flutter_);
        if (!says.empty()) {
            down = says.front();
            says.pop_front();
        }
        Wait(now.between_ms, now);
        // The counter of the chip starts again at 0 when it gets to its limit.
        const size_t counted = Edges(std::min(fake_now_us(), counts_until_us)) + flutter_;
        const int edges = has_counter ? static_cast<int>((32763 + counted - missed) % 32766) : -1;
        Wait(now.after_ms, now);
        return {.down = down, .edges = edges};
    }

private:
    static bool IsOdd(size_t n) { return n % 2 == 1; }
    static void Wait(int ms, const Pause& now) {
        fake_advance_ms(ms / 2);
        if (ms > 0 && now.meanwhile) now.meanwhile();
        fake_advance_ms(ms - ms / 2);
    }
    size_t Edges(int64_t until_us) const {
        const auto later = std::upper_bound(edges_us_.begin(), edges_us_.end(), until_us);
        return static_cast<size_t>(later - edges_us_.begin());
    }

    std::vector<int64_t> edges_us_;  // it is up before the first one
    size_t flutter_ = 0;
};
inline FakeButton button;

// Begin() is up to the test.
struct FakeRobot {
    Neck neck;
    // Whether the screen shows what the neck asks for. A late one still shows the notice from
    // before, because the main task is busy.
    enum class Screen { kShows, kIsDark, kIsLate };
    Screen screen = Screen::kShows;
    int clicks = 0;

    explicit FakeRobot(bool calibrated = true) : neck([] { return button.Read(); }, calibrated) {
        fake_now_us() = 0;
        button = {};
    }

    FakeScs& bus() { return neck.bus_for_test(); }
    void Step() {
        fake_advance_ms(Neck::MOTION_TICK_MS);
        neck.Tick();
        clicks += neck.TakeClick();
        Show();
    }
    void Show() {
        if (screen != Screen::kIsLate) {
            neck.Shown(screen == Screen::kShows ? neck.state().question : 0);
        }
    }
    void Run(int ms) {
        for (const int64_t end = fake_now_us() + ms * 1000; fake_now_us() < end;) Step();
    }
    // Somebody holds the head and presses the button, up to the step that takes hold.
    void PressAlmost() {
        button.Release();
        Step();
        button.Press();
        const int64_t seen_us = fake_now_us() + Neck::MOTION_TICK_MS * 1000;
        while (fake_now_us() + Neck::MOTION_TICK_MS * 1000 < seen_us + Neck::PRESS_MS * 1000) {
            Step();
        }
    }
    bool Press() {
        PressAlmost();
        Step();
        button.Release();
        return neck.torque_on();
    }
    bool Limp() { return !bus().Holding(SERVO_YAW_ID) && !bus().Holding(SERVO_PITCH_ID); }
};
