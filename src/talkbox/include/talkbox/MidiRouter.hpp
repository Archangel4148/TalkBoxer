#pragma once

#include "talkbox/MidiEvent.hpp"

#include <vector>

namespace talkbox {

enum class InputSource { Esp32, Keyboard };

// Mode 1 publishes up to three ports. Talkbox and Keyboard keep the sources
// apart. Merged is both sources on one port, still tagged with `source`.
enum class OutputPort { Talkbox, Keyboard, Merged };

struct RouterSettings {
    bool publishTalkbox = true;
    bool publishKeyboard = true;
    bool publishMerged = true;

    // 0 keeps the channel the source already used. 1-16 forces that channel
    // on events from the matching source, on every port those events take.
    // Any other value is treated as 0.
    int talkboxChannel = 0;
    int keyboardChannel = 0;
};

struct RoutedEvent {
    MidiEvent event;
    OutputPort port = OutputPort::Merged;
    InputSource source = InputSource::Esp32;

    friend bool operator==(const RoutedEvent& a, const RoutedEvent& b) {
        return a.event == b.event && a.port == b.port && a.source == b.source;
    }
};

class MidiRouter {
public:
    void setSettings(RouterSettings settings) { settings_ = settings; }
    const RouterSettings& settings() const { return settings_; }

    // Appends one routed copy per enabled destination. Does not clear `out`.
    void route(InputSource source, const MidiEvent& event, std::vector<RoutedEvent>& out) const;

private:
    RouterSettings settings_{};
};

}  // namespace talkbox
