// A fake SCS0009 bus for host tests. It records every call and lets a test
// decide which servo answers. Return values follow FeetechScs: 0 is an
// acknowledged write, -1 is no answer; ReadPos returns 0..1023 or -1.
#pragma once

#include <cstdint>
#include <map>
#include <vector>

struct FakeScs {
    struct Write {
        uint8_t id;
        int pos;
        int time_ms;
    };
    struct TorqueCall {
        uint8_t id;
        uint8_t on;
    };

    std::map<uint8_t, int> position;        // what ReadPos reports
    std::map<uint8_t, bool> torque_fails;   // EnableTorque gets no answer
    std::map<uint8_t, bool> write_fails;    // WritePos gets no answer
    std::map<uint8_t, bool> read_fails;     // ReadPos gets no answer
    std::vector<Write> writes;
    std::vector<TorqueCall> torque_calls;

    void begin(int, int, int, int, int) {}

    int EnableTorque(uint8_t id, uint8_t on) {
        torque_calls.push_back({id, on});
        return torque_fails[id] ? -1 : 0;
    }

    int WritePos(uint8_t id, int pos, int time_ms, int) {
        writes.push_back({id, pos, time_ms});
        if (write_fails[id]) {
            return -1;
        }
        position[id] = pos;
        return 0;
    }

    int ReadPos(uint8_t id) {
        if (read_fails[id]) {
            return -1;
        }
        auto it = position.find(id);
        return it == position.end() ? 512 : it->second;
    }

    int AttemptsTo(uint8_t id) const {
        int n = 0;
        for (const auto& c : torque_calls) n += c.id == id;
        return n;
    }
};
