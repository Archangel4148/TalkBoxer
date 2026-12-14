#pragma once

#include <cstdint>
#include <vector>

namespace talkbox::test {

// Same three-byte layout as TalkboxWheelsSerial.ino sendMidi() with MIDI_CH = 0.
inline std::vector<std::uint8_t> firmwarePitchBend(int value14) {
    return {0xE0,
            static_cast<std::uint8_t>(value14 & 0x7F),
            static_cast<std::uint8_t>((value14 >> 7) & 0x7F)};
}

inline std::vector<std::uint8_t> firmwareModWheel(int value) {
    return {0xB0, 0x01, static_cast<std::uint8_t>(value)};
}

}  // namespace talkbox::test
