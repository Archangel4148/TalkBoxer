#pragma once

#include "talkbox/InstrumentQueue.hpp"
#include "talkbox/MidiSession.hpp"

#include <memory>
#include <string>
#include <vector>

namespace talkbox::ui {

struct DeviceLists {
    std::vector<std::string> serialPorts;
    std::vector<std::string> midiInputs;
    std::vector<std::string> midiOutputs;
};

// Owns the mode 1 pipeline the window drives: serial pump, keyboard feed,
// and one MIDI sink. Public methods run on the UI thread. The sink's send
// runs on the serial and keyboard threads while the session lock is held,
// and it must not call back into the session.
//
// Shutdown order panics while the MIDI output is still open: the pump and
// the keyboard feed stop before the session, and the session is destroyed
// before the output port.
class BridgeController {
public:
    BridgeController();
    ~BridgeController();

    BridgeController(const BridgeController&) = delete;
    BridgeController& operator=(const BridgeController&) = delete;

    DeviceLists listDevices() const;

    bool connectSerial(const std::string& name, std::string& error);
    void disconnectSerial();
    bool serialOpen() const;
    std::string serialName() const;

    bool connectKeyboard(const std::string& name, std::string& error);
    void disconnectKeyboard();
    bool keyboardOpen() const;
    std::string keyboardName() const;

    // Windows opens that cable. Linux ignores the name and creates the
    // Talkbox ALSA client. The constructor already tries that on Linux;
    // call this again after a failure.
    bool connectOutput(const std::string& name, std::string& error);
    void disconnectOutput();
    bool outputOpen() const;
    std::string outputName() const;
    std::string outputStartupError() const;

    void setForward(OutputPort port);
    OutputPort forward() const;

    void setRouterSettings(RouterSettings settings);
    RouterSettings routerSettings() const;

    void panic(InputSource source);
    void panicAll();
    SessionSnapshot snapshot() const;

    // The mode 2 instrument reads this from the audio callback. The queue
    // outlives the session. Merged events are pushed even when that port is
    // unpublished on the cable.
    InstrumentQueue& instrumentQueue();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace talkbox::ui
