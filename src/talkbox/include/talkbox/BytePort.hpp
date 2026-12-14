#pragma once

#include <cstddef>
#include <cstdint>

namespace talkbox {

// Blocking byte source for Esp32Pump. SerialPort is the OS implementation.
// Tests supply an in-memory port. No implementation in this header opens a
// device.
//
// read() blocks until at least one byte is available, the port is closed, or
// the device is gone. A stretch of silence is not a return: the firmware sends
// nothing for about 14 seconds while it calibrates, and that gap has to stay
// connected.
//
//   > 0   bytes written into data
//   0     closed, or the device disconnected
//   < 0   hard error
//
// close() unblocks a waiting read and is safe to call from another thread.
// Further reads return 0. close() may be called more than once.
class BytePort {
public:
    virtual ~BytePort() = default;

    virtual int read(std::uint8_t* data, std::size_t size) = 0;
    virtual void close() = 0;
};

}  // namespace talkbox
