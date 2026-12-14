#pragma once

#include "talkbox/MidiRouter.hpp"

#include <vector>

namespace talkbox {

// Per-source note and channel memory for panic and disconnect cleanup.
//
// Feed this the events that were actually sent (after channel remapping),
// so the cleanup messages use the same channel as the instrument. Esp32 and
// Keyboard are tracked separately: disconnecting one does not silence the other.
//
// appendPanic writes, for each channel that source has used:
//   CC 120 (all sound off), CC 123 (all notes off), CC 64 (sustain off),
//   pitch bend center (8192).
// It then forgets that source. A second call appends nothing until new
// events are observed.
class MidiSafety {
public:
    void observe(InputSource source, const MidiEvent& event);

    void appendPanic(InputSource source, std::vector<MidiEvent>& out);
    void appendPanicAll(std::vector<MidiEvent>& out);

    bool sourceIsActive(InputSource source) const;
    bool noteIsHeld(InputSource source, int channel, int note) const;
    // True when any note on that source is still held. Pitch bend and control
    // change do not count. Note-on with velocity 0 clears the note.
    bool anyNoteHeld(InputSource source) const;

private:
    struct SourceState {
        bool channelUsed[16] = {};
        bool noteHeld[16][128] = {};

        void clear();
        void observe(const MidiEvent& event);
        void appendPanic(std::vector<MidiEvent>& out) const;
        bool active() const;
        bool anyNoteHeld() const;
    };

    SourceState& slot(InputSource source);
    const SourceState& slot(InputSource source) const;

    SourceState sources_[2] = {};
};

}  // namespace talkbox
