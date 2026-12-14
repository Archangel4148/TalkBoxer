#include "talkbox/FirmwareProtocolParser.hpp"

namespace talkbox {

bool FirmwareProtocolParser::isAcceptedStatus(std::uint8_t byte) {
    const std::uint8_t high = static_cast<std::uint8_t>(byte & 0xF0);
    return high == 0xE0 || high == 0xB0;
}

void FirmwareProtocolParser::reset() {
    phase_ = Phase::WantStatus;
    status_ = 0;
    data1_ = 0;
    stats_ = {};
}

void FirmwareProtocolParser::pushBytes(const std::uint8_t* data, std::size_t size, std::vector<MidiEvent>& out) {
    if (data == nullptr || size == 0) {
        return;
    }
    for (std::size_t i = 0; i < size; ++i) {
        consume(data[i], out);
    }
}

void FirmwareProtocolParser::consume(std::uint8_t byte, std::vector<MidiEvent>& out) {
    stats_.bytesSeen += 1;

    if ((byte & 0x80) != 0) {
        if (phase_ != Phase::WantStatus) {
            stats_.resyncs += 1;
        }
        if (isAcceptedStatus(byte)) {
            status_ = byte;
            phase_ = Phase::WantData1;
        } else {
            stats_.bytesDropped += 1;
            phase_ = Phase::WantStatus;
        }
        return;
    }

    if (phase_ == Phase::WantStatus) {
        stats_.bytesDropped += 1;
        return;
    }

    if (phase_ == Phase::WantData1) {
        data1_ = byte;
        phase_ = Phase::WantData2;
        return;
    }

    MidiEvent event;
    event.status = status_;
    event.data1 = data1_;
    event.data2 = byte;
    out.push_back(event);
    stats_.messagesEmitted += 1;
    phase_ = Phase::WantStatus;
}

}  // namespace talkbox
