#pragma once

#include "talkbox/MidiSession.hpp"

#include <memory>
#include <mutex>
#include <thread>

namespace talkbox {

class BytePort;

// Reads a BytePort on its own thread and pushes the bytes into a MidiSession
// as InputSource::Esp32.
//
// start() marks the ESP32 connected, then blocks in read(). If the flag was
// already set, it disconnects first so a leftover partial message cannot
// finish on the new stream, and so a source that was still marked connected
// is panicked. Silence stays inside read(), so a calibration gap does not
// panic. read() returning 0 or a hard error marks the ESP32 disconnected,
// which panics that source and resets the parser. The keyboard source is
// left alone.
//
// stop() closes the port, joins the thread, and is safe to call more than
// once. The pump is one shot: start() after stop() does nothing. Destroying
// the pump stops it. Call stop() from outside the read thread.
//
// The session must outlive the pump. The pump keeps the port alive until the
// read has returned, then drops its reference. Drop any remaining SerialPort
// reference after stop() so the OS handle closes and DTR falls.
class Esp32Pump {
public:
    Esp32Pump(MidiSession& session, std::shared_ptr<BytePort> port);
    ~Esp32Pump();

    Esp32Pump(const Esp32Pump&) = delete;
    Esp32Pump& operator=(const Esp32Pump&) = delete;

    void start();
    void stop();

private:
    void run(std::shared_ptr<BytePort> port);

    MidiSession& session_;
    std::mutex lifecycle_;
    bool started_ = false;
    std::shared_ptr<BytePort> port_;
    std::thread worker_;
};

}  // namespace talkbox
