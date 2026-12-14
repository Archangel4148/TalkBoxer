#pragma once

#include "talkbox/MidiSession.hpp"

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>

namespace talkbox {

// Queue between a MIDI driver callback and MidiSession.
//
// The driver thread only calls push() or noteDeviceGone(). Those do not take
// the session lock. A private thread calls pushKeyboard, and on the way out
// calls setKeyboardConnected(false), which panics the keyboard source.
//
// Silence is not a disconnect: an idle keyboard simply leaves the queue
// empty. noteDeviceGone() is for the driver reporting that the device left.
// stop() is the same exit, and it joins the thread. Destroying the feed
// stops it. One shot: start() after stop() does nothing.
//
// The session must outlive the feed. Call stop() from outside the feed thread.
class KeyboardFeed {
public:
    explicit KeyboardFeed(MidiSession& session);
    ~KeyboardFeed();

    KeyboardFeed(const KeyboardFeed&) = delete;
    KeyboardFeed& operator=(const KeyboardFeed&) = delete;

    void start();
    void stop();

    // False when the feed is stopped or the queue is full (1024 events).
    bool push(const MidiEvent& event);
    void noteDeviceGone();

private:
    void run();

    MidiSession& session_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<MidiEvent> queue_;
    bool started_ = false;
    bool stop_ = false;
    std::thread worker_;
};

}  // namespace talkbox
