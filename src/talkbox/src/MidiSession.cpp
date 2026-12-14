#include "talkbox/MidiSession.hpp"

#include "talkbox/InstrumentQueue.hpp"

#include <optional>

namespace talkbox {

MidiSession::MidiSession(MidiSink& sink) : sink_(sink) {
    parsed_.reserve(256);
    routed_.reserve(8);
    panicEvents_.reserve(64);
}

void MidiSession::setInstrumentQueue(InstrumentQueue* queue) {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_ = queue;
}

void MidiSession::setSettings(RouterSettings settings) {
    std::lock_guard<std::mutex> lock(mutex_);
    router_.setSettings(settings);
}

RouterSettings MidiSession::settings() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return router_.settings();
}

void MidiSession::setEsp32Connected(bool connected) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (esp32Connected_ == connected) {
        return;
    }
    if (!connected) {
        sendPanicLocked(InputSource::Esp32);
    }
    parser_.reset();
    esp32Connected_ = connected;
}

void MidiSession::setKeyboardConnected(bool connected) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (keyboardConnected_ == connected) {
        return;
    }
    if (!connected) {
        sendPanicLocked(InputSource::Keyboard);
    }
    keyboardConnected_ = connected;
}

void MidiSession::pushEsp32Bytes(const std::uint8_t* data, std::size_t size) {
    if (data == nullptr || size == 0) {
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    if (!esp32Connected_) {
        return;
    }
    parsed_.clear();
    parser_.pushBytes(data, size, parsed_);
    for (const MidiEvent& event : parsed_) {
        deliverLocked(InputSource::Esp32, event);
    }
}

void MidiSession::pushKeyboard(const MidiEvent& event) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!keyboardConnected_) {
        return;
    }
    deliverLocked(InputSource::Keyboard, event);
}

void MidiSession::panic(InputSource source) {
    std::lock_guard<std::mutex> lock(mutex_);
    sendPanicLocked(source);
}

void MidiSession::panicAll() {
    std::lock_guard<std::mutex> lock(mutex_);
    sendPanicLocked(InputSource::Esp32);
    sendPanicLocked(InputSource::Keyboard);
}

SessionSnapshot MidiSession::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    SessionSnapshot snap;
    snap.esp32Connected = esp32Connected_;
    snap.keyboardConnected = keyboardConnected_;
    snap.parser = parser_.stats();
    snap.hasPitchBend = hasPitchBend_;
    snap.pitchBend = pitchBend_;
    snap.pitchBendChannel = pitchBendChannel_;
    snap.hasModWheel = hasModWheel_;
    snap.modWheel = modWheel_;
    snap.modWheelChannel = modWheelChannel_;
    snap.esp32NotesHeld = safety_.anyNoteHeld(InputSource::Esp32);
    snap.keyboardNotesHeld = safety_.anyNoteHeld(InputSource::Keyboard);
    return snap;
}

bool MidiSession::sourceIsActive(InputSource source) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return safety_.sourceIsActive(source);
}

bool MidiSession::noteIsHeld(InputSource source, int channel, int note) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return safety_.noteIsHeld(source, channel, note);
}

void MidiSession::deliverLocked(InputSource source, const MidiEvent& event) {
    routed_.clear();
    router_.route(source, event, routed_);

    const RouterSettings settings = router_.settings();
    const int forced = source == InputSource::Esp32 ? settings.talkboxChannel : settings.keyboardChannel;
    const MidiEvent remapped = routed_.empty() ? withChannel(event, forced) : routed_.front().event;
    if (source == InputSource::Esp32) {
        noteTelemetryLocked(remapped);
    }

    bool sent = false;
    for (const RoutedEvent& routed : routed_) {
        if (sink_.send(routed)) {
            sent = true;
        }
    }
    const bool queued = queue_ != nullptr && queue_->push(remapped, false);
    if (!sent && !queued) {
        return;
    }

    safety_.observe(source, remapped);
}

void MidiSession::sendPanicLocked(InputSource source) {
    panicEvents_.clear();
    safety_.appendPanic(source, panicEvents_);

    const OutputPort own = source == InputSource::Esp32 ? OutputPort::Talkbox : OutputPort::Keyboard;
    const OutputPort ports[] = {own, OutputPort::Merged};
    for (const MidiEvent& event : panicEvents_) {
        for (OutputPort port : ports) {
            RoutedEvent routed;
            routed.event = event;
            routed.port = port;
            routed.source = source;
            sink_.send(routed);
        }
        if (queue_ != nullptr) {
            queue_->push(event, true);
        }
    }
}

void MidiSession::noteTelemetryLocked(const MidiEvent& event) {
    if (const std::optional<int> bend = event.pitchBend()) {
        hasPitchBend_ = true;
        pitchBend_ = *bend;
        pitchBendChannel_ = event.channel();
        return;
    }
    if (event.kind() == MidiKind::ControlChange && event.data1 == 1) {
        hasModWheel_ = true;
        modWheel_ = static_cast<int>(event.data2);
        modWheelChannel_ = event.channel();
    }
}

}  // namespace talkbox
