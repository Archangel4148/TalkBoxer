#include "BridgeArgs.hpp"
#include "MidiDevices.hpp"
#include "SerialPort.hpp"

#include "talkbox/Esp32Pump.hpp"
#include "talkbox/KeyboardFeed.hpp"
#include "talkbox/MidiSession.hpp"
#include "talkbox/SinglePortSink.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <csignal>
#endif

namespace {

std::atomic<bool> gStop{false};

#ifdef _WIN32
BOOL WINAPI onConsoleCtrl(DWORD) {
    gStop.store(true);
    return TRUE;
}
#else
void onSignal(int) { gStop.store(true); }
#endif

void printUsage() {
    std::cout
        << "Usage:\n"
        << "  talkbox --list\n"
#ifdef _WIN32
        << "  talkbox --serial <COM> [--keyboard <name-or-index>] --out <cable> [--forward merged|talkbox|keyboard]\n"
        << "  talkbox --keyboard <name-or-index> --out <cable>\n"
#else
        << "  talkbox --serial <tty> [--keyboard <name-or-index>]\n"
        << "  talkbox --keyboard <name-or-index>\n"
#endif
        << "\n"
        << "Reads the talkbox serial port and an optional USB MIDI keyboard, then\n"
        << "publishes MIDI for another program to play.\n"
        << "\n"
#ifdef _WIN32
        << "Windows sends one router port to an existing virtual cable (loopMIDI or\n"
        << "the same kind of tool). --forward defaults to merged, which is the keyboard\n"
        << "and the stick together.\n"
#else
        << "Linux creates an ALSA client named Talkbox with ports Talkbox, Keyboard,\n"
        << "and Merged. Other programs connect to those ports. Do not pass --out or\n"
        << "--forward.\n"
#endif
        << "\n"
        << "Ctrl+C sends panic for each source that was playing and exits.\n";
}

std::vector<std::string> arguments(int argc, char** argv) {
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) {
        if (argv[i] != nullptr) {
            args.emplace_back(argv[i]);
        }
    }
    return args;
}

void printEndpoints(const char* title, const std::vector<talkbox::MidiEndpoint>& devices) {
    std::cout << title << "\n";
    if (devices.empty()) {
        std::cout << "  (none)\n";
        return;
    }
    for (const talkbox::MidiEndpoint& device : devices) {
        std::cout << "  " << device.index << ": " << device.name << "\n";
    }
}

#ifdef _WIN32
const char* portName(talkbox::OutputPort port) {
    switch (port) {
    case talkbox::OutputPort::Talkbox:
        return "talkbox";
    case talkbox::OutputPort::Keyboard:
        return "keyboard";
    case talkbox::OutputPort::Merged:
        return "merged";
    }
    return "merged";
}
#endif

}  // namespace

int main(int argc, char** argv) {
    talkbox::BridgeArgs options;
    if (!talkbox::parseBridgeArgs(arguments(argc, argv), options)) {
        std::cerr << options.error << "\n";
        printUsage();
        return 2;
    }
    if (options.help) {
        printUsage();
        return 0;
    }
    if (options.list) {
        const std::vector<std::string> serialPorts = talkbox::listSerialPorts();
        std::cout << "Serial ports:\n";
        if (serialPorts.empty()) {
            std::cout << "  (none)\n";
        }
        for (std::size_t i = 0; i < serialPorts.size(); ++i) {
            std::cout << "  " << serialPorts[i] << "\n";
        }
        printEndpoints("MIDI inputs:", talkbox::listMidiInputs());
#ifdef _WIN32
        printEndpoints("MIDI outputs:", talkbox::listMidiOutputs());
#else
        std::cout << "MIDI outputs:\n"
                  << "  Created when talkbox runs: Talkbox, Keyboard, Merged\n";
#endif
        return 0;
    }

    if (options.serial.empty() && options.keyboard.empty()) {
        std::cerr << "Pass --serial, --keyboard, or both.\n";
        printUsage();
        return 2;
    }
#ifdef _WIN32
    if (options.out.empty()) {
        std::cerr << "Pass --out with the virtual MIDI cable to play through.\n";
        printUsage();
        return 2;
    }
#else
    if (!options.out.empty() || options.hasForward) {
        std::cerr << "Linux publishes ALSA ports Talkbox, Keyboard, and Merged. "
                     "Do not pass --out or --forward.\n";
        printUsage();
        return 2;
    }
#endif

#ifdef _WIN32
    SetConsoleCtrlHandler(onConsoleCtrl, TRUE);
#else
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);
#endif

    std::string error;
#ifdef _WIN32
    std::shared_ptr<talkbox::MidiOutPort> midiOut = talkbox::MidiOutPort::open(options.out, error);
#else
    std::shared_ptr<talkbox::MidiOutPort> midiOut = talkbox::MidiOutPort::open("Talkbox", error);
#endif
    if (!midiOut) {
        std::cerr << error << "\n";
        return 1;
    }

    // The output objects are declared before the session so shutdown panics while
    // the port is still open. On Windows only one router port is written to the cable.
    talkbox::MidiSink* sink = midiOut.get();
#ifdef _WIN32
    const talkbox::OutputPort forward = options.hasForward ? options.forward : talkbox::OutputPort::Merged;
    auto filter = std::make_unique<talkbox::SinglePortSink>(forward, *midiOut);
    sink = filter.get();
    std::cerr << "Forwarding " << portName(forward) << " to \"" << options.out << "\".\n";
#else
    std::cerr << "ALSA client \"Talkbox\" has ports Talkbox, Keyboard, and Merged.\n";
#endif

    talkbox::MidiSession session(*sink);
    std::unique_ptr<talkbox::KeyboardFeed> feed;
    std::shared_ptr<talkbox::MidiInPort> keyboard;
    if (!options.keyboard.empty()) {
        feed = std::make_unique<talkbox::KeyboardFeed>(session);
        feed->start();
        keyboard = talkbox::MidiInPort::open(options.keyboard, *feed, error);
        if (!keyboard) {
            std::cerr << error << "\n";
            return 1;
        }
        std::cerr << "Keyboard: " << options.keyboard << "\n";
    }

    std::shared_ptr<talkbox::SerialPort> serial;
    std::unique_ptr<talkbox::Esp32Pump> pump;
    if (!options.serial.empty()) {
        serial = talkbox::SerialPort::open(options.serial, error);
        if (!serial) {
            std::cerr << error << "\n";
            return 1;
        }
        pump = std::make_unique<talkbox::Esp32Pump>(session, serial);
        pump->start();
        std::cerr << "Serial: " << options.serial << "\n";
    }

    std::cerr << "Running. Ctrl+C sends panic and exits.\n";
    bool keyboardUp = options.keyboard.empty();
    bool serialUp = options.serial.empty();
    while (!gStop.load()) {
        const talkbox::SessionSnapshot snap = session.snapshot();
        if (!options.keyboard.empty()) {
            if (snap.keyboardConnected) {
                keyboardUp = true;
            } else if (keyboardUp) {
                std::cerr << "Keyboard disconnected.\n";
                break;
            }
        }
        if (!options.serial.empty()) {
            if (snap.esp32Connected) {
                serialUp = true;
            } else if (serialUp) {
                std::cerr << "Serial port disconnected.\n";
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return 0;
}
