#ifdef _WIN32
#define _CRT_SECURE_NO_WARNINGS
#endif

#include "talkbox/Format.hpp"
#include "talkbox/FirmwareProtocolParser.hpp"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

namespace {

void printUsage() {
    std::cerr << "Usage: talkbox-decode [capture.bin]\n"
              << "Decode a raw TalkboxWheelsSerial capture into one MIDI event per line.\n"
              << "With no file, reads raw bytes from stdin.\n";
}

bool decodeStream(std::istream& in, talkbox::FirmwareProtocolParser& parser) {
    std::vector<std::uint8_t> buffer(4096);
    std::vector<talkbox::MidiEvent> events;
    events.reserve(256);

    while (in) {
        in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
        const auto count = in.gcount();
        if (count <= 0) {
            break;
        }
        events.clear();
        parser.pushBytes(buffer.data(), static_cast<std::size_t>(count), events);
        for (const talkbox::MidiEvent& event : events) {
            std::cout << talkbox::formatEvent(event) << '\n';
        }
    }
    return !in.bad();
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 2) {
        printUsage();
        return 2;
    }

    talkbox::FirmwareProtocolParser parser;

    if (argc == 1) {
#ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);
#endif
        if (!decodeStream(std::cin, parser)) {
            std::cerr << "Failed while reading stdin.\n";
            return 1;
        }
    } else {
        const std::string path = argv[1];
        if (path == "-h" || path == "--help") {
            printUsage();
            return 0;
        }
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            std::cerr << "Could not open " << path << "\n";
            return 1;
        }
        if (!decodeStream(file, parser)) {
            std::cerr << "Failed while reading " << path << "\n";
            return 1;
        }
    }

    const talkbox::FirmwareProtocolParser::Stats& stats = parser.stats();
    std::ostringstream summary;
    summary << "messages=" << stats.messagesEmitted << " dropped=" << stats.bytesDropped
            << " resyncs=" << stats.resyncs << " bytes=" << stats.bytesSeen << "\n";
    std::cout.flush();
    std::cerr << summary.str();
    return 0;
}
