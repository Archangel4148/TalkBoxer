#pragma once

#include <cstdint>
#include <optional>

namespace talkbox {

enum class MidiKind {
    NoteOff,
    NoteOn,
    PolyPressure,
    ControlChange,
    ProgramChange,
    ChannelPressure,
    PitchBend,
    Other
};

// One channel-voice message. The firmware only produces pitch bend and
// control change. Keyboard input will use the same type for notes.
struct MidiEvent {
    std::uint8_t status = 0;
    std::uint8_t data1 = 0;
    std::uint8_t data2 = 0;

    // 1-16 for channel voice, 0 otherwise.
    int channel() const;
    MidiKind kind() const;
    bool isChannelVoice() const;

    // 14-bit pitch bend, 0..16383, center 8192. Empty when this is not a bend.
    std::optional<int> pitchBend() const;

    static MidiEvent noteOff(int channel, int note, int velocity);
    static MidiEvent noteOn(int channel, int note, int velocity);
    static MidiEvent controlChange(int channel, int controller, int value);
    static MidiEvent pitchBend(int channel, int value14);

    friend bool operator==(const MidiEvent& a, const MidiEvent& b) {
        return a.status == b.status && a.data1 == b.data1 && a.data2 == b.data2;
    }

    friend bool operator!=(const MidiEvent& a, const MidiEvent& b) { return !(a == b); }
};

// channel <= 0 or > 16 leaves the event unchanged. System bytes are unchanged.
MidiEvent withChannel(MidiEvent event, int channel);

}  // namespace talkbox
