#include "talkbox/MidiSafety.hpp"

namespace talkbox {

void MidiSafety::SourceState::clear() {
    for (bool& used : channelUsed) {
        used = false;
    }
    for (auto& channel : noteHeld) {
        for (bool& held : channel) {
            held = false;
        }
    }
}

void MidiSafety::SourceState::observe(const MidiEvent& event) {
    if (!event.isChannelVoice()) {
        return;
    }
    const int channel = event.channel() - 1;
    if (channel < 0 || channel > 15) {
        return;
    }
    channelUsed[channel] = true;

    if (event.data1 > 127) {
        return;
    }

    if (event.kind() == MidiKind::NoteOn) {
        noteHeld[channel][event.data1] = event.data2 > 0;
    } else if (event.kind() == MidiKind::NoteOff) {
        noteHeld[channel][event.data1] = false;
    }
}

void MidiSafety::SourceState::appendPanic(std::vector<MidiEvent>& out) const {
    for (int channel = 0; channel < 16; ++channel) {
        if (!channelUsed[channel]) {
            continue;
        }
        const int displayed = channel + 1;
        out.push_back(MidiEvent::controlChange(displayed, 120, 0));
        out.push_back(MidiEvent::controlChange(displayed, 123, 0));
        out.push_back(MidiEvent::controlChange(displayed, 64, 0));
        out.push_back(MidiEvent::pitchBend(displayed, 8192));
    }
}

bool MidiSafety::SourceState::active() const {
    for (bool used : channelUsed) {
        if (used) {
            return true;
        }
    }
    return false;
}

bool MidiSafety::SourceState::anyNoteHeld() const {
    for (const auto& row : noteHeld) {
        for (bool held : row) {
            if (held) {
                return true;
            }
        }
    }
    return false;
}

MidiSafety::SourceState& MidiSafety::slot(InputSource source) {
    return sources_[source == InputSource::Keyboard ? 1 : 0];
}

const MidiSafety::SourceState& MidiSafety::slot(InputSource source) const {
    return sources_[source == InputSource::Keyboard ? 1 : 0];
}

void MidiSafety::observe(InputSource source, const MidiEvent& event) { slot(source).observe(event); }

void MidiSafety::appendPanic(InputSource source, std::vector<MidiEvent>& out) {
    SourceState& state = slot(source);
    state.appendPanic(out);
    state.clear();
}

void MidiSafety::appendPanicAll(std::vector<MidiEvent>& out) {
    appendPanic(InputSource::Esp32, out);
    appendPanic(InputSource::Keyboard, out);
}

bool MidiSafety::sourceIsActive(InputSource source) const { return slot(source).active(); }

bool MidiSafety::noteIsHeld(InputSource source, int channel, int note) const {
    if (channel < 1 || channel > 16 || note < 0 || note > 127) {
        return false;
    }
    return slot(source).noteHeld[channel - 1][note];
}

bool MidiSafety::anyNoteHeld(InputSource source) const { return slot(source).anyNoteHeld(); }

}  // namespace talkbox
