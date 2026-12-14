#include "harness.hpp"

#include "talkbox/FirmwareProtocolParser.hpp"
#include "talkbox/Format.hpp"

#include <cstdint>
#include <vector>

TEST(format_matches_the_decode_tool_contract) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    const std::uint8_t bytes[] = {0xE0, 0x00, 0x40, 0xB0, 0x01, 0x7F};
    parser.pushBytes(bytes, 6, events);

    EXPECT(talkbox::formatEvent(events[0]) == "pitchbend channel=1 value=8192");
    EXPECT(talkbox::formatEvent(events[1]) == "cc channel=1 number=1 value=127");
    EXPECT(talkbox::formatEvent(talkbox::MidiEvent::noteOn(1, 60, 100)) ==
           "note-on channel=1 note=60 velocity=100");
    EXPECT(talkbox::formatEvent(talkbox::MidiEvent::noteOff(2, 61, 0)) ==
           "note-off channel=2 note=61 velocity=0");
}
