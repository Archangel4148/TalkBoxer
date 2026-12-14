#pragma once

#include "talkbox/MidiSink.hpp"

#include <mutex>
#include <vector>

namespace talkbox::test {

class RecordingSink : public talkbox::MidiSink {
public:
    void setAccept(bool accept) {
        std::lock_guard<std::mutex> lock(mutex_);
        accept_ = accept;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        events_.clear();
    }

    std::vector<talkbox::RoutedEvent> copy() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return events_;
    }

private:
    bool send(const talkbox::RoutedEvent& event) override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!accept_) {
            return false;
        }
        events_.push_back(event);
        return true;
    }

    mutable std::mutex mutex_;
    bool accept_ = true;
    std::vector<talkbox::RoutedEvent> events_;
};

}  // namespace talkbox::test
