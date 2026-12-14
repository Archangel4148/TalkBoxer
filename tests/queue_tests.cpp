#include "harness.hpp"

#include "recording_sink.hpp"

#include "talkbox/InstrumentQueue.hpp"
#include "talkbox/MidiSession.hpp"

namespace {

std::vector<talkbox::MidiEvent> drain(talkbox::InstrumentQueue& queue) {
    std::vector<talkbox::MidiEvent> events(queue.size());
    if (events.empty()) {
        return events;
    }
    const std::size_t written = queue.pop(events.data(), events.size());
    events.resize(written);
    return events;
}

}  // namespace

TEST(queue_keeps_arrival_order) {
    talkbox::InstrumentQueue queue(8);
    EXPECT(queue.push(talkbox::MidiEvent::noteOn(1, 60, 100)));
    EXPECT(queue.push(talkbox::MidiEvent::controlChange(1, 1, 40)));
    EXPECT(queue.push(talkbox::MidiEvent::noteOff(1, 60, 0)));

    const std::vector<talkbox::MidiEvent> events = drain(queue);
    EXPECT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].data1, 60);
    EXPECT_EQ(events[0].data2, 100);
    EXPECT(events[1].kind() == talkbox::MidiKind::ControlChange);
    EXPECT_EQ(events[1].data2, 40);
    EXPECT(events[2].kind() == talkbox::MidiKind::NoteOff);
    EXPECT_EQ(queue.size(), 0u);
}

TEST(full_queue_drops_a_controller_before_a_note_off) {
    talkbox::InstrumentQueue queue(2);
    EXPECT(queue.push(talkbox::MidiEvent::controlChange(1, 1, 1)));
    EXPECT(queue.push(talkbox::MidiEvent::controlChange(1, 1, 2)));
    EXPECT(!queue.push(talkbox::MidiEvent::controlChange(1, 1, 3)));
    EXPECT_EQ(queue.dropped(), 1u);
    EXPECT_EQ(queue.size(), 2u);

    EXPECT(queue.push(talkbox::MidiEvent::noteOff(1, 60, 0)));
    EXPECT_EQ(queue.size(), 2u);
    EXPECT_EQ(queue.dropped(), 2u);
    const std::vector<talkbox::MidiEvent> events = drain(queue);
    EXPECT(events[0].kind() == talkbox::MidiKind::ControlChange);
    EXPECT_EQ(events[0].data2, 2);
    EXPECT(events[1].kind() == talkbox::MidiKind::NoteOff);
}

TEST(note_off_displaces_a_controller_that_is_not_oldest) {
    talkbox::InstrumentQueue queue(2);
    EXPECT(queue.push(talkbox::MidiEvent::noteOn(1, 60, 100)));
    EXPECT(queue.push(talkbox::MidiEvent::controlChange(1, 1, 10)));
    EXPECT(queue.push(talkbox::MidiEvent::noteOff(1, 60, 0)));

    const std::vector<talkbox::MidiEvent> events = drain(queue);
    EXPECT_EQ(events.size(), 2u);
    EXPECT(events[0].kind() == talkbox::MidiKind::NoteOn);
    EXPECT_EQ(events[0].data1, 60);
    EXPECT(events[1].kind() == talkbox::MidiKind::NoteOff);
}

TEST(note_on_does_not_displace_a_note_off) {
    talkbox::InstrumentQueue queue(2);
    EXPECT(queue.push(talkbox::MidiEvent::noteOff(1, 60, 0)));
    EXPECT(queue.push(talkbox::MidiEvent::noteOn(1, 61, 0)));
    EXPECT(!queue.push(talkbox::MidiEvent::noteOn(1, 62, 90)));
    EXPECT_EQ(queue.dropped(), 1u);

    const std::vector<talkbox::MidiEvent> events = drain(queue);
    EXPECT_EQ(events.size(), 2u);
    EXPECT(events[0].kind() == talkbox::MidiKind::NoteOff);
    EXPECT_EQ(events[1].data2, 0);
    EXPECT_EQ(events[1].data1, 61);
}

TEST(critical_panic_displaces_a_note_on) {
    talkbox::InstrumentQueue queue(1);
    EXPECT(queue.push(talkbox::MidiEvent::noteOn(1, 60, 100)));
    EXPECT(queue.push(talkbox::MidiEvent::controlChange(1, 123, 0), true));
    const std::vector<talkbox::MidiEvent> events = drain(queue);
    EXPECT_EQ(events.size(), 1u);
    EXPECT(events[0].kind() == talkbox::MidiKind::ControlChange);
    EXPECT_EQ(events[0].data1, 123);
}

TEST(clear_forgets_pending_events_and_the_drop_count) {
    talkbox::InstrumentQueue queue(2);
    queue.push(talkbox::MidiEvent::noteOn(1, 60, 1));
    queue.push(talkbox::MidiEvent::noteOn(1, 61, 1));
    queue.push(talkbox::MidiEvent::pitchBend(1, 1000));
    EXPECT(queue.dropped() > 0u);
    queue.clear();
    EXPECT_EQ(queue.size(), 0u);
    EXPECT_EQ(queue.dropped(), 0u);
    EXPECT_EQ(queue.pop(nullptr, 4), 0u);
}

TEST(unpublished_ports_still_feed_the_instrument_once) {
    talkbox::test::RecordingSink sink;
    sink.setAccept(false);
    talkbox::InstrumentQueue queue;
    talkbox::MidiSession session(sink);
    session.setInstrumentQueue(&queue);

    talkbox::RouterSettings settings;
    settings.publishTalkbox = false;
    settings.publishKeyboard = false;
    settings.publishMerged = false;
    settings.keyboardChannel = 5;
    session.setSettings(settings);
    session.setKeyboardConnected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 80));

    EXPECT_EQ(sink.copy().size(), 0u);
    const std::vector<talkbox::MidiEvent> events = drain(queue);
    EXPECT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].channel(), 5);
    EXPECT_EQ(events[0].data1, 60);
    EXPECT(session.noteIsHeld(talkbox::InputSource::Keyboard, 5, 60));

    session.panic(talkbox::InputSource::Keyboard);
    const std::vector<talkbox::MidiEvent> panic = drain(queue);
    EXPECT_EQ(panic.size(), 4u);
    EXPECT_EQ(panic[0].data1, 120);
    EXPECT_EQ(panic[1].data1, 123);
    EXPECT_EQ(panic[2].data1, 64);
    EXPECT_EQ(*panic[3].pitchBend(), 8192);
    for (const talkbox::MidiEvent& event : panic) {
        EXPECT_EQ(event.channel(), 5);
    }
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 5, 60));
}

TEST(published_ports_enqueue_one_merged_event_not_every_copy) {
    talkbox::test::RecordingSink sink;
    talkbox::InstrumentQueue queue;
    talkbox::MidiSession session(sink);
    session.setInstrumentQueue(&queue);
    session.setKeyboardConnected(true);
    session.setEsp32Connected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(2, 64, 40));

    EXPECT_EQ(sink.copy().size(), 2u);
    EXPECT_EQ(queue.size(), 1u);

    const std::uint8_t bend[] = {0xE0, 0x00, 0x40};
    session.pushEsp32Bytes(bend, 3);
    EXPECT_EQ(queue.size(), 2u);
    const std::vector<talkbox::MidiEvent> events = drain(queue);
    EXPECT(events[0].kind() == talkbox::MidiKind::NoteOn);
    EXPECT_EQ(*events[1].pitchBend(), 8192);
}
