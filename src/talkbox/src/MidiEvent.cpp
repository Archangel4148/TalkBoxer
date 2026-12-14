#include "talkbox/MidiEvent.hpp"

namespace talkbox {
namespace {

int clampInt(int value, int lo, int hi) {
    if (value < lo) {
        return lo;
    }
    if (value > hi) {
        return hi;
    }
    return value;
}

std::uint8_t channelNibble(int channel) {
    return static_cast<std::uint8_t>(clampInt(channel, 1, 16) - 1);
}

}  // namespace

int MidiEvent::channel() const {
    if (status < 0x80 || status >= 0xF0) {
        return 0;
    }
    return int(status & 0x0F) + 1;
}

MidiKind MidiEvent::kind() const {
    switch (status & 0xF0) {
    case 0x80:
        return MidiKind::NoteOff;
    case 0x90:
        return MidiKind::NoteOn;
    case 0xA0:
        return MidiKind::PolyPressure;
    case 0xB0:
        return MidiKind::ControlChange;
    case 0xC0:
        return MidiKind::ProgramChange;
    case 0xD0:
        return MidiKind::ChannelPressure;
    case 0xE0:
        return MidiKind::PitchBend;
    default:
        return MidiKind::Other;
    }
}

bool MidiEvent::isChannelVoice() const { return status >= 0x80 && status < 0xF0; }

std::optional<int> MidiEvent::pitchBend() const {
    if ((status & 0xF0) != 0xE0) {
        return std::nullopt;
    }
    return (int(data2) << 7) | int(data1);
}

MidiEvent MidiEvent::noteOff(int channel, int note, int velocity) {
    MidiEvent event;
    event.status = static_cast<std::uint8_t>(0x80 | channelNibble(channel));
    event.data1 = static_cast<std::uint8_t>(clampInt(note, 0, 127));
    event.data2 = static_cast<std::uint8_t>(clampInt(velocity, 0, 127));
    return event;
}

MidiEvent MidiEvent::noteOn(int channel, int note, int velocity) {
    MidiEvent event;
    event.status = static_cast<std::uint8_t>(0x90 | channelNibble(channel));
    event.data1 = static_cast<std::uint8_t>(clampInt(note, 0, 127));
    event.data2 = static_cast<std::uint8_t>(clampInt(velocity, 0, 127));
    return event;
}

MidiEvent MidiEvent::controlChange(int channel, int controller, int value) {
    MidiEvent event;
    event.status = static_cast<std::uint8_t>(0xB0 | channelNibble(channel));
    event.data1 = static_cast<std::uint8_t>(clampInt(controller, 0, 127));
    event.data2 = static_cast<std::uint8_t>(clampInt(value, 0, 127));
    return event;
}

MidiEvent MidiEvent::pitchBend(int channel, int value14) {
    const int value = clampInt(value14, 0, 16383);
    MidiEvent event;
    event.status = static_cast<std::uint8_t>(0xE0 | channelNibble(channel));
    event.data1 = static_cast<std::uint8_t>(value & 0x7F);
    event.data2 = static_cast<std::uint8_t>((value >> 7) & 0x7F);
    return event;
}

MidiEvent withChannel(MidiEvent event, int channel) {
    if (!event.isChannelVoice() || channel < 1 || channel > 16) {
        return event;
    }
    event.status = static_cast<std::uint8_t>((event.status & 0xF0) | channelNibble(channel));
    return event;
}

}  // namespace talkbox
