// The robot's record of head events, as the PC reads it.
//
// Sequence numbers restart at 1 on every boot, so each boot also gets a random
// boot_id. The PC keeps the pair (boot_id, last seq) as its cursor and
// de-duplicates on (boot_id, seq). The log keeps the newest kCapacity events;
// a page says how many the reader missed when older ones were dropped, and
// says reset when the robot restarted since the reader's cursor.
//
// Plain C++ with no ESP-IDF calls, so host tests can drive it. HeadSensors
// guards it with a mutex.
#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

struct HeadEvent {
    uint32_t seq = 0;
    int64_t t_ms = 0;  // milliseconds since boot (monotonic): when it was recognised
    // When the person began it: the first touch of the first merged pat, the
    // hand arriving over the sensor, the tag being read. Always <= t_ms.
    int64_t started_ms = 0;
    std::string type;  // "pat", "wave" or "nfc_tap"
    int count = 1;     // pats merged into this event
    std::string uid;   // NFC tag UID in hex, for nfc_tap
};

struct HeadEventPage {
    uint32_t boot_id = 0;
    // The reader's boot_id is not this boot's, or its cursor is past the
    // newest event: the robot restarted. The page starts from this boot's
    // first retained event, and the reader should replace its cursor.
    bool reset = false;
    // Events the reader never saw because the log dropped them before it
    // asked. 0 when nothing was lost.
    uint32_t missed = 0;
    // seq of the oldest retained event and of the newest event (0 if none yet).
    uint32_t oldest_seq = 0;
    uint32_t last_seq = 0;
    std::vector<HeadEvent> events;
};

// An approval gate on the robot's clock (#15). The PC opens it when the
// prompt is presented, with the robot's now_ms from that same call, and
// names the action it is asking about.
struct HeadGate {
    uint32_t boot_id = 0;
    int64_t prompt_ms = 0;
};

// Whether an event can answer a gate: it was delivered live, it is from the
// same boot, and the person began it after the prompt was presented. A pat
// released before the prompt but merged and sent after it does not count,
// and neither does anything recovered from history. Which action the gate is
// about stays on the PC; the event answers only the gate that was open.
inline bool AnswersGate(const HeadEvent& event, uint32_t event_boot_id, bool live,
                        const HeadGate& gate) {
    return live && gate.boot_id != 0 && event_boot_id == gate.boot_id &&
           event.started_ms > gate.prompt_ms;
}

class HeadEventLog {
public:
    static constexpr size_t kCapacity = 32;

    // boot_id must not be 0: 0 is what a reader sends before its first read.
    explicit HeadEventLog(uint32_t boot_id = 1) : boot_id_(boot_id == 0 ? 1 : boot_id) {}

    void set_boot_id(uint32_t boot_id) { boot_id_ = boot_id == 0 ? 1 : boot_id; }
    uint32_t boot_id() const { return boot_id_; }
    uint32_t last_seq() const { return next_seq_ - 1; }

    // Numbers the event, keeps it and returns its seq.
    uint32_t Add(HeadEvent event) {
        event.seq = next_seq_++;
        events_.push_back(std::move(event));
        while (events_.size() > kCapacity) {
            events_.pop_front();
        }
        return events_.back().seq;
    }

    // Everything after the reader's cursor, oldest first.
    HeadEventPage After(uint32_t reader_boot_id, uint32_t after_seq) const {
        HeadEventPage page;
        page.boot_id = boot_id_;
        page.last_seq = last_seq();
        page.oldest_seq = events_.empty() ? next_seq_ : events_.front().seq;
        if (reader_boot_id != boot_id_ || after_seq > page.last_seq) {
            page.reset = true;
            after_seq = 0;
        }
        if (page.oldest_seq > after_seq + 1) {
            page.missed = page.oldest_seq - after_seq - 1;
        }
        for (const auto& event : events_) {
            if (event.seq > after_seq) {
                page.events.push_back(event);
            }
        }
        if (events_.empty()) {
            page.oldest_seq = 0;
        }
        return page;
    }

private:
    uint32_t boot_id_;
    uint32_t next_seq_ = 1;
    std::deque<HeadEvent> events_;
};
