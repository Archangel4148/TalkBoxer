#include "harness.hpp"

#include "talkbox/MidiRouter.hpp"

#include <vector>

TEST(esp32_event_goes_to_talkbox_and_merged_ports) {
    talkbox::MidiRouter router;
    std::vector<talkbox::RoutedEvent> routed;
    router.route(talkbox::InputSource::Esp32, talkbox::MidiEvent::pitchBend(1, 9000), routed);

    EXPECT_EQ(routed.size(), 2u);
    EXPECT(routed[0].port == talkbox::OutputPort::Talkbox);
    EXPECT(routed[1].port == talkbox::OutputPort::Merged);
    EXPECT(routed[0].source == talkbox::InputSource::Esp32);
    EXPECT(routed[1].source == talkbox::InputSource::Esp32);
    EXPECT_EQ(*routed[0].event.pitchBend(), 9000);
    EXPECT_EQ(*routed[1].event.pitchBend(), 9000);
    EXPECT(routed[0].event == routed[1].event);
}

TEST(keyboard_event_stays_off_the_talkbox_port) {
    talkbox::MidiRouter router;
    std::vector<talkbox::RoutedEvent> routed;
    router.route(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(1, 60, 100), routed);

    EXPECT_EQ(routed.size(), 2u);
    EXPECT(routed[0].port == talkbox::OutputPort::Keyboard);
    EXPECT(routed[1].port == talkbox::OutputPort::Merged);
    EXPECT(routed[0].event.kind() == talkbox::MidiKind::NoteOn);
    EXPECT_EQ(routed[0].event.data1, 60);
    EXPECT_EQ(routed[0].event.data2, 100);
}

TEST(channel_force_keeps_the_14_bit_bend) {
    talkbox::MidiRouter router;
    talkbox::RouterSettings settings;
    settings.talkboxChannel = 5;
    router.setSettings(settings);

    std::vector<talkbox::RoutedEvent> routed;
    router.route(talkbox::InputSource::Esp32, talkbox::MidiEvent::pitchBend(1, 16383), routed);

    EXPECT_EQ(routed.size(), 2u);
    EXPECT_EQ(routed[0].event.channel(), 5);
    EXPECT_EQ(routed[0].event.status, 0xE4);
    EXPECT_EQ(*routed[0].event.pitchBend(), 16383);
    EXPECT_EQ(routed[1].event.status, 0xE4);
}

TEST(keyboard_channel_force_does_not_affect_esp32) {
    talkbox::MidiRouter router;
    talkbox::RouterSettings settings;
    settings.keyboardChannel = 8;
    settings.talkboxChannel = 2;
    router.setSettings(settings);

    std::vector<talkbox::RoutedEvent> routed;
    router.route(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOn(1, 62, 40), routed);
    router.route(talkbox::InputSource::Esp32, talkbox::MidiEvent::controlChange(1, 1, 20), routed);

    EXPECT_EQ(routed[0].event.channel(), 8);
    EXPECT_EQ(routed[0].event.status, 0x97);
    EXPECT_EQ(routed[2].event.channel(), 2);
    EXPECT_EQ(routed[2].event.data1, 1);
    EXPECT_EQ(routed[2].event.data2, 20);
}

TEST(out_of_range_channel_leaves_the_event_unchanged) {
    talkbox::MidiRouter router;
    talkbox::RouterSettings settings;
    settings.talkboxChannel = 99;
    router.setSettings(settings);

    std::vector<talkbox::RoutedEvent> routed;
    router.route(talkbox::InputSource::Esp32, talkbox::MidiEvent::pitchBend(3, 8192), routed);
    EXPECT_EQ(routed[0].event.channel(), 3);
    EXPECT_EQ(routed[0].event.status, 0xE2);
}

TEST(ports_can_be_disabled_independently) {
    talkbox::MidiRouter router;
    talkbox::RouterSettings settings;
    settings.publishTalkbox = false;
    settings.publishKeyboard = false;
    settings.publishMerged = true;
    router.setSettings(settings);

    std::vector<talkbox::RoutedEvent> routed;
    router.route(talkbox::InputSource::Esp32, talkbox::MidiEvent::controlChange(1, 1, 1), routed);
    router.route(talkbox::InputSource::Keyboard, talkbox::MidiEvent::noteOff(1, 60, 0), routed);

    EXPECT_EQ(routed.size(), 2u);
    EXPECT(routed[0].port == talkbox::OutputPort::Merged);
    EXPECT(routed[0].source == talkbox::InputSource::Esp32);
    EXPECT(routed[1].port == talkbox::OutputPort::Merged);
    EXPECT(routed[1].source == talkbox::InputSource::Keyboard);
}

TEST(disabling_every_port_emits_nothing) {
    talkbox::MidiRouter router;
    talkbox::RouterSettings settings;
    settings.publishTalkbox = false;
    settings.publishKeyboard = false;
    settings.publishMerged = false;
    router.setSettings(settings);

    std::vector<talkbox::RoutedEvent> routed;
    router.route(talkbox::InputSource::Esp32, talkbox::MidiEvent::pitchBend(1, 1), routed);
    EXPECT_EQ(routed.size(), 0u);
}

TEST(route_appends) {
    talkbox::MidiRouter router;
    std::vector<talkbox::RoutedEvent> routed;
    router.route(talkbox::InputSource::Esp32, talkbox::MidiEvent::pitchBend(1, 1), routed);
    router.route(talkbox::InputSource::Esp32, talkbox::MidiEvent::pitchBend(1, 2), routed);
    EXPECT_EQ(routed.size(), 4u);
    EXPECT_EQ(*routed[0].event.pitchBend(), 1);
    EXPECT_EQ(*routed[2].event.pitchBend(), 2);
}

TEST(channel_16_uses_the_high_nibble) {
    talkbox::MidiRouter router;
    talkbox::RouterSettings settings;
    settings.talkboxChannel = 16;
    settings.publishMerged = false;
    router.setSettings(settings);

    std::vector<talkbox::RoutedEvent> routed;
    router.route(talkbox::InputSource::Esp32, talkbox::MidiEvent::pitchBend(1, 16383), routed);
    EXPECT_EQ(routed.size(), 1u);
    EXPECT_EQ(routed[0].event.status, 0xEF);
    EXPECT_EQ(*routed[0].event.pitchBend(), 16383);
}
