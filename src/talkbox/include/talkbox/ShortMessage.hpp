#pragma once

#include "talkbox/MidiEvent.hpp"

#include <cstdint>
#include <optional>

namespace talkbox {

// Pack and unpack one channel-voice message the way WinMM midiOutShortMsg
// does: bits 0-7 status, 8-15 data1, 16-23 data2. System messages, including
// SysEx and clock, are rejected. Program change and channel pressure use one
// data byte; the packed data2 is 0.
std::optional<MidiEvent> eventFromShortMessage(std::uint32_t packed);
std::optional<std::uint32_t> shortMessageFromEvent(const MidiEvent& event);

}  // namespace talkbox
