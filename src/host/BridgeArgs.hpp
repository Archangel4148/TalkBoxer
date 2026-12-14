#pragma once

#include "talkbox/MidiRouter.hpp"

#include <string>
#include <vector>

namespace talkbox {

// Command line for the `talkbox` bridge. `args` does not include the program name.
struct BridgeArgs {
    bool help = false;
    bool list = false;
    std::string serial;
    std::string keyboard;
    std::string out;
    bool hasForward = false;
    OutputPort forward = OutputPort::Merged;
    std::string error;
};

inline bool parseBridgeArgs(const std::vector<std::string>& args, BridgeArgs& out) {
    out = {};
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        auto take = [&](std::string& dest) -> bool {
            if (!dest.empty()) {
                out.error = "Repeated " + arg + ".";
                return false;
            }
            if (i + 1 >= args.size() || args[i + 1].empty() || args[i + 1][0] == '-') {
                out.error = "Missing value for " + arg + ".";
                return false;
            }
            dest = args[++i];
            return true;
        };

        if (arg == "--help" || arg == "-h") {
            out.help = true;
        } else if (arg == "--list") {
            out.list = true;
        } else if (arg == "--serial") {
            if (!take(out.serial)) {
                return false;
            }
        } else if (arg == "--keyboard") {
            if (!take(out.keyboard)) {
                return false;
            }
        } else if (arg == "--out") {
            if (!take(out.out)) {
                return false;
            }
        } else if (arg == "--forward") {
            if (out.hasForward) {
                out.error = "Repeated --forward.";
                return false;
            }
            if (i + 1 >= args.size()) {
                out.error = "Missing value for --forward.";
                return false;
            }
            const std::string value = args[++i];
            if (value == "merged") {
                out.forward = OutputPort::Merged;
            } else if (value == "talkbox") {
                out.forward = OutputPort::Talkbox;
            } else if (value == "keyboard") {
                out.forward = OutputPort::Keyboard;
            } else {
                out.error = "Unknown --forward value " + value + ". Use merged, talkbox, or keyboard.";
                return false;
            }
            out.hasForward = true;
        } else {
            out.error = "Unknown argument " + arg + ".";
            return false;
        }
    }
    return true;
}

}  // namespace talkbox
