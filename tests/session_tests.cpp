#include "harness.hpp"

#include "firmware_bytes.hpp"
#include "recording_sink.hpp"

#include "talkbox/MidiSession.hpp"

#include <cstdint>
#include <thread>
#include <vector>

namespace {

std::vector<std::uint8_t> joined(const std::vector<std::uint8_t>& first,
                                 const std::vector<std::uint8_t>& second) {
    std::vector<std::uint8_t> bytes = first;
    bytes.insert(bytes.end(), second.begin(), second.end());
    return bytes;
}

}  // namespace

TEST(esp32_bytes_publish_talkbox_and_merged_and_telemetry) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.setEsp32Connected(true);

    const std::vector<std::uint8_t> bytes =
        joined(talkbox::test::firmwarePitchBend(1000), talkbox::test::firmwareModWheel(70));
    session.pushEsp32Bytes(bytes.data(), bytes.size());

    const std::vector<talkbox::RoutedEvent> events = sink.copy();
    EXPECT_EQ(events.size(), 4u);
    EXPECT(events[0].port == talkbox::OutputPort::Talkbox);
    EXPECT(events[0].source == talkbox::InputSource::Esp32);
    EXPECT_EQ(*events[0].event.pitchBend(), 1000);
    EXPECT(events[1].port == talkbox::OutputPort::Merged);
    EXPECT_EQ(*events[1].event.pitchBend(), 1000);
    EXPECT(events[2].port == talkbox::OutputPort::Talkbox);
    EXPECT(events[2].event.kind() == talkbox::MidiKind::ControlChange);
    EXPECT_EQ(events[2].event.data1, 1);
    EXPECT_EQ(events[2].event.data2, 70);
    EXPECT(events[3].port == talkbox::OutputPort::Merged);

    const talkbox::SessionSnapshot snap = session.snapshot();
    EXPECT(snap.esp32Connected);
    EXPECT(snap.hasPitchBend);
    EXPECT_EQ(snap.pitchBend, 1000);
    EXPECT_EQ(snap.pitchBendChannel, 1);
    EXPECT(snap.hasModWheel);
    EXPECT_EQ(snap.modWheel, 70);
    EXPECT_EQ(snap.modWheelChannel, 1);
    EXPECT_EQ(snap.parser.messagesEmitted, 2u);
    EXPECT(!snap.esp32NotesHeld);
    EXPECT(!snap.keyboardNotesHeld);
}

TEST(keyboard_notes_skip_the_talkbox_port) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 100));
    EXPECT_EQ(sink.copy().size(), 0u);

    session.setKeyboardConnected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 100));
    const std::vector<talkbox::RoutedEvent> events = sink.copy();
    EXPECT_EQ(events.size(), 2u);
    EXPECT(events[0].port == talkbox::OutputPort::Keyboard);
    EXPECT(events[0].source == talkbox::InputSource::Keyboard);
    EXPECT_EQ(events[0].event.data1, 60);
    EXPECT_EQ(events[0].event.data2, 100);
    EXPECT(events[1].port == talkbox::OutputPort::Merged);
    EXPECT(session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));
    EXPECT(session.snapshot().keyboardNotesHeld);
    EXPECT(!session.snapshot().esp32NotesHeld);
    session.pushKeyboard(talkbox::MidiEvent::noteOff(1, 60, 0));
    EXPECT(!session.snapshot().keyboardNotesHeld);
}

TEST(split_serial_read_stays_in_the_session_parser) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.setEsp32Connected(true);

    const std::vector<std::uint8_t> packet = talkbox::test::firmwarePitchBend(1000);
    session.pushEsp32Bytes(packet.data(), 1);
    EXPECT_EQ(sink.copy().size(), 0u);
    session.pushEsp32Bytes(packet.data() + 1, packet.size() - 1);

    const std::vector<talkbox::RoutedEvent> events = sink.copy();
    EXPECT_EQ(events.size(), 2u);
    EXPECT_EQ(*events[0].event.pitchBend(), 1000);
    EXPECT_EQ(*events[1].event.pitchBend(), 1000);
}

TEST(bytes_while_the_esp32_is_disconnected_are_ignored) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    const std::vector<std::uint8_t> packet = talkbox::test::firmwarePitchBend(8192);
    session.pushEsp32Bytes(nullptr, packet.size());
    session.pushEsp32Bytes(packet.data(), 0);
    session.pushEsp32Bytes(packet.data(), packet.size());

    session.setEsp32Connected(true);
    const talkbox::SessionSnapshot snap = session.snapshot();
    EXPECT(snap.esp32Connected);
    EXPECT_EQ(snap.parser.bytesSeen, 0u);
    EXPECT_EQ(snap.parser.messagesEmitted, 0u);
    EXPECT_EQ(sink.copy().size(), 0u);
}

TEST(reconnect_discards_a_partial_message) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.setEsp32Connected(true);

    const std::uint8_t status = 0xE0;
    session.pushEsp32Bytes(&status, 1);
    EXPECT_EQ(session.snapshot().parser.bytesSeen, 1u);

    session.setEsp32Connected(false);
    EXPECT(!session.snapshot().esp32Connected);
    EXPECT_EQ(session.snapshot().parser.bytesSeen, 0u);
    EXPECT_EQ(sink.copy().size(), 0u);

    session.setEsp32Connected(true);
    const std::uint8_t tail[] = {0x00, 0x40};
    session.pushEsp32Bytes(tail, 2);
    EXPECT_EQ(session.snapshot().parser.messagesEmitted, 0u);
    EXPECT_EQ(session.snapshot().parser.bytesDropped, 2u);
    EXPECT_EQ(sink.copy().size(), 0u);

    const std::vector<std::uint8_t> packet = talkbox::test::firmwarePitchBend(8192);
    session.pushEsp32Bytes(packet.data(), packet.size());
    const std::vector<talkbox::RoutedEvent> events = sink.copy();
    EXPECT_EQ(events.size(), 2u);
    EXPECT_EQ(*events[0].event.pitchBend(), 8192);
    EXPECT_EQ(events[0].event.data1, 0x00);
    EXPECT_EQ(events[0].event.data2, 0x40);
}

TEST(cc_other_than_1_does_not_replace_the_mod_wheel) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.setEsp32Connected(true);

    const std::vector<std::uint8_t> mod = talkbox::test::firmwareModWheel(10);
    session.pushEsp32Bytes(mod.data(), mod.size());
    const std::uint8_t volume[] = {0xB0, 0x07, 99};
    session.pushEsp32Bytes(volume, 3);
    talkbox::SessionSnapshot snap = session.snapshot();
    EXPECT(snap.hasModWheel);
    EXPECT_EQ(snap.modWheel, 10);

    const std::vector<std::uint8_t> zero = talkbox::test::firmwareModWheel(0);
    session.pushEsp32Bytes(zero.data(), zero.size());
    snap = session.snapshot();
    EXPECT(snap.hasModWheel);
    EXPECT_EQ(snap.modWheel, 0);
}

TEST(panic_keeps_the_channel_that_was_sent) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    talkbox::RouterSettings settings;
    settings.keyboardChannel = 5;
    session.setSettings(settings);
    session.setKeyboardConnected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 90));
    EXPECT(session.noteIsHeld(talkbox::InputSource::Keyboard, 5, 60));
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));

    settings.keyboardChannel = 2;
    session.setSettings(settings);
    sink.clear();
    session.panic(talkbox::InputSource::Keyboard);

    const std::vector<talkbox::RoutedEvent> events = sink.copy();
    EXPECT_EQ(events.size(), 8u);
    EXPECT(session.snapshot().keyboardConnected);
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 5, 60));
    for (const talkbox::RoutedEvent& routed : events) {
        EXPECT_EQ(routed.event.channel(), 5);
        EXPECT(routed.source == talkbox::InputSource::Keyboard);
        EXPECT(routed.port != talkbox::OutputPort::Talkbox);
    }
    EXPECT_EQ(events[0].event.data1, 120);
    EXPECT(events[6].event.kind() == talkbox::MidiKind::PitchBend);
    EXPECT_EQ(*events[6].event.pitchBend(), 8192);
}

TEST(esp32_disconnect_leaves_the_keyboard_held) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.setEsp32Connected(true);
    session.setKeyboardConnected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(3, 64, 80));
    const std::vector<std::uint8_t> bend = talkbox::test::firmwarePitchBend(9000);
    session.pushEsp32Bytes(bend.data(), bend.size());

    session.setEsp32Connected(false);

    EXPECT(session.noteIsHeld(talkbox::InputSource::Keyboard, 3, 64));
    EXPECT(session.sourceIsActive(talkbox::InputSource::Keyboard));
    EXPECT(!session.sourceIsActive(talkbox::InputSource::Esp32));
    EXPECT(session.snapshot().hasPitchBend);
    EXPECT_EQ(session.snapshot().pitchBend, 9000);
    EXPECT(!session.snapshot().esp32Connected);
    EXPECT(session.snapshot().keyboardConnected);

    const std::vector<talkbox::RoutedEvent> events = sink.copy();
    int esp32Panic = 0;
    int keyboardPanicPort = 0;
    for (const talkbox::RoutedEvent& routed : events) {
        if (routed.event.kind() == talkbox::MidiKind::ControlChange && routed.event.data1 == 120) {
            ++esp32Panic;
            EXPECT(routed.source == talkbox::InputSource::Esp32);
            EXPECT(routed.port != talkbox::OutputPort::Keyboard);
        }
        if (routed.port == talkbox::OutputPort::Keyboard && routed.event.data1 == 120) {
            ++keyboardPanicPort;
        }
    }
    EXPECT_EQ(esp32Panic, 2);
    EXPECT_EQ(keyboardPanicPort, 0);
}

TEST(keyboard_disconnect_leaves_the_esp32_active) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.setEsp32Connected(true);
    session.setKeyboardConnected(true);
    const std::vector<std::uint8_t> bend = talkbox::test::firmwarePitchBend(12000);
    session.pushEsp32Bytes(bend.data(), bend.size());
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 67, 70));

    session.setKeyboardConnected(false);

    EXPECT(session.sourceIsActive(talkbox::InputSource::Esp32));
    EXPECT(!session.sourceIsActive(talkbox::InputSource::Keyboard));
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 67));
    EXPECT(session.snapshot().esp32Connected);
    EXPECT_EQ(session.snapshot().pitchBend, 12000);
}

TEST(user_panic_does_not_drop_the_connection) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.setEsp32Connected(true);
    session.setKeyboardConnected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 100));
    const std::vector<std::uint8_t> bend = talkbox::test::firmwarePitchBend(8192);
    session.pushEsp32Bytes(bend.data(), bend.size());

    session.panicAll();
    EXPECT(session.snapshot().esp32Connected);
    EXPECT(session.snapshot().keyboardConnected);
    EXPECT(!session.sourceIsActive(talkbox::InputSource::Esp32));
    EXPECT(!session.sourceIsActive(talkbox::InputSource::Keyboard));
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));

    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 62, 40));
    EXPECT(session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 62));
}

TEST(second_disconnect_is_quiet) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.setKeyboardConnected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 10));
    session.setKeyboardConnected(false);
    EXPECT_EQ(sink.copy().size(), 2u + 8u);

    sink.clear();
    session.setKeyboardConnected(false);
    EXPECT_EQ(sink.copy().size(), 0u);
    EXPECT(!session.snapshot().keyboardConnected);
}

TEST(unpublished_port_is_skipped_until_panic) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    talkbox::RouterSettings settings;
    settings.publishTalkbox = false;
    settings.publishKeyboard = false;
    settings.publishMerged = true;
    session.setSettings(settings);
    session.setKeyboardConnected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 100));

    std::vector<talkbox::RoutedEvent> events = sink.copy();
    EXPECT_EQ(events.size(), 1u);
    EXPECT(events[0].port == talkbox::OutputPort::Merged);
    EXPECT(session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));

    settings.publishMerged = false;
    session.setSettings(settings);
    sink.clear();
    session.setKeyboardConnected(false);

    events = sink.copy();
    EXPECT_EQ(events.size(), 8u);
    EXPECT(events[0].port == talkbox::OutputPort::Keyboard);
    EXPECT(events[1].port == talkbox::OutputPort::Merged);
    EXPECT_EQ(events[0].event.data1, 120);
    EXPECT_EQ(events[2].event.data1, 123);
    EXPECT_EQ(events[4].event.data1, 64);
    EXPECT(events[6].event.kind() == talkbox::MidiKind::PitchBend);
    EXPECT_EQ(*events[6].event.pitchBend(), 8192);
}

TEST(rejected_send_still_updates_talkbox_telemetry) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    sink.setAccept(false);
    session.setEsp32Connected(true);

    const std::vector<std::uint8_t> bytes =
        joined(talkbox::test::firmwarePitchBend(1500), talkbox::test::firmwareModWheel(12));
    session.pushEsp32Bytes(bytes.data(), bytes.size());

    const talkbox::SessionSnapshot snap = session.snapshot();
    EXPECT(snap.hasPitchBend);
    EXPECT_EQ(snap.pitchBend, 1500);
    EXPECT_EQ(snap.pitchBendChannel, 1);
    EXPECT(snap.hasModWheel);
    EXPECT_EQ(snap.modWheel, 12);
    EXPECT(!snap.esp32NotesHeld);
    EXPECT(!session.sourceIsActive(talkbox::InputSource::Esp32));
}

TEST(rejected_send_does_not_arm_panic) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    sink.setAccept(false);
    session.setKeyboardConnected(true);
    session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 100));
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));
    EXPECT(!session.sourceIsActive(talkbox::InputSource::Keyboard));

    session.setKeyboardConnected(false);
    EXPECT_EQ(sink.copy().size(), 0u);
}

TEST(forced_talkbox_channel_is_what_telemetry_reports) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    talkbox::RouterSettings settings;
    settings.talkboxChannel = 6;
    session.setSettings(settings);
    session.setEsp32Connected(true);

    const std::vector<std::uint8_t> bend = talkbox::test::firmwarePitchBend(16383);
    session.pushEsp32Bytes(bend.data(), bend.size());
    const talkbox::SessionSnapshot snap = session.snapshot();
    EXPECT_EQ(snap.pitchBend, 16383);
    EXPECT_EQ(snap.pitchBendChannel, 6);
    EXPECT_EQ(sink.copy()[0].event.status, 0xE5);
}

TEST(both_sources_can_push_together) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    session.setEsp32Connected(true);
    session.setKeyboardConnected(true);

    constexpr int kCount = 100;
    std::thread serial([&] {
        for (int i = 0; i < kCount; ++i) {
            const std::vector<std::uint8_t> bend = talkbox::test::firmwarePitchBend(8192);
            session.pushEsp32Bytes(bend.data(), bend.size());
        }
    });
    std::thread keys([&] {
        for (int i = 0; i < kCount; ++i) {
            session.pushKeyboard(talkbox::MidiEvent::noteOn(1, 60, 100));
            session.pushKeyboard(talkbox::MidiEvent::noteOff(1, 60, 0));
        }
    });
    serial.join();
    keys.join();

    const std::vector<talkbox::RoutedEvent> events = sink.copy();
    int talkbox = 0;
    int keyboard = 0;
    int merged = 0;
    for (const talkbox::RoutedEvent& routed : events) {
        if (routed.port == talkbox::OutputPort::Talkbox) {
            ++talkbox;
            EXPECT(routed.source == talkbox::InputSource::Esp32);
        } else if (routed.port == talkbox::OutputPort::Keyboard) {
            ++keyboard;
            EXPECT(routed.source == talkbox::InputSource::Keyboard);
        } else {
            ++merged;
        }
    }
    EXPECT_EQ(talkbox, kCount);
    EXPECT_EQ(keyboard, kCount * 2);
    EXPECT_EQ(merged, kCount + kCount * 2);
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));
}
