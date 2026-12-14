#include "harness.hpp"

#include "firmware_bytes.hpp"
#include "recording_sink.hpp"

#include "talkbox/BytePort.hpp"
#include "talkbox/Esp32Pump.hpp"
#include "talkbox/MidiSession.hpp"

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace {

class QueuePort : public talkbox::BytePort {
public:
    void push(std::vector<std::uint8_t> chunk) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (closed_) {
            return;
        }
        chunks_.push_back(std::move(chunk));
        cv_.notify_one();
    }

    int read(std::uint8_t* data, std::size_t size) override {
        if (data == nullptr || size == 0) {
            return -1;
        }
        std::unique_lock<std::mutex> lock(mutex_);
        cv_.wait(lock, [&] { return closed_ || !chunks_.empty(); });
        if (chunks_.empty()) {
            return 0;
        }
        std::vector<std::uint8_t> chunk = std::move(chunks_.front());
        chunks_.pop_front();
        const std::size_t n = chunk.size() < size ? chunk.size() : size;
        std::memcpy(data, chunk.data(), n);
        if (n < chunk.size()) {
            chunks_.push_front(std::vector<std::uint8_t>(chunk.begin() + static_cast<std::ptrdiff_t>(n), chunk.end()));
        }
        return static_cast<int>(n);
    }

    void close() override {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
        cv_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<std::vector<std::uint8_t>> chunks_;
    bool closed_ = false;
};

struct Rig {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session;
    std::shared_ptr<QueuePort> port;
    talkbox::Esp32Pump pump;

    Rig() : session(sink), port(std::make_shared<QueuePort>()), pump(session, port) {}
};

template <typename Pred>
bool waitFor(Pred pred, int timeoutMs) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (!pred()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return true;
}

}  // namespace

TEST(pump_delivers_serial_bytes) {
    Rig rig;
    rig.pump.start();
    EXPECT(waitFor([&] { return rig.session.snapshot().esp32Connected; }, 2000));

    rig.port->push(talkbox::test::firmwarePitchBend(1000));
    rig.port->push(talkbox::test::firmwareModWheel(64));
    EXPECT(waitFor([&] { return rig.sink.copy().size() >= 4u; }, 2000));

    const std::vector<talkbox::RoutedEvent> events = rig.sink.copy();
    EXPECT_EQ(events.size(), 4u);
    EXPECT(events[0].source == talkbox::InputSource::Esp32);
    EXPECT(events[0].port == talkbox::OutputPort::Talkbox);
    EXPECT_EQ(*events[0].event.pitchBend(), 1000);
    EXPECT_EQ(events[2].event.data1, 1);
    EXPECT_EQ(events[2].event.data2, 64);
    EXPECT_EQ(rig.session.snapshot().modWheel, 64);
}

TEST(silence_while_the_read_blocks_stays_connected) {
    Rig rig;
    rig.pump.start();
    EXPECT(waitFor([&] { return rig.session.snapshot().esp32Connected; }, 2000));

    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    EXPECT(rig.session.snapshot().esp32Connected);
    EXPECT_EQ(rig.sink.copy().size(), 0u);
    EXPECT(!rig.session.sourceIsActive(talkbox::InputSource::Esp32));
}

TEST(closing_the_port_panics_only_the_esp32) {
    Rig rig;
    rig.session.setKeyboardConnected(true);
    rig.pump.start();
    EXPECT(waitFor([&] { return rig.session.snapshot().esp32Connected; }, 2000));

    rig.session.pushKeyboard(talkbox::MidiEvent::noteOn(4, 72, 110));
    rig.port->push(talkbox::test::firmwarePitchBend(4000));
    EXPECT(waitFor([&] { return rig.sink.copy().size() >= 4u; }, 2000));

    rig.port->close();
    EXPECT(waitFor([&] { return !rig.session.snapshot().esp32Connected; }, 2000));

    EXPECT(rig.session.noteIsHeld(talkbox::InputSource::Keyboard, 4, 72));
    EXPECT(rig.session.sourceIsActive(talkbox::InputSource::Keyboard));
    EXPECT(!rig.session.sourceIsActive(talkbox::InputSource::Esp32));
    EXPECT(rig.session.snapshot().keyboardConnected);

    int esp32AllSoundOff = 0;
    for (const talkbox::RoutedEvent& routed : rig.sink.copy()) {
        if (routed.event.kind() == talkbox::MidiKind::ControlChange && routed.event.data1 == 120) {
            ++esp32AllSoundOff;
            EXPECT(routed.source == talkbox::InputSource::Esp32);
        }
    }
    EXPECT_EQ(esp32AllSoundOff, 2);
}

TEST(pump_start_discards_a_partial_message) {
    Rig rig;
    rig.session.setEsp32Connected(true);
    const std::uint8_t status = 0xE0;
    rig.session.pushEsp32Bytes(&status, 1);

    rig.pump.start();
    // The session is already connected, so wait until the pump's reset has cleared
    // the partial byte. Connected-and-empty is the state after that transition.
    EXPECT(waitFor(
        [&] {
            const talkbox::SessionSnapshot snap = rig.session.snapshot();
            return snap.esp32Connected && snap.parser.bytesSeen == 0;
        },
        2000));

    rig.port->push({0x00, 0x40});
    EXPECT(waitFor([&] { return rig.session.snapshot().parser.bytesSeen >= 2u; }, 2000));
    EXPECT_EQ(rig.sink.copy().size(), 0u);
    EXPECT_EQ(rig.session.snapshot().parser.messagesEmitted, 0u);

    rig.port->push(talkbox::test::firmwarePitchBend(500));
    EXPECT(waitFor([&] { return rig.sink.copy().size() >= 2u; }, 2000));
    EXPECT_EQ(*rig.sink.copy()[0].event.pitchBend(), 500);
}

TEST(pump_does_not_restart_after_stop) {
    Rig rig;
    rig.pump.start();
    EXPECT(waitFor([&] { return rig.session.snapshot().esp32Connected; }, 2000));
    rig.pump.stop();
    EXPECT(waitFor([&] { return !rig.session.snapshot().esp32Connected; }, 2000));

    rig.pump.start();
    rig.port->push(talkbox::test::firmwarePitchBend(8192));
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    EXPECT(!rig.session.snapshot().esp32Connected);
    EXPECT_EQ(rig.sink.copy().size(), 0u);
}
