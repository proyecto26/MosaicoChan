// Host tests for ServoNeckT with a fake bus: who makes the neck hold the head,
// how it moves, and when it lets go. test_neck_power.cc has the tests for power
// cuts.
#define SERVO_NECK_TESTING 1
#define SERVO_NECK_STAGE 2

#include "fake_robot.h"
#include "test_main.h"

#include <array>

using Torque = Neck::Torque;

namespace {

constexpr uint8_t kBoth[] = {SERVO_YAW_ID, SERVO_PITCH_ID};

int Yaw(int deg) { return Neck::YawDegToPos(deg); }
int Pitch(int deg) { return Neck::PitchDegToPos(deg); }
// The same without the limits, for a head that hangs past them.
int RawPitch(int deg) {
    return Neck::DegToPos(deg, SERVO_PITCH_CENTER_POS, SERVO_PITCH_DIRECTION);
}
// How far a goal may be from where the servo is when it arrives: the limit, and
// what a servo turns while the answer that it goes by gets old.
constexpr int kFurthest = Neck::MAX_LEAD_DEG + 480 * static_cast<int>(Neck::FRESH_MS) / 1000 + 1;

struct Bench : FakeRobot {
    using FakeRobot::FakeRobot;
    void Silence(uint8_t id, bool silent) { bus().read_fails[id] = bus().deaf[id] = silent; }
    void Silence(bool silent) {
        for (uint8_t id : kBoth) Silence(id, silent);
    }
    bool NothingAskedToHold() {
        for (const auto& call : bus().torque_calls) {
            if (call.on) return false;
        }
        return bus().writes.empty();
    }
    // How long it takes from then until the first order that can switch a torque on, or until the
    // neck has the answer to its question. Up to 10 seconds. The neck task may be late.
    int FirstOrderMs(int64_t since_us, int late_ms) {
        while (bus().writes.empty() && fake_now_us() - since_us < 10000000) {
            fake_advance_ms(late_ms);
            Step();
        }
        const int64_t at_us = bus().writes.empty() ? fake_now_us() : bus().writes.front().at_us;
        return static_cast<int>((at_us - since_us) / 1000);
    }
    int AnsweredMs(int64_t since_us) {
        const int64_t end = since_us + 10000000;
        while (neck.state().notice != NeckNotice::kNone && fake_now_us() < end) Step();
        return static_cast<int>((fake_now_us() - since_us) / 1000);
    }
    // How long the neck goes on holding, up to a limit.
    int HeldMs(int limit_ms) {
        const int64_t start = fake_now_us();
        while (neck.torque_on() && fake_now_us() - start < limit_ms * 1000) Step();
        return static_cast<int>((fake_now_us() - start) / 1000);
    }
};

// A neck with both servos at centre that has held the head for a while.
struct Rig : Bench {
    Rig() {
        neck.Begin();
        Press();
        Run(5100);
        bus().Forget();
    }
};

}  // namespace

// ---- start

TEST(nothing_holds_the_head_before_the_neck_starts) {
    Bench bench;
    CHECK(!bench.Press());
    CHECK(!bench.neck.StartMove(0, 0, 1500));
    CHECK(bench.NothingAskedToHold());
}

// The robot was switched on, or it restarted while the servos held the head.
TEST(the_head_starts_limp_and_waits_for_the_button) {
    for (bool held : {false, true}) {
        Bench bench;
        if (held) {
            for (uint8_t id : kBoth) bench.bus().HoldByItself(id);
        }
        bench.neck.Begin();
        CHECK(bench.Limp());
        for (int i = 0; i < 60; ++i) {
            CHECK(!bench.neck.StartMove(0, 0, 1500));
            bench.Run(1000);
        }
        const auto s = bench.neck.state();
        CHECK_EQ(s.servos_found, 2);
        CHECK(!s.holding);
        CHECK(!s.moving);
        CHECK(s.reason == NeckReason::kNotAsked);
        CHECK(s.notice == NeckNotice::kPressToHold);
        CHECK(bench.NothingAskedToHold());
        CHECK(bench.Press());
    }
}

TEST(a_press_holds_both_servos_where_they_are) {
    Bench bench;
    bench.neck.Begin();
    bench.bus().TurnByHand(SERVO_YAW_ID, Yaw(-20));
    bench.bus().TurnByHand(SERVO_PITCH_ID, Pitch(30));
    CHECK(bench.Press());
    bench.Run(4000);
    const auto s = bench.neck.state();
    CHECK(s.holding);
    CHECK(s.reason == NeckReason::kNone);
    CHECK(s.notice == NeckNotice::kNone);
    CHECK(s.yaw_torque == Torque::kOn);
    CHECK(s.pitch_torque == Torque::kOn);
    CHECK_EQ(s.yaw, -20);
    CHECK_EQ(s.pitch, 30);
    for (uint8_t id : kBoth) CHECK(bench.bus().Holding(id));
    CHECK_EQ(bench.bus().LongestJump(), 0);
    CHECK_EQ(bench.bus().At(SERVO_YAW_ID), Yaw(-20));
    CHECK_EQ(bench.bus().At(SERVO_PITCH_ID), Pitch(30));
}

// The frame with torque and goal runs over a register that no document names.
TEST(a_register_without_a_name_keeps_what_it_has) {
    Bench bench;
    bench.neck.Begin();
    for (uint8_t id : kBoth) bench.bus().SetReg41(id, 40 + id);
    CHECK(bench.Press());
    for (uint8_t id : kBoth) CHECK_EQ(bench.bus().Reg41(id), 40 + id);
}

// Nothing is held until both servos have said where they are, so the one that
// answers stays limp too.
TEST(one_silent_servo_keeps_both_limp) {
    for (uint8_t id : kBoth) {
        Bench bench;
        bench.Silence(id, true);
        bench.neck.Begin();
        CHECK(!bench.Press());
        CHECK(!bench.neck.StartMove(0, 0, 1500));
        bench.Run(1500);
        const auto s = bench.neck.state();
        CHECK_EQ(s.servos_found, 1);
        // Nobody knows where this one is, so nobody may make up an angle for it.
        CHECK_EQ(s.yaw_raw, id == SERVO_YAW_ID ? -1 : Yaw(0));
        CHECK_EQ(s.pitch_raw, id == SERVO_PITCH_ID ? -1 : Pitch(0));
        CHECK(!s.holding);
        CHECK(s.reason == NeckReason::kNotAsked);
        CHECK(s.notice == NeckNotice::kKeepOff);
        CHECK(bench.NothingAskedToHold());
        CHECK(bench.Limp());
    }
}

// A board whose neck is not calibrated may not have one.
TEST(a_board_without_servos) {
    for (bool calibrated : {true, false}) {
        Bench bench(calibrated);
        bench.Silence(true);
        bench.neck.Begin();
        bench.Run(1500);
        const auto s = bench.neck.state();
        CHECK_EQ(s.servos_found, 0);
        CHECK(s.yaw_torque == Torque::kUnknown);
        CHECK(s.pitch_torque == Torque::kUnknown);
        CHECK(s.notice == (calibrated ? NeckNotice::kKeepOff : NeckNotice::kNotFound));
        CHECK(!bench.Press());
        CHECK(bench.NothingAskedToHold());
    }
}

// The board restarted while the servos held the head, and it cannot reach one
// of them any more. So that one still pushes, however long it takes.
TEST(a_servo_that_cannot_be_reached_is_told_until_it_lets_go) {
    for (uint8_t id : kBoth) {
        for (bool calibrated : {true, false}) {
            Bench bench(calibrated);
            for (uint8_t servo : kBoth) bench.bus().HoldByItself(servo);
            bench.Silence(id, true);
            bench.neck.Begin();
            bench.Run(20000);
            CHECK(bench.bus().Holding(id));
            CHECK(bench.neck.state().notice == NeckNotice::kKeepOff);
            bench.Silence(id, false);
            bench.Run(1500);
            CHECK(bench.Limp());
            CHECK(bench.neck.state().notice != NeckNotice::kKeepOff);
        }
    }
}

// The numbers in config.h are not from this robot yet. Somebody turns the limp
// head to read its positions, so it must not hold or move for anybody.
TEST(without_calibration_it_only_reads) {
    Bench bench(/*calibrated=*/false);
    for (uint8_t id : kBoth) bench.bus().HoldByItself(id);
    bench.neck.Begin();
    CHECK(bench.Limp());
    CHECK(!bench.Press());
    CHECK(!bench.neck.StartMove(0, 0, 1500));
    bench.bus().TurnByHand(SERVO_YAW_ID, 300);
    bench.bus().TurnByHand(SERVO_PITCH_ID, 800);
    bench.Run(1500);
    const auto s = bench.neck.state();
    CHECK_EQ(s.servos_found, 2);
    CHECK_EQ(s.yaw_raw, 300);
    CHECK_EQ(s.pitch_raw, 800);
    CHECK(s.reason == NeckReason::kNotCalibrated);
    CHECK(s.notice == NeckNotice::kCalibrate);
    CHECK(bench.NothingAskedToHold());
}

// Nobody is asked to turn the head while a servo may still push.
TEST(calibration_waits_until_both_servos_are_limp) {
    for (uint8_t id : kBoth) {
        Bench bench(/*calibrated=*/false);
        for (uint8_t servo : kBoth) bench.bus().HoldByItself(servo);
        bench.bus().deaf[id] = true;
        bench.neck.Begin();
        bench.Run(3000);
        CHECK(bench.neck.state().notice == NeckNotice::kKeepOff);
        bench.bus().deaf[id] = false;
        bench.Run(1500);
        CHECK(bench.Limp());
        CHECK(bench.neck.state().notice == NeckNotice::kCalibrate);
    }
}

// ---- taking hold

// A servo may not take torque and goal in one frame, or only one of them. The goal
// before it or the answer after it may get lost. Then it holds where it is, or the
// neck does not hold at all. It never gets its torque with its old goal, also when
// the neck has held the head somewhere else before.
TEST(a_servo_that_takes_only_a_part_of_the_frame) {
    using Hold = FakeScs::Hold;
    enum class Lost { kNothing, kGoal, kAnswer };
    for (uint8_t id : kBoth) {
        for (Hold hold : {Hold::kTaken, Hold::kRefused, Hold::kOnlyTorque, Hold::kOnlyGoal}) {
            for (int kind = 0; kind < 4; ++kind) {
                const bool goal_turns_torque_on = kind & 1;
                const bool held_before = kind & 2;
                for (Lost lost : {Lost::kNothing, Lost::kGoal, Lost::kAnswer}) {
                    Bench bench;
                    bench.bus().write_turns_torque_on = goal_turns_torque_on;
                    bench.neck.Begin();
                    if (held_before) {
                        CHECK(bench.Press());
                        bench.neck.LetGo();
                    }
                    bench.bus().TurnByHand(SERVO_YAW_ID, Yaw(-30));
                    bench.bus().TurnByHand(SERVO_PITCH_ID, Pitch(30));
                    bench.bus().hold[id] = hold;
                    bench.bus().misses_goals[id] = lost == Lost::kGoal;
                    bench.bus().torque_fails[id] = lost == Lost::kAnswer;
                    const bool holds = lost == Lost::kNothing && hold != Hold::kRefused &&
                                       (hold != Hold::kOnlyGoal || goal_turns_torque_on);
                    CHECK_EQ(bench.Press(), holds);
                    bench.Run(2000);
                    CHECK_EQ(bench.neck.torque_on(), holds);
                    CHECK_EQ(bench.bus().LongestJump(), 0);
                    CHECK_EQ(bench.bus().At(SERVO_YAW_ID), Yaw(-30));
                    CHECK_EQ(bench.bus().At(SERVO_PITCH_ID), Pitch(30));
                    if (!holds) {
                        CHECK(bench.Limp());
                        CHECK(bench.neck.state().reason == NeckReason::kNotConfirmed);
                        CHECK(bench.neck.state().notice == NeckNotice::kPressToHold);
                        bench.bus().hold[id] = Hold::kTaken;
                        bench.bus().misses_goals[id] = bench.bus().torque_fails[id] = false;
                        CHECK(bench.Press());
                    }
                }
            }
        }
    }
}

// The goal that goes out with the torque ends up as another one. The neck asks right after it,
// so the head turns for one question and not for a whole step.
TEST(a_torque_with_another_goal_ends_at_once) {
    for (uint8_t id : kBoth) {
        Bench bench;
        bench.neck.Begin();
        bench.bus().hold[id] = FakeScs::Hold::kOneByteOff;
        bench.bus().Watch();
        CHECK(!bench.Press());
        CHECK(bench.neck.state().reason == NeckReason::kNotConfirmed);
        bench.Run(1000);
        CHECK(bench.Limp());
        CHECK(bench.bus().Furthest() <= 3);
    }
}

// Somebody presses the button. Before the neck takes hold, a servo stops answering, or says that
// it holds. Whether the neck has seen that already or not.
TEST(a_press_needs_two_limp_servos) {
    for (uint8_t id : kBoth) {
        for (bool silent : {true, false}) {
            for (bool seen : {true, false}) {
                Bench bench;
                bench.neck.Begin();
                bench.PressAlmost();
                if (silent) {
                    bench.Silence(id, true);
                } else {
                    bench.bus().deaf[id] = true;
                    bench.bus().HoldByItself(id);
                }
                if (seen) {
                    button.Release();
                    bench.Run(1100);
                    button.Press();
                    bench.Run(3000);
                } else {
                    bench.Step();
                    CHECK(bench.neck.state().reason ==
                          (silent ? NeckReason::kNoAnswer : NeckReason::kNotConfirmed));
                }
                CHECK(bench.NothingAskedToHold());
                CHECK(bench.neck.state().notice == NeckNotice::kKeepOff);
                bench.Silence(id, false);
                bench.Run(1100);
                CHECK(bench.Limp());
                CHECK(bench.Press());
            }
        }
    }
}

// ---- the button

// Short presses add up to nothing. The first order that can switch a torque on goes out when the
// finger has been there for 2 seconds, whenever the neck looks at the button.
TEST(a_press_has_to_last) {
    for (int ms : {1, 200, 1000, 1500, 1999}) {
        Bench bench;
        bench.neck.Begin();
        for (int i = 0; i < 40; ++i) {
            const int64_t down_us = fake_now_us() + 20000 + i * 700;
            button.Plan(down_us, true);
            button.Plan(down_us + ms * 1000, false);
            bench.Run(ms + 80);
        }
        CHECK(bench.NothingAskedToHold());
    }
    for (int phase_us = 0; phase_us < 25000; phase_us += 700) {
        for (int late_ms : {0, 30, 290}) {
            Bench bench;
            bench.neck.Begin();
            bench.Run(1000);
            const int64_t down_us = fake_now_us() + phase_us;
            button.Plan(down_us, true);
            const int ms = bench.FirstOrderMs(down_us, late_ms);
            CHECK(ms >= 2000 && ms <= 2060 + 2 * late_ms);
        }
    }
}

// The button is down from before the robot has started, or from before the screen asked for it.
// Or it is stuck.
TEST(a_press_from_before_does_not_count) {
    for (bool held : {false, true}) {
        for (bool silent : {false, true}) {
            for (int after_ms : {0, 1000}) {
                for (int wait_ms : {500, 3000}) {
                    if (after_ms > 0 && !held && !silent) continue;  // it already asks for it
                    Bench bench;
                    if (held) bench.bus().deaf[SERVO_YAW_ID] = true;
                    if (held) bench.bus().HoldByItself(SERVO_YAW_ID);
                    bench.Silence(SERVO_PITCH_ID, silent);
                    if (after_ms == 0) button.Press();
                    bench.neck.Begin();
                    bench.Run(after_ms);
                    button.Press();
                    bench.Run(wait_ms);
                    bench.bus().deaf[SERVO_YAW_ID] = false;
                    bench.Silence(SERVO_PITCH_ID, false);
                    bench.Run(20000);
                    CHECK(bench.neck.state().notice == NeckNotice::kPressToHold);
                    CHECK(bench.NothingAskedToHold());
                    CHECK(bench.Press());
                }
            }
        }
    }
}

// The finger slips off at any time, and however short: between two steps, in the middle of one, or
// while the neck waits for servos that do not answer. Only the time after that counts.
TEST(a_press_with_a_break_starts_again) {
    for (bool calibrated : {true, false}) {
        for (int first_us = 20000; first_us < 2000000; first_us += 13700) {
            for (int break_us : {2, 12000, 60000}) {
                Bench bench(calibrated);
                bench.Silence(!calibrated);
                bench.neck.Begin();
                bench.Run(1500);
                const int64_t down_us = fake_now_us() + 3000;
                const int64_t again_us = down_us + first_us + break_us;
                button.Plan(down_us, true);
                button.Plan(down_us + first_us, false);
                button.Plan(again_us, true);
                const int ms = bench.AnsweredMs(again_us);
                CHECK(ms >= 2000 && ms <= 2200);
            }
        }
    }
}

// Nothing gets any time for a while, and the finger leaves for a moment just then.
TEST(a_break_that_no_task_sees) {
    for (int after_ms : {100, 800, 1600, 1950}) {
        for (int break_ms : {1, 100, 290}) {
            Bench bench;
            bench.neck.Begin();
            bench.Run(1000);
            button.Press();
            bench.Run(after_ms);
            const int64_t back_us = fake_now_us() + 295000;
            button.Plan(back_us - break_ms * 1000, false);
            button.Plan(back_us, true);
            fake_advance_ms(300);
            const int ms = bench.AnsweredMs(back_us);
            CHECK(ms >= 2000 && ms <= 2060);
        }
    }
}

// The task of the neck loses its turn for 0.3 s in the middle of a look at the button, which reads
// it twice. Just then the finger comes, leaves, or leaves for a moment.
TEST(a_look_that_takes_long) {
    for (bool calibrated : {true, false}) {
        for (int where = 0; where < 6; ++where) {
            for (int after_ms : {0, 300, 1000, 1500, 1900, 1950}) {
                for (int break_ms : {1, 100, 100000}) {
                    Bench bench(calibrated);
                    bench.Silence(!calibrated);
                    bench.neck.Begin();
                    bench.Run(1500);
                    if (after_ms > 0) {
                        button.Press();
                        bench.Run(after_ms);
                    }
                    button.pause = {.from_us = fake_now_us(),
                                    .readings = where / 3,
                                    .before_ms = where % 3 == 0 ? 300 : 0,
                                    .between_ms = where % 3 == 1 ? 300 : 0,
                                    .after_ms = where % 3 == 2 ? 300 : 0};
                    const auto asks = bench.neck.state().notice;
                    const int64_t up_us = fake_now_us() + 200000;
                    const int64_t back_us = up_us + break_ms * 1000;
                    button.Plan(up_us, false);
                    button.Plan(back_us, true);
                    if (break_ms > 300) {
                        bench.Run(5000);
                        CHECK(bench.neck.state().notice == asks);
                        CHECK(bench.NothingAskedToHold());
                    } else {
                        const int ms = bench.AnsweredMs(back_us);
                        CHECK(ms >= 2000 && ms <= 2360);
                    }
                }
            }
        }
    }
}

// The finger stays on the button, whatever happens after it. That does not hold the head again.
TEST(a_press_counts_once) {
    for (int reason = 0; reason < 3; ++reason) {
        Bench bench;
        bench.neck.Begin();
        bench.PressAlmost();
        if (reason == 0) bench.bus().TurnByHand(SERVO_PITCH_ID, RawPitch(70));
        bench.Step();
        CHECK_EQ(bench.neck.torque_on(), reason != 0);
        bench.Run(1000);
        if (reason == 0) bench.bus().TurnByHand(SERVO_PITCH_ID, RawPitch(0));
        if (reason == 1) bench.neck.LetGo();
        if (reason == 2) bench.bus().Block(SERVO_YAW_ID, Yaw(40));
        bench.Run(1000);
        bench.bus().Unblock(SERVO_YAW_ID);
        bench.bus().Forget();
        bench.Run(20000);
        CHECK(bench.NothingAskedToHold());
        CHECK(bench.Limp());
        CHECK(bench.Press());
    }
}

// A tool lets go while somebody presses the button, at any time up to the step that would take
// hold. They have to press it again.
TEST(letting_go_cancels_a_press) {
    for (int ms = 0; ms < static_cast<int>(Neck::PRESS_MS); ms += 100) {
        Bench bench;
        bench.neck.Begin();
        bench.Step();
        button.Press();
        bench.Run(ms);
        bench.neck.LetGo();
        bench.Run(5000);
        CHECK(bench.NothingAskedToHold());
        CHECK(bench.Limp());
        CHECK(bench.Press());
    }
}

// It was let go before the press, but the screen still shows the question from before that. Or the
// screen has the new one right after the finger has come, and nothing has looked at the button yet.
TEST(a_press_for_an_older_question_does_not_count) {
    for (bool screen_is_late : {true, false}) {
        Bench bench;
        bench.neck.Begin();
        bench.Run(500);
        if (screen_is_late) {
            bench.screen = FakeRobot::Screen::kIsLate;
            bench.neck.LetGo();
            button.Press();
            bench.Run(3000);
            bench.screen = FakeRobot::Screen::kShows;
        } else {
            button.Press();
            bench.neck.LetGo();
            bench.Show();
        }
        bench.Run(3000);
        CHECK(bench.NothingAskedToHold());
        CHECK(bench.Press());
    }
}

// Nobody can read what the neck asks for, so the press was for something else. The screen was dark
// when the press began, or it still showed an older text.
TEST(a_press_without_the_question_on_the_screen) {
    for (auto screen : {FakeRobot::Screen::kIsDark, FakeRobot::Screen::kIsLate}) {
        for (bool worked_before : {false, true}) {
            for (bool calibrated : {true, false}) {
                if (worked_before && screen == FakeRobot::Screen::kIsLate) continue;
                Bench bench(calibrated);
                bench.Silence(!calibrated);
                if (!worked_before) bench.screen = screen;
                bench.neck.Begin();
                bench.Run(1500);
                bench.screen = screen;
                bench.Run(200);
                const auto asks = bench.neck.state().notice;
                button.Press();
                bench.Run(1000);
                bench.screen = FakeRobot::Screen::kShows;
                bench.Run(10000);
                CHECK(bench.neck.state().notice == asks);
                CHECK(bench.NothingAskedToHold());
                bench.Press();
                CHECK(bench.neck.state().notice == NeckNotice::kNone);
            }
        }
    }
}

// The screen gets dark at any time of a press, maybe only for a moment.
TEST(the_dark_cancels_a_press) {
    for (int lit_ms = 0; lit_ms < 2000; lit_ms += 130) {
        for (int dark_ms : {0, 30, 1500}) {
            Bench bench;
            bench.neck.Begin();
            bench.Run(1500);
            button.Press();
            bench.Run(lit_ms);
            bench.screen = FakeRobot::Screen::kIsDark;
            bench.Show();
            bench.Run(dark_ms);
            bench.screen = FakeRobot::Screen::kShows;
            bench.Show();
            bench.Run(5000);
            CHECK(bench.NothingAskedToHold());
            CHECK(bench.Press());
        }
    }
}

// The same in the middle of the step that takes hold, after any of its commands.
TEST(nothing_takes_hold_in_the_dark) {
    int held = 0;
    for (int commands = 0; commands < 30; ++commands) {
        Bench bench;
        bench.neck.Begin();
        bench.PressAlmost();
        int orders = -1;
        const auto count = [&bench] {
            int n = static_cast<int>(bench.bus().writes.size());
            for (const auto& call : bench.bus().torque_calls) n += call.on;
            return n;
        };
        bench.bus().event = {commands, [&] {
                                 bench.neck.Shown(0);
                                 orders = count();
                             }};
        bench.Step();
        CHECK(orders < 0 || count() == orders);
        CHECK(bench.neck.torque_on() || bench.Limp());
        held += bench.neck.torque_on();
    }
    CHECK(held > 0 && held < 25);
}

// One answer gets lost or is wrong while somebody presses the button, and the next ones are fine.
// Nobody knows what has happened to the head, so it takes another press.
TEST(a_fault_cancels_a_press) {
    for (int after_ms = 0; after_ms < 2000; after_ms += 90) {
        for (int which = 0; which < 4; ++which) {
            for (bool lost : {true, false}) {
                Bench bench;
                bench.neck.Begin();
                bench.Run(1500);
                button.Press();
                bench.Run(after_ms);
                if (lost) {
                    bench.bus().commands_until_lost = which;
                } else {
                    bench.bus().wrong = {kBoth[which % 2], 700, which / 2, 1};
                }
                bench.Run(6000);
                CHECK(bench.neck.state().notice == NeckNotice::kPressToHold);
                CHECK(bench.NothingAskedToHold());
                CHECK(bench.Press());
            }
        }
    }
}

// A click starts a talk or opens the setup portal. The neck may have had no time to look at the
// button during the press, or after it, and its counter may stand still.
TEST(a_long_press_is_no_click) {
    for (bool calibrated : {true, false}) {
        for (int seen = 0; seen < 5; ++seen) {
            Bench bench(calibrated);
            if (seen == 4) button.counts_until_us = 0;
            const bool sees_it_come = seen & 1 || seen == 4, sees_it_go = seen & 2 || seen == 4;
            bench.neck.Begin();
            bench.Run(300);
            for (int ms : {200, 1600, 50, 1200, 3000, 200, 1600, 1600}) {
                bench.clicks = 0;
                button.Press();
                sees_it_come ? bench.Run(ms) : fake_advance_ms(ms);
                CHECK_EQ(bench.clicks, 0);
                button.Release();
                sees_it_go ? bench.Run(200) : fake_advance_ms(200);
                bench.Run(300);
                CHECK_EQ(bench.clicks, sees_it_come && seen != 4 && ms < 1500);
                bench.Run(1000);
                CHECK_EQ(bench.clicks, sees_it_come && seen != 4 && ms < 1500);
            }
        }
    }
}

// It is one as soon as the button is at rest again, and only then.
TEST(a_short_press_is_a_click) {
    Bench bench;
    bench.neck.Begin();
    bench.Run(300);
    for (int ms = 45; ms < 1450; ms += 5) {
        bench.clicks = 0;
        button.Press();
        button.Plan(fake_now_us() + ms * 1000, false);
        bench.Run(ms + Neck::REST_MS - 20);
        CHECK_EQ(bench.clicks, 0);
        bench.Run(60);
        CHECK_EQ(bench.clicks, 1);
        bench.Run(300);
        CHECK_EQ(bench.clicks, 1);
    }
}

// A finger that is on the button when the robot starts may have been there for long. The next one
// is a click again, also when the counter has started after the first one came.
TEST(a_press_from_before_the_start_is_no_click) {
    for (int missed : {0, 1}) {
        Bench bench;
        button.Press();
        button.missed = missed;
        bench.neck.Begin();
        bench.Run(600);
        button.Release();
        bench.Run(1000);
        CHECK_EQ(bench.clicks, 0);
        button.Press();
        bench.Run(200);
        button.Release();
        bench.Run(600);
        CHECK_EQ(bench.clicks, 1);
    }
}

// The contact bounces when the finger leaves, and that looks like a second, short press. It ends
// whenever it likes, and the neck sees all of it, a part or nothing.
TEST(a_bounce_after_a_long_press_is_no_click) {
    for (int press_ms : {300, 1600, 2500}) {
        for (int up_ms : {1, 20, 60, 170}) {
            for (int down_us : {2, 900, 5000, 30000, 45000, 90000}) {
                for (int seen = 0; seen < 8; ++seen) {
                    Bench bench;
                    const auto wait = [&](int ms, bool sees) {
                        sees ? bench.Run(ms) : fake_advance_ms(ms);
                    };
                    bench.neck.Begin();
                    bench.Run(300);
                    button.Press();
                    wait(press_ms, seen & 1);
                    button.Release();
                    wait(up_ms, seen & 2);
                    button.Press();
                    button.Plan(fake_now_us() + down_us, false);
                    wait(400, seen & 4);
                    bench.Run(600);
                    // All of it may be one short press of which the neck has seen only the end.
                    const bool touched = seen & 1 || (seen & 4 && down_us > 40000);
                    CHECK_EQ(bench.clicks, press_ms < 1500 && touched);
                }
            }
        }
    }
}

// Noise on the wire of the button, also right after a press, at any moment between two looks.
TEST(noise_is_no_click) {
    for (int press_ms : {0, 200, 2100}) {
        for (int from_us = 0; from_us < 20000; from_us += 700) {
            for (int down_us : {2, 1000, 9000}) {
                Bench bench;
                bench.neck.Begin();
                bench.Run(300);
                if (press_ms > 0) button.Press();
                bench.Run(press_ms);
                button.Release();
                bench.Run(300);
                CHECK_EQ(bench.clicks, press_ms == 200);
                for (int i = 0; i < 5; ++i) {
                    const int64_t at_us = fake_now_us() + from_us;
                    button.Plan(at_us, true);
                    button.Plan(at_us + down_us, false);
                    bench.Run(40 + 90 * i);
                }
                bench.Run(600);
                CHECK_EQ(bench.clicks, press_ms == 200);
            }
        }
    }
}

// The counter stands still after a click, and the neck sees nothing of the long press after it, a
// part of it, or all.
TEST(no_click_from_a_press_that_nobody_has_seen) {
    for (int stops_after_ms : {0, 100, 300, 1000}) {
        for (int seen = 0; seen < 4; ++seen) {
            Bench bench;
            bench.neck.Begin();
            bench.Run(300);
            button.Press();
            bench.Run(200);
            button.Release();
            bench.Run(300);
            CHECK_EQ(bench.clicks, 1);
            button.counts_until_us = fake_now_us() + stops_after_ms * 1000;
            bench.Run(300);
            button.Press();
            seen & 1 ? bench.Run(2500) : fake_advance_ms(2500);
            button.Release();
            seen & 2 ? bench.Run(300) : fake_advance_ms(300);
            bench.Run(1000);
            CHECK_EQ(bench.clicks, 1);
        }
    }
}

// Nobody knows what the button does when its counter stops, before or during a press, or is not
// there at all. So a press is no click then, and neither is noise that comes at every look.
TEST(no_click_without_a_counter) {
    for (int press_ms : {1, 45, 200, 1600}) {
        for (int presses = 1; presses <= 4; ++presses) {
            for (int stops_us = 9500; stops_us < 110000; stops_us += 2500) {
                Bench bench;
                bench.neck.Begin();
                bench.Run(300);
                const int64_t start_us = fake_now_us();
                int64_t end_us = start_us;
                for (int i = 0; i < presses; ++i) {
                    const int64_t at_us = std::max(start_us + 20000 * (i + 1), end_us + 500);
                    button.Plan(at_us - 500, true);
                    button.Plan(end_us = at_us - 500 + press_ms * 1000, false);
                }
                button.counts_until_us = start_us + stops_us;
                button.has_counter = stops_us > 10000;
                bench.Run(static_cast<int>((end_us - start_us) / 1000) + 600);
                // All of it may have been over before the counter stopped.
                const bool counted = end_us <= button.counts_until_us && button.has_counter;
                CHECK_EQ(bench.clicks, counted && press_ms == 45);
                bench.clicks = 0;
                for (int ms : {200, 50, 1600}) {
                    button.Press();
                    bench.Run(ms);
                    button.Release();
                    bench.Run(600);
                }
                CHECK_EQ(bench.clicks, 0);
            }
        }
    }
}

// Right after a short press the counter stops, and the neck gets no time while a long one follows.
TEST(a_long_press_behind_a_short_one_is_no_click) {
    for (int seen_ms : {0, 10, 20, 60, 150}) {
        for (int gap_ms : {1, 20, 80, 180}) {
            for (bool stops : {true, false}) {
                Bench bench;
                bench.neck.Begin();
                bench.Run(300);
                button.Press();
                bench.Run(60);
                button.Release();
                if (stops) button.counts_until_us = fake_now_us() + 500;
                bench.Run(std::min(seen_ms, gap_ms));
                const int64_t next_us = fake_now_us() + (gap_ms - std::min(seen_ms, gap_ms)) * 1000;
                button.Plan(next_us, true);
                button.Plan(next_us + 1800000, false);
                fake_advance_ms(2000);
                bench.Run(1000);
                CHECK_EQ(bench.clicks, 0);
            }
        }
    }
}

// One look sees no more than a moment, and two at the same time are no better.
TEST(a_click_takes_two_looks) {
    for (int looks : {1, 2, 5}) {
        Bench bench;
        bench.neck.Begin();
        bench.Run(300);
        button.Press();
        for (int i = 0; i < looks; ++i) bench.neck.Tick();
        fake_advance_ms(5);
        button.Release();
        bench.Run(600);
        CHECK_EQ(bench.clicks, 0);
    }
}

// The robot does something else from some moment of a press on, or right before it.
TEST(an_ignored_press_is_no_click) {
    for (int from_ms = -60; from_ms < 380; from_ms += 20) {
        Bench bench;
        bench.neck.Begin();
        bench.Run(300);
        button.Plan(fake_now_us() + 65000, true);
        button.Plan(fake_now_us() + 265000, false);
        bench.Run(60 + from_ms);
        bench.neck.IgnorePress();
        bench.Run(1000 - from_ms);
        // That is over with the next look at the button at rest.
        CHECK_EQ(bench.clicks, from_ms < 0);
        bench.clicks = 0;
        button.Press();
        bench.Run(100);
        button.Release();
        bench.Run(600);
        CHECK_EQ(bench.clicks, 1);
    }
}

// The contact bounces faster than the neck can read it, in any look of a press.
TEST(a_click_survives_a_look_at_a_bounce) {
    for (int look = 1; look < 14; ++look) {
        Bench bench;
        bench.neck.Begin();
        bench.Run(300);
        button.Press();
        button.Plan(fake_now_us() + 200000, false);
        for (int i = 1; i < 14; ++i) {
            button.flutters = i == look;
            bench.Step();
        }
        button.flutters = false;
        bench.Run(600);
        CHECK_EQ(bench.clicks, 1);
    }
}

// The neck already holds the head when its counter stops, and then the finger leaves.
TEST(it_still_moves_when_the_counter_stops) {
    Bench bench;
    bench.neck.Begin();
    bench.PressAlmost();
    bench.Step();
    CHECK(bench.neck.torque_on());
    button.counts_until_us = fake_now_us() - 1;  // so it misses that the finger leaves
    button.Release();
    bench.Run(Neck::STILL_AT_FIRST_MS + 100);
    CHECK(bench.neck.StartMove(20, 0, 500));
}

// Whoever takes the clicks may come late. It gets one for all of them.
TEST(a_click_waits_until_it_is_taken) {
    Bench bench;
    bench.neck.Begin();
    bench.Run(300);
    for (int presses : {1, 3}) {
        for (int i = 0; i < presses; ++i) {
            for (int ms = 0; ms < 1200; ms += 20) {
                if (ms == 0) button.Press();
                if (ms == 200) button.Release();
                fake_advance_ms(20);
                bench.neck.Tick();
            }
        }
        CHECK(bench.neck.TakeClick());
        CHECK(!bench.neck.TakeClick());
    }
}

// The contact flutters in the last look, and is down again at the end of it.
TEST(a_contact_that_flutters_holds_nothing) {
    Bench bench;
    bench.neck.Begin();
    bench.PressAlmost();
    button.says = {true, false, true, false, true};
    bench.Step();
    CHECK(!bench.neck.torque_on());
    CHECK(bench.NothingAskedToHold());
    bench.Run(1900);
    CHECK(bench.NothingAskedToHold());
    bench.Run(200);
    CHECK(bench.neck.torque_on());
}

// A button that never stops changing does not keep the neck from letting go, and holds nothing.
TEST(a_button_that_flutters) {
    for (bool by_tool : {true, false}) {
        Rig rig;
        button.flutters = true;
        if (by_tool) {
            CHECK(rig.neck.LetGo().ok());
        } else {
            rig.bus().CutPower(SERVO_YAW_ID);
        }
        rig.Run(300);
        CHECK(!rig.neck.torque_on());
        CHECK(rig.Limp());
        rig.bus().RestorePower(SERVO_YAW_ID);
        rig.bus().Forget();
        rig.Run(1500);
        rig.Run(10000);
        CHECK_EQ(rig.clicks, 0);
        CHECK(rig.NothingAskedToHold());
        button.flutters = false;
        button.Release();
        rig.Run(500);
        CHECK(rig.Press());
    }
}

// Nothing counts the presses any more, or nothing ever did. The neck could not tell one from two,
// so none that comes after that holds the head.
TEST(a_counter_that_stops) {
    for (int taps = 0; taps < 3; ++taps) {
        for (bool in_a_press : {false, true}) {
            for (bool has_counter : {true, false}) {
                Bench bench;
                button.has_counter = has_counter || taps > 0;
                bench.neck.Begin();
                bench.Run(1000);
                for (int i = 0; i < taps; ++i) {
                    button.Press();
                    bench.Run(300);
                    button.Release();
                    bench.Run(300);
                }
                if (in_a_press) {
                    button.Press();
                    bench.Run(300);
                }
                button.counts_until_us = fake_now_us();
                button.has_counter = has_counter;
                // The one that goes on has been counted. Without an answer nobody knows that.
                if (!has_counter) bench.Run(4000);
                button.Release();
                bench.Run(300);
                for (int i = 0; i < 5; ++i) {
                    button.Press();
                    bench.Run(3000);
                    button.Release();
                    bench.Run(100 + 90 * i);
                }
                CHECK(bench.NothingAskedToHold());
                CHECK(bench.Limp());
                CHECK(bench.neck.state().notice == NeckNotice::kPressToHold);
                button.has_counter = true;
                button.counts_until_us = INT64_MAX;
                CHECK(bench.Press());
            }
        }
    }
}

// A step takes longer while the servos do not answer. The press hardly does.
TEST(a_press_takes_as_long_without_servos) {
    for (int phase_ms = 0; phase_ms < 1000; phase_ms += 7) {
        Bench bench(/*calibrated=*/false);
        bench.Silence(true);
        bench.neck.Begin();
        bench.Run(5000);
        const int64_t down_us = fake_now_us() + phase_ms * 1000;
        button.Plan(down_us, true);
        const int ms = bench.AnsweredMs(down_us);
        CHECK(ms >= 2000 && ms <= 2300);
    }
}

// The finger leaves while the neck takes hold, or while the neck task has to wait meanwhile, and it
// may be back by then. No order that can switch a torque on goes out after the finger has left.
TEST(no_torque_without_a_finger_on_the_button) {
    int held = 0, let_go = 0;
    for (int commands = 0; commands < 30; ++commands) {
        for (int wait_ms : {0, 40, 250}) {
            for (int back_us : {0, 2, 12000, 30000}) {
                for (int leaves_after_us = 0; leaves_after_us < 30000; leaves_after_us += 400) {
                    Bench bench;
                    bench.neck.Begin();
                    bench.PressAlmost();
                    fake_advance_ms(Neck::MOTION_TICK_MS);
                    bench.bus().cut = {commands, FakeScs::kNobody, false, wait_ms};
                    const int64_t up_us = fake_now_us() + leaves_after_us;
                    button.Plan(up_us, false);
                    if (back_us > 0) button.Plan(up_us + back_us, true);
                    bench.neck.Tick();
                    const int64_t last_us = up_us + bench.bus().command_us;
                    for (const auto& w : bench.bus().writes) CHECK(w.at_us <= last_us);
                    for (const auto& c : bench.bus().torque_calls) {
                        CHECK(!c.on || c.at_us <= last_us);
                    }
                    CHECK(bench.neck.torque_on() || bench.Limp());
                    CHECK_EQ(bench.bus().LongestJump(), 0);
                    ++(bench.neck.torque_on() ? held : let_go);
                }
            }
        }
    }
    CHECK(held > 300);
    CHECK(let_go > 300);
}

// The same, and the task loses its turn at any of its looks at the button during that step. An
// order goes out at most FRESH_MS after the finger has left. Then the neck lets go again.
TEST(no_torque_after_a_look_that_takes_long) {
    int held = 0, let_go = 0, late = 0;
    for (int readings = 0; readings < 14; ++readings) {
        for (int where = 0; where < 3; ++where) {
            for (int ms : {2, 8, 14, 300}) {
                for (bool comes_back : {false, true}) {
                    Bench bench;
                    bench.neck.Begin();
                    bench.PressAlmost();
                    fake_advance_ms(Neck::MOTION_TICK_MS);
                    int64_t left_us = INT64_MAX / 2;
                    button.pause = {.from_us = fake_now_us(),
                                    .readings = readings,
                                    .before_ms = where == 0 ? ms : 0,
                                    .between_ms = where == 1 ? ms : 0,
                                    .after_ms = where == 2 ? ms : 0,
                                    .meanwhile = [&left_us, comes_back] {
                                        left_us = fake_now_us();
                                        button.Release();
                                        if (comes_back) button.Plan(left_us + 500, true);
                                    }};
                    bench.neck.Tick();
                    int64_t last_us = 0;
                    for (const auto& w : bench.bus().writes) last_us = w.at_us;
                    for (const auto& c : bench.bus().torque_calls) {
                        if (c.on) last_us = std::max(last_us, c.at_us);
                    }
                    last_us -= bench.bus().command_us;
                    CHECK(last_us <= left_us + Neck::FRESH_MS * 1000);
                    CHECK(last_us <= left_us || !bench.neck.torque_on());
                    CHECK(bench.neck.torque_on() || bench.Limp());
                    CHECK_EQ(bench.bus().LongestJump(), 0);
                    late += last_us > left_us;
                    ++(bench.neck.torque_on() ? held : let_go);
                }
            }
        }
    }
    CHECK(held > 30);
    CHECK(let_go > 200);
    CHECK(late > 0);
}

// It loses its turn right before it sends one of the four orders, and nothing can stop that one any
// more. By then the finger has left, or somebody has turned the head. The neck lets go right after
// it.
TEST(an_order_that_goes_out_too_late) {
    enum Finger { kStays, kLeaves, kLeavesForAMoment };
    for (int i = 0; i < 2 * 4 * 3 * 2 * 3; ++i) {
        const int orders = i % 4, ms = std::array{1, 300, 5000}[i / 4 % 3];
        const int turned_steps = i / 12 % 2 * Neck::Steps(40);
        const Finger finger = std::array{kStays, kLeaves, kLeavesForAMoment}[i / 24 % 3];
        bool holds = finger == kStays;
        Bench bench;
        auto& bus = bench.bus();
        bus.write_turns_torque_on = i / 72;
        bench.neck.Begin();
        bench.PressAlmost();
        bus.late = {orders, ms, [&] {
                        if (finger != kStays) button.Release();
                        if (finger == kLeavesForAMoment) button.Plan(fake_now_us() + 500, true);
                        for (uint8_t id : kBoth) {
                            if (turned_steps == 0 || bus.Holding(id)) continue;
                            bus.TurnByHand(id, bus.At(id) + turned_steps);
                            holds = false;
                        }
                        bus.Watch();
                    }};
        bench.Step();
        CHECK_EQ(bus.late.orders, -1);
        CHECK(bus.Furthest() <= 2);
        CHECK_EQ(bench.neck.torque_on(), holds);
        CHECK_EQ(bench.Limp(), !holds);
        bench.Run(5000);
        CHECK_EQ(bench.Limp(), !holds);
    }
}

// The neck counts milliseconds in 32 bits. After 49.7 days they start again at 0.
TEST(a_press_after_many_days) {
    for (int before_ms : {3000, 1000, 10}) {
        Bench bench;
        bench.neck.Begin();
        fake_now_us() = ((int64_t{1} << 32) - before_ms) * 1000;
        bench.Step();
        button.Press();
        const int ms = bench.FirstOrderMs(fake_now_us(), 0);
        CHECK(ms >= 2000 && ms <= 2060);
        bench.Run(6000);
        CHECK(bench.neck.torque_on());
    }
}

// A board without a neck shows that it has found no servos, until somebody presses the button for
// as long. When a servo answers after all, there is a neck.
TEST(a_press_says_that_there_is_no_neck) {
    Bench bench(/*calibrated=*/false);
    bench.Silence(true);
    bench.neck.Begin();
    button.Press();
    bench.Run(1500);
    button.Release();
    bench.Run(60000);
    CHECK(bench.neck.state().notice == NeckNotice::kNotFound);
    button.Press();
    bench.Run(3000);
    CHECK(bench.neck.state().notice == NeckNotice::kNone);
    button.Release();
    bench.Run(60000);
    CHECK(bench.neck.state().notice == NeckNotice::kNone);
    CHECK(bench.NothingAskedToHold());
    bench.Silence(SERVO_YAW_ID, false);
    bench.Run(1100);
    CHECK(bench.neck.state().notice == NeckNotice::kKeepOff);
    bench.Silence(SERVO_PITCH_ID, false);
    bench.Run(1100);
    CHECK(bench.neck.state().notice == NeckNotice::kCalibrate);
}

// Whoever presses the button still has a hand on the head, and for a while after that.
TEST(nothing_moves_the_head_right_after_a_press) {
    for (int stays_ms : {0, 1000, 4900, 30000}) {
        Bench bench;
        bench.neck.Begin();
        bench.PressAlmost();
        bench.Step();
        CHECK(bench.neck.torque_on());
        bench.bus().Forget();
        for (const int64_t end = fake_now_us() + stays_ms * 1000; fake_now_us() < end;) {
            CHECK(!bench.neck.StartMove(30, 10, 200));
            bench.Step();
        }
        button.Release();
        const int64_t start = fake_now_us();
        while (!bench.neck.StartMove(30, 10, 200) && fake_now_us() - start < 10000000) {
            CHECK(bench.bus().writes.empty());
            bench.Step();
        }
        const int64_t ms = (fake_now_us() - start) / 1000;
        CHECK(ms >= 5000 && ms <= 5060);
        // From then on a press is for a talk, and the head goes on.
        button.Press();
        bench.Run(100);
        CHECK(bench.neck.StartMove(-30, 0, 200));
    }
}

// A servo gets a torque by itself in the middle of that, or says something else than on and off.
// The neck gives it no order any more once it has heard of it. Its own first order may switch the
// torque on, so that alone is no reason to stop.
TEST(a_torque_that_comes_too_early) {
    for (uint8_t id : kBoth) {
        for (uint8_t torque : {1, 2}) {
            for (bool turns_on : {true, false}) {
                for (int commands = 0; commands < 30; ++commands) {
                    Bench bench;
                    bench.bus().write_turns_torque_on = turns_on;
                    bench.neck.Begin();
                    bench.PressAlmost();
                    bench.bus().event = {commands, [&] { bench.bus().SetTorque(id, torque); }};
                    bench.Step();
                    CHECK_EQ(bench.bus().orders_in_spite_of_torque, 0);
                    CHECK(bench.neck.torque_on() || bench.Limp());
                }
            }
        }
    }
}

// Up to three wrong answers in a row while the neck takes hold, to any of its
// questions.
TEST(a_wrong_position_is_not_held) {
    for (uint8_t id : kBoth) {
        for (int wrong : {450, 540, 1023}) {
            for (int after = 0; after < 10; ++after) {
                for (int times : {1, 2, 3}) {
                    Bench bench;
                    bench.neck.Begin();
                    bench.PressAlmost();
                    bench.bus().wrong = {id, wrong, after, times};
                    bench.Step();
                    CHECK_EQ(bench.bus().LongestJump(), 0);
                    CHECK_EQ(bench.bus().At(id), Yaw(0));
                }
            }
        }
    }
}

// The head hangs just out of reach. The first answers are off by as much as two
// readings of a servo may differ, and they would be within reach.
TEST(the_reach_goes_by_the_last_answer) {
    Bench bench;
    bench.neck.Begin();
    bench.bus().TurnByHand(SERVO_PITCH_ID, RawPitch(HOLD_PITCH_MAX + Neck::SAME_DEG));
    bench.PressAlmost();
    bench.bus().wrong = {SERVO_PITCH_ID, RawPitch(HOLD_PITCH_MAX), 0, 2};
    bench.Step();
    CHECK(!bench.neck.torque_on());
    CHECK(bench.NothingAskedToHold());
}

// Where the printed parts cannot be: the calibration is wrong, or a horn slipped.
TEST(a_head_out_of_reach_is_not_held) {
    for (int deg : {-25, 55, 70}) {
        Bench bench;
        bench.neck.Begin();
        bench.bus().TurnByHand(SERVO_PITCH_ID, RawPitch(deg));
        CHECK(!bench.Press());
        CHECK(bench.neck.state().reason == NeckReason::kOutOfReach);
        CHECK(bench.neck.state().notice == NeckNotice::kPressToHold);
        bench.Run(3000);
        CHECK(bench.NothingAskedToHold());

        bench.bus().TurnByHand(SERVO_PITCH_ID, RawPitch(30));
        CHECK(bench.Press());
    }
}

// So the screen does not ask for a press that could not help.
TEST(a_position_that_makes_no_sense_is_no_answer) {
    for (bool calibrated : {true, false}) {
        for (int wrong : {1024, 2047, 65535}) {
            Bench bench(calibrated);
            bench.neck.Begin();
            bench.bus().wrong = {SERVO_YAW_ID, wrong};
            CHECK(!bench.Press());
            CHECK_EQ(bench.neck.state().yaw_raw, -1);
            CHECK(bench.neck.state().notice == NeckNotice::kKeepOff);
            CHECK(bench.NothingAskedToHold());
            bench.bus().wrong = {};
            bench.Run(1100);
            CHECK(bench.neck.state().yaw_raw >= 0);
            CHECK_EQ(bench.Press(), calibrated);
        }
    }
}

// The answers take so long that nobody knows whether the servo still is where it
// said. Then no order goes out.
TEST(a_bus_that_is_too_slow_moves_nothing) {
    Bench bench;
    bench.neck.Begin();
    bench.bus().command_us = 6000;
    CHECK(!bench.Press());
    CHECK(bench.NothingAskedToHold());

    Rig rig;
    rig.neck.StartMove(60, 30, 2000);
    rig.Run(300);
    rig.bus().command_us = 6000;
    rig.bus().Forget();
    rig.Run(500);
    CHECK(rig.NothingAskedToHold());
    CHECK(rig.neck.state().reason == NeckReason::kNoAnswer);
    CHECK(rig.Limp());
}

// ---- moves

TEST(a_move_reaches_its_target) {
    Rig rig;
    CHECK(rig.neck.StartMove(30, 10, 200));
    rig.Run(300);
    const auto s = rig.neck.state();
    CHECK(!s.moving);
    CHECK(!s.stalled);
    CHECK_EQ(s.yaw, 30);
    CHECK_EQ(s.pitch, 10);
    CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(30));
    CHECK_EQ(rig.bus().At(SERVO_PITCH_ID), Pitch(10));
}

TEST(a_move_that_replaces_another_goes_on_from_there) {
    Rig rig;
    rig.neck.StartMove(60, 30, 2000);
    rig.Run(300);
    rig.neck.StartMove(-60, 0, 2000);
    rig.Run(2500);
    CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(-60));
    CHECK(rig.bus().LongestJump() <= 8);
}

// The quickest move that the tools allow, from end to end. The servo is slower
// than its path, and that must not look like somebody holding the head.
TEST(a_servo_that_runs_behind_is_not_a_blocked_one) {
    Rig rig;
    CHECK(rig.neck.StartMove(SAFE_YAW_MIN, 0, 1500));
    rig.Run(3000);
    for (int offset = 0; offset < 500; offset += 100) {
        CHECK(rig.neck.StartMove(SAFE_YAW_MAX, 0, 360));
        rig.Run(1000 + offset);
        CHECK(rig.neck.StartMove(SAFE_YAW_MIN, 0, 360));
        rig.Run(100 + offset);
        CHECK(rig.neck.StartMove(SAFE_YAW_MAX, 0, 360));
        rig.Run(50);
        CHECK(rig.neck.StartMove(SAFE_YAW_MIN, 0, 360));
        rig.Run(1000);
        CHECK(rig.neck.torque_on());
        CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(SAFE_YAW_MIN));
    }
    CHECK(rig.bus().LongestJump() <= kFurthest);
}

// A servo with a heavy head or a low voltage turns at less than half the speed
// in the data sheet.
TEST(a_slow_servo_is_not_a_blocked_one) {
    Rig rig;
    rig.bus().speed = 0.45;
    for (int side = 1; side < 6; ++side) {
        CHECK(rig.neck.StartMove(side % 2 ? 90 : -90, 20 * (side % 2), 360));
        rig.Run(1500);
        CHECK(rig.neck.torque_on());
        CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(side % 2 ? 90 : -90));
    }
}

// The same with a turn back, and a lost answer that holds one servo up while the
// other one runs on.
TEST(a_quick_turn_back_keeps_the_limit) {
    for (int lost = 0; lost < 16; ++lost) {
        for (int ticks : {1, 2, 4}) {
            Rig rig;
            rig.neck.StartMove(90, 0, 180);
            rig.Run(ticks * 20);
            rig.neck.StartMove(-30, 30, 120);
            rig.bus().commands_until_lost = lost;
            rig.Run(1500);
            CHECK(rig.bus().LongestJump() <= kFurthest);
            CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(-30));
            CHECK_EQ(rig.bus().At(SERVO_PITCH_ID), Pitch(30));
        }
    }
}

TEST(a_dropped_order_is_repeated_and_the_move_finishes) {
    Rig rig;
    rig.neck.StartMove(30, 0, 200);
    rig.bus().deaf[SERVO_YAW_ID] = true;
    rig.Run(60);
    CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(0));
    rig.bus().deaf[SERVO_YAW_ID] = false;
    rig.Run(600);
    CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(30));
    CHECK(rig.neck.torque_on());
}

// The servo heard the order and only its answer got lost.
TEST(a_lost_answer_changes_nothing) {
    Rig rig;
    rig.neck.StartMove(90, 0, 180);
    rig.bus().write_fails[SERVO_YAW_ID] = true;
    rig.Run(200);
    rig.bus().write_fails[SERVO_YAW_ID] = false;
    rig.Run(1000);
    CHECK(rig.neck.torque_on());
    CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(90));
}

// Nobody knows whether the head still is where it was sent.
TEST(a_silent_servo_may_be_moving) {
    Rig rig;
    CHECK(!rig.neck.moving());
    rig.Silence(SERVO_YAW_ID, true);
    rig.Step();
    CHECK(rig.neck.torque_on());
    CHECK(rig.neck.moving());
}

// The path waits for a silent servo. It does not run ahead and make up for it in
// one jump.
TEST(a_move_goes_on_from_where_it_waited) {
    Rig rig;
    rig.neck.StartMove(60, 30, 1500);
    rig.Run(300);
    rig.Silence(SERVO_PITCH_ID, true);
    rig.Run(80);
    // Whoever asks now learns that one servo did not answer.
    const auto s = rig.neck.state();
    CHECK(s.holding);
    CHECK_EQ(s.servos_found, 1);
    CHECK_EQ(s.pitch_raw, -1);
    CHECK(s.pitch_torque == Torque::kUnknown);
    rig.Silence(SERVO_PITCH_ID, false);
    rig.Run(2000);
    CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(60));
    CHECK_EQ(rig.bus().At(SERVO_PITCH_ID), Pitch(30));
    CHECK(rig.bus().LongestJump() <= 6);
}

TEST(a_servo_that_stops_answering_ends_the_move_for_both) {
    for (uint8_t id : kBoth) {
        const uint8_t other = id == SERVO_YAW_ID ? SERVO_PITCH_ID : SERVO_YAW_ID;
        Rig rig;
        rig.neck.StartMove(60, 30, 2000);
        rig.Run(300);
        rig.Silence(id, true);
        rig.Run(500);
        const auto s = rig.neck.state();
        CHECK(!s.holding);
        CHECK(!s.moving);
        CHECK(s.stalled);
        CHECK(s.reason == NeckReason::kNoAnswer);
        CHECK(!rig.bus().Holding(other));
        // The one that answers does not have to wait for the silent one.
        CHECK_EQ(rig.bus().torque_calls.front().id, other);
        // The silent one did not hear it and still pushes.
        CHECK(rig.bus().Holding(id));
        CHECK(s.notice == NeckNotice::kKeepOff);
        rig.Silence(id, false);
        rig.Run(1500);
        CHECK(rig.Limp());
        CHECK(rig.neck.state().notice == NeckNotice::kPressToHold);
    }
}

// Its answers get lost, but it still hears. So it is told to let go, and nobody
// takes that for granted.
TEST(a_servo_that_hears_but_does_not_answer_is_let_go) {
    for (uint8_t id : kBoth) {
        Rig rig;
        rig.neck.StartMove(60, 30, 2000);
        rig.Run(300);
        rig.bus().read_fails[id] = true;
        rig.Run(500);
        CHECK(rig.Limp());
        CHECK(rig.neck.state().notice == NeckNotice::kKeepOff);
    }
}

// A servo has something in its registers that the neck did not write, and it has not
// started again. Nobody knows what it does next.
TEST(a_servo_that_changed_by_itself_is_let_go_at_once) {
    for (uint8_t id : kBoth) {
        for (int what = 0; what < 3; ++what) {
            Rig rig;
            if (what == 0) rig.bus().SetGoal(id, Yaw(4));
            if (what == 1) rig.bus().SetTorque(id, 0);
            if (what == 2) rig.bus().SetTorque(id, 2);
            rig.Step();
            CHECK(rig.neck.state().reason == NeckReason::kLostPower);
            CHECK(rig.Limp());
        }
        // The register map calls a torque of 2 a damping state. That is not limp.
        Rig rig;
        rig.neck.LetGo();
        rig.bus().deaf[id] = true;
        rig.bus().SetTorque(id, 2);
        rig.Run(1100);
        const auto s = rig.neck.state();
        CHECK((id == SERVO_YAW_ID ? s.yaw_torque : s.pitch_torque) == Torque::kUnknown);
        CHECK(s.notice == NeckNotice::kKeepOff);
    }
}

// It says where it is, but its goals do not change any more.
TEST(a_servo_that_takes_no_orders_ends_the_move) {
    Rig rig;
    rig.neck.StartMove(60, 30, 2000);
    rig.Run(300);
    rig.bus().deaf[SERVO_YAW_ID] = true;
    rig.Run(500);
    CHECK(!rig.neck.torque_on());
    CHECK(rig.neck.state().reason == NeckReason::kNoAnswer);
    CHECK(rig.neck.state().notice == NeckNotice::kKeepOff);
    CHECK(!rig.bus().Holding(SERVO_PITCH_ID));
}

// A limp head hangs a little past the limits. It is held there, not snapped to
// the limit, and the first move brings it back along its path.
TEST(a_head_past_the_limits_comes_back_slowly) {
    Bench bench;
    bench.neck.Begin();
    bench.bus().TurnByHand(SERVO_PITCH_ID, RawPitch(-15));
    CHECK(bench.Press());
    bench.Run(5100);
    CHECK_EQ(bench.bus().At(SERVO_PITCH_ID), RawPitch(-15));
    CHECK(bench.neck.StartMove(0, 0, 1500));
    bench.Run(2000);
    CHECK_EQ(bench.bus().At(SERVO_PITCH_ID), RawPitch(0));
    CHECK(bench.bus().LongestJump() <= 2);
}

TEST(measured_angles_come_from_the_servo) {
    Rig rig;
    rig.neck.LetGo();
    rig.bus().TurnByHand(SERVO_YAW_ID, Yaw(25));
    rig.Run(1100);
    CHECK(rig.neck.state().notice == NeckNotice::kPressToHold);
    CHECK_EQ(rig.neck.state().measured_yaw, 25);
    rig.bus().read_fails[SERVO_PITCH_ID] = true;
    rig.Run(1100);
    const auto s = rig.neck.state();
    CHECK_EQ(s.servos_found, 1);
    CHECK_EQ(s.yaw, 25);
    CHECK_EQ(s.yaw_raw, Yaw(25));
    CHECK_EQ(s.pitch_raw, -1);
    // The servo that did not answer may have changed its mind too.
    CHECK(s.pitch_torque == Torque::kUnknown);
    CHECK(s.notice == NeckNotice::kKeepOff);
}

// One wrong answer that could be right. It must not take the servo anywhere.
TEST(a_wrong_position_does_not_move_the_head) {
    for (uint8_t id : kBoth) {
        for (int wrong : {0, 400, 540, 700, 1023}) {
            for (bool moves : {false, true}) {
                Rig rig;
                if (moves) rig.neck.StartMove(30, 30, 1000);
                rig.Run(200);
                rig.bus().wrong = {id, wrong, 0, 1};
                rig.Run(1500);
                CHECK(rig.neck.torque_on());
                CHECK(rig.bus().LongestJump() <= 6);
                CHECK_EQ(rig.bus().At(id), moves ? Yaw(30) : Yaw(0));
            }
        }
    }
}

// The path is already far ahead of a blocked head when one wrong answer says that
// the head follows. The next order must not go by it, and the time until the neck
// lets go must not start anew.
TEST(a_wrong_position_in_a_quick_move_is_no_order) {
    for (int after = 0; after < 10; ++after) {
        for (int deg : {3, 6, 10, 14, 20, 45, 90}) {
            Rig rig;
            rig.bus().Block(SERVO_YAW_ID, Yaw(0));
            rig.neck.StartMove(90, 0, 180);
            // An answer that is far off may even come twice.
            rig.bus().wrong = {SERVO_YAW_ID, Yaw(deg), after, deg < 20 ? 1 : 2};
            CHECK(rig.HeldMs(1000) <= 300);
            CHECK(rig.bus().LongestJump() <= Neck::MAX_LEAD_DEG);
            CHECK(rig.Limp());
        }
    }
}

// The quickest move turns back, so the path and the head are on different sides. One
// wrong answer says that the servo is where the path started, or anywhere else.
TEST(a_wrong_position_in_a_turn_back_is_no_order) {
    for (int after = 0; after < 30; ++after) {
        for (int deg = -60; deg <= 60; deg += 5) {
            for (int steps : {1, 3, 6}) {
                Rig rig;
                rig.neck.StartMove(90, 0, 180);
                rig.Run(steps * 20);
                rig.neck.StartMove(-90, 0, 210);
                rig.bus().wrong = {SERVO_YAW_ID, Yaw(deg), after, 1};
                rig.Run(1500);
                CHECK(rig.bus().LongestJump() <= kFurthest);
                CHECK(rig.neck.torque_on());
            }
        }
    }
}

// A sensor that says something else every time, or that says the same wrong thing
// twice in a row and then another one.
TEST(positions_that_cannot_be_end_the_move) {
    for (int times : {1, 2}) {
        Rig rig;
        rig.neck.StartMove(30, 0, 1000);
        rig.Run(200);
        for (int i = 0; i < 10 && rig.neck.torque_on(); ++i) {
            rig.bus().wrong = {SERVO_YAW_ID, i % 2 ? 100 : 900, 0, times};
            rig.Step();
            // Whoever asks now learns that nobody knows where the servo is.
            const auto s = rig.neck.state();
            CHECK(!s.holding || (s.yaw_raw == -1 && s.moving));
        }
        CHECK(rig.neck.state().reason == NeckReason::kNoAnswer);
        CHECK(rig.bus().LongestJump() <= 6);
        CHECK(rig.Limp());
    }
}

TEST(degrees_survive_the_way_to_the_servo_and_back) {
    for (int deg = SAFE_YAW_MIN; deg <= SAFE_YAW_MAX; ++deg) {
        for (int direction : {1, -1}) {
            CHECK_EQ(Neck::PosToDeg(Neck::DegToPos(deg, 512, direction), 512, direction), deg);
        }
    }
}

// ---- a blocked head

// Somebody holds the head, or it is jammed against something. The servo would
// push until it overheats, so the neck lets go of both.
TEST(a_blocked_head_is_let_go) {
    for (uint8_t id : kBoth) {
        for (int deg : {7, 20, 40}) {
            Rig rig;
            rig.bus().Block(id, rig.bus().At(id));
            rig.neck.StartMove(deg, deg, 500);
            rig.Run(deg < 10 ? 1200 : 600);
            const auto s = rig.neck.state();
            CHECK(!s.holding);
            CHECK(s.stalled);
            CHECK(s.reason == NeckReason::kMoved);
            CHECK(s.notice == NeckNotice::kPressToHold);
            CHECK(rig.Limp());
        }
    }
}

// It turns, but against so much friction that the servo is nearly stalled.
TEST(a_head_that_hardly_turns_is_let_go) {
    Rig rig;
    rig.bus().speed = 0.2;
    rig.neck.StartMove(90, 0, 360);
    CHECK(rig.HeldMs(1000) <= 500);
    CHECK(rig.neck.state().reason == NeckReason::kMoved);
}

// The weight of the head, or a hand that leans on it.
TEST(a_head_that_gives_way_a_little_is_still_held) {
    Rig rig;
    rig.bus().Block(SERVO_PITCH_ID, Pitch(4));
    rig.Run(10000);
    CHECK(rig.neck.torque_on());
}

// The moves go from one side of the blocked place to the other, so the path
// passes it again and again.
TEST(moves_that_change_their_mind_do_not_hide_a_blocked_head) {
    for (int move_ms : {120, 300, 700}) {
        Rig rig;
        rig.bus().Block(SERVO_YAW_ID, Yaw(0));
        int ms = 0;
        for (int side = 20; rig.neck.StartMove(side, 0, move_ms) && ms < 10000; side = -side) {
            rig.Run(move_ms);
            ms += move_ms;
        }
        CHECK(ms <= 1000);
        CHECK(rig.Limp());
    }
}

// Now and then the head is where it should be, or nearly.
TEST(small_moves_do_not_hide_a_blocked_head) {
    constexpr int kTargets[][2] = {{7, 5}, {10, 0}, {12, -2}, {20, 1}};
    for (const auto& targets : kTargets) {
        Rig rig;
        rig.bus().Block(SERVO_YAW_ID, Yaw(0));
        int ms = 0;
        for (int i = 0; rig.neck.StartMove(targets[i % 2], 0, 120) && ms < 20000; ++i) {
            rig.Run(120);
            ms += 120;
        }
        CHECK(ms <= 3000);
        CHECK(rig.Limp());
    }
}

// A PC that repeats its order, and a head that gives way a little each time.
TEST(repeated_orders_do_not_hide_a_blocked_head) {
    for (int every : {1, 2, 4, 8}) {
        for (int give : {0, 6, 10}) {
            Rig rig;
            int ms = 0;
            for (int i = 0; rig.neck.torque_on() && ms < 20000; ++i) {
                if (i % every == 0) {
                    rig.neck.StartMove(40, 0, 120);
                    rig.bus().Block(SERVO_YAW_ID, Yaw(0) + (i / every % 2 ? give : 0));
                }
                rig.Step();
                ms += Neck::MOTION_TICK_MS;
            }
            CHECK(ms <= 1000);
            CHECK(rig.Limp());
        }
    }
}

// The neck seldom gets an answer from both servos. That must not put the
// release off.
TEST(lost_answers_do_not_hide_a_blocked_head) {
    for (uint8_t silent : kBoth) {
        for (int lost = 1; lost < Neck::MAX_MISSES; ++lost) {
            Rig rig;
            rig.bus().Block(SERVO_YAW_ID, Yaw(0));
            rig.neck.StartMove(90, 0, 180);
            const int64_t start = fake_now_us();
            for (int step = 0; rig.neck.torque_on() && step < 1000; ++step) {
                rig.bus().read_fails[silent] = step % (lost + 1) != 0;
                rig.Step();
            }
            CHECK((fake_now_us() - start) / 1000 <= 500);
            rig.bus().read_fails[silent] = false;
            rig.Run(1100);
            CHECK(rig.Limp());
        }
    }
}

// A blocked servo never gets a goal far away. So it does not shoot off when the
// head comes free before the neck has let go.
TEST(a_blocked_head_that_comes_free_does_not_jump) {
    Rig rig;
    rig.bus().Block(SERVO_YAW_ID, Yaw(0));
    rig.neck.StartMove(90, 0, 360);
    rig.Run(150);
    rig.bus().Unblock(SERVO_YAW_ID);
    rig.Run(1000);
    CHECK_EQ(rig.bus().At(SERVO_YAW_ID), Yaw(90));
    CHECK(rig.bus().LongestJump() <= kFurthest);
}

TEST(a_head_that_is_turned_by_hand_is_let_go) {
    Rig rig;
    rig.bus().Block(SERVO_PITCH_ID, Pitch(20));
    rig.Run(300);
    CHECK(rig.neck.state().reason == NeckReason::kMoved);
    CHECK(rig.Limp());
}

// A hand turns the head away, and may leave it at any moment. Wherever the head is,
// its goal is near.
TEST(a_head_that_is_turned_has_no_goal_far_away) {
    for (int way : {-10, -4, 4, 10}) {
        for (int to : {-30, 0, 30}) {
            Rig rig;
            rig.neck.StartMove(to, 0, 2000);
            for (int hand = 0; std::abs(hand) < 90 && rig.neck.torque_on(); hand += way) {
                rig.bus().Block(SERVO_YAW_ID, Yaw(hand));
                rig.Step();
                const int away = std::abs(rig.bus().Goal(SERVO_YAW_ID) - Yaw(hand));
                CHECK(!rig.neck.torque_on() || away <= Neck::Steps(Neck::MAX_LEAD_DEG));
            }
            CHECK(rig.HeldMs(1000) <= 200);
            CHECK(rig.neck.state().reason == NeckReason::kMoved);
            CHECK(rig.Limp());
        }
    }
}

// ---- letting go

TEST(letting_go_tries_both_servos) {
    for (bool yaw_hears : {true, false}) {
        for (bool pitch_hears : {true, false}) {
            Rig rig;
            rig.bus().deaf[SERVO_YAW_ID] = !yaw_hears;
            rig.bus().deaf[SERVO_PITCH_ID] = !pitch_hears;
            const auto r = rig.neck.LetGo();
            CHECK_EQ(r.yaw_ok, yaw_hears);
            CHECK_EQ(r.pitch_ok, pitch_hears);
            CHECK_EQ(rig.bus().AttemptsTo(SERVO_YAW_ID), 1);
            CHECK_EQ(rig.bus().AttemptsTo(SERVO_PITCH_ID), 1);
            const auto s = rig.neck.state();
            CHECK(!s.holding);
            CHECK(s.reason == NeckReason::kLetGo);
            CHECK_EQ(s.yaw_torque == Torque::kOff, yaw_hears);
            CHECK_EQ(s.pitch_torque == Torque::kOff, pitch_hears);
            CHECK(s.notice == (r.ok() ? NeckNotice::kPressToHold : NeckNotice::kKeepOff));
        }
    }
}

// It says that it let go, but not where it is. The screen says to switch its 5 V off, so this must
// not sound as if all was well.
TEST(letting_go_is_not_done_while_a_servo_makes_no_sense) {
    for (uint8_t id : kBoth) {
        for (int wrong : {1024, 65535}) {
            Rig rig;
            rig.bus().wrong = {id, wrong};
            const auto r = rig.neck.LetGo();
            CHECK_EQ(r.yaw_ok, id != SERVO_YAW_ID);
            CHECK_EQ(r.pitch_ok, id != SERVO_PITCH_ID);
            CHECK(rig.neck.state().notice == NeckNotice::kKeepOff);
        }
    }
}

// A servo that did not hear "let go" still holds, so it is told again.
TEST(a_release_that_was_not_heard_is_repeated) {
    Rig rig;
    rig.bus().deaf[SERVO_PITCH_ID] = true;
    CHECK(!rig.neck.LetGo().ok());
    rig.Run(300);
    CHECK(rig.bus().Holding(SERVO_PITCH_ID));
    rig.bus().deaf[SERVO_PITCH_ID] = false;
    rig.Run(150);
    CHECK(rig.Limp());
    CHECK(rig.neck.state().notice == NeckNotice::kPressToHold);
}

TEST(letting_go_forgets_the_move) {
    Rig rig;
    rig.neck.StartMove(40, 0, 400);
    rig.Run(100);
    rig.neck.LetGo();
    rig.bus().Forget();
    CHECK(!rig.neck.StartMove(30, 10, 200));
    rig.Run(1000);
    const auto s = rig.neck.state();
    CHECK(rig.NothingAskedToHold());
    CHECK_EQ(s.target_yaw, s.yaw);
    CHECK(s.yaw > 0 && s.yaw < 40);
    CHECK(!s.stalled);
}

// A tool lets go of a limp head. What happened before is still the reason.
TEST(letting_go_again_does_not_hide_a_fault) {
    Rig rig;
    rig.bus().Block(SERVO_YAW_ID, Yaw(0));
    rig.neck.StartMove(40, 0, 400);
    rig.Run(1000);
    rig.bus().Unblock(SERVO_YAW_ID);
    CHECK(rig.neck.LetGo().ok());
    CHECK(rig.neck.state().reason == NeckReason::kMoved);
    CHECK(rig.neck.state().stalled);
    CHECK(rig.Press());
    CHECK(rig.neck.state().reason == NeckReason::kNone);
    CHECK(!rig.neck.state().stalled);
}

int main() { return RunAllTests(); }
