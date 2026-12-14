#pragma once

#include "talkbox/MidiEvent.hpp"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace talkbox {

// Bounded queue between MidiSession and the mode 2 audio callback.
//
// push() runs on the session's threads, while the session lock is already
// held, so it must return quickly and must not call back into the session.
// pop() runs on the audio callback. clear() runs on the UI thread when a
// plugin is loaded or audio starts, so a new instrument does not replay a
// backlog. The mutex is held only long enough to copy events. The audio
// callback releases it before rendering.
//
// When the queue is full, controller messages are discarded first. A note-off
// (including note-on with velocity 0) and a critical event such as panic can
// displace a controller, then a note-on, to make room. A note-on never
// displaces a note-off.
class InstrumentQueue {
public:
    explicit InstrumentQueue(std::size_t capacity = 256);

    // True when the event is stored. False when it was discarded.
    bool push(const MidiEvent& event, bool critical = false);

    // Copies the oldest events into `destination` and removes them.
    // Returns how many were written. Does not allocate.
    std::size_t pop(MidiEvent* destination, std::size_t max);

    void clear();

    std::size_t size() const;
    std::uint64_t dropped() const;

private:
    struct Slot {
        MidiEvent event{};
        // 0 expendable, 1 note-on, 2 note-off or an explicitly critical event.
        std::uint8_t rank = 0;
    };

    Slot& at(std::size_t offset);
    bool evict(std::uint8_t maxRank);

    mutable std::mutex mutex_;
    std::vector<Slot> slots_;
    std::size_t read_ = 0;
    std::size_t write_ = 0;
    std::size_t count_ = 0;
    std::uint64_t dropped_ = 0;
};

}  // namespace talkbox
