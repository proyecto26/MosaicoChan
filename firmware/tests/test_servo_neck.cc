// Host tests for ServoNeckT with a fake bus. Covers the review on PR #24:
// torque changes reach both servos even when one fails, partial failures are
// reported and stop motion, and a write the servo did not acknowledge never
// counts as reached.
#define SERVO_NECK_TESTING 1

#include "fake_scs.h"
#include "test_main.h"
#include "servo_neck.h"

using Neck = ServoNeckT<FakeScs>;
using Torque = Neck::Torque;

namespace {

// A neck that booted with both servos at centre.
struct Rig {
    Neck neck;
    FakeScs& bus() { return neck.bus_for_test(); }
    Rig() {
        fake_now_us() = 0;
        neck.Begin();
        bus().writes.clear();
    }
    // Run the motion task for ms milliseconds.
    void Run(int ms) {
        for (int t = 0; t < ms; t += Neck::MOTION_TICK_MS) {
            fake_advance_ms(Neck::MOTION_TICK_MS);
            neck.Tick();
        }
    }
};

}  // namespace

TEST(boot_marks_both_servos_holding) {
    Rig rig;
    CHECK_EQ(rig.neck.servos_found(), 2);
    CHECK(rig.neck.torque_on());
}

TEST(boot_with_silent_yaw_leaves_its_torque_unknown) {
    fake_now_us() = 0;
    Neck neck;
    neck.bus_for_test().read_fails[SERVO_YAW_ID] = true;
    neck.Begin();
    CHECK_EQ(neck.servos_found(), 1);
    CHECK(neck.yaw_torque() == Torque::kUnknown);
    CHECK(neck.pitch_torque() == Torque::kOn);
    CHECK(!neck.torque_on());
}

TEST(no_servos_at_boot_rejects_centring_and_motion) {
    fake_now_us() = 0;
    Neck neck;
    auto& bus = neck.bus_for_test();
    bus.read_fails[SERVO_YAW_ID] = bus.read_fails[SERVO_PITCH_ID] = true;
    CHECK(neck.Begin());
    CHECK_EQ(neck.servos_found(), 0);
    CHECK(neck.yaw_torque() == Torque::kUnknown);
    CHECK(neck.pitch_torque() == Torque::kUnknown);
    CHECK(!neck.StartMove(BOOT_INIT_YAW_DEG, BOOT_INIT_PITCH_DEG, 1500));
    CHECK(!neck.StartMove(30, 10, 200));
    fake_advance_ms(1500);
    neck.Tick();
    CHECK(bus.writes.empty());
    CHECK(!neck.moving());
}

TEST(readable_position_without_hold_ack_does_not_unlock_motion) {
    for (int id : {SERVO_YAW_ID, SERVO_PITCH_ID}) {
        fake_now_us() = 0;
        Neck neck;
        auto& bus = neck.bus_for_test();
        bus.position[SERVO_PITCH_ID] = 576;
        bus.write_fails[id] = true;
        CHECK(neck.Begin());
        CHECK_EQ(neck.servos_found(), 2);
        CHECK_EQ(neck.yaw_torque(), id == SERVO_YAW_ID ? Torque::kUnknown : Torque::kOn);
        CHECK_EQ(neck.pitch_torque(), id == SERVO_PITCH_ID ? Torque::kUnknown : Torque::kOn);
        CHECK_EQ(neck.pitch_deg(), 20);
        bus.writes.clear();
        CHECK(!neck.StartMove(BOOT_INIT_YAW_DEG, BOOT_INIT_PITCH_DEG, 1500));
        fake_advance_ms(1500);
        neck.Tick();
        CHECK(bus.writes.empty());
        CHECK(!neck.moving());
    }
}

TEST(torque_off_yaw_fails_still_releases_pitch) {
    Rig rig;
    rig.bus().torque_fails[SERVO_YAW_ID] = true;
    auto r = rig.neck.SetTorque(false);
    CHECK(!r.ok());
    CHECK(!r.yaw_ok);
    CHECK(r.pitch_ok);
    CHECK_EQ(rig.bus().AttemptsTo(SERVO_YAW_ID), 1);
    CHECK_EQ(rig.bus().AttemptsTo(SERVO_PITCH_ID), 1);
    CHECK(rig.neck.yaw_torque() == Torque::kUnknown);
    CHECK(rig.neck.pitch_torque() == Torque::kOff);
    CHECK(!rig.neck.torque_on());
}

TEST(torque_off_pitch_fails_reports_pitch) {
    Rig rig;
    rig.bus().torque_fails[SERVO_PITCH_ID] = true;
    auto r = rig.neck.SetTorque(false);
    CHECK(r.yaw_ok);
    CHECK(!r.pitch_ok);
    CHECK_EQ(rig.bus().AttemptsTo(SERVO_YAW_ID), 1);
    CHECK_EQ(rig.bus().AttemptsTo(SERVO_PITCH_ID), 1);
    CHECK(rig.neck.yaw_torque() == Torque::kOff);
    CHECK(rig.neck.pitch_torque() == Torque::kUnknown);
}

TEST(torque_off_both_fail_tries_both) {
    Rig rig;
    rig.bus().torque_fails[SERVO_YAW_ID] = true;
    rig.bus().torque_fails[SERVO_PITCH_ID] = true;
    auto r = rig.neck.SetTorque(false);
    CHECK(!r.yaw_ok);
    CHECK(!r.pitch_ok);
    CHECK_EQ(rig.bus().AttemptsTo(SERVO_YAW_ID), 1);
    CHECK_EQ(rig.bus().AttemptsTo(SERVO_PITCH_ID), 1);
    CHECK(rig.neck.yaw_torque() == Torque::kUnknown);
    CHECK(rig.neck.pitch_torque() == Torque::kUnknown);
    CHECK(!rig.neck.torque_on());
}

TEST(partial_torque_on_failure_keeps_motion_suspended) {
    Rig rig;
    rig.neck.SetTorque(false);
    rig.bus().torque_fails[SERVO_PITCH_ID] = true;
    auto r = rig.neck.SetTorque(true);
    CHECK(r.yaw_ok);
    CHECK(!r.pitch_ok);
    // Yaw holds, pitch is unknown: torque_on() is what set_head_angles and the
    // reflexes check, and it must stay false.
    CHECK(rig.neck.yaw_torque() == Torque::kOn);
    CHECK(!rig.neck.torque_on());

    // A retry that reaches both brings it back.
    rig.bus().torque_fails[SERVO_PITCH_ID] = false;
    CHECK(rig.neck.SetTorque(true).ok());
    CHECK(rig.neck.torque_on());
}

TEST(torque_failure_cancels_a_move_in_flight) {
    Rig rig;
    rig.neck.StartMove(40, 20, 400);
    rig.Run(100);
    CHECK(rig.neck.moving());
    rig.bus().torque_fails[SERVO_YAW_ID] = true;
    rig.neck.SetTorque(true);
    CHECK(!rig.neck.moving());
    size_t writes = rig.bus().writes.size();
    rig.Run(200);
    CHECK_EQ(rig.bus().writes.size(), writes);
}

TEST(acknowledged_move_reaches_target) {
    Rig rig;
    rig.neck.StartMove(30, 10, 200);
    rig.Run(300);
    CHECK(!rig.neck.moving());
    CHECK_EQ(rig.neck.yaw_deg(), 30);
    CHECK_EQ(rig.neck.pitch_deg(), 10);
    CHECK(!rig.neck.yaw_stalled());
}

TEST(dropped_writes_never_report_the_target_as_reached) {
    Rig rig;
    rig.bus().write_fails[SERVO_YAW_ID] = true;
    rig.neck.StartMove(30, 10, 200);
    rig.Run(100);
    // Yaw has not been acknowledged once, so it is still where it was.
    CHECK_EQ(rig.neck.yaw_deg(), 0);
    CHECK_EQ(rig.neck.yaw_target_deg(), 30);
    CHECK(rig.neck.moving());
    rig.Run(500);
    // Pitch arrived; yaw gave up after MAX_FAILED_WRITES and says so.
    CHECK_EQ(rig.neck.pitch_deg(), 10);
    CHECK_EQ(rig.neck.yaw_deg(), 0);
    CHECK(rig.neck.yaw_stalled());
    CHECK(!rig.neck.pitch_stalled());
    CHECK(!rig.neck.moving());
    int yaw_writes = 0;
    for (const auto& w : rig.bus().writes) yaw_writes += w.id == SERVO_YAW_ID;
    CHECK_EQ(yaw_writes, Neck::MAX_FAILED_WRITES);
}

TEST(one_dropped_write_is_retried_and_the_move_finishes) {
    Rig rig;
    rig.neck.StartMove(30, 0, 200);
    rig.bus().write_fails[SERVO_YAW_ID] = true;
    rig.Run(60);
    int stuck_at = rig.neck.yaw_deg();
    rig.bus().write_fails[SERVO_YAW_ID] = false;
    rig.Run(400);
    CHECK_EQ(stuck_at, 0);
    CHECK_EQ(rig.neck.yaw_deg(), 30);
    CHECK(!rig.neck.yaw_stalled());
}

TEST(a_new_move_clears_a_stall) {
    Rig rig;
    rig.bus().write_fails[SERVO_YAW_ID] = true;
    rig.neck.StartMove(30, 0, 100);
    rig.Run(400);
    CHECK(rig.neck.yaw_stalled());
    rig.bus().write_fails[SERVO_YAW_ID] = false;
    rig.neck.StartMove(-20, 0, 100);
    CHECK(!rig.neck.yaw_stalled());
    rig.Run(300);
    CHECK_EQ(rig.neck.yaw_deg(), -20);
}

TEST(measured_angles_come_from_the_servo) {
    Rig rig;
    rig.bus().position[SERVO_YAW_ID] = Neck::YawDegToPos(25);
    rig.bus().read_fails[SERVO_PITCH_ID] = true;
    int yaw = -999, pitch = -999;
    CHECK(!rig.neck.ReadMeasured(yaw, pitch));
    CHECK_EQ(yaw, 25);
    CHECK_EQ(pitch, -999);
}

TEST(torque_off_clears_the_old_target) {
    Rig rig;
    rig.neck.StartMove(40, 0, 400);
    rig.Run(100);
    rig.neck.SetTorque(false);
    CHECK_EQ(rig.neck.yaw_target_deg(), rig.neck.yaw_deg());
}

// Review on a112931: with yaw silent at boot, the board's 1,500 ms boot
// centring must not move pitch around an axis in an unknown state.
TEST(boot_centring_does_not_move_pitch_when_yaw_is_unknown) {
    fake_now_us() = 0;
    Neck neck;
    neck.bus_for_test().read_fails[SERVO_YAW_ID] = true;
    neck.bus_for_test().position[SERVO_PITCH_ID] = 576;
    neck.Begin();
    neck.bus_for_test().writes.clear();
    CHECK(!neck.torque_on());
    CHECK(!neck.StartMove(BOOT_INIT_YAW_DEG, BOOT_INIT_PITCH_DEG, 1500));
    for (int i = 0; i < 75; ++i) {
        fake_advance_ms(Neck::MOTION_TICK_MS);
        neck.Tick();
    }
    CHECK_EQ(neck.bus_for_test().writes.size(), 0u);
    CHECK_EQ(neck.bus_for_test().position[SERVO_PITCH_ID], 576);
    CHECK(!neck.moving());
}

TEST(no_move_is_staged_while_torque_is_off) {
    Rig rig;
    rig.neck.SetTorque(false);
    CHECK(!rig.neck.StartMove(30, 10, 200));
    rig.Run(300);
    CHECK_EQ(rig.bus().writes.size(), 0u);
    CHECK_EQ(rig.neck.yaw_target_deg(), rig.neck.yaw_deg());
}

TEST(motion_resumes_once_both_servos_confirm_torque) {
    fake_now_us() = 0;
    Neck neck;
    neck.bus_for_test().read_fails[SERVO_YAW_ID] = true;
    neck.Begin();
    neck.bus_for_test().read_fails[SERVO_YAW_ID] = false;
    CHECK(neck.SetTorque(true).ok());
    CHECK(neck.StartMove(20, 10, 200));
    for (int i = 0; i < 15; ++i) {
        fake_advance_ms(Neck::MOTION_TICK_MS);
        neck.Tick();
    }
    CHECK_EQ(neck.yaw_deg(), 20);
    CHECK_EQ(neck.pitch_deg(), 10);
}

int main() { return RunAllTests(); }
