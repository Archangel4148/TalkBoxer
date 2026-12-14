#pragma once

#include "talkbox/FirmwareProtocolParser.hpp"
#include "talkbox/InstrumentQueue.hpp"
#include "talkbox/MidiRouter.hpp"
#include "talkbox/MidiSafety.hpp"
#include "talkbox/MidiSink.hpp"

#include <cstdint>
#include <mutex>
#include <vector>

namespace talkbox {

// Latest values a UI can copy out. Parser counters restart when the ESP32
// port connects or disconnects, because that calls FirmwareProtocolParser::reset().
//
// Pitch bend and mod wheel follow the latest ESP32 message after channel
// force, including when the sink rejected every copy. That lets a window show
// the stick while the Windows cable is closed. Held-note flags only count
// notes a destination accepted (the sink or the instrument queue), matching panic.
struct SessionSnapshot {
    bool esp32Connected = false;
    bool keyboardConnected = false;
    FirmwareProtocolParser::Stats parser{};
    bool hasPitchBend = false;
    int pitchBend = 0;
    int pitchBendChannel = 0;
    bool hasModWheel = false;
    int modWheel = 0;
    int modWheelChannel = 0;
    bool esp32NotesHeld = false;
    bool keyboardNotesHeld = false;
};

// Mode 1 pipeline. Owns the parser, the router, and per-source panic.
//
// The serial thread calls pushEsp32Bytes. The keyboard callback calls
// pushKeyboard. The UI thread calls setSettings, snapshot, and panic. Those
// calls share one lock. MidiSink::send runs under that lock.
//
// Channel force is applied before MidiSafety sees the event, and only when at
// least one destination accepted the copy. A destination is the sink, or the
// optional instrument queue. Panic later uses that same channel. It is not
// routed again, so a settings change after the note does not aim the cleanup
// at a different channel. Esp32 and Keyboard are panicked separately.
//
// The instrument queue, when set, receives one remapped event per input
// message even if every published port is off. That is the merged stream the
// in-process plugin hears. Panic is pushed there once, marked critical, in
// addition to the sink copies. The queue pointer must outlive any push. The
// session does not take the queue's lock except inside push().
//
// Panic is written to that source's own port and to the merged port, including
// when those ports are currently unpublished, so turning an output off still
// cleans up what was already sent. The sink owns what "published" means on
// the OS. This class does not open a MIDI device.
//
// The session does not time out a quiet source. Call setEsp32Connected(false)
// only when the serial port closes or the device is gone.
//
// The sink and this object are not synchronized against each other beyond the
// session lock. The sink must outlive the session.
class MidiSession {
public:
    explicit MidiSession(MidiSink& sink);
    MidiSession(const MidiSession&) = delete;
    MidiSession& operator=(const MidiSession&) = delete;

    void setSettings(RouterSettings settings);
    RouterSettings settings() const;

    // Null disconnects the in-process instrument. The pointer is read under
    // the session lock. Pass null before destroying the queue.
    void setInstrumentQueue(InstrumentQueue* queue);

    // Transition into connected resets the parser. Transition out panics that
    // source, then resets the parser. Calling with the current value does nothing.
    void setEsp32Connected(bool connected);
    void setKeyboardConnected(bool connected);

    // Ignored while that source is disconnected. Each accepted copy is one send().
    void pushEsp32Bytes(const std::uint8_t* data, std::size_t size);
    void pushKeyboard(const MidiEvent& event);

    // User panic. Leaves the connection flags as they are.
    void panic(InputSource source);
    void panicAll();

    SessionSnapshot snapshot() const;
    bool sourceIsActive(InputSource source) const;
    bool noteIsHeld(InputSource source, int channel, int note) const;

private:
    void deliverLocked(InputSource source, const MidiEvent& event);
    void sendPanicLocked(InputSource source);
    void noteTelemetryLocked(const MidiEvent& event);

    MidiSink& sink_;
    InstrumentQueue* queue_ = nullptr;
    mutable std::mutex mutex_;
    FirmwareProtocolParser parser_;
    MidiRouter router_;
    MidiSafety safety_;
    bool esp32Connected_ = false;
    bool keyboardConnected_ = false;
    bool hasPitchBend_ = false;
    int pitchBend_ = 0;
    int pitchBendChannel_ = 0;
    bool hasModWheel_ = false;
    int modWheel_ = 0;
    int modWheelChannel_ = 0;
    std::vector<MidiEvent> parsed_;
    std::vector<RoutedEvent> routed_;
    std::vector<MidiEvent> panicEvents_;
};

}  // namespace talkbox
