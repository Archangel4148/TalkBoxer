#include "harness.hpp"

#include "talkbox/ShortMessage.hpp"

TEST(short_message_round_trips_notes_cc_and_pitch_bend) {
    const talkbox::MidiEvent note = talkbox::MidiEvent::noteOn(1, 60, 100);
    const std::optional<std::uint32_t> packed = talkbox::shortMessageFromEvent(note);
    EXPECT(packed.has_value());
    EXPECT_EQ(*packed, 0x00643C90u);

    const std::optional<talkbox::MidiEvent> decoded = talkbox::eventFromShortMessage(*packed);
    EXPECT(decoded.has_value());
    EXPECT(decoded == note);

    const talkbox::MidiEvent off = talkbox::MidiEvent::noteOff(16, 127, 0);
    const std::optional<talkbox::MidiEvent> offBack =
        talkbox::eventFromShortMessage(*talkbox::shortMessageFromEvent(off));
    EXPECT(offBack.has_value());
    EXPECT(*offBack == off);
    EXPECT_EQ(offBack->status, 0x8F);

    const talkbox::MidiEvent wheel = talkbox::MidiEvent::controlChange(1, 1, 70);
    const std::optional<talkbox::MidiEvent> wheelBack =
        talkbox::eventFromShortMessage(*talkbox::shortMessageFromEvent(wheel));
    EXPECT(wheelBack.has_value());
    EXPECT(*wheelBack == wheel);
}

TEST(every_pitch_bend_short_message_round_trips) {
    int mismatches = 0;
    for (int value = 0; value <= 16383; ++value) {
        const talkbox::MidiEvent bend = talkbox::MidiEvent::pitchBend(1, value);
        const std::optional<std::uint32_t> packed = talkbox::shortMessageFromEvent(bend);
        if (!packed) {
            ++mismatches;
            continue;
        }
        const std::optional<talkbox::MidiEvent> back = talkbox::eventFromShortMessage(*packed);
        if (!back || !back->pitchBend() || *back->pitchBend() != value || back->status != 0xE0) {
            ++mismatches;
        }
    }
    EXPECT_EQ(mismatches, 0);
    const std::optional<std::uint32_t> center = talkbox::shortMessageFromEvent(talkbox::MidiEvent::pitchBend(1, 8192));
    EXPECT(center.has_value());
    EXPECT_EQ(*center, 0x004000E0u);
}

TEST(two_byte_channel_messages_clear_the_unused_data_byte) {
    talkbox::MidiEvent program;
    program.status = 0xC3;
    program.data1 = 40;
    program.data2 = 9;
    const std::optional<talkbox::MidiEvent> back =
        talkbox::eventFromShortMessage(*talkbox::shortMessageFromEvent(program));
    EXPECT(back.has_value());
    EXPECT_EQ(back->status, 0xC3);
    EXPECT_EQ(back->data1, 40);
    EXPECT_EQ(back->data2, 0);
    EXPECT(back->kind() == talkbox::MidiKind::ProgramChange);

    talkbox::MidiEvent pressure;
    pressure.status = 0xD0;
    pressure.data1 = 12;
    pressure.data2 = 3;
    const std::optional<talkbox::MidiEvent> pressureBack =
        talkbox::eventFromShortMessage(*talkbox::shortMessageFromEvent(pressure));
    EXPECT(pressureBack.has_value());
    EXPECT_EQ(pressureBack->data1, 12);
    EXPECT_EQ(pressureBack->data2, 0);
}

TEST(system_and_bad_data_bytes_are_rejected) {
    EXPECT(!talkbox::eventFromShortMessage(0xF8).has_value());
    EXPECT(!talkbox::eventFromShortMessage(0x000000F0).has_value());
    EXPECT(!talkbox::eventFromShortMessage(0x00008090).has_value());
    talkbox::MidiEvent clock;
    clock.status = 0xF8;
    EXPECT(!talkbox::shortMessageFromEvent(clock).has_value());
    talkbox::MidiEvent bad;
    bad.status = 0x90;
    bad.data1 = 0x80;
    bad.data2 = 1;
    EXPECT(!talkbox::shortMessageFromEvent(bad).has_value());
}
