// The servo neck: two SCS0009 servos, pan (yaw) and tilt (pitch).
//
// Copied from ServoNeck in xiaozhi-esp32 main/boards/m5stack/stackchan/stackchan.cc
// (MIT). MosaicoChan changes the degree conversion to use the calibration in
// config.h, clamps yaw as well as pitch, turns on the bus echo check, and asks
// both servos what they hold before every step. When something is wrong it tells
// them to let go of the head. Only a person who presses the button on the robot
// makes it hold the head.
//
// The bus is a template parameter so host tests can drive it with a fake bus
// (firmware/tests/). The firmware uses ServoNeck, the FeetechScs version.
#pragma once

#include "config.h"
#include "feetech_scs.h"

#include <esp_log.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>

// Why the neck does not hold the head, so the tools can say it in words.
enum class NeckReason : uint8_t {
    kNone,           // it holds the head
    kNotCalibrated,  // it only reads where the servos are (SERVO_NECK_STAGE 0)
    kNotAsked,       // the robot has started, and nobody has asked it with the button yet
    kLetGo,          // a tool asked it to let go
    kNoAnswer,       // a servo stopped answering, or taking its orders
    kLostPower,      // a servo has started again, or has forgotten its torque or its goal
    kMoved,          // the head does not get where it was sent: blocked, or turned by hand
    kOutOfReach,     // the head hangs further out than the neck takes hold of it
    kNotConfirmed,   // a servo did not confirm that it holds
};

// What the person next to the robot has to know.
enum class NeckNotice : uint8_t {
    kNone,         // the neck holds the head, or somebody has said that there is no neck
    kNotFound,     // stage 0, and no servo has answered since the start: perhaps there are none
    kKeepOff,      // a servo does not answer, or has not let go, so it may still push
    kPressToHold,  // both are limp: hold the head and press the button
    kCalibrate,    // both are limp: turn the head by hand and read the numbers
};

// Two Feetech SCS0009 on a half-duplex serial bus, interpolated on this side.
//
// Non-blocking by design. StartMove stages a request and returns; a task calls Tick() every
// MOTION_TICK_MS to advance it. That matters because this robot moves its head WHILE doing other
// things - it poses before speaking, wanders when idle, and moves to the beat - so a MoveHead
// that blocked for the duration of the move would stall speech and expressions with it.
// Upstream's nearest equivalent, electron-bot's Otto::MoveServos, blocks in a vTaskDelay loop,
// which is fine for a dancing robot and not for this one.
//
// Linear advance with a cubic ease-out, and no spring: the fork's spring mode needs
// smooth_ui_toolkit (110 files, 13570 lines, a git submodule) for one interpolator, and upstream
// has no submodules. The curve below is upstream's own, from electron-bot/movements.cc.
//
// The servos have a 5 V supply of their own. It can fail and come back while this board runs on
// its battery or on USB-C, and by then the head hangs somewhere else. So:
//
//   * While the head is limp, the neck asks the servos and tells them to let go. It sends nothing
//     else, because nobody has written down which other registers switch a torque on.
//   * To take hold, a servo first gets the place where it is as its goal, with a move time. Then
//     its torque goes out, with the same goal in the same frame, because it may just have started
//     again. So it has no other goal to go to, even if it takes only a part of that frame.
//   * The register map says that a servo starts with a move time of 0. Nothing writes that time
//     again after the neck has given it another one: neither the order with the torque nor the
//     goals of a move. So a 0 says that it has started again, whatever else it remembers. One
//     order may reach it before that.
//   * Every step first asks both servos for their registers and, twice, for their position. It
//     writes a goal only if both still hold, and each has its last goal or the one before.
//   * A goal is at most MAX_LEAD_DEG from where the servo was at most FRESH_MS ago. It has to say
//     that twice in a row, so one wrong answer leads no goal away.
//   * When something is wrong, both servos are told to let go until they confirm it.
//   * Only a person makes the neck hold the head: after the start, after a fault, and after a tool
//     let go of it. No program can see whether somebody has the head in their hand. But the button
//     is on the head, and the neck takes hold only while a finger is on it.
//   * A press answers a question that the person could read all the time, from before the press
//     until both servos hold. The question gets a new number whenever the neck lets go, and
//     whenever a limp servo is not as it should be or has started again. So after a fault the
//     finger has to leave the button, and press it again.
//   * The chip counts every press and every release by itself. So a task that gets no time for a
//     while still learns that there was one, and never takes two presses for one. This task may
//     also lose its turn right before an order. So it looks once more after the last one, and lets
//     go if the finger has left meanwhile.
//
// One mutex guards the bus and everything else here, for a whole step or a whole LetGo(). So
// nothing moves the head after it was let go, and a caller waits for a few milliseconds, or for
// 0.1 to 0.2 s while a servo does not answer.
template <typename ScsBus>
class ServoNeckT {
public:
    // What a servo last said about its torque. kUnknown: it did not answer, or something else.
    enum class Torque : uint8_t { kOff, kOn, kUnknown };

    // The button of the robot right now. edges is another number after every press and after every
    // release, whether or not a task has looked in between, and it is odd and even in turn. It is
    // -1 when nothing counts them.
    struct Button {
        bool down = false;
        int edges = -1;
        bool operator==(const Button&) const = default;
    };

    struct TorqueResult {
        bool yaw_ok = false;
        bool pitch_ok = false;
        bool ok() const { return yaw_ok && pitch_ok; }
    };

    // The whole neck at one moment. Angles are in degrees.
    struct State {
        bool holding;
        bool moving;
        bool stalled;  // the neck let go before the head got where it was sent
        NeckReason reason;
        NeckNotice notice;
        uint32_t question;  // the number of what the notice asks for, or 0 if it asks for nothing
        int servos_found;  // how many of the two said where they are the last time
        int yaw, pitch;    // the last order while it holds, or where the limp head hangs
        int target_yaw, target_pitch;
        int measured_yaw, measured_pitch;  // where the servos were when they last said it
        Torque yaw_torque, pitch_torque;
        int yaw_raw, pitch_raw;  // the same as positions, and -1 if the last answer was no good
    };

    static constexpr uint32_t MOTION_TICK_MS = 20;
    // How long a servo takes for every goal, so a dropped tick glides rather than steps. It is
    // also the mark of a servo that has not started again, because then it has 0.
    static constexpr int MOVE_TIME_MS = 30;
    // How old an answer may be when a command follows it. Without lost answers it takes 4 ms.
    static constexpr uint32_t FRESH_MS = 10;
    // At its top speed a servo turns 10 degrees between two steps, so this does not slow it down.
    static constexpr int MAX_LEAD_DEG = 15;
    // More than an SCS0009 can do: 60 degrees in 0.125 s at 4.8 V and without a load.
    static constexpr int TOP_DEG_PER_S = 600;
    // Two readings of a servo that does not move can differ by this much.
    static constexpr int SAME_DEG = 2;
    // Steps in a row in which a servo did not answer, answered too late or with a position that
    // cannot be, or did not have its last order.
    static constexpr int MAX_MISSES = 3;
    // The same by the clock, because a step takes longer while a servo does not answer.
    static constexpr uint32_t LOST_MS = 100;
    // Blocked: a servo that stays away from its last order for this long and hardly turns. The
    // time counts in full from FAR_BEHIND_DEG on, half halfway to BEHIND_DEG, and runs back
    // slowly below that.
    static constexpr int BLOCKED_MS = 200;
    static constexpr int FAR_BEHIND_DEG = 10;
    static constexpr int BEHIND_DEG = 5;
    // How long a press of the button lasts before it counts, and from when on it is no click.
    static constexpr uint32_t PRESS_MS = 2000;
    static constexpr uint32_t LONG_PRESS_MS = 1500;
    // After being up for so long the button is at rest, and a press is over. A contact that bounces
    // or slips meanwhile still belongs to it. What the button does in a longer time than UNSEEN_MS
    // without a look at it, nobody knows, so that is no rest.
    static constexpr uint32_t REST_MS = 200;
    static constexpr uint32_t UNSEEN_MS = 100;
    // What is down for less than this is noise, and no click.
    static constexpr uint32_t TOUCH_MS = 10;
    // Whoever has just put the head in its place still has a hand on it. The time counts from when
    // the finger leaves the button.
    static constexpr uint32_t STILL_AT_FIRST_MS = 5000;

    explicit ServoNeckT(Button (*read_button)(), bool calibrated = SERVO_NECK_STAGE > 0)
        : read_button_(read_button),
          mutex_(xSemaphoreCreateMutexStatic(&mutex_memory_)),
          calibrated_(calibrated) {}

    // Upstream's curve, from main/boards/electron-bot/movements.cc. Fast at the start, settling
    // into the target without overshooting it.
    static float EaseOutCubic(float t) {
        float inv = 1.0f - t;
        return 1.0f - inv * inv * inv;
    }

    // Degrees to a raw position and back, with the calibration in config.h.
    static constexpr int Steps(int deg) { return deg * SERVO_STEPS_PER_5_DEG / 5; }
    static constexpr int DegToPos(int deg, int centre, int direction) {
        return centre + direction * Steps(deg);
    }
    static constexpr int PosToDeg(int pos, int centre, int direction) {
        const int steps = direction * (pos - centre);
        const int half = steps < 0 ? -SERVO_STEPS_PER_5_DEG / 2 : SERVO_STEPS_PER_5_DEG / 2;
        return (steps * 5 + half) / SERVO_STEPS_PER_5_DEG;
    }

    static constexpr int YawDegToPos(int deg) {
        return DegToPos(std::clamp(deg, SAFE_YAW_MIN, SAFE_YAW_MAX), SERVO_YAW_CENTER_POS,
                        SERVO_YAW_DIRECTION);
    }
    static constexpr int PitchDegToPos(int deg) {
        return DegToPos(std::clamp(deg, SAFE_PITCH_MIN, SAFE_PITCH_MAX), SERVO_PITCH_CENTER_POS,
                        SERVO_PITCH_DIRECTION);
    }

    // The head starts limp, also when the servos still hold it from before a restart.
    void Begin() {
        Lock lock(mutex_);
        bus_.begin(SERVO_UART_NUM, SERVO_BAUDRATE, SERVO_TX_PIN, SERVO_RX_PIN, SERVO_BUS_ECHO);
        LetGo(calibrated_ ? NeckReason::kNotAsked : NeckReason::kNotCalibrated);
    }

    // Stage a move. Returns at once; Tick() does the work. Refuses, and returns false, unless
    // the neck has held the head for long enough. Every caller (tools, reflexes, the pat nod)
    // goes through here.
    bool StartMove(int yaw_deg, int pitch_deg, uint32_t duration_ms) {
        Lock lock(mutex_);
        if (!holding_ || still_) {
            return false;
        }
        Aim(yaw_, yaw_deg);
        Aim(pitch_, pitch_deg);
        path_ms_ = 0;
        duration_ms_ = duration_ms;
        return true;
    }

    // Let go of the head, so that it can be posed by hand. Always tries both servos, and a result
    // is only ok when the servo itself said that it let go, and where it is.
    TorqueResult LetGo() {
        Lock lock(mutex_);
        return LetGo(holding_ ? NeckReason::kLetGo : reason_);
    }

    // Which question the person can read from now on: State::question, or 0. The screen says so
    // from its own tasks, one at a time, and does not wait for a step of the neck.
    void Shown(uint32_t question) {
        if (question == shown_) {
            return;
        }
        if (question != 0) {
            shown_edges_ = read_button_().edges;
        }
        shown_ = question;
    }

    // True once after every short press, for the task that calls Tick(). The neck finds out by
    // itself what was a click, because whoever else measures the presses may be late, and then
    // takes one for another.
    bool TakeClick() {
        Lock lock(mutex_);
        return std::exchange(clicked_, false);
    }

    // Whatever the button does before its next rest is no click.
    void IgnorePress() {
        Lock lock(mutex_);
        ignored_ = true;
    }

    bool torque_on() const { return holding_; }
    bool moving() const {
        Lock lock(mutex_);
        return Moving();
    }

    // The measured angles are from the last step, or up to a second old while the head is limp.
    State state() const {
        Lock lock(mutex_);
        const bool on = holding_;
        return {
            .holding = on,
            .moving = Moving(),
            .stalled = stalled_,
            .reason = reason_,
            .notice = Notice(),
            .question = Question(),
            .servos_found = yaw_.sure + pitch_.sure,
            .yaw = ToDeg(yaw_, on ? yaw_.sent : yaw_.at),
            .pitch = ToDeg(pitch_, on ? pitch_.sent : pitch_.at),
            .target_yaw = ToDeg(yaw_, on ? yaw_.to : yaw_.at),
            .target_pitch = ToDeg(pitch_, on ? pitch_.to : pitch_.at),
            .measured_yaw = ToDeg(yaw_, yaw_.at),
            .measured_pitch = ToDeg(pitch_, pitch_.at),
            .yaw_torque = yaw_.torque,
            .pitch_torque = pitch_.torque,
            .yaw_raw = yaw_.sure ? yaw_.at : -1,
            .pitch_raw = pitch_.sure ? pitch_.at : -1,
        };
    }

    // For the log.
    static const char* ReasonName(NeckReason reason) {
        switch (reason) {
            case NeckReason::kNone: return "holding";
            case NeckReason::kNotCalibrated: return "not calibrated";
            case NeckReason::kNotAsked: return "waiting for the button";
            case NeckReason::kLetGo: return "asked to";
            case NeckReason::kNoAnswer: return "no answer";
            case NeckReason::kLostPower: return "a servo lost its power";
            case NeckReason::kMoved: return "blocked or turned by hand";
            case NeckReason::kOutOfReach: return "out of reach";
            case NeckReason::kNotConfirmed: return "not confirmed";
        }
        return "";
    }

    static const char* TorqueName(Torque t) {
        switch (t) {
            case Torque::kOn: return "on";
            case Torque::kOff: return "off";
            default: return "unknown";
        }
    }

    // One step for both axes. Call every MOTION_TICK_MS from a task.
    void Tick() {
        Lock lock(mutex_);
        const bool answered = IsAnswered();
        if (holding_) {
            Step();
        } else if (answered && calibrated_) {
            TakeHold();
        } else {
            no_neck_ |= answered;
            Look();
        }
    }

private:
    struct Lock {
        explicit Lock(SemaphoreHandle_t mutex) : mutex_(mutex) {
            xSemaphoreTake(mutex_, portMAX_DELAY);
        }
        ~Lock() { xSemaphoreGive(mutex_); }
        Lock(const Lock&) = delete;
        Lock& operator=(const Lock&) = delete;
        SemaphoreHandle_t mutex_;
    };

    struct Axis {
        const uint8_t id;
        const int centre;
        const int direction;
        const int safe_min, safe_max;  // where moves may go, in degrees
        const int hold_min, hold_max;  // where the neck may take hold of a limp head

        // What the servo said the last time it was asked. Positions are raw from here on.
        uint32_t asked_ms = 0;
        bool answers = false;  // it said what it has in its registers
        bool sure = false;     // and twice in a row where it is, which can be
        bool has_mark = false;  // the move time that the neck gave it, so it has not started again
        Torque torque = Torque::kUnknown;
        int goal = 0;
        uint8_t reg_41 = 0;
        int at = centre;  // the last time it was sure

        int sent = centre;  // the last order
        int had = centre;   // the last one that the servo is known to have
        int from = centre;  // the path of the move
        int to = centre;

        int was = centre;  // where it was in the last step that could use the answers
        int blocked_ms = 0;
    };

    static uint32_t NowMs() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }
    static int ToDeg(const Axis& axis, int pos) {
        return PosToDeg(pos, axis.centre, axis.direction);
    }
    // How far a servo can turn in this time.
    static int CanTurn(int ms) { return Steps(TOP_DEG_PER_S) * ms / 1000; }

    // ---- everything below runs with the mutex held

    static bool IsThere(const Axis& axis) {
        return std::abs(axis.to - axis.at) <= Steps(BEHIND_DEG);
    }
    bool HasArrived() const {
        return path_ms_ >= duration_ms_ && IsThere(yaw_) && IsThere(pitch_);
    }
    // Also while nobody knows where a servo is.
    bool Moving() const { return holding_ && !(HasArrived() && yaw_.sure && pitch_.sure); }

    NeckNotice Notice() const {
        if (holding_) {
            return NeckNotice::kNone;
        }
        if (limp_) {
            return calibrated_ ? NeckNotice::kPressToHold : NeckNotice::kCalibrate;
        }
        if (calibrated_ || found_) {
            return NeckNotice::kKeepOff;
        }
        return no_neck_ ? NeckNotice::kNone : NeckNotice::kNotFound;
    }

    // What the person is asked right now, if anything.
    uint32_t Question() const {
        const NeckNotice notice = Notice();
        const bool asks = notice == NeckNotice::kPressToHold || notice == NeckNotice::kNotFound;
        return asks ? question_ : 0;
    }

    // button_us_ is for how long the button has been as it is, as far as this task can tell. It
    // starts after the first look that saw it so, and ends before this one. So a late look makes it
    // shorter than it was, and never longer.
    void LookAtButton() {
        const int64_t now_us = esp_timer_get_time();
        // Twice the same, because it may change between its level and its count. One that never
        // stops changing must not keep the neck from letting go, so that is a change as well.
        Button button = read_button_();
        bool steady = false;
        for (int i = 0; i < 4 && !steady; ++i) {
            const Button again = read_button_();
            steady = again == button;
            button = again;
        }
        const int64_t end_us = esp_timer_get_time();
        const bool same = steady && button == button_;
        const bool unseen = end_us - looked_us_ > UNSEEN_MS * 1000;
        looked_us_ = end_us;
        if (!same) {
            button_ = button;
            button_from_us_ = end_us;
        }
        button_us_ = same ? now_us - button_from_us_ : 0;
        if (!button.down) {
            up_edges_ = button.edges;
        }

        // Since its last rest the button is down after every odd change, and up after every even
        // one. If not, its counter does not work, and nobody knows how often it was pressed.
        ignored_ |= steady && button.down != (((button.edges ^ rested_edges_) & 1) != 0);
        touched_ |= button.down && button_us_ >= TOUCH_MS * 1000;
        if (!same || button.down || unseen) {
            quiet_from_us_ = end_us;
        } else if (now_us - quiet_from_us_ >= REST_MS * 1000) {
            Rest(now_us);
        }
    }

    // All that the button has done since its last rest is one press. It is a click if it was surely
    // down for a moment, and surely short: from the last look at the button at rest to the first
    // one that saw it up again, whatever the neck has missed in between.
    void Rest(int64_t now_us) {
        clicked_ |= touched_ && !ignored_ && quiet_from_us_ - rested_us_ < LONG_PRESS_MS * 1000;
        touched_ = false;
        ignored_ = false;
        rested_edges_ = button_.edges;
        rested_us_ = now_us;
    }

    // Whether a finger is on the button right now, for long enough, and came when the person could
    // already read the question. They still can. And the chip has counted that it came, so it
    // would also count if it left for a moment.
    bool IsAnswered() {
        LookAtButton();
        const uint32_t question = Question();
        return question != 0 && shown_ == question && button_.edges != shown_edges_ &&
               button_.down && button_us_ >= PRESS_MS * 1000 && button_.edges >= 0 &&
               button_.edges != up_edges_;
    }

    // False unless the servo says twice in a row that it is in the same place. Its registers count
    // after the first time.
    bool Ask(Axis& axis) {
        typename ScsBus::Status status;
        const bool had_mark = axis.has_mark;
        axis.asked_ms = NowMs();
        axis.sure = axis.has_mark = false;
        axis.torque = Torque::kUnknown;
        axis.answers = bus_.ReadStatus(axis.id, status) == 0;
        if (!axis.answers) {
            return false;
        }
        found_ = true;
        axis.has_mark = status.time_ms == MOVE_TIME_MS;
        if (had_mark && !axis.has_mark) {
            ++question_;  // it has started again, so a press from before that does not count
        }
        axis.torque = status.torque == 0   ? Torque::kOff
                      : status.torque == 1 ? Torque::kOn
                                           : Torque::kUnknown;
        axis.goal = status.goal;
        axis.reg_41 = status.reg_41;
        const int at = bus_.ReadPos(axis.id);
        if (status.position > 1023 || at < 0 || at > 1023 ||
            std::abs(at - status.position) > Steps(SAME_DEG)) {
            return false;
        }
        axis.at = at;
        axis.sure = true;
        return true;
    }
    // Ask it, and see whether it is still in this place.
    bool IsAt(Axis& axis, int here) {
        return Ask(axis) && std::abs(axis.at - here) <= Steps(SAME_DEG);
    }
    static bool IsLimp(const Axis& axis) { return axis.sure && axis.torque == Torque::kOff; }
    bool AskBoth() {
        const bool pitch = Ask(pitch_);
        const bool both = Ask(yaw_) && pitch;
        const bool limp = IsLimp(pitch_) && IsLimp(yaw_);
        if (limp_ && !limp) {
            ++question_;  // a press that began before this was for the head as it was then
        }
        limp_ = limp;
        return both;
    }
    static bool Fresh(const Axis& axis) {
        return axis.sure && NowMs() - axis.asked_ms <= FRESH_MS;
    }
    // Whether the servos that answered are as this neck left them.
    bool StillHold() const {
        for (const Axis* axis : {&pitch_, &yaw_}) {
            if (axis->answers && (axis->torque != Torque::kOn || !axis->has_mark ||
                                  (axis->goal != axis->sent && axis->goal != axis->had))) {
                return false;
            }
        }
        return true;
    }

    void Aim(Axis& axis, int deg) {
        deg = std::clamp(deg, axis.safe_min, axis.safe_max);
        axis.from = axis.sent;
        axis.to = DegToPos(deg, axis.centre, axis.direction);
    }

    // Where the eased curve is now.
    int Path(const Axis& axis) const {
        if (path_ms_ >= duration_ms_) {
            return axis.to;
        }
        const float t = static_cast<float>(path_ms_) / static_cast<float>(duration_ms_);
        return axis.from + static_cast<int>(lroundf((axis.to - axis.from) * EaseOutCubic(t)));
    }

    void Step() {
        // Progress goes by the clock, so bus latency cannot stretch a move. After a longer gap it
        // goes on from where it was instead of making up for it.
        const uint32_t now_ms = NowMs();
        const uint32_t step_ms = std::min(now_ms - stepped_ms_, 2 * MOTION_TICK_MS);
        stepped_ms_ = now_ms;
        if (!button_.down && button_us_ >= STILL_AT_FIRST_MS * 1000) {
            still_ = false;
        }

        bool usable = AskBoth();
        if (!StillHold()) {
            LetGo(NeckReason::kLostPower);
            return;
        }
        const int since_ms = static_cast<int>(std::min<uint32_t>(now_ms - judged_ms_, 1000));
        bool missed = late_;
        for (Axis* axis : {&pitch_, &yaw_}) {
            if (!axis->answers) {
                continue;
            }
            axis->had = axis->goal;
            missed |= axis->goal != axis->sent;
            // A position that it cannot have reached since the last one is a wrong reading.
            axis->sure &= std::abs(axis->at - axis->was) <= CanTurn(since_ms) + Steps(SAME_DEG);
            usable &= axis->sure;
        }
        misses_ = missed || !usable ? misses_ + 1 : 0;
        if (misses_ >= MAX_MISSES || (!usable && NowMs() - judged_ms_ > LOST_MS)) {
            LetGo(NeckReason::kNoAnswer);
            return;
        }
        if (!usable) {
            return;  // the path waits
        }

        judged_ms_ = now_ms;
        bool blocked = false;
        for (Axis* axis : {&pitch_, &yaw_}) {
            blocked |= Blocked(*axis, since_ms);
            axis->was = axis->at;
        }
        if (blocked) {
            LetGo(NeckReason::kMoved);
            return;
        }
        path_ms_ = std::min(path_ms_ + step_ms, duration_ms_);
        late_ = false;
        for (Axis* axis : {&pitch_, &yaw_}) {
            late_ |= !Order(*axis);
        }
    }

    // The next goal: where the path is, or as near to it as the lead allows. So a head that is
    // blocked or turned by hand never has a goal far away. The next step sees whether the servo
    // has it. False when the answer is too old to send anything.
    bool Order(Axis& axis) {
        const int lead = Steps(MAX_LEAD_DEG);
        const int goal = std::clamp(Path(axis), axis.at - lead, axis.at + lead);
        if (goal != axis.had) {
            if (!Fresh(axis)) {
                return false;
            }
            bus_.WriteGoal(axis.id, goal);
        }
        axis.sent = goal;
        return true;
    }

    // Since the last step that could use the answers, the servo had its last order and turned
    // from axis.was to axis.at. A free one gets there, or turns as fast as it can. The time counts
    // when it did less than a quarter of that. Neither a new move nor a wrong reading starts it
    // anew, so a PC that repeats its orders does not hide a blocked head.
    static bool Blocked(Axis& axis, int since_ms) {
        const int left = axis.sent - axis.was;
        const int turned = left < 0 ? axis.was - axis.at : axis.at - axis.was;
        const int behind = std::abs(left) - Steps(BEHIND_DEG);
        const int range = Steps(FAR_BEHIND_DEG) - Steps(BEHIND_DEG);
        if (behind > 0 && turned * 4 < std::min(std::abs(left), CanTurn(since_ms))) {
            axis.blocked_ms += since_ms * std::min(behind, range) / range;
        } else {
            axis.blocked_ms = std::max(axis.blocked_ms - since_ms / 4, 0);
        }
        return axis.blocked_ms >= BLOCKED_MS;
    }

    TorqueResult LetGo(NeckReason why) {
        if (holding_) {
            stalled_ = why != NeckReason::kLetGo && !HasArrived();
            ESP_LOGW(TAG_NECK, "letting go, %s: yaw at %d of %d, pitch at %d of %d",
                     ReasonName(why), yaw_.at, yaw_.sent, pitch_.at, pitch_.sent);
        }
        holding_ = false;
        ++question_;
        reason_ = why;
        let_go_ms_ = NowMs();
        return Release();
    }

    // Tell both servos first and ask them after it. The one that has just answered goes first, so
    // a silent one does not hold it up.
    TorqueResult Release() {
        Axis& first = pitch_.answers ? pitch_ : yaw_;
        Axis& second = pitch_.answers ? yaw_ : pitch_;
        bus_.EnableTorque(first.id, 0);
        bus_.EnableTorque(second.id, 0);
        AskBoth();
        looked_ms_ = NowMs();
        return {IsLimp(yaw_), IsLimp(pitch_)};
    }

    // While the neck does not hold the head, no servo may. One that does, or that was not reached,
    // is told again.
    void Look() {
        const uint32_t now_ms = NowMs();
        const uint32_t every_ms = !limp_ && now_ms - let_go_ms_ < 1000 ? 100 : 1000;
        if (now_ms - looked_ms_ < every_ms) {
            return;
        }
        AskBoth();
        looked_ms_ = NowMs();
        if (!limp_) {
            Release();
        }
        if (!calibrated_ && (yaw_.answers || pitch_.answers)) {
            ESP_LOGI(TAG_NECK, "turn (servo %u) at %d, tilt (servo %u) at %d", yaw_.id,
                     yaw_.sure ? yaw_.at : -1, pitch_.id, pitch_.sure ? pitch_.at : -1);
        }
    }

    // Nothing is written before both servos have said that they are limp and where they are. If one
    // is not, the press is void, and Hold() sees that.
    void TakeHold() {
        NeckReason problem = NeckReason::kNone;
        stalled_ = false;
        if (!AskBoth()) {
            problem = NeckReason::kNoAnswer;
        } else if (!WithinReach(pitch_) || !WithinReach(yaw_)) {
            problem = NeckReason::kOutOfReach;
        } else if (!Hold(pitch_) || !Hold(yaw_) || !IsAnswered()) {
            // Pitch first, because pitch is the axis that falls.
            problem = NeckReason::kNotConfirmed;
        }
        if (problem != NeckReason::kNone) {
            ESP_LOGW(TAG_NECK, "not holding the head: %s", ReasonName(problem));
            LetGo(problem);
            return;
        }
        path_ms_ = duration_ms_ = 0;
        still_ = true;
        stepped_ms_ = judged_ms_ = NowMs();
        misses_ = 0;
        late_ = false;
        reason_ = NeckReason::kNone;
        holding_ = true;
    }

    static bool WithinReach(const Axis& axis) {
        const int deg = ToDeg(axis, axis.at);
        return deg >= axis.hold_min && deg <= axis.hold_max;
    }

    // Hold the servo where it is. Its old goal is from before, and after a power cut it has none
    // worth going to (upstream StackChan issues 121 and 123). So it gets the goal and its mark
    // first, and its torque only when it has said that it has both. If it starts again right
    // before that, it holds at the right place, but without the mark. Then the neck lets go.
    bool Hold(Axis& axis) {
        const int here = axis.at;
        if (!StillAt(axis, here) || axis.torque != Torque::kOff) {
            return false;
        }
        bus_.WritePos(axis.id, here, MOVE_TIME_MS, 0);
        // This goal may have switched its torque on already.
        if (!StillAt(axis, here) || axis.torque == Torque::kUnknown || axis.goal != here ||
            !axis.has_mark) {
            return false;
        }
        const bool heard = bus_.HoldAt(axis.id, here, axis.reg_41) == 0;
        if (!heard || !IsAt(axis, here) || axis.goal != here || axis.torque != Torque::kOn ||
            !axis.has_mark) {
            ESP_LOGW(TAG_NECK, "servo %u did not confirm that it holds %d", axis.id, here);
            return false;
        }
        axis.sent = axis.had = axis.from = axis.to = axis.was = here;
        axis.blocked_ms = 0;
        ESP_LOGI(TAG_NECK, "servo %u held at raw %d (%d deg)", axis.id, here, ToDeg(axis, here));
        return true;
    }
    // Everything that has to be true right before each of the two orders that take hold of a limp
    // servo. The time comes last, so neither its answer nor the look at the button is an old one.
    bool StillAt(Axis& axis, int here) {
        return IsAt(axis, here) && WithinReach(axis) && IsAnswered() && Fresh(axis);
    }

    static constexpr const char* TAG_NECK = "ServoNeck";

    ScsBus bus_;
    Button (*const read_button_)();
    StaticSemaphore_t mutex_memory_;
    const SemaphoreHandle_t mutex_;
    const bool calibrated_;
    Axis yaw_{SERVO_YAW_ID, SERVO_YAW_CENTER_POS, SERVO_YAW_DIRECTION, SAFE_YAW_MIN, SAFE_YAW_MAX,
              HOLD_YAW_MIN, HOLD_YAW_MAX};
    Axis pitch_{SERVO_PITCH_ID, SERVO_PITCH_CENTER_POS, SERVO_PITCH_DIRECTION, SAFE_PITCH_MIN,
                SAFE_PITCH_MAX, HOLD_PITCH_MIN, HOLD_PITCH_MAX};
    std::atomic<bool> holding_{false};  // also read without the mutex
    bool limp_ = false;                 // both servos said so the last time, and where they are
    bool found_ = false;                // a servo has answered since the start

    // The question and its answer. Other tasks use the atomics without the mutex.
    uint32_t question_ = 0;  // Begin() makes it 1
    bool no_neck_ = false;   // somebody has said so, and no servo has answered yet
    std::atomic<uint32_t> shown_{0};    // the question that the person can read
    std::atomic<int> shown_edges_{0};   // the button when it came on, and written before it
    Button button_;                     // the last look at it
    int64_t button_from_us_ = 0;
    int64_t button_us_ = 0;
    int up_edges_ = -1;  // in the last look that saw it up
    int64_t looked_us_ = 0;
    int64_t quiet_from_us_ = 0;  // since when it is up, without a longer time that nobody has seen
    int64_t rested_us_ = 0;      // the last look at it at rest
    int rested_edges_ = -1;
    bool touched_ = false;  // it was surely down for TOUCH_MS since then
    bool ignored_ = true;   // what it does until the next one is no click, also after the start
    bool clicked_ = false;

    // The move. Both axes start and end together.
    uint32_t path_ms_ = 0;
    uint32_t duration_ms_ = 0;
    uint32_t stepped_ms_ = 0;
    uint32_t judged_ms_ = 0;  // the last step that could use the answers
    bool still_ = false;      // nothing may move the head yet
    int misses_ = 0;
    bool late_ = false;  // an answer came too late for the order that should follow it

    // After it let go, and before Begin().
    NeckReason reason_ = NeckReason::kNotAsked;
    bool stalled_ = false;
    uint32_t let_go_ms_ = 0;
    uint32_t looked_ms_ = 0;

#ifdef SERVO_NECK_TESTING
public:
    ScsBus& bus_for_test() { return bus_; }
#endif
};

using ServoNeck = ServoNeckT<FeetechScs>;

static_assert(SERVO_NECK_STAGE >= 0 && SERVO_NECK_STAGE <= 2, "There are stages 0, 1 and 2.");
static_assert(SERVO_YAW_DIRECTION * SERVO_YAW_DIRECTION == 1 &&
                  SERVO_PITCH_DIRECTION * SERVO_PITCH_DIRECTION == 1 && SERVO_STEPS_PER_5_DEG > 0,
              "A direction is 1 or -1, and the scale is positive.");
// A servo counts from 0 to 1023. A centre too close to one end leaves no room for the whole turn.
constexpr bool IsServoPosition(int pos) { return pos >= 0 && pos <= 1023; }
static_assert(IsServoPosition(ServoNeck::YawDegToPos(SAFE_YAW_MIN)) &&
                  IsServoPosition(ServoNeck::YawDegToPos(SAFE_YAW_MAX)) &&
                  IsServoPosition(ServoNeck::PitchDegToPos(SAFE_PITCH_MIN)) &&
                  IsServoPosition(ServoNeck::PitchDegToPos(SAFE_PITCH_MAX)),
              "A SERVO_*_CENTER_POS in config.h is wrong, or a horn is on the wrong tooth");
