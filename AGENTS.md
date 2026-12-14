# Agent handoff

Read this, then `docs/protocol.md` and `docs/architecture.md`. The specification is background. Where it disagrees with this file, follow this file.

The owner’s daily machine is Linux Mint. Windows must work too. They do not have the talkbox hardware right now. Tests have to pass with no device attached.

## What the app is

One program that owns the talkbox’s inputs, with two destinations on the same MIDI pipeline.

**Mode 1, build this first.** Read the ESP32 serial stream and a USB MIDI keyboard. Publish three MIDI outputs another host can play (Reaper, standalone Dexed, anything else):

- talkbox only (stick and wheel)
- keyboard only
- both merged

**Mode 2, later.** Same pipeline, plus an in-process VST3. Open the plugin editor in its own window when the plugin provides one. Send that plugin’s audio to the talkbox driver. A plugin that makes sound is still a success if it has no editor.

There is no built-in synthesizer. Do not add one.

Dexed is not a component of this app. `Provided Firmware Code/Talkbox_basic` and `Talkbox_basic_settings` are the builder’s old laptop preset (Hairless + loopMIDI + standalone Dexed). Leave them as reference. Do not parse or load them.

## Decisions that override the spec

- External MIDI output is the first product, not an optional extra. The spec’s phase order (prove Dexed hosting before a usable router) is reversed.
- The “rotary encoder / tremolo rate and depth” hardware description is wrong for this firmware. The stick’s Y axis is 14-bit pitch bend. A potentiometer is CC1 (mod wheel). The stick button only starts on-device calibration and never becomes MIDI.
- Host-side smoothing, scaling, and deadzone default to off. The firmware already filters the stick. Extra smoothing feels laggy.
- While the stick is moving, the firmware sends at most one message per 2 ms and prefers pitch bend, so CC1 can pause. Forward only what arrives. Do not invent the missing values.
- On Linux, create an ALSA sequencer port. No extra utility.
- On Windows, normal MIDI APIs cannot create a port other programs see. Mode 1 may send to one existing virtual cable (loopMIDI or equivalent). That is the one extra tool the owner will accept. Do not block mode 1 on Windows MIDI Services.
- JUCE is for the app shell (window, devices, plugins), not for the protocol. `talkbox-core` stays free of JUCE and of OS calls. Do not reimplement the parser inside the UI.
- Call `MidiSafety` with events after channel remap. Panicking one source must not silence the other.

## Firmware

`Provided Firmware Code/TalkboxWheelsSerial.ino` is the protocol source. The wire format is in `docs/protocol.md`.

Do not reflash that sketch. Line 31 has a stray `a` before the comment on `BTN_PIN`, so it does not compile. Assume the board is already flashed. Confirm with a capture through `talkbox-decode` when hardware is available. Until then, tests use synthetic packets shaped like `sendMidi()`.

## What is already done

`talkbox-core` (C++17):

- `FirmwareProtocolParser` — 3-byte pitch bend and control change, partial reads, resync, no running status
- `MidiRouter` — the three ports and per-source channel force
- `MidiSafety` — per-source held notes and panic (CC 120, CC 123, CC 64 off, pitch bend center)
- `MidiSession` — lock around those three. Remap, deliver, then `observe`. Panic uses the channel that was sent and does not go through the router again. `pushKeyboard` / `setKeyboardConnected` are what the keyboard callback will call. A quiet source is not a disconnect.
- `Esp32Pump` — read thread over a `BytePort`. `parser.reset()` on the connect transition and on disconnect. Silence stays blocked in `read()`.
- `KeyboardFeed` — driver callback enqueues; a private thread calls `pushKeyboard`. `noteDeviceGone()` panics the keyboard. Idle is not a disconnect.
- `SinglePortSink` — forwards one `OutputPort`. Windows wraps the virtual cable with this. Default port is merged.
- Short MIDI messages — pack and unpack channel voice the way WinMM does. System bytes are rejected.
- `talkbox-decode` — prints a raw capture, one event per line
- `src/host/SerialPort` — Windows COM and Linux tty, 115200 8N1, DTR asserted on open and cleared on `close()`. A read timeout is not a disconnect.
- `src/host/MidiDevices` — WinMM input and output, or one ALSA client `Talkbox` with ports Talkbox, Keyboard, and Merged. A second client `Talkbox In` subscribes to the chosen keyboard. Not part of `talkbox-core`.
- `talkbox` — `tools/bridge`. Console process that opens serial, optional keyboard, and MIDI out. Ctrl+C panics.
- `InstrumentQueue` — bounded queue for the in-process instrument. Controllers are dropped before note-offs when it is full. Panic is marked critical.
- `talkbox-ui` — JUCE window over that same session. Live, Devices, Routing, and Instrument are tabs; the icon on a tab opens that panel in its own window. Device choices, channel and port routing, panic, live stick and wheel values, a saved colour theme, one VST3, and a system audio output. The gear opens settings: theme, which tab opens next time, and shortcuts. Shortcuts start unset and are saved with the other settings. A plugin editor opens in its own window. A plugin with no editor shows its parameters in that same kind of window when it has any. Closing the editor window leaves the instrument playing. Panic stays on the main window. The plugin hears the merged stream after channel force, including when that port is unpublished. It does not connect devices, open audio, or load a plugin on launch. JUCE is not linked into `talkbox-core`. The first configure fetches JUCE. Windows audio is WASAPI shared. Linux audio is ALSA, which is how PipeWire is reached. ASIO and JACK are not required.

`tests/data/sample_session.bin` is synthetic, not a recording. `talkbox-tests` does not open a device. `talkbox-host-tests` opens names that are not devices. The suite was compiled and passed with MSVC on Windows. The ALSA code has not been compiled on Linux Mint yet. First thing on Mint: install `libasound2-dev`, the README build, then `ctest`. Do not claim the talkbox or a keyboard was tested.

## What to build next

Mode 2 is in the window: scan and load one VST3, feed it the merged stream, play its audio to a chosen output, and open the editor in its own window when the plugin provides one. A missing editor still leaves the plugin playing.

Not checked yet: a real VST3 on this machine, the talkbox speaker, and a Linux Mint build. First thing on Mint: install `libasound2-dev` and the GUI packages in the README, then the README build and `ctest`. Do not claim the talkbox, a keyboard, or a plugin was heard.

## Build

Linux Mint and Windows commands are in `README.md`. CMake 3.22+, C++17, no third-party libraries for the core. The window fetches JUCE.

A tag matching `v*.*.*` runs `.github/workflows/release.yml`. That builds Ubuntu 22.04 and Windows, runs the tests, and attaches the archives to a GitHub Release. The Linux archive is the Mint build. Until that workflow or a Mint machine has compiled the ALSA code, it is still unchecked.
