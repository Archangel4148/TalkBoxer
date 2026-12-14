#pragma once

#include "talkbox/BytePort.hpp"

#include <memory>
#include <string>
#include <vector>

namespace talkbox {

// Why open() failed. classifySerialOpenError maps a platform code onto this.
enum class SerialOpenFailure { NotFound, Busy, AccessDenied, Other };

// USB CDC ignores the baud rate. 115200 is still set so the port matches the
// bridge the board was built for. Data format is 8N1, no flow control.
// Opening the port asserts DTR so the OLED can show "MIDI OK". close() drops
// DTR. The OS handle is released in the destructor, after a blocked read has
// returned, so stop the Esp32Pump before dropping the last SerialPort reference.
//
// A read timeout means "no bytes yet" and keeps waiting. About 14 seconds of
// silence is the firmware calibrating, not a disconnect. read() returns 0 when
// the caller closes the port or the device is gone.
class SerialPort final : public BytePort {
public:
    static constexpr int kBaud = 115200;

    static std::shared_ptr<SerialPort> open(const std::string& portName, std::string& error);

    SerialPort(const SerialPort&) = delete;
    SerialPort& operator=(const SerialPort&) = delete;
    ~SerialPort() override;

    int read(std::uint8_t* data, std::size_t size) override;
    void close() override;

private:
    struct Os;

    explicit SerialPort(std::unique_ptr<Os> os);

    std::unique_ptr<Os> os_;
};

// Common USB serial names. Other names can still be passed to open().
// Windows: COM ports. Linux: /dev/ttyACM* and /dev/ttyUSB*.
std::vector<std::string> listSerialPorts();

SerialOpenFailure classifySerialOpenError(unsigned long platformCode);
std::string describeSerialOpenFailure(const std::string& portName,
                                      SerialOpenFailure failure,
                                      unsigned long platformCode);

// True when a read error is a timeout or an interrupted wait. Those keep the
// port open. Device-removal codes are not retries.
bool serialReadShouldRetry(unsigned long platformCode);

}  // namespace talkbox
