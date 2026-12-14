#include "harness.hpp"

#include "recording_sink.hpp"

#include "talkbox/MidiSession.hpp"
#include "talkbox/SinglePortSink.hpp"

TEST(merged_forward_keeps_one_copy_and_still_arms_panic) {
    talkbox::test::RecordingSink recording;
    talkbox::SinglePortSink merged(talkbox::OutputPort::Merged, recording);
    talkbox::MidiSession session(merged);
    session.setKeyboardConnected(true);
    session.setEsp32Connected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 100));

    const std::uint8_t bend[] = {0xE0, 0x00, 0x40};
    session.pushEsp32Bytes(bend, 3);

    const std::vector<talkbox::RoutedEvent> events = recording.copy();
    EXPECT_EQ(events.size(), 2u);
    EXPECT(events[0].port == talkbox::OutputPort::Merged);
    EXPECT(events[0].source == talkbox::InputSource::Keyboard);
    EXPECT_EQ(events[0].event.data1, 60);
    EXPECT(events[1].port == talkbox::OutputPort::Merged);
    EXPECT(events[1].source == talkbox::InputSource::Esp32);
    EXPECT_EQ(*events[1].event.pitchBend(), 8192);
    EXPECT(session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));
    EXPECT(session.sourceIsActive(talkbox::InputSource::Esp32));

    recording.clear();
    session.setKeyboardConnected(false);
    const std::vector<talkbox::RoutedEvent> panic = recording.copy();
    EXPECT_EQ(panic.size(), 4u);
    for (const talkbox::RoutedEvent& routed : panic) {
        EXPECT(routed.port == talkbox::OutputPort::Merged);
        EXPECT(routed.source == talkbox::InputSource::Keyboard);
    }
    EXPECT(session.sourceIsActive(talkbox::InputSource::Esp32));
}

TEST(forwarding_the_talkbox_port_does_not_arm_keyboard_notes) {
    talkbox::test::RecordingSink recording;
    talkbox::SinglePortSink talkboxOnly(talkbox::OutputPort::Talkbox, recording);
    talkbox::MidiSession session(talkboxOnly);
    session.setKeyboardConnected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 40));
    EXPECT_EQ(recording.copy().size(), 0u);
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));
}
