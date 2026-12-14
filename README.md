# TalkBoxer

Agents continuing this repo: read [AGENTS.md](AGENTS.md) before the specification.

A desktop app for a custom talkbox controller. The ESP32-C3 sends pitch bend and mod-wheel MIDI over USB serial. This program reads that stream, takes a USB MIDI keyboard as well, and publishes clean MIDI for another host to play. Hosting a VST3 instrument inside the same window is the later mode. It uses the same MIDI pipeline.

Linux Mint is the primary platform. Windows is required too. On Windows, mode 1 can send into one existing virtual MIDI cable (loopMIDI or the same kind of tool) so Reaper or Dexed can see the port. The app does not require Hairless.

## What is implemented

The portable core, with tests that do not need the talkbox:

- Firmware protocol parser. Fixed 3-byte pitch bend and control change, partial reads, and resync. See [docs/protocol.md](docs/protocol.md).
- Router with three outputs: talkbox only, keyboard only, and both merged. Per-source channel remap that keeps 14-bit pitch bend.
- Panic and disconnect cleanup per input source: all sound off, all notes off, sustain off, pitch bend back to center.
- `MidiSession`, which locks the parser, router, and panic together. Channel force is applied before panic remembers an event. A quiet source is not a disconnect.
- `Esp32Pump`, a read thread over a `BytePort`. Tests drive it with an in-memory port. Silence, including calibration, stays connected.
- `talkbox-decode`, which prints a raw serial capture as one event per line.
- `talkbox`, a console bridge. It opens the serial port, an optional USB MIDI keyboard, and a MIDI output.
- `talkbox-ui`, the same bridge in a window: device choices, channel and port routing, panic, live stick and wheel readouts, and a saved colour theme. The first configure downloads JUCE. The core library does not link it.

`SerialPort` opens a Windows COM port or a Linux tty at 115200 8N1 and asserts DTR so the OLED can show `MIDI OK`. Keyboard bytes are ordinary MIDI short messages. On Windows the bridge writes one router port (merged, unless `--forward` says otherwise) to an existing virtual cable. On Linux it creates an ALSA client named Talkbox with ports Talkbox, Keyboard, and Merged.

`talkbox-host-tests` only tries names that are not devices. No talkbox, keyboard, or virtual cable was opened for that check. The Linux ALSA code has not been compiled on Mint yet.

Not built yet: the window, and the VST3 host.

## Layout

```
src/talkbox/     C++17 library (talkbox-core). No serial or MIDI devices.
src/host/        SerialPort and MIDI in/out for Windows and Linux
tests/           Core tests, plus host tests that do not need the board
tools/decode/    talkbox-decode
tools/bridge/    talkbox console bridge
src/ui/          talkbox-ui window. JUCE stays out of talkbox-core
docs/protocol.md Wire format from TalkboxWheelsSerial.ino
docs/architecture.md  Modes, threads, and what comes next
```

The firmware that was supplied with the project lives in `Provided Firmware Code/`. Do not reflash `TalkboxWheelsSerial.ino` as checked in: line 31 has a stray `a` and the sketch will not compile. The parser follows that file's `sendMidi()` layout. A short capture from the already-flashed board is the way to confirm the wire format.

## Build and test

Requirements: CMake 3.22 or newer, and a C++17 compiler. No third-party libraries for the core. The first configure downloads JUCE for the window.

### Linux Mint

The second `apt` line is for the window. The console tools need only the first.

```bash
sudo apt install build-essential cmake libasound2-dev
sudo apt install libgtk-3-dev libfreetype6-dev libx11-dev libxinerama-dev libxrandr-dev libxcursor-dev libxext-dev libxcomposite-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/talkbox-decode tests/data/sample_session.bin
```

### Windows

From a Visual Studio developer prompt (or after `vcvars64.bat`), with CMake on `PATH`:

```bat
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
build\Release\talkbox-decode.exe tests\data\sample_session.bin
```

A Ninja build uses `build\talkbox-decode.exe` instead of the `Release` subdirectory.

`tests/data/sample_session.bin` is a synthetic capture, not a recording from the board. The decoder should print:

```
pitchbend channel=1 value=8192
cc channel=1 number=1 value=64
pitchbend channel=1 value=16383
cc channel=1 number=1 value=0
```

and on stderr: `messages=4 dropped=0 resyncs=0 bytes=12`.

With no arguments, `talkbox-decode` reads raw bytes from stdin.

## Run

`talkbox --list` prints serial ports and MIDI devices. It does not open them.

Windows needs one virtual cable created in loopMIDI (or the same kind of tool). Reaper or Dexed then uses that cable as a MIDI input. `--forward` defaults to `merged` (keyboard plus stick and wheel). `talkbox` and `keyboard` send only that source.

```bat
talkbox --list
talkbox --serial COM5 --keyboard "USB MIDI" --out "loopMIDI Port"
```

Linux creates the output ports itself. Connect the synth to `Talkbox:Merged`.

```bash
talkbox --list
talkbox --serial /dev/ttyACM0 --keyboard "My Keyboard:My Keyboard MIDI 1"
```

Ctrl+C sends panic for each source that was playing and exits. A name that is not a device fails without writing MIDI. This path has not been tried with the talkbox or a keyboard attached.

The window is the `talkbox-ui` target, titled TalkBoxer. It remembers the theme and the last device and routing choices, and it does not connect until you click. The gear opens the colour themes. On Windows, pick the loopMIDI cable under MIDI output and leave Cable carries on Merged. On Linux the window creates the Talkbox ALSA ports when it opens.

```bat
cmake --build build --config Release --target talkbox-ui
build\talkbox-ui_artefacts\Release\talkbox-ui.exe
```

A single-config build (Ninja) still places the executable under `talkbox-ui_artefacts`. The Linux ALSA code and this window have not been compiled on Mint yet.

## Next

Add the in-process VST3 host as a second destination on that same pipeline, and put its controls in this window.
