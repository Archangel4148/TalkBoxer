#include "talkbox/InstrumentQueue.hpp"

namespace talkbox {
namespace {

std::uint8_t rankOf(const MidiEvent& event, bool critical) {
    if (critical) {
        return 2;
    }
    if (event.kind() == MidiKind::NoteOff) {
        return 2;
    }
    if (event.kind() == MidiKind::NoteOn) {
        return event.data2 == 0 ? 2 : 1;
    }
    return 0;
}

}  // namespace

InstrumentQueue::InstrumentQueue(std::size_t capacity) : slots_(capacity < 1 ? 1 : capacity) {}

bool InstrumentQueue::push(const MidiEvent& event, bool critical) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::uint8_t rank = rankOf(event, critical);
    if (count_ == slots_.size()) {
        bool madeRoom = false;
        if (rank == 1) {
            madeRoom = evict(0);
        } else if (rank >= 2) {
            madeRoom = evict(0) || evict(1) || evict(2);
        }
        if (!madeRoom) {
            ++dropped_;
            return false;
        }
        ++dropped_;
    }

    slots_[write_] = Slot{event, rank};
    write_ = (write_ + 1) % slots_.size();
    ++count_;
    return true;
}

std::size_t InstrumentQueue::pop(MidiEvent* destination, std::size_t max) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (destination == nullptr || max == 0) {
        return 0;
    }
    std::size_t written = 0;
    while (written < max && count_ > 0) {
        destination[written] = slots_[read_].event;
        read_ = (read_ + 1) % slots_.size();
        --count_;
        ++written;
    }
    return written;
}

void InstrumentQueue::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    read_ = 0;
    write_ = 0;
    count_ = 0;
    dropped_ = 0;
}

std::size_t InstrumentQueue::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return count_;
}

std::uint64_t InstrumentQueue::dropped() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return dropped_;
}

InstrumentQueue::Slot& InstrumentQueue::at(std::size_t offset) {
    return slots_[(read_ + offset) % slots_.size()];
}

bool InstrumentQueue::evict(std::uint8_t maxRank) {
    for (std::size_t index = 0; index < count_; ++index) {
        if (at(index).rank > maxRank) {
            continue;
        }
        for (std::size_t shift = index; shift + 1 < count_; ++shift) {
            at(shift) = at(shift + 1);
        }
        --count_;
        write_ = (read_ + count_) % slots_.size();
        return true;
    }
    return false;
}

}  // namespace talkbox
