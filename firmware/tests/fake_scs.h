// A fake bus with two SCS0009 servos for host tests. Return values follow
// FeetechScs: 0 is an acknowledged write, -1 is no answer, and ReadPos gives
// 0..1023 or -1.
//
// Every command takes as long as on the real bus, and behind the registers
// there is a head. A servo with its torque on runs to its goal at the speed in
// the data sheet. Without torque or without its 5 V it stays where somebody
// leaves it. So a test can ask what a person next to the robot would see.
#pragma once

#include "config.h"
#include "esp_timer.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <vector>

struct FakeScs {
    struct Status {
        uint8_t torque;
        uint8_t reg_41;
        uint16_t goal;
        uint16_t time_ms;
        uint16_t position;
    };
    struct Write {
        uint8_t id;
        int pos;
        int jump;  // steps between the goal and where the servo was, if it heard this
        int seq;
        int64_t at_us;
    };
    struct TorqueCall {
        uint8_t id;
        uint8_t on;
        int jump;  // the same, for the goal that the servo already had
        int seq;
        int64_t at_us;
    };

    // Faults. The servo hears the command, but the board gets no answer.
    std::map<uint8_t, bool> torque_fails;
    std::map<uint8_t, bool> write_fails;
    // The servo does not hear goals and torque commands at all.
    std::map<uint8_t, bool> deaf;
    // It does not hear a goal on its own, or a "let go" after this many others.
    std::map<uint8_t, bool> misses_goals;
    std::map<uint8_t, int> misses_release_after;
    // It does not take torque and goal in one frame, or only one of them, or the goal
    // lands one byte off, because nobody knows what the register between them does.
    enum class Hold : uint8_t { kTaken, kRefused, kOnlyTorque, kOnlyGoal, kOneByteOff };
    std::map<uint8_t, Hold> hold;
    // The servo does not answer reads.
    std::map<uint8_t, bool> read_fails;
    // What a servo says instead of its position, after this many right answers,
    // and how often.
    struct Wrong {
        uint8_t id = 0;
        int position = 0;
        int after = 0;
        int times = 1000000;
    };
    Wrong wrong;

    // A servo that starts has a move time of 0, as Waveshare's register map for the
    // SC series says. What the map and the data sheet leave open is here, so the
    // tests try every case. Does a goal also turn the torque on, as in other Feetech
    // servos? What else is in the registers after a power cut? How long after it does
    // a servo take orders, and when does it answer? It is about 200 ms in upstream
    // StackChan issue 138.
    enum : int { kOldGoal = -1, kWhereItIs = -2 };
    bool write_turns_torque_on = true;
    uint8_t torque_after_cut = 0;
    int goal_after_cut = 0;
    int hears_after_ms = 200;
    int answers_after_ms = 200;

    // After this many more commands the 5 V of one servo fail, or of both with
    // id 0, and come back at once if it is short. The board takes stall_ms until
    // it goes on. Negative: they do not fail. With kNobody only the board stalls.
    static constexpr uint8_t kNobody = 99;
    struct Cut {
        int commands = -1;
        uint8_t id = 0;
        bool is_short = false;
        int stall_ms = 0;
    };
    Cut cut;
    int64_t cut_us = -1;  // when it happened
    // The 5 V of this servo fail for a moment right before it gets its torque.
    uint8_t cut_before_torque = 0;
    // The servo hears this command, but its answer gets lost.
    int commands_until_lost = -1;
    // After this many more commands something happens by itself.
    struct Event {
        int commands = -1;
        std::function<void()> happens;
    };
    Event event;
    // The board loses its turn right before it sends one of the orders that take hold, after this
    // many others.
    struct Late {
        int orders = -1;
        int ms = 0;
        std::function<void()> meanwhile;
    };
    Late late;
    // A frame, the answer and the time in between.
    int command_us = 500;
    // How fast the servos turn, compared to the data sheet.
    double speed = 1;

    std::vector<Write> writes;
    std::vector<TorqueCall> torque_calls;
    // The most orders that reached a servo that had started again while the neck held
    // it or took hold. And how many of them came after it had said so.
    int most_orders_since_start = 0;
    int orders_in_spite_of_start = 0;
    // Orders to take hold of a servo that had just said that its torque is on already, or
    // something that makes no sense.
    int orders_in_spite_of_torque = 0;

    void begin(int, int, int, int, int) { ready_ = true; }

    int EnableTorque(uint8_t id, uint8_t on) {
        Servo& s = Command(id);
        const bool missed =
            !on && misses_release_after.contains(id) && misses_release_after[id]-- == 0;
        const bool heard = Hears(s) && !deaf[id] && !missed;
        torque_calls.push_back(
            {id, on, heard && on ? Steps(s.goal - s.pos) : 0, seq_++, fake_now_us()});
        if (heard) {
            s.torque = on;
        }
        return Answer(heard && Answers(s) && !torque_fails[id]);
    }

    int WriteGoal(uint8_t id, int pos) {
        Servo& s = Command(id);
        const bool heard = Hears(s) && !deaf[id] && !misses_goals[id];
        writes.push_back({id, pos, heard ? Steps(pos - s.pos) : 0, seq_++, fake_now_us()});
        if (heard) {
            s.goal = pos;
            s.torque |= write_turns_torque_on;
            CountOrder(s);
        }
        return Answer(heard && Answers(s) && !write_fails[id]);
    }

    // The neck takes hold: the goal, and the move time that a servo loses when it starts.
    int WritePos(uint8_t id, int pos, int time_ms, int) {
        LoseTurn();
        Servo& s = Command(id);
        orders_in_spite_of_torque += s.said_torque != 0;
        const bool heard = Hears(s) && !deaf[id] && !misses_goals[id];
        writes.push_back({id, pos, heard ? Steps(pos - s.pos) : 0, seq_++, fake_now_us()});
        if (heard) {
            s.goal = pos;
            s.time_ms = time_ms;
            s.torque |= write_turns_torque_on;
            s.has_restarted = false;
        }
        return Answer(heard && Answers(s) && !write_fails[id]);
    }

    int HoldAt(uint8_t id, int pos, uint8_t reg_41) {
        LoseTurn();
        Servo& s = Command(id);
        orders_in_spite_of_torque += s.said_torque > 1;
        if (id == cut_before_torque) {
            cut_before_torque = 0;
            CutPower(id);
            RestorePower(id);
            Watch();
        }
        const bool heard = Hears(s) && !deaf[id] && hold[id] != Hold::kRefused;
        const bool takes_goal = hold[id] != Hold::kOnlyTorque;
        if (hold[id] == Hold::kOneByteOff) pos = (reg_41 << 8 | pos >> 8) & 1023;
        torque_calls.push_back({id, 1, heard ? Steps((takes_goal ? pos : s.goal) - s.pos) : 0,
                                seq_++, fake_now_us()});
        if (heard) {
            if (takes_goal) s.goal = pos;
            s.torque |= hold[id] != Hold::kOnlyGoal;
            s.reg_41 = reg_41;
            CountOrder(s);
        }
        return Answer(heard && Answers(s) && !torque_fails[id]);
    }

    int ReadPos(uint8_t id) {
        Servo& s = Command(id);
        const bool is_wrong = id == wrong.id && wrong.after-- <= 0 && wrong.times-- > 0;
        return Answer(Answers(s) && !read_fails[id], is_wrong ? wrong.position : Rounded(s));
    }

    int ReadStatus(uint8_t id, Status& out) {
        Servo& s = Command(id);
        out.torque = s.torque;
        out.reg_41 = s.reg_41;
        out.goal = static_cast<uint16_t>(s.goal);
        out.time_ms = static_cast<uint16_t>(s.time_ms);
        const bool has_restarted = s.has_restarted;
        if (Answer(Answers(s) && !read_fails[id]) != 0) {
            return -1;
        }
        s.has_said_so = has_restarted;
        s.said_torque = out.torque;
        const int pos = ReadPos(id);
        out.position = static_cast<uint16_t>(pos);
        return pos < 0 ? -1 : 0;
    }

    // ---- the physical side

    // Where the servo is now.
    int At(uint8_t id) { return Rounded(Settled(id)); }
    int Goal(uint8_t id) { return Settled(id).goal; }
    bool Holding(uint8_t id) { return Settled(id).powered && Settled(id).torque == 1; }

    // Somebody turns a limp head, or holds one that fights back.
    void TurnByHand(uint8_t id, int pos) {
        Settled(id).pos = pos;
        servos_[id].watched_from = pos;
    }
    void Block(uint8_t id, int pos) {
        TurnByHand(id, pos);
        servos_[id].blocked = true;
    }
    void Unblock(uint8_t id) { Settled(id).blocked = false; }
    // It has something in its registers that this board did not write, for example torque from
    // before the board restarted.
    void HoldByItself(uint8_t id) { Settled(id).torque = 1; }
    void SetTorque(uint8_t id, uint8_t torque) { Settled(id).torque = torque; }
    void SetGoal(uint8_t id, int goal) { Settled(id).goal = goal; }
    void SetReg41(uint8_t id, uint8_t value) { Settled(id).reg_41 = value; }
    uint8_t Reg41(uint8_t id) { return Settled(id).reg_41; }
    // Since it was told a goal with a move time.
    bool HasStartedAgain(uint8_t id) { return Settled(id).has_restarted; }

    // From now on, or from a cut in the middle of a step: how far a servo turns the head, in
    // degrees, also if it comes back. Hands do not count.
    void Watch() {
        for (uint8_t id : {SERVO_YAW_ID, SERVO_PITCH_ID}) {
            Servo& s = Settled(id);
            s.watched_from = s.pos;
            s.furthest = 0;
        }
    }
    int Furthest(uint8_t id) {
        return static_cast<int>(std::ceil(Settled(id).furthest * 5 / SERVO_STEPS_PER_5_DEG));
    }
    int Furthest() { return std::max(Furthest(SERVO_YAW_ID), Furthest(SERVO_PITCH_ID)); }

    // The 5 V of one servo, or of both.
    void CutPower(uint8_t id) { Settled(id).powered = false; }
    void RestorePower(uint8_t id) {
        Servo& s = Settled(id);
        s.powered = true;
        s.hears_at_us = fake_now_us() + hears_after_ms * 1000;
        s.answers_at_us = fake_now_us() + answers_after_ms * 1000;
        s.torque = torque_after_cut;
        s.time_ms = 0;
        s.reg_41 = 0;
        s.has_restarted = true;
        s.has_said_so = false;
        s.orders_since_start = 0;
        if (goal_after_cut != kOldGoal) {
            s.goal = goal_after_cut == kWhereItIs ? At(id) : goal_after_cut;
        }
    }
    void CutPower() {
        CutPower(SERVO_YAW_ID);
        CutPower(SERVO_PITCH_ID);
    }
    void RestorePower() {
        RestorePower(SERVO_YAW_ID);
        RestorePower(SERVO_PITCH_ID);
    }

    int AttemptsTo(uint8_t id) const {
        int n = 0;
        for (const auto& c : torque_calls) n += c.id == id;
        return n;
    }
    int WritesTo(uint8_t id) const {
        int n = 0;
        for (const auto& w : writes) n += w.id == id;
        return n;
    }
    // The longest way that one command asked a servo to go, in degrees.
    int LongestJump() const {
        int jump = 0;
        for (const auto& w : writes) jump = w.jump > jump ? w.jump : jump;
        for (const auto& c : torque_calls) jump = c.jump > jump ? c.jump : jump;
        return jump * 5 / SERVO_STEPS_PER_5_DEG;
    }
    void Forget() {
        writes.clear();
        torque_calls.clear();
    }

private:
    struct Servo {
        double pos = 512;
        int goal = 512;
        int time_ms = 0;
        uint8_t torque = 0;
        uint8_t reg_41 = 0;
        bool has_restarted = false;
        bool has_said_so = false;
        uint8_t said_torque = 0;
        int orders_since_start = 0;
        double watched_from = 512;
        double furthest = 0;
        bool powered = true;
        bool blocked = false;
        int64_t hears_at_us = 0;
        int64_t answers_at_us = 0;
        int64_t settled_at_us = 0;
    };

    // An answer that does not come costs the time that FeetechScs waits for it.
    static constexpr int kNoAnswerUs = 20000;
    // 60 degrees in 0.125 s, without a load.
    static constexpr double kStepsPerUs = 480.0 * SERVO_STEPS_PER_5_DEG / 5 / 1e6;

    static int Steps(double way) { return static_cast<int>(std::lround(std::abs(way))); }
    static int Rounded(const Servo& s) { return static_cast<int>(std::lround(s.pos)); }

    void CountOrder(Servo& s) {
        s.orders_since_start += s.has_restarted;
        most_orders_since_start = std::max(most_orders_since_start, s.orders_since_start);
        orders_in_spite_of_start += s.has_restarted && s.has_said_so;
    }

    // FeetechScs does nothing before begin() either.
    bool Hears(const Servo& s) const {
        return ready_ && s.powered && fake_now_us() >= s.hears_at_us;
    }
    bool Answers(const Servo& s) const {
        return ready_ && s.powered && fake_now_us() >= s.answers_at_us;
    }
    Servo& Command(uint8_t id) {
        fake_now_us() += command_us;
        return Settled(id);
    }
    void LoseTurn() {
        if (late.orders >= 0 && late.orders-- == 0) {
            late.meanwhile();
            fake_advance_ms(late.ms);
        }
    }
    // What the board gets, and what happens until it goes on.
    int Answer(bool answers, int value = 0) {
        if (commands_until_lost >= 0 && commands_until_lost-- == 0) {
            answers = false;
        }
        if (!answers) {
            fake_now_us() += kNoAnswerUs;
        }
        if (cut.commands >= 0 && cut.commands-- == 0) {
            cut_us = fake_now_us();
            for (uint8_t id : {SERVO_YAW_ID, SERVO_PITCH_ID}) {
                if (cut.id != 0 && cut.id != id) continue;
                CutPower(id);
                if (cut.is_short) RestorePower(id);
            }
            Watch();
            fake_advance_ms(cut.stall_ms);
        }
        if (event.commands >= 0 && event.commands-- == 0) {
            event.happens();
        }
        return answers ? value : -1;
    }

    // The servo after it moved for the time since the last look at it.
    Servo& Settled(uint8_t id) {
        Servo& s = servos_[id];
        const double way =
            static_cast<double>(fake_now_us() - s.settled_at_us) * kStepsPerUs * speed;
        s.settled_at_us = fake_now_us();
        if (s.powered && s.torque == 1 && !s.blocked) {
            const double left = s.goal - s.pos;
            s.pos = std::abs(left) <= way ? s.goal : s.pos + std::copysign(way, left);
            s.furthest = std::max(s.furthest, std::abs(s.pos - s.watched_from));
        }
        return s;
    }

    std::map<uint8_t, Servo> servos_;
    bool ready_ = false;
    int seq_ = 0;
};
