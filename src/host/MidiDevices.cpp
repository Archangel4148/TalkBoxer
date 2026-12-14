#include "MidiDevices.hpp"

#include "talkbox/ShortMessage.hpp"

#include <atomic>
#include <cctype>
#include <limits>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>
#else
#include <cerrno>
#include <poll.h>
#include <vector>
#include <alsa/asoundlib.h>
#endif

namespace talkbox {
namespace {

bool parseIndex(const std::string& text, unsigned long& index) {
    if (text.empty()) {
        return false;
    }
    unsigned long value = 0;
    for (unsigned char character : text) {
        if (std::isdigit(character) == 0) {
            return false;
        }
        const unsigned long digit = static_cast<unsigned long>(character - '0');
        if (value > (std::numeric_limits<unsigned long>::max() - digit) / 10ul) {
            return false;
        }
        value = value * 10ul + digit;
    }
    index = value;
    return true;
}

}  // namespace

std::optional<MidiEndpoint> findMidiEndpoint(const std::vector<MidiEndpoint>& devices,
                                             const std::string& nameOrIndex,
                                             std::string& error) {
    if (nameOrIndex.empty()) {
        error = "MIDI port name is empty.";
        return std::nullopt;
    }
    for (const MidiEndpoint& device : devices) {
        if (device.name == nameOrIndex) {
            return device;
        }
    }

    unsigned long index = 0;
    if (parseIndex(nameOrIndex, index)) {
        for (const MidiEndpoint& device : devices) {
            if (device.index >= 0 && static_cast<unsigned long>(device.index) == index) {
                return device;
            }
        }
    }

    error = "Could not open " + nameOrIndex + ": no such MIDI port.";
    return std::nullopt;
}

MidiOpenFailure classifyMidiOpenError(unsigned long platformCode) {
#ifdef _WIN32
    switch (platformCode) {
    case MMSYSERR_BADDEVICEID:
    case MMSYSERR_NODRIVER:
    case MMSYSERR_INVALPARAM:
    case MIDIERR_NODEVICE:
        return MidiOpenFailure::NotFound;
    case MMSYSERR_ALLOCATED:
        return MidiOpenFailure::Busy;
    default:
        return MidiOpenFailure::Other;
    }
#else
    switch (platformCode) {
    case ENOENT:
    case ENODEV:
    case ENXIO:
        return MidiOpenFailure::NotFound;
    case EBUSY:
        return MidiOpenFailure::Busy;
    case EACCES:
    case EPERM:
        return MidiOpenFailure::AccessDenied;
    default:
        return MidiOpenFailure::Other;
    }
#endif
}

std::string describeMidiOpenFailure(const std::string& portName,
                                    MidiOpenFailure failure,
                                    unsigned long platformCode) {
    switch (failure) {
    case MidiOpenFailure::NotFound:
        return "Could not open " + portName + ": no such MIDI port.";
    case MidiOpenFailure::Busy:
        return "Could not open " + portName + ": the port is already open in another program.";
    case MidiOpenFailure::AccessDenied:
#ifdef _WIN32
        return "Could not open " + portName + ": access denied.";
#else
        return "Could not open " + portName +
               ": permission denied. Check that this user is in the audio group.";
#endif
    case MidiOpenFailure::Other:
        break;
    }
    return "Could not open " + portName + ": system error " + std::to_string(platformCode) + ".";
}

#ifdef _WIN32

namespace {

std::string narrow(const wchar_t* text) {
    if (text == nullptr || text[0] == L'\0') {
        return {};
    }
    const std::wstring wide(text);
    const int size = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8,
                        0,
                        wide.data(),
                        static_cast<int>(wide.size()),
                        out.data(),
                        size,
                        nullptr,
                        nullptr);
    return out;
}

struct WinMidiIn {
    HMIDIIN handle = nullptr;
    KeyboardFeed* feed = nullptr;
    std::atomic<bool> closing{false};
};

void CALLBACK midiInCallback(HMIDIIN, UINT message, DWORD_PTR instance, DWORD_PTR param1, DWORD_PTR) {
    auto* state = reinterpret_cast<WinMidiIn*>(instance);
    if (state == nullptr || state->closing.load()) {
        return;
    }
    if (message == MIM_DATA) {
        const auto packed = static_cast<std::uint32_t>(param1 & 0xFFFFFFFFu);
        if (const std::optional<MidiEvent> event = eventFromShortMessage(packed)) {
            state->feed->push(*event);
        }
        return;
    }
    if (message == MIM_CLOSE) {
        state->feed->noteDeviceGone();
    }
}

}  // namespace

struct MidiOutPort::Os {
    HMIDIOUT handle = nullptr;

    ~Os() {
        if (handle != nullptr) {
            midiOutReset(handle);
            midiOutClose(handle);
            handle = nullptr;
        }
    }
};

struct MidiInPort::Os {
    WinMidiIn state;
};

std::vector<MidiEndpoint> listMidiInputs() {
    std::vector<MidiEndpoint> devices;
    const UINT count = midiInGetNumDevs();
    for (UINT id = 0; id < count; ++id) {
        MIDIINCAPSW caps{};
        if (midiInGetDevCapsW(id, &caps, sizeof(caps)) != MMSYSERR_NOERROR) {
            continue;
        }
        MidiEndpoint endpoint;
        endpoint.index = static_cast<int>(id);
        endpoint.name = narrow(caps.szPname);
        if (endpoint.name.empty()) {
            endpoint.name = "MIDI input " + std::to_string(id);
        }
        devices.push_back(endpoint);
    }
    return devices;
}

std::vector<MidiEndpoint> listMidiOutputs() {
    std::vector<MidiEndpoint> devices;
    const UINT count = midiOutGetNumDevs();
    for (UINT id = 0; id < count; ++id) {
        MIDIOUTCAPSW caps{};
        if (midiOutGetDevCapsW(id, &caps, sizeof(caps)) != MMSYSERR_NOERROR) {
            continue;
        }
        MidiEndpoint endpoint;
        endpoint.index = static_cast<int>(id);
        endpoint.name = narrow(caps.szPname);
        if (endpoint.name.empty()) {
            endpoint.name = "MIDI output " + std::to_string(id);
        }
        devices.push_back(endpoint);
    }
    return devices;
}

MidiOutPort::MidiOutPort(std::unique_ptr<Os> os) : os_(std::move(os)) {}

MidiOutPort::~MidiOutPort() = default;

std::shared_ptr<MidiOutPort> MidiOutPort::open(const std::string& nameOrIndex, std::string& error) {
    const std::optional<MidiEndpoint> endpoint = findMidiEndpoint(listMidiOutputs(), nameOrIndex, error);
    if (!endpoint) {
        return nullptr;
    }

    auto os = std::make_unique<Os>();
    const MMRESULT result =
        midiOutOpen(&os->handle, static_cast<UINT>(endpoint->index), 0, 0, CALLBACK_NULL);
    if (result != MMSYSERR_NOERROR) {
        os->handle = nullptr;
        error = describeMidiOpenFailure(endpoint->name, classifyMidiOpenError(result), result);
        return nullptr;
    }
    error.clear();
    return std::shared_ptr<MidiOutPort>(new MidiOutPort(std::move(os)));
}

bool MidiOutPort::send(const RoutedEvent& event) {
    const std::optional<std::uint32_t> packed = shortMessageFromEvent(event.event);
    if (!packed || !os_ || os_->handle == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> lock(sendMutex_);
    return midiOutShortMsg(os_->handle, *packed) == MMSYSERR_NOERROR;
}

MidiInPort::MidiInPort(KeyboardFeed& feed, std::unique_ptr<Os> os) : feed_(feed), os_(std::move(os)) {}

MidiInPort::~MidiInPort() {
    if (os_) {
        os_->state.closing.store(true);
        if (os_->state.handle != nullptr) {
            midiInReset(os_->state.handle);
            midiInClose(os_->state.handle);
            os_->state.handle = nullptr;
        }
    }
    feed_.noteDeviceGone();
}

std::shared_ptr<MidiInPort> MidiInPort::open(const std::string& nameOrIndex,
                                            KeyboardFeed& feed,
                                            std::string& error) {
    const std::optional<MidiEndpoint> endpoint = findMidiEndpoint(listMidiInputs(), nameOrIndex, error);
    if (!endpoint) {
        return nullptr;
    }

    auto os = std::make_unique<Os>();
    os->state.feed = &feed;
    const MMRESULT opened = midiInOpen(&os->state.handle,
                                       static_cast<UINT>(endpoint->index),
                                       reinterpret_cast<DWORD_PTR>(&midiInCallback),
                                       reinterpret_cast<DWORD_PTR>(&os->state),
                                       CALLBACK_FUNCTION);
    if (opened != MMSYSERR_NOERROR) {
        os->state.handle = nullptr;
        error = describeMidiOpenFailure(endpoint->name, classifyMidiOpenError(opened), opened);
        return nullptr;
    }
    const MMRESULT started = midiInStart(os->state.handle);
    if (started != MMSYSERR_NOERROR) {
        midiInClose(os->state.handle);
        os->state.handle = nullptr;
        error = describeMidiOpenFailure(endpoint->name, classifyMidiOpenError(started), started);
        return nullptr;
    }
    error.clear();
    return std::shared_ptr<MidiInPort>(new MidiInPort(feed, std::move(os)));
}

#else

namespace {

bool isOwnClient(const std::string& name) { return name == "Talkbox" || name == "Talkbox In"; }

void collectPorts(snd_seq_t* seq, unsigned int requiredCaps, std::vector<MidiEndpoint>& devices) {
    snd_seq_client_info_t* clientInfo = nullptr;
    snd_seq_port_info_t* portInfo = nullptr;
    snd_seq_client_info_alloca(&clientInfo);
    snd_seq_port_info_alloca(&portInfo);
    snd_seq_client_info_set_client(clientInfo, -1);
    int index = 0;
    while (snd_seq_query_next_client(seq, clientInfo) >= 0) {
        const int client = snd_seq_client_info_get_client(clientInfo);
        if (client == 0) {
            continue;
        }
        const char* clientName = snd_seq_client_info_get_name(clientInfo);
        const std::string clientText = clientName == nullptr ? std::string() : std::string(clientName);
        if (isOwnClient(clientText)) {
            continue;
        }
        snd_seq_port_info_set_client(portInfo, client);
        snd_seq_port_info_set_port(portInfo, -1);
        while (snd_seq_query_next_port(seq, portInfo) >= 0) {
            const unsigned int caps = snd_seq_port_info_get_capability(portInfo);
            if ((caps & requiredCaps) != requiredCaps) {
                continue;
            }
            const char* portName = snd_seq_port_info_get_name(portInfo);
            MidiEndpoint endpoint;
            endpoint.index = index++;
            endpoint.client = client;
            endpoint.port = snd_seq_port_info_get_port(portInfo);
            endpoint.name = clientText + ":" + (portName == nullptr ? std::string() : std::string(portName));
            devices.push_back(endpoint);
        }
    }
}

std::vector<MidiEndpoint> listWithCaps(unsigned int caps) {
    snd_seq_t* seq = nullptr;
    if (snd_seq_open(&seq, "default", SND_SEQ_OPEN_INPUT, 0) < 0 || seq == nullptr) {
        return {};
    }
    std::vector<MidiEndpoint> devices;
    collectPorts(seq, caps, devices);
    snd_seq_close(seq);
    return devices;
}

bool pushIfChannel(KeyboardFeed& feed, int channel, const MidiEvent& event) {
    if (channel < 0 || channel > 15) {
        return false;
    }
    return feed.push(event);
}

}  // namespace

struct MidiOutPort::Os {
    snd_seq_t* seq = nullptr;
    int ports[3] = {-1, -1, -1};

    ~Os() {
        if (seq != nullptr) {
            snd_seq_close(seq);
            seq = nullptr;
        }
    }
};

struct MidiInPort::Os {
    snd_seq_t* seq = nullptr;
    int port = -1;
    int sourceClient = -1;
    int sourcePort = -1;
    std::atomic<bool> stop{false};

    ~Os() {
        if (seq != nullptr) {
            snd_seq_close(seq);
            seq = nullptr;
        }
    }
};

std::vector<MidiEndpoint> listMidiInputs() {
    return listWithCaps(SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ);
}

std::vector<MidiEndpoint> listMidiOutputs() {
    return listWithCaps(SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE);
}

MidiOutPort::MidiOutPort(std::unique_ptr<Os> os) : os_(std::move(os)) {}

MidiOutPort::~MidiOutPort() = default;

std::shared_ptr<MidiOutPort> MidiOutPort::open(const std::string& nameOrIndex, std::string& error) {
    (void)nameOrIndex;
    auto os = std::make_unique<Os>();
    const int opened = snd_seq_open(&os->seq, "default", SND_SEQ_OPEN_OUTPUT, 0);
    if (opened < 0 || os->seq == nullptr) {
        const int code = opened < 0 ? -opened : errno;
        error = describeMidiOpenFailure("Talkbox", classifyMidiOpenError(static_cast<unsigned long>(code)),
                                        static_cast<unsigned long>(code));
        os->seq = nullptr;
        return nullptr;
    }
    snd_seq_set_client_name(os->seq, "Talkbox");
    const char* names[] = {"Talkbox", "Keyboard", "Merged"};
    const unsigned int caps = SND_SEQ_PORT_CAP_READ | SND_SEQ_PORT_CAP_SUBS_READ;
    const unsigned int type = SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION;
    for (int i = 0; i < 3; ++i) {
        const int port = snd_seq_create_simple_port(os->seq, names[i], caps, type);
        if (port < 0) {
            error = describeMidiOpenFailure("Talkbox", MidiOpenFailure::Other, static_cast<unsigned long>(-port));
            return nullptr;
        }
        os->ports[i] = port;
    }
    error.clear();
    return std::shared_ptr<MidiOutPort>(new MidiOutPort(std::move(os)));
}

bool MidiOutPort::send(const RoutedEvent& event) {
    if (!os_ || os_->seq == nullptr || event.event.channel() < 1) {
        return false;
    }
    int source = -1;
    switch (event.port) {
    case OutputPort::Talkbox:
        source = os_->ports[0];
        break;
    case OutputPort::Keyboard:
        source = os_->ports[1];
        break;
    case OutputPort::Merged:
        source = os_->ports[2];
        break;
    }
    if (source < 0) {
        return false;
    }

    snd_seq_event_t alsa;
    snd_seq_ev_clear(&alsa);
    snd_seq_ev_set_source(&alsa, source);
    snd_seq_ev_set_subs(&alsa);
    snd_seq_ev_set_direct(&alsa);
    const int channel = event.event.channel() - 1;
    switch (event.event.kind()) {
    case MidiKind::NoteOff:
        snd_seq_ev_set_noteoff(&alsa, channel, event.event.data1, event.event.data2);
        break;
    case MidiKind::NoteOn:
        snd_seq_ev_set_noteon(&alsa, channel, event.event.data1, event.event.data2);
        break;
    case MidiKind::PolyPressure:
        snd_seq_ev_set_keypress(&alsa, channel, event.event.data1, event.event.data2);
        break;
    case MidiKind::ControlChange:
        if (event.event.data1 > 127 || event.event.data2 > 127) {
            return false;
        }
        snd_seq_ev_set_controller(&alsa, channel, event.event.data1, event.event.data2);
        break;
    case MidiKind::ProgramChange:
        snd_seq_ev_set_pgmchange(&alsa, channel, event.event.data1);
        break;
    case MidiKind::ChannelPressure:
        snd_seq_ev_set_chanpress(&alsa, channel, event.event.data1);
        break;
    case MidiKind::PitchBend: {
        const std::optional<int> bend = event.event.pitchBend();
        if (!bend) {
            return false;
        }
        int signedBend = *bend - 8192;
        if (signedBend > 8191) {
            signedBend = 8191;
        }
        if (signedBend < -8192) {
            signedBend = -8192;
        }
        snd_seq_ev_set_pitchbend(&alsa, channel, signedBend);
        break;
    }
    default:
        return false;
    }

    std::lock_guard<std::mutex> lock(sendMutex_);
    return snd_seq_event_output_direct(os_->seq, &alsa) >= 0;
}

MidiInPort::MidiInPort(KeyboardFeed& feed, std::unique_ptr<Os> os) : feed_(feed), os_(std::move(os)) {}

MidiInPort::~MidiInPort() {
    if (os_) {
        os_->stop.store(true);
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    os_.reset();
    feed_.noteDeviceGone();
}

void MidiInPort::run() {
    const int watchClient = os_->sourceClient;
    const int watchPort = os_->sourcePort;
    while (!os_->stop.load()) {
        const int count = snd_seq_poll_descriptors_count(os_->seq, POLLIN);
        if (count <= 0) {
            ::poll(nullptr, 0, 200);
            continue;
        }
        std::vector<pollfd> pfds(static_cast<std::size_t>(count));
        snd_seq_poll_descriptors(os_->seq, pfds.data(), static_cast<unsigned int>(count), POLLIN);
        const int ready = ::poll(pfds.data(), static_cast<nfds_t>(count), 200);
        if (os_->stop.load()) {
            break;
        }
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        if (ready == 0) {
            continue;
        }

        while (!os_->stop.load()) {
            snd_seq_event_t* event = nullptr;
            const int rc = snd_seq_event_input(os_->seq, &event);
            if (rc == -EAGAIN) {
                break;
            }
            if (rc < 0 || event == nullptr) {
                os_->stop.store(true);
                break;
            }
            const int channel = event->data.note.channel;
            switch (event->type) {
            case SND_SEQ_EVENT_NOTEOFF:
                pushIfChannel(feed_, channel, MidiEvent::noteOff(channel + 1, event->data.note.note, event->data.note.velocity));
                break;
            case SND_SEQ_EVENT_NOTEON:
                pushIfChannel(feed_, channel, MidiEvent::noteOn(channel + 1, event->data.note.note, event->data.note.velocity));
                break;
            case SND_SEQ_EVENT_KEYPRESS:
                if (event->data.note.note < 128 && event->data.note.velocity < 128) {
                    MidiEvent key;
                    key.status = static_cast<std::uint8_t>(0xA0 | (channel & 0x0F));
                    key.data1 = static_cast<std::uint8_t>(event->data.note.note);
                    key.data2 = static_cast<std::uint8_t>(event->data.note.velocity);
                    pushIfChannel(feed_, channel, key);
                }
                break;
            case SND_SEQ_EVENT_CONTROLLER:
                if (event->data.control.param >= 0 && event->data.control.param <= 127 &&
                    event->data.control.value >= 0 && event->data.control.value <= 127) {
                    pushIfChannel(feed_,
                                  event->data.control.channel,
                                  MidiEvent::controlChange(event->data.control.channel + 1,
                                                           event->data.control.param,
                                                           event->data.control.value));
                }
                break;
            case SND_SEQ_EVENT_PGMCHANGE:
                if (event->data.control.value >= 0 && event->data.control.value <= 127) {
                    MidiEvent program;
                    program.status = static_cast<std::uint8_t>(0xC0 | (event->data.control.channel & 0x0F));
                    program.data1 = static_cast<std::uint8_t>(event->data.control.value);
                    pushIfChannel(feed_, event->data.control.channel, program);
                }
                break;
            case SND_SEQ_EVENT_CHANPRESS:
                if (event->data.control.value >= 0 && event->data.control.value <= 127) {
                    MidiEvent pressure;
                    pressure.status = static_cast<std::uint8_t>(0xD0 | (event->data.control.channel & 0x0F));
                    pressure.data1 = static_cast<std::uint8_t>(event->data.control.value);
                    pushIfChannel(feed_, event->data.control.channel, pressure);
                }
                break;
            case SND_SEQ_EVENT_PITCHBEND: {
                int value = event->data.control.value + 8192;
                if (value < 0) {
                    value = 0;
                }
                if (value > 16383) {
                    value = 16383;
                }
                pushIfChannel(feed_, event->data.control.channel, MidiEvent::pitchBend(event->data.control.channel + 1, value));
                break;
            }
            case SND_SEQ_EVENT_CLIENT_EXIT:
                if (event->data.addr.client == watchClient) {
                    os_->stop.store(true);
                }
                break;
            case SND_SEQ_EVENT_PORT_EXIT:
                if (event->data.addr.client == watchClient && event->data.addr.port == watchPort) {
                    os_->stop.store(true);
                }
                break;
            default:
                break;
            }
        }
    }
    feed_.noteDeviceGone();
}

std::shared_ptr<MidiInPort> MidiInPort::open(const std::string& nameOrIndex,
                                            KeyboardFeed& feed,
                                            std::string& error) {
    const std::optional<MidiEndpoint> endpoint = findMidiEndpoint(listMidiInputs(), nameOrIndex, error);
    if (!endpoint) {
        return nullptr;
    }

    auto os = std::make_unique<Os>();
    os->sourceClient = endpoint->client;
    os->sourcePort = endpoint->port;
    const int opened = snd_seq_open(&os->seq, "default", SND_SEQ_OPEN_INPUT, SND_SEQ_NONBLOCK);
    if (opened < 0 || os->seq == nullptr) {
        const int code = opened < 0 ? -opened : errno;
        error = describeMidiOpenFailure(endpoint->name, classifyMidiOpenError(static_cast<unsigned long>(code)),
                                        static_cast<unsigned long>(code));
        os->seq = nullptr;
        return nullptr;
    }
    snd_seq_set_client_name(os->seq, "Talkbox In");
    const int port = snd_seq_create_simple_port(os->seq,
                                                "Keyboard in",
                                                SND_SEQ_PORT_CAP_WRITE | SND_SEQ_PORT_CAP_SUBS_WRITE,
                                                SND_SEQ_PORT_TYPE_MIDI_GENERIC | SND_SEQ_PORT_TYPE_APPLICATION);
    if (port < 0) {
        error = describeMidiOpenFailure(endpoint->name, MidiOpenFailure::Other, static_cast<unsigned long>(-port));
        return nullptr;
    }
    os->port = port;
    if (snd_seq_connect_from(os->seq, port, endpoint->client, endpoint->port) < 0) {
        error = describeMidiOpenFailure(endpoint->name, classifyMidiOpenError(static_cast<unsigned long>(errno)),
                                        static_cast<unsigned long>(errno));
        return nullptr;
    }

    auto self = std::shared_ptr<MidiInPort>(new MidiInPort(feed, std::move(os)));
    self->worker_ = std::thread([raw = self.get()] { raw->run(); });
    error.clear();
    return self;
}

#endif

}  // namespace talkbox
