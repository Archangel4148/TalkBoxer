#include "talkbox/ShortMessage.hpp"

namespace talkbox {
namespace {

// 0 when this status is not a channel-voice message we forward.
// Program change and channel pressure carry one data byte. The rest carry two.
int dataByteCount(std::uint8_t status) {
    if (status < 0x80 || status >= 0xF0) {
        return 0;
    }
    const std::uint8_t high = static_cast<std::uint8_t>(status & 0xF0);
    if (high == 0xC0 || high == 0xD0) {
        return 1;
    }
    return 2;
}

bool dataByteOk(std::uint8_t byte) { return byte < 0x80; }

}  // namespace

std::optional<MidiEvent> eventFromShortMessage(std::uint32_t packed) {
    packed &= 0x00FFFFFFu;
    const auto status = static_cast<std::uint8_t>(packed & 0xFFu);
    const auto data1 = static_cast<std::uint8_t>((packed >> 8) & 0xFFu);
    const auto data2 = static_cast<std::uint8_t>((packed >> 16) & 0xFFu);
    const int count = dataByteCount(status);
    if (count == 0 || !dataByteOk(data1)) {
        return std::nullopt;
    }
    if (count == 2 && !dataByteOk(data2)) {
        return std::nullopt;
    }

    MidiEvent event;
    event.status = status;
    event.data1 = data1;
    event.data2 = count == 2 ? data2 : 0;
    return event;
}

std::optional<std::uint32_t> shortMessageFromEvent(const MidiEvent& event) {
    const int count = dataByteCount(event.status);
    if (count == 0 || !dataByteOk(event.data1)) {
        return std::nullopt;
    }
    if (count == 2 && !dataByteOk(event.data2)) {
        return std::nullopt;
    }
    const auto data2 = static_cast<std::uint32_t>(count == 2 ? event.data2 : 0);
    return static_cast<std::uint32_t>(event.status) | (static_cast<std::uint32_t>(event.data1) << 8) |
           (data2 << 16);
}

}  // namespace talkbox
