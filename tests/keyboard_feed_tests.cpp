#include "harness.hpp"

#include "recording_sink.hpp"

#include "talkbox/KeyboardFeed.hpp"
#include "talkbox/MidiSession.hpp"
#include "talkbox/ShortMessage.hpp"

#include <chrono>
#include <thread>

namespace {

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

TEST(keyboard_feed_delivers_a_short_message_and_panic_on_stop) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    talkbox::KeyboardFeed feed(session);
    EXPECT(!feed.push(talkbox::MidiEvent::noteOn(1, 60, 100)));

    feed.start();
    const std::optional<std::uint32_t> packed =
        talkbox::shortMessageFromEvent(talkbox::MidiEvent::noteOn(2, 64, 90));
    EXPECT(packed.has_value());
    const std::optional<talkbox::MidiEvent> event = talkbox::eventFromShortMessage(*packed);
    EXPECT(event.has_value());
    EXPECT(feed.push(*event));
    EXPECT(waitFor([&] { return session.noteIsHeld(talkbox::InputSource::Keyboard, 2, 64); }, 2000));
    EXPECT(session.snapshot().keyboardConnected);
    EXPECT(!session.sourceIsActive(talkbox::InputSource::Esp32));

    feed.noteDeviceGone();
    EXPECT(waitFor([&] { return !session.snapshot().keyboardConnected; }, 2000));
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 2, 64));
    EXPECT(!session.sourceIsActive(talkbox::InputSource::Keyboard));

    int allSoundOff = 0;
    for (const talkbox::RoutedEvent& routed : sink.copy()) {
        if (routed.event.kind() == talkbox::MidiKind::ControlChange && routed.event.data1 == 120) {
            ++allSoundOff;
            EXPECT(routed.source == talkbox::InputSource::Keyboard);
        }
    }
    EXPECT_EQ(allSoundOff, 2);
}

TEST(keyboard_feed_does_not_restart) {
    talkbox::test::RecordingSink sink;
    talkbox::MidiSession session(sink);
    talkbox::KeyboardFeed feed(session);
    feed.start();
    EXPECT(waitFor([&] { return session.snapshot().keyboardConnected; }, 2000));
    feed.stop();
    EXPECT(!session.snapshot().keyboardConnected);
    feed.start();
    EXPECT(!feed.push(talkbox::MidiEvent::noteOn(1, 60, 1)));
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    EXPECT(!session.snapshot().keyboardConnected);
    EXPECT(!session.noteIsHeld(talkbox::InputSource::Keyboard, 1, 60));
}
