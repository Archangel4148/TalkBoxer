#include "talkbox/Esp32Pump.hpp"

#include "talkbox/BytePort.hpp"

#include <cstdint>

namespace talkbox {
namespace {

constexpr std::size_t kReadBytes = 512;

}  // namespace

Esp32Pump::Esp32Pump(MidiSession& session, std::shared_ptr<BytePort> port)
    : session_(session), port_(std::move(port)) {}

Esp32Pump::~Esp32Pump() { stop(); }

void Esp32Pump::start() {
    std::lock_guard<std::mutex> lock(lifecycle_);
    if (started_ || !port_) {
        return;
    }
    const std::shared_ptr<BytePort> port = port_;
    started_ = true;
    try {
        worker_ = std::thread([this, port] { run(port); });
    } catch (...) {
        started_ = false;
        throw;
    }
}

void Esp32Pump::stop() {
    std::shared_ptr<BytePort> port;
    std::thread worker;
    {
        std::lock_guard<std::mutex> lock(lifecycle_);
        started_ = true;
        port = std::move(port_);
        worker = std::move(worker_);
    }
    if (port) {
        port->close();
    }
    if (worker.joinable()) {
        worker.join();
    }
}

void Esp32Pump::run(std::shared_ptr<BytePort> port) {
    // false then true forces parser.reset() even when a caller left the flag up.
    session_.setEsp32Connected(false);
    session_.setEsp32Connected(true);
    std::uint8_t buffer[kReadBytes];
    while (true) {
        const int n = port->read(buffer, kReadBytes);
        if (n <= 0) {
            break;
        }
        session_.pushEsp32Bytes(buffer, static_cast<std::size_t>(n));
    }
    session_.setEsp32Connected(false);
}

}  // namespace talkbox
