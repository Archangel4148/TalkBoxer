#pragma once

#include "talkbox/MidiEvent.hpp"

#include <sstream>
#include <string>

namespace talkbox {

// One-line text form used by talkbox-decode. Not used on the audio path.
inline std::string formatEvent(const MidiEvent& event) {
    std::ostringstream line;
    switch (event.kind()) {
    case MidiKind::PitchBend:
        line << "pitchbend channel=" << event.channel() << " value=" << *event.pitchBend();
        break;
    case MidiKind::ControlChange:
        line << "cc channel=" << event.channel() << " number=" << int(event.data1)
             << " value=" << int(event.data2);
        break;
    case MidiKind::NoteOn:
        line << "note-on channel=" << event.channel() << " note=" << int(event.data1)
             << " velocity=" << int(event.data2);
        break;
    case MidiKind::NoteOff:
        line << "note-off channel=" << event.channel() << " note=" << int(event.data1)
             << " velocity=" << int(event.data2);
        break;
    default:
        line << "midi status=" << int(event.status) << " data1=" << int(event.data1)
             << " data2=" << int(event.data2);
        break;
    }
    return line.str();
}

}  // namespace talkbox
