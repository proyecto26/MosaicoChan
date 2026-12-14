// Tells the reflexes when the PC's session is over, so the head stops
// holding whatever the PC last asked for. Pure logic, tested on the host.
#pragma once

#include <cstdint>

// The session is up while the robot is connecting, listening or speaking.
// Ended() returns true once, when it has been down for grace_ms after having
// been up: the conversation ended or the link to the PC dropped. A short dip,
// such as a state change between turns, does not count.
class SessionWatch {
public:
    explicit SessionWatch(uint32_t grace_ms) : grace_ms_(grace_ms) {}

    bool Ended(uint32_t now_ms, bool in_session) {
        if (in_session) {
            was_up_ = true;
            down_ = false;
            return false;
        }
        if (!was_up_) {
            return false;
        }
        if (!down_) {
            down_ = true;
            down_since_ms_ = now_ms;
            return false;
        }
        if (now_ms - down_since_ms_ >= grace_ms_) {
            was_up_ = false;
            down_ = false;
            return true;
        }
        return false;
    }

private:
    uint32_t grace_ms_;
    bool was_up_ = false;
    bool down_ = false;
    uint32_t down_since_ms_ = 0;
};
