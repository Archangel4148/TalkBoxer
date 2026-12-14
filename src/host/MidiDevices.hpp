#pragma once

#include "talkbox/KeyboardFeed.hpp"
#include "talkbox/MidiSink.hpp"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace talkbox {

// One MIDI port a user can pass on the command line, by name or by index.
// On Linux, client and port are the ALSA address. On Windows, index is the
// WinMM device id and client/port stay -1.
struct MidiEndpoint {
    int index = 0;
    std::string name;
    int client = -1;
    int port = -1;
};

enum class MidiOpenFailure { NotFound, Busy, AccessDenied, Other };

// Name match wins over a numeric index, so a port literally named "1" is that
// port. The returned endpoint is a copy. An empty name, an unknown name, and
// an index that is not in the list set `error` and return empty.
std::optional<MidiEndpoint> findMidiEndpoint(const std::vector<MidiEndpoint>& devices,
                                             const std::string& nameOrIndex,
                                             std::string& error);

std::vector<MidiEndpoint> listMidiInputs();
std::vector<MidiEndpoint> listMidiOutputs();

MidiOpenFailure classifyMidiOpenError(unsigned long platformCode);
std::string describeMidiOpenFailure(const std::string& portName,
                                    MidiOpenFailure failure,
                                    unsigned long platformCode);

// Windows: open one existing output. The bridge should wrap this in
// SinglePortSink so only one router port is written to that cable.
// Linux: create an ALSA client named Talkbox with ports Talkbox, Keyboard,
// and Merged. `nameOrIndex` is ignored; other programs connect to those ports.
class MidiOutPort : public MidiSink {
public:
    static std::shared_ptr<MidiOutPort> open(const std::string& nameOrIndex, std::string& error);

    MidiOutPort(const MidiOutPort&) = delete;
    MidiOutPort& operator=(const MidiOutPort&) = delete;
    ~MidiOutPort() override;

    bool send(const RoutedEvent& event) override;

private:
    struct Os;
    explicit MidiOutPort(std::unique_ptr<Os> os);

    std::unique_ptr<Os> os_;
    std::mutex sendMutex_;
};

// Subscribes to one existing keyboard and pushes short messages into `feed`.
// The feed must outlive this object. Destroying the port stops the driver
// callback (or the ALSA read) before it returns, then tells the feed the
// device is gone so the keyboard source is panicked.
class MidiInPort {
public:
    static std::shared_ptr<MidiInPort> open(const std::string& nameOrIndex,
                                            KeyboardFeed& feed,
                                            std::string& error);

    MidiInPort(const MidiInPort&) = delete;
    MidiInPort& operator=(const MidiInPort&) = delete;
    ~MidiInPort();

private:
    struct Os;
    MidiInPort(KeyboardFeed& feed, std::unique_ptr<Os> os);
    void run();

    KeyboardFeed& feed_;
    std::unique_ptr<Os> os_;
    std::thread worker_;
};

}  // namespace talkbox
