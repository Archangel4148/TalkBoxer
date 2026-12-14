#include "talkbox/MidiRouter.hpp"

namespace talkbox {
namespace {

int forcedChannel(InputSource source, const RouterSettings& settings) {
    return source == InputSource::Esp32 ? settings.talkboxChannel : settings.keyboardChannel;
}

bool portEnabled(InputSource source, OutputPort port, const RouterSettings& settings) {
    if (port == OutputPort::Merged) {
        return settings.publishMerged;
    }
    if (port == OutputPort::Talkbox) {
        return source == InputSource::Esp32 && settings.publishTalkbox;
    }
    return source == InputSource::Keyboard && settings.publishKeyboard;
}

}  // namespace

void MidiRouter::route(InputSource source, const MidiEvent& event, std::vector<RoutedEvent>& out) const {
    const MidiEvent routed = withChannel(event, forcedChannel(source, settings_));

    const OutputPort ports[] = {OutputPort::Talkbox, OutputPort::Keyboard, OutputPort::Merged};
    for (OutputPort port : ports) {
        if (!portEnabled(source, port, settings_)) {
            continue;
        }
        RoutedEvent copy;
        copy.event = routed;
        copy.port = port;
        copy.source = source;
        out.push_back(copy);
    }
}

}  // namespace talkbox
