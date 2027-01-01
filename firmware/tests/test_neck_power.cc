// What the head does when the 5 V of the servos goes away, comes back or comes
// late, while the board keeps running on its own battery or on USB-C. The head
// must not jump, and nothing may hold or move it until a person presses the button.
// The tests measure both how far away an order is and how far the head turns.
//
// A servo that starts has a move time of 0, as Waveshare's register map for the SC
// series says. It is the only thing that the neck needs to know about it. Neither
// the map nor the data sheet of the SCS0009 says whether a goal turns the torque
// on, how soon a servo takes orders again, or how soon it answers. So each test
// runs for every kind of servo in Kinds().
#define SERVO_NECK_TESTING 1
#define SERVO_NECK_STAGE 2

#include "fake_robot.h"
#include "freertos/semphr.h"
#include "test_main.h"

namespace {

struct Servos {
    bool write_turns_torque_on;
    uint8_t torque_after_cut;
    int goal_after_cut;
    int hears_after_ms;
    int answers_after_ms;
};
std::vector<Servos> Kinds() {
    // Its torque and its goal. The last one even remembers both, as if nothing had
    // happened.
    constexpr int kAfterCut[][2] = {{0, 0},
                                    {0, FakeScs::kOldGoal},
                                    {1, FakeScs::kWhereItIs},
                                    {1, FakeScs::kOldGoal}};
    // It starts in 200 ms, as in upstream StackChan issue 138, much faster, or at
    // once. It takes orders long before it answers, or the other way round.
    constexpr int kStarts[][2] = {{200, 200}, {20, 20}, {0, 0}, {5, 200}, {200, 5}};
    std::vector<Servos> kinds;
    for (bool write_turns_torque_on : {true, false}) {
        for (const auto& cut : kAfterCut) {
            for (const auto& start : kStarts) {
                kinds.push_back({write_turns_torque_on, static_cast<uint8_t>(cut[0]), cut[1],
                                 start[0], start[1]});
            }
        }
    }
    return kinds;
}
const std::vector<Servos> kServos = Kinds();
// It starts with its torque on and its old goal, so it turns before it listens to anybody.
bool GoesBackByItself(const Servos& servos) {
    return servos.torque_after_cut && servos.goal_after_cut == FakeScs::kOldGoal;
}

// Which servos lose their 5 V. Only the plug of one of them may be loose.
constexpr uint8_t kBoth = 0;
constexpr uint8_t kWhich[] = {kBoth, SERVO_YAW_ID, SERVO_PITCH_ID};

int Yaw(int deg) { return Neck::YawDegToPos(deg); }
int Pitch(int deg) { return Neck::PitchDegToPos(deg); }

// Further than any single step of a calm move.
constexpr int kJump = 6;
// How far a servo may turn for the last order that it gets: the limit, and what it turns while
// the answer that the order goes by gets old.
constexpr int kLastOrder =
    Neck::MAX_LEAD_DEG + 480 * static_cast<int>(Neck::FRESH_MS) / 1000 + 1;

struct Robot : FakeRobot {
    explicit Robot(const Servos& servos, bool power = true, bool calibrated = true)
        : FakeRobot(calibrated) {
        bus().write_turns_torque_on = servos.write_turns_torque_on;
        bus().torque_after_cut = servos.torque_after_cut;
        bus().goal_after_cut = servos.goal_after_cut;
        bus().hears_after_ms = servos.hears_after_ms;
        bus().answers_after_ms = servos.answers_after_ms;
        if (!power) bus().CutPower();
        neck.Begin();
        if (power) {
            CHECK(Press());
            Run(5100);
        }
    }
    void Cut(uint8_t id) {
        if (id != SERVO_PITCH_ID) bus().CutPower(SERVO_YAW_ID);
        if (id != SERVO_YAW_ID) bus().CutPower(SERVO_PITCH_ID);
    }
    void Restore(uint8_t id) {
        if (id != SERVO_PITCH_ID) bus().RestorePower(SERVO_YAW_ID);
        if (id != SERVO_YAW_ID) bus().RestorePower(SERVO_PITCH_ID);
    }
    // The head hangs to one side after a cut.
    void Sag(uint8_t id = kBoth) {
        if (id != SERVO_PITCH_ID) bus().TurnByHand(SERVO_YAW_ID, Yaw(-30));
        if (id != SERVO_YAW_ID) bus().TurnByHand(SERVO_PITCH_ID, Pitch(-5));
    }
    bool Sagged() { return Near(SERVO_YAW_ID, Yaw(-30), 0) && Near(SERVO_PITCH_ID, Pitch(-5), 0); }
    // The same before the first start of the servos. One that remembers its torque goes
    // to its old goal by itself, and nobody can stop that. So that is where it hangs.
    void SagWithoutPower() {
        Sag();
        if (bus().torque_after_cut) {
            bus().SetGoal(SERVO_YAW_ID, Yaw(-30));
            bus().SetGoal(SERVO_PITCH_ID, Pitch(-5));
        }
    }
    bool Near(uint8_t id, int pos, int deg) {
        return std::abs(bus().At(id) - pos) <= Neck::Steps(deg);
    }
    bool HasStartedAgain() {
        return bus().HasStartedAgain(SERVO_YAW_ID) || bus().HasStartedAgain(SERVO_PITCH_ID);
    }

    // Nothing holds or moves the head, whoever asks, and nothing jumped on the way
    // here. The reflexes and the PC ask for a move again and again.
    void CheckItStaysLimp() {
        CHECK(bus().LongestJump() <= kJump);
        CHECK(bus().most_orders_since_start <= 1);
        CHECK_EQ(bus().orders_in_spite_of_start, 0);
        CHECK(Limp());
        Sag();
        bus().Forget();
        for (int i = 0; i < 5; ++i) {
            CHECK(!neck.StartMove(15, 10 + i % 2, 900));
            Run(1000);
        }
        neck.LetGo();
        Run(1000);
        CHECK(bus().writes.empty());
        CHECK(!neck.torque_on());
        CHECK(Limp());
        CHECK(Sagged());
    }
    // After a person has taken hold, the head stays there and moves on from there.
    void CheckItGoesOnFromWhereItIs() {
        CHECK(Press());
        Run(6000);
        CHECK(Sagged());
        CHECK(neck.StartMove(0, 0, 1500));
        Run(2000);
        CHECK(Near(SERVO_YAW_ID, Yaw(0), 0) && Near(SERVO_PITCH_ID, Pitch(0), 0));
        CHECK(bus().LongestJump() <= kJump);
    }
};

}  // namespace

TEST(a_cut_while_the_head_rests) {
    for (const Servos& servos : kServos) {
        Robot robot(servos);
        robot.neck.StartMove(40, 30, 1000);
        robot.Run(3000);
        robot.bus().CutPower();
        robot.Run(5000);
        robot.Sag();
        robot.bus().Watch();
        robot.bus().RestorePower();
        robot.Run(1300);
        if (!GoesBackByItself(servos)) CHECK_EQ(robot.bus().Furthest(), 0);
        robot.CheckItStaysLimp();
        robot.CheckItGoesOnFromWhereItIs();
    }
}

// No program can stop a servo that comes back with its torque and its old goal, because it
// turns before it listens. firmware/README.md has a check for that, and such a servo does not
// belong in this robot. The neck still makes it let go.
TEST(a_servo_that_goes_back_by_itself_does_not_belong_here) {
    int furthest = 0;
    for (const Servos& servos : kServos) {
        if (!GoesBackByItself(servos)) continue;
        Robot robot(servos);
        robot.neck.StartMove(40, 30, 1000);
        robot.Run(3000);
        robot.bus().CutPower();
        robot.Run(5000);
        robot.Sag();
        robot.bus().Watch();
        robot.bus().RestorePower();
        robot.Run(1300);
        furthest = std::max(furthest, robot.bus().Furthest());
        CHECK(robot.Limp());
    }
    CHECK_EQ(furthest, 70);
}

// However short the cut is, and also when the neck had no time to look at its
// servos meanwhile. If only one of them loses its 5 V, the other one must not go
// on by itself.
TEST(a_cut_in_the_middle_of_a_move) {
    for (const Servos& servos : kServos) {
        for (uint8_t id : kWhich) {
            for (bool neck_runs : {true, false}) {
                for (int cut_ms : {0, 1, 20, 100, 300, 3000}) {
                    Robot robot(servos);
                    robot.neck.StartMove(60, 30, 2000);
                    robot.Run(600);
                    robot.Cut(id);
                    if (neck_runs) {
                        robot.Run(cut_ms);
                    } else {
                        fake_advance_ms(cut_ms);
                    }
                    robot.Sag(id);
                    robot.bus().Watch();
                    robot.Restore(id);
                    if (!neck_runs) fake_advance_ms(300);
                    robot.Run(1300);
                    for (uint8_t servo : {SERVO_YAW_ID, SERVO_PITCH_ID}) {
                        const bool was_cut = id == kBoth || id == servo;
                        if (was_cut && GoesBackByItself(servos)) continue;
                        CHECK(robot.bus().Furthest(servo) <= (was_cut ? 0 : kLastOrder));
                    }
                    robot.CheckItStaysLimp();
                }
            }
        }
    }
}

// The 5 V fail after any command of a step. They stay away, or they come back at
// once. Meanwhile the board goes on, or it stands still for so long that the
// servo takes the next command. That one finds the servo where it was a moment
// ago. Then the neck lets go, whatever the servo says.
TEST(a_cut_after_any_command_of_a_step) {
    for (const Servos& servos : kServos) {
        for (uint8_t id : kWhich) {
            for (int commands = 0; commands < 16; ++commands) {
                for (bool is_short : {true, false}) {
                    for (int stall_ms : {0, 15, 30, 250}) {
                        Robot robot(servos);
                        robot.neck.StartMove(60, 30, 2000);
                        robot.Run(600);
                        robot.bus().Forget();
                        robot.bus().cut = {commands, id, is_short, stall_ms};
                        robot.Run(300 + stall_ms);
                        CHECK(!robot.neck.torque_on());
                        CHECK(robot.bus().Furthest() <= kLastOrder);
                        if (!is_short) {
                            robot.Sag(id);
                            robot.bus().Watch();
                            robot.Restore(id);
                        }
                        robot.Run(1600);
                        if (is_short) {
                            CHECK(robot.bus().Furthest() <= kLastOrder);
                        } else if (!GoesBackByItself(servos)) {
                            CHECK_EQ(robot.bus().Furthest(), 0);
                        }
                        robot.CheckItStaysLimp();
                    }
                }
            }
        }
    }
}

// A servo that starts again and remembers its torque and its goal looks the same as
// before, and it may answer right away. Only its move time tells.
TEST(a_servo_that_remembers_everything_is_let_go_at_once) {
    for (uint8_t id : {SERVO_YAW_ID, SERVO_PITCH_ID}) {
        Robot robot({true, 1, FakeScs::kOldGoal, 0, 0});
        robot.Cut(id);
        robot.Restore(id);
        robot.Step();
        CHECK(robot.neck.state().reason == NeckReason::kLostPower);
        CHECK(robot.Limp());
    }
}

// One servo loses its 5 V during the quickest move of the other one. That one may
// still get the order of this step. Then it stops and gets limp, also when the
// answers begin to take ten times as long.
TEST(the_other_servo_stops_soon) {
    for (const Servos& servos : kServos) {
        for (uint8_t id : {SERVO_YAW_ID, SERVO_PITCH_ID}) {
            const uint8_t other = id == SERVO_YAW_ID ? SERVO_PITCH_ID : SERVO_YAW_ID;
            for (int commands = 0; commands < 50; ++commands) {
                for (bool is_short : {true, false}) {
                    for (int command_us : {500, 2000, 5000}) {
                        Robot robot(servos);
                        robot.neck.StartMove(other == SERVO_YAW_ID ? 60 : 0,
                                             other == SERVO_PITCH_ID ? 40 : 0, 120);
                        robot.bus().cut = {commands, id, is_short};
                        while (robot.bus().cut_us < 0) robot.Step();
                        robot.bus().command_us = command_us;
                        const int64_t end = fake_now_us() + 1000000;
                        while (robot.neck.torque_on() && fake_now_us() < end) robot.Step();
                        const auto& calls = robot.bus().torque_calls;
                        const auto told = std::find_if(calls.begin(), calls.end(), [&](auto& c) {
                            return c.id == other && !c.on && c.at_us >= robot.bus().cut_us;
                        });
                        CHECK(told != calls.end());
                        CHECK(told->at_us - robot.bus().cut_us <= 150000);
                        CHECK(!robot.neck.torque_on());
                        CHECK(!robot.bus().Holding(other));
                        robot.Run(1300);
                        CHECK(robot.Limp());
                        CHECK(robot.bus().Furthest(other) <= kLastOrder);
                    }
                }
            }
        }
    }
}

// The neck task got no time to run for a while. The head goes on from where it
// waits, and does not make up for the time.
TEST(a_move_that_was_held_up_does_not_skip_ahead) {
    Robot robot(kServos[0]);
    robot.neck.StartMove(60, 30, 2000);
    robot.Run(200);
    fake_advance_ms(400);
    robot.Run(3000);
    CHECK(robot.bus().LongestJump() <= kJump);
    CHECK(robot.Near(SERVO_YAW_ID, Yaw(60), 0) && robot.Near(SERVO_PITCH_ID, Pitch(30), 0));
}

// The lights were out, and everything starts by itself. The 5 V may also come
// long after the board, or right when it looks at its servos.
TEST(five_volts_that_come_with_or_after_the_board) {
    for (const Servos& servos : kServos) {
        for (int late_ms : {0, 1, 10, 50, 150, 190, 250, 900, 5000}) {
            Robot robot(servos, /*power=*/false);
            CHECK(!robot.Press());
            robot.Run(late_ms);
            robot.Sag();
            robot.bus().Watch();
            robot.bus().RestorePower();
            robot.Run(2000);
            if (!GoesBackByItself(servos)) CHECK_EQ(robot.bus().Furthest(), 0);
            robot.CheckItStaysLimp();
            robot.CheckItGoesOnFromWhereItIs();
        }
    }
}

// Nobody has written down which registers switch a torque on. So as long as nobody has asked
// for more, a servo gets no order but to let go, whatever happens to its 5 V. Without the
// calibration that is so for good, also after a press of the button.
TEST(a_limp_head_gets_no_order_but_to_let_go) {
    for (const Servos& servos : kServos) {
        for (bool calibrated : {false, true}) {
            Robot robot(servos, /*power=*/false, calibrated);
            for (uint8_t id : kWhich) {
                for (int cut_ms : {1, 20, 300, 3000}) {
                    robot.Restore(id);
                    robot.Run(1500);
                    robot.Cut(id);
                    robot.Run(cut_ms);
                    robot.neck.LetGo();
                    CHECK(!robot.neck.StartMove(20, 20, 500));
                    if (!calibrated) CHECK(!robot.Press());
                }
                robot.Restore(id);
            }
            robot.Run(1500);
            CHECK(robot.Limp());
            CHECK_EQ(robot.neck.state().servos_found, 2);
            CHECK(robot.bus().writes.empty());
            CHECK(robot.bus().torque_calls.size() > 20);
            for (const auto& call : robot.bus().torque_calls) CHECK(!call.on);
        }
    }
}

// The 5 V fail again while the neck takes hold, after any of its commands, and
// one of the answers that follow gets lost as well. Torque and goal go out
// together, so a servo that has just started again gets no other goal than the
// place where it is. The neck does not hold with a servo that has started again
// since it got its move time, and it does not try again while the finger stays.
TEST(a_cut_while_it_takes_hold) {
    for (const Servos& servos : kServos) {
        for (uint8_t id : kWhich) {
            for (int commands = 0; commands < 28; ++commands) {
                for (bool is_short : {true, false}) {
                    for (int stall_ms : {0, 15, 250}) {
                        for (int lost : {-1, 0, 1, 2}) {
                            Robot robot(servos, /*power=*/false);
                            robot.SagWithoutPower();
                            robot.bus().RestorePower();
                            robot.Run(1500);
                            robot.PressAlmost();
                            robot.bus().Forget();
                            robot.bus().cut = {commands, id, is_short, stall_ms};
                            robot.bus().commands_until_lost = lost < 0 ? -1 : commands + lost;
                            robot.Run(500);
                            if (!is_short) {
                                CHECK(!robot.neck.torque_on());
                                robot.Restore(id);
                            }
                            robot.Run(1300);
                            CHECK_EQ(robot.bus().LongestJump(), 0);
                            CHECK_EQ(robot.bus().Furthest(), 0);
                            CHECK(robot.bus().most_orders_since_start <= 1);
                            CHECK_EQ(robot.bus().orders_in_spite_of_start, 0);
                            CHECK(robot.Sagged());
                            CHECK(robot.neck.torque_on() ? !robot.HasStartedAgain()
                                                         : robot.Limp());
                        }
                    }
                }
            }
        }
    }
}

// The same with a servo that takes only a part of the frame with its torque. If it
// starts again right before that frame, it has the torque and the wrong goal. The
// neck has to see that before the head gets anywhere.
TEST(a_cut_right_before_a_torque_that_comes_alone) {
    using Hold = FakeScs::Hold;
    for (const Servos& servos : kServos) {
        for (uint8_t id : {SERVO_YAW_ID, SERVO_PITCH_ID}) {
            for (Hold hold : {Hold::kOnlyTorque, Hold::kOnlyGoal}) {
                for (int commands = 0; commands < 28; ++commands) {
                    Robot robot(servos, /*power=*/false);
                    robot.SagWithoutPower();
                    robot.bus().RestorePower();
                    robot.Run(1500);
                    robot.PressAlmost();
                    robot.bus().hold[id] = hold;
                    robot.bus().cut = {commands, id, true};
                    robot.Run(2300);  // the cut may come as late as the next look
                    CHECK(robot.neck.torque_on() ? !robot.HasStartedAgain() : robot.Limp());
                    CHECK(robot.bus().Furthest() <= 2);
                }
            }
        }
    }
}

// The 5 V of a servo fail for a moment between its last answer and the order that switches its
// torque on. It takes that order, and then it holds at the right place as if nothing had
// happened. But it has lost its move time, so the neck lets go, and it takes another press.
// The answer to that order may get lost as well, or the servo takes only a part of it.
TEST(a_cut_right_before_the_torque_needs_another_press) {
    using Hold = FakeScs::Hold;
    for (const Servos& servos : kServos) {
        for (uint8_t id : {SERVO_YAW_ID, SERVO_PITCH_ID}) {
            for (Hold hold : {Hold::kTaken, Hold::kOnlyTorque, Hold::kOnlyGoal}) {
                for (bool answer_is_lost : {false, true}) {
                    Robot robot(servos, /*power=*/false);
                    robot.SagWithoutPower();
                    robot.bus().RestorePower();
                    robot.Run(1500);
                    robot.bus().hold[id] = hold;
                    robot.bus().torque_fails[id] = answer_is_lost;
                    robot.bus().cut_before_torque = id;
                    CHECK(!robot.Press());
                    robot.Run(2000);
                    CHECK(!robot.neck.torque_on());
                    CHECK(robot.Limp());
                    // A torque without its goal pulls until the neck has waited for the answer.
                    const bool pulls = hold == Hold::kOnlyTorque;
                    CHECK(robot.bus().Furthest() <= (!pulls ? 0 : answer_is_lost ? 12 : 2));
                    robot.bus().hold[id] = Hold::kTaken;
                    robot.bus().torque_fails[id] = false;
                    CHECK(robot.Press());
                }
            }
        }
    }
}

// The 5 V fail and come back while somebody presses the button, and the neck has not held the head
// since the servos started. So they have no mark to lose, and only a missing answer shows the cut.
// The head was limp before it and is limp after it. So the neck holds it where it is now, or not at
// all if it has seen the cut.
TEST(a_cut_during_a_press) {
    constexpr int kPressMs = Neck::PRESS_MS;
    int held = 0, let_go = 0;
    for (const Servos& servos : kServos) {
        for (uint8_t id : kWhich) {
            for (int after_ms : {0, 1000, kPressMs - 100, kPressMs - 40, kPressMs - 20}) {
                for (int cut_ms : {0, 1, 20, 60, 200, 1500}) {
                    for (bool neck_runs : {true, false}) {
                        Robot robot(servos, /*power=*/false);
                        robot.SagWithoutPower();
                        robot.bus().RestorePower();
                        robot.Run(3000);
                        robot.bus().Watch();
                        button.Press();
                        robot.Run(after_ms);
                        robot.Cut(id);
                        if (neck_runs) {
                            robot.Run(cut_ms);
                        } else {
                            fake_advance_ms(cut_ms);
                        }
                        robot.Restore(id);
                        robot.Run(4000);
                        button.Release();
                        CHECK(robot.neck.torque_on() || robot.Limp());
                        ++(robot.neck.torque_on() ? held : let_go);
                        CHECK_EQ(robot.bus().Furthest(), 0);
                        CHECK_EQ(robot.bus().LongestJump(), 0);
                        CHECK(robot.Sagged());
                        if (robot.neck.torque_on()) robot.neck.LetGo();
                        robot.CheckItStaysLimp();
                        robot.CheckItGoesOnFromWhereItIs();
                    }
                }
            }
        }
    }
    CHECK(held > 1000);
    CHECK(let_go > 1000);
}

// The neck has held the head before, and a tool has let go of it. Then the servos still have their
// mark. One that starts again during the next press loses it, and that press holds nothing, however
// short the cut was.
TEST(a_cut_during_a_press_after_a_hold) {
    constexpr int kPressMs = Neck::PRESS_MS;
    for (const Servos& servos : kServos) {
        for (uint8_t id : kWhich) {
            for (int after_ms : {0, 1000, kPressMs - 40, kPressMs - 20}) {
                for (int cut_ms : {0, 20, 1500}) {
                    Robot robot(servos);
                    robot.neck.LetGo();
                    robot.Run(1500);
                    button.Press();
                    robot.Run(after_ms);
                    robot.Cut(id);
                    fake_advance_ms(cut_ms);
                    robot.Restore(id);
                    robot.bus().Forget();
                    robot.Run(5000);
                    CHECK(robot.bus().writes.empty());
                    CHECK(!robot.neck.torque_on());
                    button.Release();
                    robot.CheckItStaysLimp();
                    robot.CheckItGoesOnFromWhereItIs();
                }
            }
        }
    }
}

// A tool lets go at any time around a cut. Nothing but a press holds the head again.
TEST(a_cut_around_a_release) {
    for (const Servos& servos : kServos) {
        for (uint8_t id : kWhich) {
            for (int ms : {0, 1, 20, 100, 1000}) {
                for (bool cut_first : {true, false}) {
                    Robot robot(servos);
                    robot.neck.StartMove(40, 30, 1000);
                    robot.Run(3000);
                    if (cut_first) robot.Cut(id);
                    fake_advance_ms(cut_first ? ms : 0);
                    robot.neck.LetGo();
                    fake_advance_ms(cut_first ? 0 : ms);
                    if (!cut_first) robot.Cut(id);
                    robot.Run(200);
                    robot.Sag();
                    robot.Restore(id);
                    robot.Run(1300);
                    robot.CheckItStaysLimp();
                    robot.CheckItGoesOnFromWhereItIs();
                }
            }
        }
    }
}

// A tool call can let go at any moment of a step. Whatever the moment, no servo
// gets an order after it.
TEST(nothing_is_written_after_the_head_was_let_go) {
    for (int moment = 0; moment < 12; ++moment) {
        Robot robot(kServos[0]);
        robot.neck.StartMove(60, 30, 2000);
        robot.Run(600);
        int left = moment;
        int let_go_at = -1;
        fake_other_task() = [&]() {
            if (left-- == 0) {
                robot.neck.LetGo();
                let_go_at = robot.bus().torque_calls.back().seq;
            }
        };
        robot.Run(400);
        fake_other_task() = nullptr;
        robot.Run(3000);
        CHECK(let_go_at > 0);
        CHECK(robot.bus().writes.back().seq < let_go_at);
        CHECK(robot.Limp());
    }
}

int main() { return RunAllTests(); }
