#pragma once

#include "talkbox/MidiSink.hpp"

namespace talkbox {

// Forwards one OutputPort and reports the others as not delivered.
//
// Windows can open a single existing virtual cable, so the bridge wraps the
// cable in this sink. The merged port is the one that carries the keyboard
// and the stick together. Returning false for the other copies leaves panic
// armed when the selected port accepted its copy.
class SinglePortSink : public MidiSink {
public:
    SinglePortSink(OutputPort selected, MidiSink& inner) : selected_(selected), inner_(inner) {}

    SinglePortSink(const SinglePortSink&) = delete;
    SinglePortSink& operator=(const SinglePortSink&) = delete;

    bool send(const RoutedEvent& event) override {
        if (event.port != selected_) {
            return false;
        }
        return inner_.send(event);
    }

private:
    OutputPort selected_;
    MidiSink& inner_;
};

}  // namespace talkbox
