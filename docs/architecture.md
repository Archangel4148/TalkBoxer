# Architecture

Linux Mint is the main target. Windows has to run the same core. Device I/O and plugin hosting sit on top of a library that has no OS calls, which is why the tests run with the talkbox unplugged.

## Modes

Both modes share one pipeline. Mode 1 is the first product. Mode 2 adds a destination.

```text
ESP32 serial ── parser ──┐
                         ├── router ── talkbox port ────── external host (Reaper, Dexed, ...)
USB keyboard ────────────┤            ├─ keyboard port ─── external host
                         │            └─ merged port ───── external host
                         │
                         └── the same routed events ──► in-process VST3 (mode 2)
                                                          └── audio out to the talkbox driver
```

Mode 1 makes the sound in whatever host is already in use. The app's job is the controller: parse the ESP32, take the keyboard, remap channels, and publish MIDI.

On Linux the app should create an ALSA sequencer port. Other programs connect to it, so no virtual-cable utility is required.

On Windows, normal MIDI APIs open an existing port. The first Windows output will be a virtual cable created once in loopMIDI (or an equivalent). That is the optional second program. Creating the port inside the app is a later Windows MIDI Services task, not a requirement for playing.

Mode 2 loads a VST3, delivers the same routed MIDI to it, opens its editor in a separate window when the plugin allows that, and plays the plugin's audio to the selected output. A plugin with no editor gets a parameter list in that same kind of window when it exposes parameters. Closing the editor window leaves the instrument playing. A plugin that makes sound is still useful if it has neither. There is no built-in synthesizer.

## Modules

| Piece | Status | Role |
| --- | --- | --- |
| `MidiEvent` | Done | Channel-voice message, 14-bit pitch bend helpers |
| `FirmwareProtocolParser` | Done | Serial bytes to events. Owns at most one partial message |
| `MidiRouter` | Done | Per-source copies onto the talkbox, keyboard, and merged ports |
| `MidiSafety` | Done | Held notes and per-source panic |
| `MidiSession` | Done | Lock around parser, router, and safety. Deliver after remap, then observe |
| `Esp32Pump` | Done | Serial thread. Reads a `BytePort`, pushes bytes, panic on close |
| `KeyboardFeed` | Done | Queue from the driver callback into `pushKeyboard`. Panic when the device leaves |
| `SinglePortSink` | Done | Forwards one `OutputPort`. Windows uses it for the one virtual cable |
| `talkbox-decode` | Done | Read a capture file, print events |
| `talkbox` | Done | Console bridge: serial, keyboard, and MIDI out |
| `InstrumentQueue` | Done | Bounded queue of remapped events for the in-process instrument |
| `talkbox-ui` | Done | Window over the same session: tabbed devices, routing, panic, telemetry, themes, shortcuts, VST3. Each tab can pop out |
| `SerialPort` | Done | Windows and Linux open at 115200, DTR on. In `src/host`, not the core |
| MIDI devices | Done | WinMM in/out, or an ALSA client with three ports. In `src/host` |
| VST3 host and audio | Done | One VST3 and a system audio output in the same window. JUCE stays out of the core |

The router does not merge by summing controllers. It copies whole messages. Pitch bend from the stick and notes from the keyboard stay ordered per source. Across sources, order is whatever order the app feeds `route()`.

Channel numbers on `RouterSettings` are applied before the event is copied to any port. `0` keeps the channel already on the message. Feed `MidiSafety` the events after that remap, so panic uses the channel the instrument heard. `appendPanic` then forgets that source. The other source is left alone, so unplugging the ESP32 does not cut off the keyboard.

Panic for each channel that source has used, in channel order:

1. CC 120, value 0 (all sound off)
2. CC 123, value 0 (all notes off)
3. CC 64, value 0 (sustain off)
4. Pitch bend center (`00 40`, value 8192)

Note-on with velocity 0 clears a held note, matching MIDI.

## Threads

`FirmwareProtocolParser`, `MidiRouter`, and `MidiSafety` are still unsynchronized if something calls them directly. `MidiSession` is the lock around that trio. The serial thread and the keyboard callback both call the session. `MidiSink::send` runs on the calling thread while the lock is held, so a sink must return quickly and must not call back into the session.

- `Esp32Pump`: blocking read, then `pushEsp32Bytes`. A zero-byte timeout inside `SerialPort` keeps waiting. `setEsp32Connected(false)` runs only when `read` returns 0 or an error, which is close or unplug. That panics the talkbox source and calls `parser.reset()`.
- Keyboard driver callback: `KeyboardFeed::push` only. The feed's thread calls `pushKeyboard`. `noteDeviceGone()` leads to `setKeyboardConnected(false)`. An idle keyboard is not a disconnect.
- UI thread: `setSettings`, `snapshot`, `panic`. It copies the latest values out. It does not parse.
- Audio callback (mode 2): `InstrumentQueue::pop` only. The session pushes one remapped event per input message, including when every MIDI port is unpublished, and one critical copy of each panic event. The callback does not read serial, allocate, load a plugin, or call `MidiSession`. The queue mutex is released before the plugin renders.

The parser does not allocate. The session reuses its vectors and reserves them. A large serial read may still grow those vectors. The audio callback must not.

Settings are copied under the same lock, between events. Host-side smoothing stays off unless a control is explicitly given some. The firmware already deadzones and filters the stick. A second smoother adds lag.

Panic bytes keep the channel `MidiSafety` observed. They are copied straight to that source's port and to the merged port, including when those outputs are currently unpublished. They are not passed through `MidiRouter` again.

On Linux the output binding should be one ALSA sequencer client with three ports, one per `OutputPort`. On Windows the process opens one existing virtual cable and should forward one `OutputPort` (merged, unless the user picks another). The session still emits every copy; the sink decides which copies the OS port receives.

## Tests without the board

`tests/parser_tests.cpp` builds the same three-byte packets `sendMidi()` writes, then splits them, corrupts them, and checks the 14-bit value. `tests/data/sample_session.bin` is that kind of fixture for the decoder. `talkbox-tests` never opens a serial port or a MIDI device. The pump tests use an in-memory `BytePort`, including a blocked read that has to stay connected.

`talkbox-host-tests` links `SerialPort`. It opens one name that is not a device and checks the failure text. It does not claim a talkbox was attached.

When a real capture exists, drop it on `talkbox-decode` and compare the pitch-bend and CC lines with the joystick and the wheel. That is the check that the flashed firmware still matches this document.

## App framework

The core stays free of JUCE so a protocol change can be tested with CTest alone. `talkbox-ui` is the JUCE window. It links `talkbox-host` and calls `MidiSession` for settings, panic, and `snapshot()`. It does not parse. Plugin hosting and the audio device that feeds the talkbox driver are mode 2, added in that same window. Do not reimplement the parser inside the UI.
