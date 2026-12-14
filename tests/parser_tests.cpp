#include "harness.hpp"

#include "talkbox/FirmwareProtocolParser.hpp"

#include <cstdint>
#include <vector>

namespace {

std::vector<talkbox::MidiEvent> parseAll(const std::vector<std::uint8_t>& bytes) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    parser.pushBytes(bytes.data(), bytes.size(), events);
    return events;
}

// Same layout as TalkboxWheelsSerial.ino sendMidi() with MIDI_CH = 0.
std::vector<std::uint8_t> firmwarePitchBend(int value14) {
    return {0xE0, static_cast<std::uint8_t>(value14 & 0x7F),
            static_cast<std::uint8_t>((value14 >> 7) & 0x7F)};
}

std::vector<std::uint8_t> firmwareModWheel(int value) {
    return {0xB0, 0x01, static_cast<std::uint8_t>(value)};
}

}  // namespace

TEST(pitch_bend_center_matches_firmware_encoding) {
    const std::vector<talkbox::MidiEvent> events = parseAll(firmwarePitchBend(8192));
    EXPECT_EQ(events.size(), 1u);
    EXPECT(events[0].pitchBend().has_value());
    EXPECT_EQ(*events[0].pitchBend(), 8192);
    EXPECT_EQ(events[0].status, 0xE0);
    EXPECT_EQ(events[0].data1, 0x00);
    EXPECT_EQ(events[0].data2, 0x40);
    EXPECT_EQ(events[0].channel(), 1);
}

TEST(pitch_bend_endpoints) {
    const std::vector<talkbox::MidiEvent> low = parseAll(firmwarePitchBend(0));
    const std::vector<talkbox::MidiEvent> high = parseAll(firmwarePitchBend(16383));
    EXPECT_EQ(*low[0].pitchBend(), 0);
    EXPECT_EQ(low[0].data1, 0x00);
    EXPECT_EQ(low[0].data2, 0x00);
    EXPECT_EQ(*high[0].pitchBend(), 16383);
    EXPECT_EQ(high[0].data1, 0x7F);
    EXPECT_EQ(high[0].data2, 0x7F);
}

TEST(every_14_bit_pitch_bend_value_round_trips) {
    std::vector<std::uint8_t> bytes;
    bytes.reserve(16384u * 3u);
    for (int value = 0; value <= 16383; ++value) {
        const std::vector<std::uint8_t> packet = firmwarePitchBend(value);
        bytes.insert(bytes.end(), packet.begin(), packet.end());
    }

    const std::vector<talkbox::MidiEvent> events = parseAll(bytes);
    EXPECT_EQ(events.size(), 16384u);
    if (events.size() != 16384u) {
        return;
    }
    int mismatches = 0;
    for (int value = 0; value <= 16383; ++value) {
        if (!events[static_cast<std::size_t>(value)].pitchBend() ||
            *events[static_cast<std::size_t>(value)].pitchBend() != value) {
            ++mismatches;
        }
    }
    EXPECT_EQ(mismatches, 0);
}

TEST(mod_wheel_cc1) {
    const std::vector<talkbox::MidiEvent> events = parseAll(firmwareModWheel(100));
    EXPECT_EQ(events.size(), 1u);
    EXPECT(events[0].kind() == talkbox::MidiKind::ControlChange);
    EXPECT_EQ(events[0].channel(), 1);
    EXPECT_EQ(events[0].data1, 1);
    EXPECT_EQ(events[0].data2, 100);
    EXPECT(!events[0].pitchBend().has_value());
}

TEST(two_messages_in_one_read) {
    std::vector<std::uint8_t> bytes = firmwarePitchBend(8192);
    const std::vector<std::uint8_t> mod = firmwareModWheel(64);
    bytes.insert(bytes.end(), mod.begin(), mod.end());

    const std::vector<talkbox::MidiEvent> events = parseAll(bytes);
    EXPECT_EQ(events.size(), 2u);
    EXPECT_EQ(*events[0].pitchBend(), 8192);
    EXPECT_EQ(events[1].data2, 64);
}

TEST(message_split_across_reads_at_every_boundary) {
    const std::vector<std::uint8_t> packet = firmwarePitchBend(1000);
    for (std::size_t split = 0; split <= packet.size(); ++split) {
        talkbox::FirmwareProtocolParser parser;
        std::vector<talkbox::MidiEvent> events;
        parser.pushBytes(packet.data(), split, events);
        EXPECT_EQ(events.size(), split == packet.size() ? 1u : 0u);
        parser.pushBytes(packet.data() + split, packet.size() - split, events);
        EXPECT_EQ(events.size(), 1u);
        EXPECT_EQ(*events[0].pitchBend(), 1000);
    }
}

TEST(partial_message_is_retained_until_it_completes) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    const std::uint8_t first[] = {0xE0, 0x01};
    parser.pushBytes(first, 2, events);
    EXPECT_EQ(events.size(), 0u);
    EXPECT_EQ(parser.stats().messagesEmitted, 0u);
    EXPECT_EQ(parser.stats().bytesSeen, 2u);

    const std::uint8_t second[] = {0x40};
    parser.pushBytes(second, 1, events);
    EXPECT_EQ(events.size(), 1u);
    EXPECT_EQ(*events[0].pitchBend(), 8193);
}

TEST(push_appends_and_does_not_clear) {
    std::vector<talkbox::MidiEvent> events = parseAll(firmwarePitchBend(8192));
    talkbox::FirmwareProtocolParser parser;
    const std::vector<std::uint8_t> mod = firmwareModWheel(3);
    parser.pushBytes(mod.data(), mod.size(), events);
    EXPECT_EQ(events.size(), 2u);
    EXPECT_EQ(*events[0].pitchBend(), 8192);
    EXPECT_EQ(events[1].data2, 3);
}

TEST(leading_garbage_is_dropped) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    const std::uint8_t bytes[] = {0x00, 0x01, 0x02, 0xE0, 0x00, 0x40};
    parser.pushBytes(bytes, 6, events);
    EXPECT_EQ(events.size(), 1u);
    EXPECT_EQ(*events[0].pitchBend(), 8192);
    EXPECT_EQ(parser.stats().bytesDropped, 3u);
    EXPECT_EQ(parser.stats().resyncs, 0u);
}

TEST(data_without_status_is_not_running_status) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    const std::vector<std::uint8_t> first = firmwareModWheel(10);
    parser.pushBytes(first.data(), first.size(), events);
    const std::uint8_t stray[] = {0x01, 0x20};
    parser.pushBytes(stray, 2, events);
    EXPECT_EQ(events.size(), 1u);
    EXPECT_EQ(parser.stats().bytesDropped, 2u);
    EXPECT_EQ(events[0].data2, 10);
}

TEST(lost_data_byte_resyncs_onto_the_next_status) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    // Pitch bend lost its MSB. The following CC must still parse, and no bend is emitted.
    const std::uint8_t bytes[] = {0xE0, 0x00, 0xB0, 0x01, 0x0A};
    parser.pushBytes(bytes, 5, events);
    EXPECT_EQ(events.size(), 1u);
    EXPECT(events[0].kind() == talkbox::MidiKind::ControlChange);
    EXPECT_EQ(events[0].data1, 1);
    EXPECT_EQ(events[0].data2, 0x0A);
    EXPECT_EQ(parser.stats().resyncs, 1u);
    EXPECT_EQ(parser.stats().bytesDropped, 0u);
}

TEST(non_talkbox_status_is_ignored_and_the_stream_recovers) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    const std::uint8_t bytes[] = {0x90, 0x3C, 0x7F, 0xB0, 0x01, 0x02};
    parser.pushBytes(bytes, 6, events);
    EXPECT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].data2, 2);
    EXPECT_EQ(parser.stats().bytesDropped, 3u);
    EXPECT_EQ(parser.stats().resyncs, 0u);
}

TEST(rejected_status_inside_a_message_resyncs) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    const std::uint8_t bytes[] = {0xE0, 0x10, 0x90, 0xB0, 0x01, 0x03};
    parser.pushBytes(bytes, 6, events);
    EXPECT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].data1, 1);
    EXPECT_EQ(events[0].data2, 3);
    EXPECT_EQ(parser.stats().resyncs, 1u);
    EXPECT_EQ(parser.stats().bytesDropped, 1u);
}

TEST(other_channel_pitch_bend_and_cc_are_accepted) {
    const std::uint8_t bytes[] = {0xE1, 0x00, 0x40, 0xB5, 0x01, 0x08};
    const std::vector<talkbox::MidiEvent> events = parseAll(std::vector<std::uint8_t>(bytes, bytes + 6));
    EXPECT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].channel(), 2);
    EXPECT_EQ(*events[0].pitchBend(), 8192);
    EXPECT_EQ(events[1].channel(), 6);
    EXPECT_EQ(events[1].data2, 8);
}

TEST(reset_discards_a_partial_message_and_clears_stats) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    const std::uint8_t partial[] = {0xE0, 0x00};
    parser.pushBytes(partial, 2, events);
    parser.reset();
    EXPECT_EQ(parser.stats().bytesSeen, 0u);
    EXPECT_EQ(parser.stats().messagesEmitted, 0u);

    const std::uint8_t rest[] = {0x40};
    parser.pushBytes(rest, 1, events);
    EXPECT_EQ(events.size(), 0u);
    EXPECT_EQ(parser.stats().bytesDropped, 1u);

    const std::vector<std::uint8_t> fresh = firmwarePitchBend(8192);
    parser.pushBytes(fresh.data(), fresh.size(), events);
    EXPECT_EQ(events.size(), 1u);
    EXPECT_EQ(*events[0].pitchBend(), 8192);
}

TEST(empty_and_null_input_are_ignored) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    parser.pushBytes(nullptr, 0, events);
    parser.pushBytes(nullptr, 4, events);
    const std::uint8_t nothing[] = {0xE0};
    parser.pushBytes(nothing, 0, events);
    EXPECT_EQ(events.size(), 0u);
    EXPECT_EQ(parser.stats().bytesSeen, 0u);
}

TEST(clean_pair_does_not_count_as_a_resync) {
    talkbox::FirmwareProtocolParser parser;
    std::vector<talkbox::MidiEvent> events;
    std::vector<std::uint8_t> bytes = firmwarePitchBend(8192);
    const std::vector<std::uint8_t> mod = firmwareModWheel(1);
    bytes.insert(bytes.end(), mod.begin(), mod.end());
    parser.pushBytes(bytes.data(), bytes.size(), events);
    EXPECT_EQ(events.size(), 2u);
    EXPECT_EQ(parser.stats().resyncs, 0u);
    EXPECT_EQ(parser.stats().bytesDropped, 0u);
    EXPECT_EQ(parser.stats().bytesSeen, 6u);
}
