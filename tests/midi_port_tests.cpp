#include "harness.hpp"

#include "BridgeArgs.hpp"
#include "MidiDevices.hpp"

#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#else
#include <cerrno>
#endif

TEST(find_midi_endpoint_prefers_a_name_over_an_index) {
    const std::vector<talkbox::MidiEndpoint> devices = {
        {0, "1", -1, -1},
        {1, "loopMIDI Port", -1, -1},
        {4, "USB MIDI", 128, 0},
    };
    std::string error;
    const std::optional<talkbox::MidiEndpoint> named = talkbox::findMidiEndpoint(devices, "1", error);
    EXPECT(named.has_value());
    EXPECT_EQ(named->index, 0);
    EXPECT_EQ(named->name, std::string("1"));

    const std::optional<talkbox::MidiEndpoint> byIndex = talkbox::findMidiEndpoint(devices, "4", error);
    EXPECT(byIndex.has_value());
    EXPECT_EQ(byIndex->name, std::string("USB MIDI"));
    EXPECT_EQ(byIndex->client, 128);

    const std::optional<talkbox::MidiEndpoint> missing = talkbox::findMidiEndpoint(devices, "nope", error);
    EXPECT(!missing.has_value());
    EXPECT_EQ(error, std::string("Could not open nope: no such MIDI port."));

    error.clear();
    const std::optional<talkbox::MidiEndpoint> empty = talkbox::findMidiEndpoint(devices, "", error);
    EXPECT(!empty.has_value());
    EXPECT_EQ(error, std::string("MIDI port name is empty."));
}

TEST(midi_open_failure_text) {
    EXPECT_EQ(talkbox::describeMidiOpenFailure("loop", talkbox::MidiOpenFailure::NotFound, 2),
              std::string("Could not open loop: no such MIDI port."));
    EXPECT_EQ(talkbox::describeMidiOpenFailure("loop", talkbox::MidiOpenFailure::Busy, 4),
              std::string("Could not open loop: the port is already open in another program."));
    EXPECT_EQ(talkbox::describeMidiOpenFailure("loop", talkbox::MidiOpenFailure::Other, 99),
              std::string("Could not open loop: system error 99."));
#ifdef _WIN32
    EXPECT_EQ(talkbox::describeMidiOpenFailure("loop", talkbox::MidiOpenFailure::AccessDenied, 5),
              std::string("Could not open loop: access denied."));
    EXPECT(talkbox::classifyMidiOpenError(MMSYSERR_BADDEVICEID) == talkbox::MidiOpenFailure::NotFound);
    EXPECT(talkbox::classifyMidiOpenError(MIDIERR_NODEVICE) == talkbox::MidiOpenFailure::NotFound);
    EXPECT(talkbox::classifyMidiOpenError(MMSYSERR_ALLOCATED) == talkbox::MidiOpenFailure::Busy);
#else
    EXPECT_EQ(talkbox::describeMidiOpenFailure("Talkbox", talkbox::MidiOpenFailure::AccessDenied, EACCES),
              std::string("Could not open Talkbox: permission denied. Check that this user is in the audio group."));
    EXPECT(talkbox::classifyMidiOpenError(ENOENT) == talkbox::MidiOpenFailure::NotFound);
    EXPECT(talkbox::classifyMidiOpenError(EBUSY) == talkbox::MidiOpenFailure::Busy);
    EXPECT(talkbox::classifyMidiOpenError(EACCES) == talkbox::MidiOpenFailure::AccessDenied);
#endif
}

TEST(missing_midi_output_is_reported_and_not_opened) {
    std::string error = "unchanged";
    const std::shared_ptr<talkbox::MidiOutPort> port =
        talkbox::MidiOutPort::open("talkbox-no-such-midi-port", error);
#ifdef _WIN32
    EXPECT(port == nullptr);
    EXPECT(error.find("no such MIDI port") != std::string::npos);
#else
    // Linux creates its own client and ignores the name. Opening it needs a
    // running sequencer, which these tests do not require. The lookup helper
    // above covers a missing name.
    (void)port;
    (void)error;
#endif
}

TEST(listed_midi_port_names_are_non_empty) {
    for (const talkbox::MidiEndpoint& device : talkbox::listMidiInputs()) {
        EXPECT(!device.name.empty());
        EXPECT(device.index >= 0);
    }
    for (const talkbox::MidiEndpoint& device : talkbox::listMidiOutputs()) {
        EXPECT(!device.name.empty());
        EXPECT(device.index >= 0);
    }
}

TEST(bridge_args_accept_serial_keyboard_and_forward) {
    talkbox::BridgeArgs options;
    EXPECT(talkbox::parseBridgeArgs({"--serial", "COM5", "--keyboard", "USB MIDI", "--out", "loopMIDI Port",
                                     "--forward", "talkbox"},
                                    options));
    EXPECT_EQ(options.serial, std::string("COM5"));
    EXPECT_EQ(options.keyboard, std::string("USB MIDI"));
    EXPECT_EQ(options.out, std::string("loopMIDI Port"));
    EXPECT(options.hasForward);
    EXPECT(options.forward == talkbox::OutputPort::Talkbox);

    EXPECT(talkbox::parseBridgeArgs({"--list"}, options));
    EXPECT(options.list);
    EXPECT(options.serial.empty());

    EXPECT(talkbox::parseBridgeArgs({"--help"}, options));
    EXPECT(options.help);
}

TEST(bridge_args_reject_a_bad_command_line) {
    talkbox::BridgeArgs options;
    EXPECT(!talkbox::parseBridgeArgs({"--serial"}, options));
    EXPECT_EQ(options.error, std::string("Missing value for --serial."));

    EXPECT(!talkbox::parseBridgeArgs({"--forward", "both"}, options));
    EXPECT_EQ(options.error, std::string("Unknown --forward value both. Use merged, talkbox, or keyboard."));

    EXPECT(!talkbox::parseBridgeArgs({"--nope"}, options));
    EXPECT_EQ(options.error, std::string("Unknown argument --nope."));

    EXPECT(!talkbox::parseBridgeArgs({"--keyboard", "A", "--keyboard", "B"}, options));
    EXPECT_EQ(options.error, std::string("Repeated --keyboard."));
}
