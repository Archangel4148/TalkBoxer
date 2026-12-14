#include "talkbox/KeyboardFeed.hpp"

namespace talkbox {
namespace {

constexpr std::size_t kQueueCap = 1024;

}  // namespace

KeyboardFeed::KeyboardFeed(MidiSession& session) : session_(session) {}

KeyboardFeed::~KeyboardFeed() { stop(); }

void KeyboardFeed::start() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (started_) {
        return;
    }
    stop_ = false;
    worker_ = std::thread([this] { run(); });
    started_ = true;
}

void KeyboardFeed::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        started_ = true;
        stop_ = true;
    }
    cv_.notify_all();
    if (worker_.joinable()) {
        worker_.join();
    }
}

bool KeyboardFeed::push(const MidiEvent& event) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (stop_ || !started_ || queue_.size() >= kQueueCap) {
            return false;
        }
        queue_.push_back(event);
    }
    cv_.notify_one();
    return true;
}

void KeyboardFeed::noteDeviceGone() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    cv_.notify_all();
}

void KeyboardFeed::run() {
    session_.setKeyboardConnected(false);
    session_.setKeyboardConnected(true);
    while (true) {
        std::deque<MidiEvent> batch;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [&] { return stop_ || !queue_.empty(); });
            if (queue_.empty()) {
                break;
            }
            batch.swap(queue_);
        }
        for (const MidiEvent& event : batch) {
            session_.pushKeyboard(event);
        }
    }
    session_.setKeyboardConnected(false);
}

}  // namespace talkbox
