#pragma once

#include "talkbox/MidiEvent.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace talkbox {

// Turns the ESP32 byte stream into MIDI events.
//
// The firmware writes fixed 3-byte messages: pitch bend (0xEn) or control
// change (0xBn), each followed by two data bytes. There is no framing byte
// and no running status. See docs/protocol.md.
//
// A parser instance holds at most one partial message. Call reset() when the
// serial port reconnects so bytes from the old stream cannot finish a message
// in the new one. The parser itself does not allocate; growth of `out` is up
// to the caller (reuse one vector and reserve it).
class FirmwareProtocolParser {
public:
    struct Stats {
        std::uint64_t bytesSeen = 0;
        std::uint64_t messagesEmitted = 0;
        // Status bytes that are not pitch bend or control change, and data
        // bytes that arrived while no message was in progress.
        std::uint64_t bytesDropped = 0;
        // A new status byte arrived before the current message had both data
        // bytes. The incomplete message is discarded and the new status is
        // processed on its own.
        std::uint64_t resyncs = 0;
    };

    void reset();
    const Stats& stats() const { return stats_; }

    // Appends complete messages to `out`. Does not clear `out`.
    void pushBytes(const std::uint8_t* data, std::size_t size, std::vector<MidiEvent>& out);

    static bool isAcceptedStatus(std::uint8_t byte);

private:
    enum class Phase { WantStatus, WantData1, WantData2 };

    void consume(std::uint8_t byte, std::vector<MidiEvent>& out);

    Phase phase_ = Phase::WantStatus;
    std::uint8_t status_ = 0;
    std::uint8_t data1_ = 0;
    Stats stats_{};
};

}  // namespace talkbox
