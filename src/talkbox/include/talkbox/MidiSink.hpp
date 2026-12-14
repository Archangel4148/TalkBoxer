#pragma once

#include "talkbox/MidiRouter.hpp"

namespace talkbox {

// One routed copy leaving MidiSession. Platform MIDI output implements this.
//
// send() runs on the thread that pushed the input, while MidiSession holds its
// lock. It must return quickly, it must not throw, and it must not call back
// into the session. Return false when this copy was not delivered. Panic is
// armed only from copies that returned true.
class MidiSink {
public:
    virtual ~MidiSink() = default;
    virtual bool send(const RoutedEvent& event) = 0;
};

}  // namespace talkbox
