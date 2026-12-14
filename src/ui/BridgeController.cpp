#include "BridgeController.hpp"

#include "MidiDevices.hpp"
#include "SerialPort.hpp"

#include "talkbox/Esp32Pump.hpp"
#include "talkbox/InstrumentQueue.hpp"
#include "talkbox/KeyboardFeed.hpp"

#include <mutex>
#include <utility>

namespace talkbox::ui {
namespace {

// Forwards to the open output. On Windows only one router port is written,
// because WinMM cannot publish the three ports as separate cables.
//
// Lock order is the session lock, then this mutex, then the output port.
// Swapping the port releases the previous one outside this mutex so a close
// cannot run while send() is inside the old port, and so the UI thread never
// holds this mutex while calling the session.
class AppSink : public MidiSink {
public:
    bool send(const RoutedEvent& event) override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!out_) {
            return false;
        }
#ifdef _WIN32
        if (event.port != forward_) {
            return false;
        }
#endif
        return out_->send(event);
    }

    void setOutput(std::shared_ptr<MidiOutPort> next) {
        std::shared_ptr<MidiOutPort> previous;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            previous = std::move(out_);
            out_ = std::move(next);
        }
    }

    bool open() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return static_cast<bool>(out_);
    }

    void setForward(OutputPort port) {
        std::lock_guard<std::mutex> lock(mutex_);
        forward_ = port;
    }

private:
    mutable std::mutex mutex_;
    std::shared_ptr<MidiOutPort> out_;
    OutputPort forward_ = OutputPort::Merged;
};

}  // namespace

struct BridgeController::Impl {
    // Declared in destruction order's reverse: pump stops first, while the
    // session, the output, and the instrument queue are still alive.
    InstrumentQueue queue;
    AppSink sink;
    std::unique_ptr<MidiSession> session;
    std::unique_ptr<KeyboardFeed> feed;
    std::shared_ptr<MidiInPort> keyboard;
    std::shared_ptr<SerialPort> serial;
    std::unique_ptr<Esp32Pump> pump;
    std::string serialName;
    std::string keyboardName;
    std::string outputName;
    std::string startupError;
    OutputPort forward = OutputPort::Merged;
    RouterSettings settings{};
};

BridgeController::BridgeController() : impl_(std::make_unique<Impl>()) {
    impl_->session = std::make_unique<MidiSession>(impl_->sink);
    impl_->session->setInstrumentQueue(&impl_->queue);
#ifndef _WIN32
    std::string error;
    std::shared_ptr<MidiOutPort> port = MidiOutPort::open("Talkbox", error);
    if (port) {
        impl_->sink.setOutput(std::move(port));
        impl_->outputName = "Talkbox";
    } else {
        impl_->startupError = std::move(error);
    }
#endif
}

BridgeController::~BridgeController() = default;

DeviceLists BridgeController::listDevices() const {
    DeviceLists lists;
    lists.serialPorts = listSerialPorts();
    for (const MidiEndpoint& endpoint : listMidiInputs()) {
        if (!endpoint.name.empty()) {
            lists.midiInputs.push_back(endpoint.name);
        }
    }
    for (const MidiEndpoint& endpoint : listMidiOutputs()) {
        if (!endpoint.name.empty()) {
            lists.midiOutputs.push_back(endpoint.name);
        }
    }
    return lists;
}

bool BridgeController::connectSerial(const std::string& name, std::string& error) {
    disconnectSerial();
    std::shared_ptr<SerialPort> port = SerialPort::open(name, error);
    if (!port) {
        return false;
    }
    impl_->serial = std::move(port);
    impl_->pump = std::make_unique<Esp32Pump>(*impl_->session, impl_->serial);
    try {
        impl_->pump->start();
    } catch (...) {
        impl_->pump.reset();
        impl_->serial.reset();
        throw;
    }
    impl_->serialName = name;
    return true;
}

void BridgeController::disconnectSerial() {
    if (impl_->pump) {
        impl_->pump->stop();
    }
    impl_->pump.reset();
    impl_->serial.reset();
    impl_->serialName.clear();
}

bool BridgeController::serialOpen() const { return impl_->pump != nullptr; }

std::string BridgeController::serialName() const { return impl_->serialName; }

bool BridgeController::connectKeyboard(const std::string& name, std::string& error) {
    disconnectKeyboard();
    impl_->feed = std::make_unique<KeyboardFeed>(*impl_->session);
    impl_->feed->start();
    impl_->keyboard = MidiInPort::open(name, *impl_->feed, error);
    if (!impl_->keyboard) {
        impl_->feed->stop();
        impl_->feed.reset();
        return false;
    }
    impl_->keyboardName = name;
    return true;
}

void BridgeController::disconnectKeyboard() {
    impl_->keyboard.reset();
    if (impl_->feed) {
        impl_->feed->stop();
        impl_->feed.reset();
    }
    impl_->keyboardName.clear();
}

bool BridgeController::keyboardOpen() const { return impl_->keyboard != nullptr; }

std::string BridgeController::keyboardName() const { return impl_->keyboardName; }

bool BridgeController::connectOutput(const std::string& name, std::string& error) {
#ifdef _WIN32
    std::shared_ptr<MidiOutPort> port = MidiOutPort::open(name, error);
#else
    (void)name;
    std::shared_ptr<MidiOutPort> port = MidiOutPort::open("Talkbox", error);
#endif
    if (!port) {
        return false;
    }
    impl_->sink.setOutput(std::move(port));
#ifdef _WIN32
    impl_->outputName = name;
#else
    impl_->outputName = "Talkbox";
#endif
    impl_->startupError.clear();
    return true;
}

void BridgeController::disconnectOutput() {
    impl_->sink.setOutput(nullptr);
    impl_->outputName.clear();
}

bool BridgeController::outputOpen() const { return impl_->sink.open(); }

std::string BridgeController::outputName() const { return impl_->outputName; }

std::string BridgeController::outputStartupError() const { return impl_->startupError; }

void BridgeController::setForward(OutputPort port) {
    impl_->forward = port;
    impl_->sink.setForward(port);
}

OutputPort BridgeController::forward() const { return impl_->forward; }

void BridgeController::setRouterSettings(RouterSettings settings) {
    impl_->settings = settings;
    impl_->session->setSettings(settings);
}

RouterSettings BridgeController::routerSettings() const { return impl_->settings; }

void BridgeController::panic(InputSource source) { impl_->session->panic(source); }

void BridgeController::panicAll() { impl_->session->panicAll(); }

SessionSnapshot BridgeController::snapshot() const { return impl_->session->snapshot(); }

InstrumentQueue& BridgeController::instrumentQueue() { return impl_->queue; }

}  // namespace talkbox::ui
