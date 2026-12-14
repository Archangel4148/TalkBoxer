#include "harness.hpp"

#include "talkbox/MidiSafety.hpp"

#include <vector>

namespace {

void expectPanic(const talkbox::MidiEvent& event, int channel, int controllerOrZero, bool bend) {
    EXPECT_EQ(event.channel(), channel);
    if (bend) {
        EXPECT(event.kind() == talkbox::MidiKind::PitchBend);
        EXPECT(event.pitchBend().has_value());
        EXPECT_EQ(*event.pitchBend(), 8192);
        EXPECT_EQ(event.data1, 0x00);
        EXPECT_EQ(event.data2, 0x40);
        return;
    }
    EXPECT(event.kind() == talkbox::MidiKind::ControlChange);
    EXPECT_EQ(event.data1, controllerOrZero);
    EXPECT_EQ(event.data2, 0);
}

}  // namespace

TEST(panic_for_a_held_note_is_the_channel_mode_sequence) {
    talkbox::MidiSafety safety;
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(1, 60, 100));
    EXPECT(safety.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));

    std::vector<talkbox::MidiEvent> panic;
    safety.appendPanic(talkbox::InputSource::Keyboard, panic);

    EXPECT_EQ(panic.size(), 4u);
    expectPanic(panic[0], 1, 120, false);
    expectPanic(panic[1], 1, 123, false);
    expectPanic(panic[2], 1, 64, false);
    expectPanic(panic[3], 1, 0, true);
    EXPECT(!safety.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));
    EXPECT(!safety.sourceIsActive(talkbox::InputSource::Keyboard));
}

TEST(second_panic_appends_nothing) {
    talkbox::MidiSafety safety;
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(2, 64, 80));
    std::vector<talkbox::MidiEvent> panic;
    safety.appendPanic(talkbox::InputSource::Keyboard, panic);
    safety.appendPanic(talkbox::InputSource::Keyboard, panic);
    EXPECT_EQ(panic.size(), 4u);
}

TEST(panic_with_no_activity_appends_nothing) {
    talkbox::MidiSafety safety;
    std::vector<talkbox::MidiEvent> panic;
    safety.appendPanic(talkbox::InputSource::Esp32, panic);
    safety.appendPanicAll(panic);
    EXPECT_EQ(panic.size(), 0u);
}

TEST(note_on_velocity_zero_clears_the_held_note) {
    talkbox::MidiSafety safety;
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(1, 60, 100));
    EXPECT(safety.anyNoteHeld(talkbox::InputSource::Keyboard));
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(1, 60, 0));
    EXPECT(!safety.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));
    EXPECT(!safety.anyNoteHeld(talkbox::InputSource::Keyboard));
    EXPECT(safety.sourceIsActive(talkbox::InputSource::Keyboard));
}

TEST(note_off_clears_the_held_note) {
    talkbox::MidiSafety safety;
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(1, 67, 90));
    EXPECT(safety.anyNoteHeld(talkbox::InputSource::Keyboard));
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOff(1, 67, 0));
    EXPECT(!safety.noteIsHeld(talkbox::InputSource::Keyboard, 1, 67));
    EXPECT(!safety.anyNoteHeld(talkbox::InputSource::Keyboard));
}

TEST(sources_panic_independently) {
    talkbox::MidiSafety safety;
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(4, 72, 110));
    safety.observe(talkbox::InputSource::Esp32, talkbox::MidiEvent::pitchBend(1, 10000));

    std::vector<talkbox::MidiEvent> panic;
    safety.appendPanic(talkbox::InputSource::Esp32, panic);
    EXPECT_EQ(panic.size(), 4u);
    EXPECT_EQ(panic[3].channel(), 1);
    EXPECT_EQ(*panic[3].pitchBend(), 8192);
    EXPECT(safety.noteIsHeld(talkbox::InputSource::Keyboard, 4, 72));
    EXPECT(!safety.sourceIsActive(talkbox::InputSource::Esp32));

    safety.appendPanic(talkbox::InputSource::Keyboard, panic);
    EXPECT_EQ(panic.size(), 8u);
    EXPECT_EQ(panic[4].channel(), 4);
    EXPECT(!safety.noteIsHeld(talkbox::InputSource::Keyboard, 4, 72));
}

TEST(panic_all_emits_esp32_then_keyboard) {
    talkbox::MidiSafety safety;
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(3, 60, 1));
    safety.observe(talkbox::InputSource::Esp32, talkbox::MidiEvent::controlChange(1, 1, 40));

    std::vector<talkbox::MidiEvent> panic;
    safety.appendPanicAll(panic);
    EXPECT_EQ(panic.size(), 8u);
    EXPECT_EQ(panic[0].channel(), 1);
    EXPECT_EQ(panic[4].channel(), 3);
    EXPECT(!safety.sourceIsActive(talkbox::InputSource::Esp32));
    EXPECT(!safety.sourceIsActive(talkbox::InputSource::Keyboard));
}

TEST(active_channels_are_panicked_in_ascending_order) {
    talkbox::MidiSafety safety;
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(5, 60, 10));
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(1, 62, 10));
    safety.observe(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(3, 64, 10));

    std::vector<talkbox::MidiEvent> panic;
    safety.appendPanic(talkbox::InputSource::Keyboard, panic);
    EXPECT_EQ(panic.size(), 12u);
    EXPECT_EQ(panic[0].channel(), 1);
    EXPECT_EQ(panic[4].channel(), 3);
    EXPECT_EQ(panic[8].channel(), 5);
    EXPECT_EQ(panic[0].data1, 120);
    EXPECT_EQ(panic[1].data1, 123);
    EXPECT_EQ(panic[2].data1, 64);
    EXPECT_EQ(*panic[3].pitchBend(), 8192);
}

TEST(pitch_bend_activity_still_resets_to_center) {
    talkbox::MidiSafety safety;
    safety.observe(talkbox::InputSource::Esp32, talkbox::MidiEvent::pitchBend(1, 0));
    std::vector<talkbox::MidiEvent> panic;
    safety.appendPanic(talkbox::InputSource::Esp32, panic);
    EXPECT_EQ(panic.size(), 4u);
    EXPECT_EQ(*panic[3].pitchBend(), 8192);
    EXPECT_EQ(panic[3].data1, 0x00);
    EXPECT_EQ(panic[3].data2, 0x40);
}
