# Custom Talkbox Control & VST3 Host

## Software Requirements and Implementation Specification

**Document status:** Development-ready specification\
**Primary platform:** Linux Mint\
**Secondary platform:** Windows 11\
**Primary implementation language:** C++\
**Application framework:** JUCE\
**Initial plugin target:** Dexed (VST3, where an appropriate native
build is available)

------------------------------------------------------------------------

## 1. Executive Summary

### 1.1 Project overview

This project is a cross-platform desktop application for operating a
custom-built hardware talkbox. The hardware, designed and assembled by
an electrical-engineering roommate, combines:

-   An ESP32-C3 microcontroller.
-   A 0.42-inch OLED display.
-   A joystick used for expressive pitch control.
-   A rotary encoder used for tremolo/modulation control.
-   A custom acoustic driver and tubing assembly.

The software will connect to the ESP32 over USB serial, translate its
control messages into MIDI events, accept input from a separate USB MIDI
keyboard, process and route the combined MIDI data, host third-party
VST3 instruments, and send the resulting audio to the selected output
device.

The intended result is a single, self-contained talkbox workstation that
replaces the current collection of bridge, routing, and synthesizer
applications.

### 1.2 Existing software workflow

The current setup uses four separate components:

1.  **ESP32 firmware (`TalkboxWheelsSerial.ino`)**\
    Runs on the ESP32-C3 and sends MIDI-formatted data over USB serial.
    The current Windows setup uses `COM8` and a configured baud rate of
    approximately `115200`.

2.  **Hairless MIDI\<-\>Serial Bridge**\
    Reads the ESP32 serial stream and translates it into MIDI messages.

3.  **loopMIDI**\
    Creates a virtual MIDI port so other applications can receive the
    translated controller messages.

4.  **Dexed**\
    A standalone FM synthesizer that receives MIDI from both the
    physical keyboard and the virtual MIDI port, generates audio, and
    routes it to the talkbox audio hardware.

This workflow functions, but it requires multiple applications and
manual configuration. It also relies on legacy software and a
Windows-specific virtual MIDI utility.

### 1.3 Problem statement

The existing workflow has several limitations:

-   **Setup overhead:** Multiple applications must be launched and
    configured before playing.
-   **Platform lock-in:** The current virtual MIDI routing utility is
    Windows-specific, while the serial bridge is legacy software with
    compatibility concerns.
-   **Fragmented configuration:** Hardware connection, MIDI routing,
    expressive control scaling, and synthesizer configuration are
    managed separately.
-   **Limited observability:** There is no unified view of serial
    connection health, incoming controls, MIDI events, and audio output.
-   **Limited portability:** Reproducing the same workflow on Linux Mint
    requires replacing or reconfiguring multiple components.

### 1.4 Project objective

Create one cross-platform C++/JUCE application that:

-   Connects directly to the ESP32 serial interface.
-   Accepts simultaneous input from the ESP32 and external MIDI devices.
-   Parses, conditions, merges, and routes MIDI messages internally.
-   Hosts third-party VST3 instruments.
-   Provides audio-device and buffer configuration.
-   Displays the hosted plugin's native editor when supported.
-   Saves and restores application and plugin state.
-   Runs on Linux Mint and Windows without requiring the legacy
    Hairless/loopMIDI workflow.

------------------------------------------------------------------------

## 2. Goals and Non-Goals

### 2.1 Primary goals

1.  **Consolidate the workflow.** Replace the serial bridge, MIDI
    routing utility, and standalone synthesizer workflow with one
    application.
2.  **Support Linux and Windows.** Maintain one primary codebase and
    provide native platform integrations where necessary.
3.  **Preserve third-party instruments.** Host compatible VST3
    instruments rather than implementing a custom synthesizer.
4.  **Provide responsive controls.** Keep the path from physical control
    movement to audio response predictable and low-latency.
5.  **Make the system observable.** Provide useful connection status,
    controller telemetry, MIDI monitoring, and audio status.
6.  **Persist sessions.** Restore device selections, routing, control
    mappings, plugin selection, and plugin state.
7.  **Remain modular.** Keep serial input, MIDI processing, plugin
    hosting, audio output, and UI responsibilities separated.

### 2.2 Non-goals for the initial release

-   Building a custom FM, subtractive, or other synthesizer.
-   Implementing a multitrack DAW timeline or audio
    recording/arrangement system.
-   Replacing or redesigning the ESP32 firmware as part of the initial
    release.
-   Supporting every plugin format. VST3 is the primary plugin format;
    LV2 may be considered later for Linux.
-   Guaranteeing compatibility with every third-party plugin or every
    plugin editor implementation.
-   Requiring a system-wide virtual MIDI port for the application's own
    internal routing.

------------------------------------------------------------------------

## 3. Users, Devices, and Operating Environment

### 3.1 Hardware

The initial target setup consists of:

  -----------------------------------------------------------------------
  Device                              Purpose
  ----------------------------------- -----------------------------------
  ESP32-C3 talkbox controller         Joystick and rotary encoder input;
                                      serial MIDI/control stream

  USB MIDI keyboard (e.g. Nektar      Note input
  Impact GX Mini)                     

  Computer                            Runs the unified application

  Audio interface or sound card       Audio output

  Talkbox amplifier and driver        Produces the acoustic talkbox
                                      signal

  OLED display                        Hardware-side status display
  -----------------------------------------------------------------------

The exact audio interface, amplifier, and output-channel configuration
must be documented during implementation.

### 3.2 Operating systems

**Primary:** Linux Mint, using native Linux builds of the application
and plugins.

**Secondary:** Windows 11, using native Windows builds of the
application and plugins.

The application must not depend on Wine to run Windows plugins on Linux.
A plugin must have a compatible native build for the operating system on
which it is hosted.

### 3.3 Development and runtime assumptions

-   C++ application built with JUCE.
-   64-bit desktop operating systems.
-   USB serial access to the ESP32.
-   USB MIDI input support.
-   VST3 plugin hosting.
-   Audio output through a supported system audio backend.

Exact minimum OS versions, JUCE version, compiler versions, and
packaging targets must be selected and recorded at project setup.

------------------------------------------------------------------------

## 4. High-Level Architecture

The application should be divided into independent modules with explicit
interfaces.

``` text
                    HARDWARE INPUTS
             +---------------------------+
             |                           |
       ESP32-C3 serial              USB MIDI keyboard
             |                           |
             v                           v
       Serial reader                MIDI input manager
             |                           |
       Serial protocol parser             |
             |                           |
             +-------------+-------------+
                           |
                           v
                  MIDI event pipeline
                           |
             +-------------+-------------+
             |                           |
       Source/channel                Control conditioning
       configuration                 and mapping
             |                           |
             +-------------+-------------+
                           |
                           v
                   Internal MIDI bus
                           |
                           v
                    VST3 plugin host
                           |
                           v
                    Audio processing
                           |
                           v
                    Audio device output
                           |
                           v
                 Talkbox amplifier/driver
```

The UI observes and configures these modules but must not perform
blocking work on the audio thread.

### 4.1 Core modules

1.  **Serial Device Manager**
    -   Enumerates serial devices.
    -   Opens and closes the ESP32 connection.
    -   Manages reconnect behavior.
    -   Reports connection state.
2.  **Serial Protocol Parser**
    -   Converts the firmware's byte stream into structured messages.
    -   Handles partial messages, malformed data, and stream recovery.
    -   Emits parsed MIDI/control events to the MIDI pipeline.
3.  **MIDI Input Manager**
    -   Enumerates and opens external MIDI input devices.
    -   Receives keyboard messages.
    -   Tracks source identity and connection state.
4.  **MIDI Processing Engine**
    -   Merges or separates input sources.
    -   Applies channel assignment and filtering.
    -   Conditions pitch bend and modulation controls.
    -   Tracks note/controller state for safe cleanup.
5.  **Plugin Host**
    -   Scans and loads compatible VST3 instruments.
    -   Delivers MIDI events to the active plugin.
    -   Retrieves generated audio.
    -   Manages plugin lifecycle and state.
6.  **Audio Device Manager**
    -   Enumerates audio devices and output channels.
    -   Configures sample rate and buffer size.
    -   Reports device and processing errors.
7.  **Application UI and Session Manager**
    -   Displays device and controller telemetry.
    -   Exposes routing and control settings.
    -   Hosts the plugin editor when supported.
    -   Saves and restores application state.

------------------------------------------------------------------------

## 5. Functional Requirements

### 5.1 Serial device management

The application must:

-   Enumerate available serial devices.
-   Display recognizable device names and port identifiers.
-   Support Windows COM ports and Linux `/dev/ttyACM*` and
    `/dev/ttyUSB*` devices, without assuming those are the only possible
    device names.
-   Allow the user to select, connect, and disconnect a device.
-   Use the baud rate and serial settings required by the firmware.
-   Detect disconnection and report it clearly.
-   Support configurable automatic reconnection.
-   Avoid repeatedly opening a port that is already in use.
-   Provide actionable error messages for missing permissions,
    unavailable devices, and port-lock conflicts.

The initial expected baud rate is `115200`, subject to verification
against the actual firmware.

On Linux, if the user lacks permission to access the serial device, the
application should explain the likely permission issue and provide
appropriate guidance, such as checking `dialout` group membership. It
must not silently attempt privileged operations.

### 5.2 Firmware protocol compatibility

The initial release must work with the existing
`TalkboxWheelsSerial.ino` firmware without requiring firmware changes.

**The firmware source file and/or a complete serial protocol document
must be supplied to the implementation agent before the parser is
finalized.** The application must not guess the protocol from the
expected control behavior.

The protocol contract must document:

-   Baud rate and serial configuration.
-   Message framing and message boundaries.
-   Whether messages are raw MIDI bytes or a custom serial
    representation.
-   MIDI status bytes and supported message types.
-   Pitch-bend encoding and byte order.
-   Control Change numbers used by the joystick and encoder.
-   Any custom messages, headers, delimiters, or checksums.
-   Whether the firmware sends periodic state updates or only changes.
-   Startup, reset, and reconnection behavior.
-   Expected message rates and maximum message sizes.

The parser must:

-   Handle messages split across serial reads.
-   Handle multiple messages arriving in one read.
-   Reject or recover from malformed and incomplete data.
-   Avoid interpreting arbitrary bytes as valid events.
-   Avoid blocking the UI or audio callback.
-   Expose useful parser and connection diagnostics.

If the firmware sends standard MIDI byte streams, the parser must
correctly handle MIDI message lengths and any applicable running-status
behavior. If it sends a custom format, the parser must implement the
documented framing rules.

### 5.3 External MIDI input

The application must:

-   Enumerate available MIDI input devices.
-   Allow the user to select and enable one or more devices.
-   Receive note, controller, pitch-bend, and other supported MIDI
    events.
-   Preserve the source identity of incoming events.
-   Handle device disconnection and reconnection.
-   Avoid stuck notes when an input device disappears.

The initial use case requires simultaneous input from the ESP32 and one
USB MIDI keyboard. The architecture should not unnecessarily prevent
additional MIDI inputs later.

### 5.4 MIDI routing and source management

The application must provide two routing modes.

**Merged mode** - Combine ESP32 and keyboard events into the internal
MIDI bus. - Allow configurable channel assignment for each source. -
Preserve event ordering where required. - Allow the user to filter or
remap supported message types.

**Independent mode** - Preserve source separation. - Allow
source-specific routing to supported plugin inputs or internal
destinations. - Avoid merging sources unless explicitly configured.

Internal MIDI routing must work without creating a system-wide virtual
MIDI port.

#### External virtual MIDI output

External MIDI output is an optional compatibility feature for routing
the ESP32-derived MIDI stream into other applications, such as
standalone Dexed.

Platform-specific considerations:

-   **Linux:** Support an externally visible MIDI output through the
    appropriate ALSA sequencer infrastructure where available.
-   **Windows:** Use a supported virtual MIDI endpoint mechanism, such
    as compatible Windows MIDI Services functionality or an established
    virtual MIDI driver integration.
-   Keep the internal MIDI pipeline independent of the external endpoint
    implementation.
-   If external virtual MIDI output is unavailable, the application's
    integrated plugin host must continue to work normally.
-   Clearly report when the external endpoint cannot be created or
    opened.

Do not make the Windows implementation depend on an assumed ability to
create a virtual MIDI port through ordinary MIDI input/output APIs.
Verify the selected Windows MIDI endpoint technology, supported OS
versions, deployment requirements, and JUCE integration during Phase 1.

### 5.5 MIDI control conditioning

The application must provide configurable processing for expressive
controller messages.

At minimum:

-   Clamp minimum and maximum values.
-   Invert an axis or controller.
-   Scale controller ranges.
-   Apply configurable smoothing.
-   Configure pitch-bend response.
-   Configure modulation/tremolo mappings.
-   Enable or bypass processing per control.

The interface should make it clear which physical control maps to which
MIDI message.

#### Pitch bend

-   Preserve the full 14-bit MIDI pitch-bend value.
-   Correctly interpret the MIDI center value.
-   Allow configurable minimum, center, and maximum response behavior
    where appropriate.
-   Make the expected synthesizer pitch-bend range clear to the user.
-   Avoid unintentionally reducing pitch-bend resolution to 7-bit
    values.

The synthesizer's own pitch-bend range must be considered. Software-side
scaling alone cannot guarantee a particular musical bend range if the
hosted instrument is configured differently.

#### Tremolo/modulation

The exact mapping must be based on the existing firmware protocol.

The implementation must distinguish between: - A controller value
representing modulation depth. - A controller value representing
modulation rate. - Any separate enable, mode, or other modulation
controls.

Do not assume the encoder sends both rate and depth unless the firmware
confirms that behavior.

The user should be able to configure the supported mapping without
modifying the firmware.

### 5.6 MIDI safety and note-state management

Provide a global **MIDI Panic** control.

The panic operation should, as appropriate for the active channels and
destinations:

-   Send All Sound Off (CC120).
-   Send All Notes Off (CC123).
-   Disable sustain (CC64 off).
-   Reset pitch bend to center.
-   Clear internally tracked held-note state.
-   Clear or invalidate stale queued events that could reintroduce
    unwanted notes.

The application must also handle cleanup when:

-   The ESP32 disconnects.
-   A keyboard disconnects while notes are held.
-   The plugin is unloaded or replaced.
-   The audio device changes or becomes unavailable.
-   The application is shutting down.

Cleanup must not depend solely on the user pressing the panic button.

### 5.7 MIDI monitoring and telemetry

Provide a compact live monitoring area showing:

-   ESP32 connection status.
-   Selected serial device and configured baud rate.
-   External MIDI device connection status.
-   Joystick state or mapped pitch-bend value.
-   Rotary encoder/modulation state.
-   Recent MIDI events, including message type, channel, and value.
-   Parser or device errors when applicable.

Telemetry updates must not run on the audio callback. UI refresh rates
should be bounded so that high-rate controller traffic does not overload
the interface.

### 5.8 VST3 plugin hosting

The application must host third-party VST3 instrument plugins.

Required capabilities:

-   Scan user-configured plugin directories.
-   Discover and list compatible VST3 plugins.
-   Load and unload an instrument.
-   Display plugin identity and load status.
-   Deliver MIDI events to the loaded plugin.
-   Receive the plugin's audio output.
-   Handle plugin load failures and incompatible plugins gracefully.
-   Avoid blocking the audio callback during plugin scanning, loading,
    or unloading.

VST3 is the required initial plugin format. LV2 support on Linux may be
considered after the initial release and must not delay VST3
functionality.

The application must support native plugins for the current operating
system. A Windows VST3 binary is not assumed to work natively on Linux.

#### Reference plugin

Use **Dexed** as the primary compatibility test instrument, provided a
suitable native VST3 build is available for each target platform.

The host should not be designed exclusively around Dexed. It must use
JUCE's general plugin-hosting abstractions so other compatible
instruments can be loaded.

### 5.9 Plugin editor hosting

The application should display the loaded plugin's native graphical
editor within the main application window.

Requirements:

-   Use JUCE's plugin editor facilities.
-   Create and destroy editor instances safely with the plugin
    lifecycle.
-   Handle editor resizing and window constraints.
-   Handle plugins that do not provide a usable custom editor.
-   Provide a fallback state or generic plugin information view when an
    editor cannot be displayed.
-   Test native editor behavior separately on Linux and Windows.

**Compatibility qualification:** Native plugin editor embedding cannot
be guaranteed to work perfectly with every third-party plugin. The
initial release must target and verify Dexed, then document any
plugin-specific limitations discovered during testing.

The application must distinguish between: 1. Successful plugin loading
and audio processing. 2. Successful creation and display of the plugin's
custom editor.

A plugin may be usable for audio processing even if its editor cannot be
embedded.

### 5.10 Audio engine and device management

Provide audio configuration for:

-   Audio backend/device selection.
-   Output channel selection.
-   Sample rate.
-   Buffer size.
-   Audio status and error reporting.

Initial target sample rates:

-   44.1 kHz.
-   48 kHz.

Initial buffer-size targets:

-   64 samples.
-   128 samples.
-   256 samples.

These are configuration targets, not guarantees that every
device/backend supports every combination.

Platform support:

**Linux** - Prioritize PipeWire with JACK-compatible operation for
low-latency use. - Support ALSA as a fallback where practical. - Avoid
implementing redundant independent audio paths when a supported
PipeWire/JACK configuration provides the required functionality.

**Windows** - Support WASAPI shared mode. - Support WASAPI exclusive
mode where appropriate. - Support ASIO when a suitable driver is
installed.

The application must report unsupported sample rates, unavailable
devices, and failed device initialization clearly.

#### Talkbox output routing

The application must allow selection of the output channel or channels
feeding the talkbox amplifier.

The initial setup must establish whether the talkbox expects mono or
stereo input and document the intended channel mapping.

Do not assume that the system's default audio output is the correct
talkbox output.

The application should provide a safe startup behavior, such as muted
output until the audio device and plugin are initialized, to avoid
unexpected loud audio when connecting or switching devices.

### 5.11 Real-time performance requirements

Audio rendering and plugin processing must execute through JUCE's audio
processing infrastructure.

The audio callback must not perform:

-   Heap allocations.
-   Blocking mutex acquisition.
-   Serial port reads or writes.
-   Disk access.
-   Plugin scanning or loading.
-   UI operations or direct UI updates.
-   Unbounded work or waits.

Communication between the serial reader, MIDI input handlers, UI, and
audio processing must use suitable real-time-safe mechanisms, such as
bounded lock-free FIFOs, preallocated event buffers, and atomics.

The implementation must:

-   Bound queue capacity and define overflow behavior.
-   Avoid unbounded event accumulation.
-   Avoid blocking the audio thread when queues are full.
-   Preserve MIDI note-on/note-off safety as far as practical under
    overload.
-   Avoid applying stale controller events after reconnection.
-   Keep plugin lifecycle operations outside the audio callback.
-   Ensure audio buffers and event storage are prepared before real-time
    processing begins.

#### MIDI event timing

MIDI events should retain timing information wherever the framework and
source permit it.

-   Deliver events at the appropriate position within the audio
    processing block when sample-offset timing is available.
-   Avoid unnecessary buffering between serial input and plugin
    processing.
-   Define predictable behavior for bursts of controller events.
-   Preserve note event ordering.
-   Measure actual input-to-audio response rather than assuming a small
    audio buffer guarantees low latency.

#### Latency target and measurement

The initial performance objective is responsive, playable operation with
no perceptible control lag during ordinary use.

Before final acceptance, establish a repeatable measurement method
for: - Keyboard MIDI input to audio output. - ESP32 physical control
movement to audio response. - Audio round-trip latency where the
available hardware permits it.

Record the hardware, audio backend, sample rate, buffer size, and
measured results. Set a numeric acceptance threshold after a baseline
measurement on the target hardware rather than claiming an unsupported
universal latency value.

### 5.12 Session and preset persistence

Save and restore:

-   Selected serial device and serial settings.
-   Auto-reconnect preference.
-   Selected MIDI input devices.
-   Source routing and channel assignments.
-   Control conditioning and mapping settings.
-   Selected audio device and output channels.
-   Sample rate and buffer size where supported.
-   Loaded plugin identity and plugin path.
-   Plugin's native serialized state.
-   Application UI preferences.

Plugin state must be stored and restored using the plugin-host
framework's supported state serialization mechanisms.

The application must handle missing devices and missing plugins
gracefully when restoring a session. It must not fail to launch merely
because a previously selected device or plugin is unavailable.

A missing plugin should produce an actionable warning and allow the user
to continue with the rest of the session.

------------------------------------------------------------------------

## 6. Technical Architecture and Implementation Constraints

### 6.1 Primary technology stack

  -----------------------------------------------------------------------
  Area                                Technology
  ----------------------------------- -----------------------------------
  Language                            C++

  Desktop/audio framework             JUCE

  Plugin format                       VST3

  Serial communication                Cross-platform C++ serial library
                                      or platform-specific wrapper

  Linux audio                         PipeWire/JACK-compatible operation;
                                      ALSA fallback

  Windows audio                       WASAPI and ASIO

  Linux MIDI                          JUCE MIDI support and ALSA
                                      infrastructure

  Windows MIDI                        JUCE MIDI support plus verified
                                      virtual endpoint integration if
                                      required

  Build system                        JUCE-supported CMake workflow

  UI                                  JUCE components
  -----------------------------------------------------------------------

The serial library should be selected based on current maintenance,
licensing, platform support, and compatibility with the required serial
behavior. A small custom platform wrapper using Linux `termios` and
Windows serial APIs is also acceptable if it is well isolated and
tested.

### 6.2 Why JUCE

JUCE is the recommended framework because it provides:

-   Cross-platform desktop UI functionality.
-   Audio device management.
-   MIDI input/output abstractions.
-   Plugin hosting infrastructure.
-   VST3 support.
-   Plugin editor abstractions.
-   Application and state-management utilities.

Using JUCE from the beginning avoids building a temporary application in
one language and rewriting its core functionality for the integrated
host later.

### 6.3 Suggested module boundaries

Keep the following components logically independent:

``` text
Application
├── UI
│   ├── MainWindow
│   ├── HardwarePanel
│   ├── MidiMonitor
│   ├── RoutingPanel
│   ├── AudioSettingsPanel
│   └── PluginEditorPanel
│
├── Hardware
│   ├── SerialDeviceManager
│   ├── SerialReader
│   └── FirmwareProtocolParser
│
├── MIDI
│   ├── MidiInputManager
│   ├── MidiEventRouter
│   ├── MidiSourceState
│   ├── ControlConditioner
│   ├── MidiSafetyManager
│   └── ExternalMidiOutput
│
├── Audio
│   ├── AudioDeviceManager
│   ├── PluginHost
│   ├── PluginStateManager
│   └── AudioRouting
│
└── Session
    ├── SessionState
    ├── SessionSerializer
    └── DeviceRestoreManager
```

These are suggested responsibilities, not a requirement to create one
source file per class. Keep interfaces clear without overengineering the
project.

### 6.4 Threading model

At minimum, separate:

-   **UI/message thread:** Window management, user interaction,
    telemetry display, and configuration.
-   **Serial reader thread:** Blocking serial reads, byte-stream
    parsing, and event submission.
-   **MIDI input handling:** Receive external MIDI events and submit
    them to the routing pipeline.
-   **Audio callback thread:** Plugin processing and audio rendering.

Use appropriate synchronization between threads. Do not share mutable
objects across threads without a defined ownership and synchronization
strategy.

The audio callback must remain real-time safe. A lock-free data
structure is not automatically sufficient if its operations can
allocate, retry without bound, or cause unbounded work. Prefer
preallocated bounded structures with documented overflow behavior.

### 6.5 Error handling and diagnostics

Errors must be visible and actionable.

Examples include:

-   Serial device unavailable.
-   Serial device permission denied.
-   Serial device already open elsewhere.
-   Invalid or malformed firmware message.
-   MIDI input device disconnected.
-   Virtual MIDI endpoint unavailable.
-   Plugin scan failure.
-   Plugin load failure.
-   Plugin editor creation failure.
-   Audio device unavailable.
-   Unsupported sample rate or buffer size.
-   Audio processing overload.

The application should maintain useful diagnostic logs without writing
to disk from the audio callback.

------------------------------------------------------------------------

## 7. Development Roadmap

Development must use one C++/JUCE codebase from the beginning. Each
phase should produce a usable, testable application and should build on
the previous phase rather than replacing it.

### Phase 0: Technical discovery and compatibility proof

Before substantial implementation:

1.  Obtain and inspect `TalkboxWheelsSerial.ino`.
2.  Document the exact serial protocol.
3.  Confirm the ESP32 serial settings and message rates.
4.  Confirm the available native Dexed VST3 builds for Linux and
    Windows.
5.  Create a minimal JUCE project that builds on both platforms.
6.  Prove that the project can load Dexed, receive MIDI, and produce
    audio.
7.  Test plugin editor creation on both platforms.
8.  Verify the proposed Linux and Windows audio backends.
9.  Verify the selected Windows external virtual MIDI endpoint approach
    if Phase 1 external routing is required.

**Deliverable:** A short technical validation report, a working JUCE
project skeleton, and a documented firmware protocol.

**Exit criteria:** No unresolved architectural blocker prevents
proceeding with the chosen framework and target plugin. Any
platform-specific limitations are documented.

### Phase 1: Hardware and MIDI router (MVP)

Implement:

-   Cross-platform JUCE application shell.
-   Serial device enumeration and connection.
-   Background serial reader.
-   Firmware protocol parser.
-   Live serial telemetry.
-   External MIDI keyboard input.
-   Internal MIDI event pipeline.
-   Merged and independent routing modes.
-   Configurable channel assignment.
-   Basic pitch-bend and controller conditioning.
-   MIDI event monitor.
-   MIDI Panic and disconnect cleanup.
-   Optional external virtual MIDI output where supported.

**Deliverable:** A reliable standalone hardware/MIDI application that
replaces the Hairless serial bridge and, where external output is
implemented, the loopMIDI routing step.

**Acceptance criteria:**

1.  The ESP32 connects and disconnects without requiring an application
    restart.
2.  The application correctly parses the documented firmware messages.
3.  The keyboard and ESP32 can operate simultaneously.
4.  Incoming MIDI events are correctly identified and routed.
5.  Pitch bend retains its 14-bit resolution.
6.  Configured controller transformations produce the expected values.
7.  Disconnecting an input does not leave notes stuck.
8.  MIDI Panic silences active notes and resets relevant controllers.
9.  High-rate serial/controller traffic does not freeze the UI.
10. The application builds and runs on both target operating systems.

### Phase 2: Integrated audio engine and headless VST3 host

Implement:

-   Audio device enumeration and configuration.
-   Sample-rate and buffer-size selection.
-   Output-channel selection.
-   VST3 plugin scanning.
-   Plugin loading and unloading.
-   MIDI delivery to the hosted plugin.
-   Plugin audio rendering.
-   Audio output to the selected talkbox channel.
-   Plugin state save/restore.
-   Graceful handling of audio-device and plugin failures.

Initially, plugin processing must work without requiring the plugin's
custom editor to be visible.

**Deliverable:** A complete hardware-to-audio path inside one
executable.

**Acceptance criteria:**

1.  The ESP32 and keyboard can control Dexed simultaneously.
2.  Dexed generates audio through the application's audio engine.
3.  Audio reaches the intended talkbox output channel.
4.  The application can change supported audio settings.
5.  Plugin loading and unloading do not occur on the audio callback.
6.  Device changes and plugin failures produce understandable errors.
7.  The application remains responsive during ordinary operation.
8.  No external serial-to-MIDI bridge or virtual MIDI port is required
    for the integrated workflow.

### Phase 3: Full workstation UI and embedded plugin editor

Implement:

-   Embedded native plugin editor.
-   Hardware connection and telemetry panel.
-   MIDI routing and channel configuration UI.
-   Pitch-bend and modulation controls.
-   MIDI Panic control.
-   Audio configuration panel.
-   Session save/load interface.
-   Plugin selection and status display.
-   Connection recovery and polished error handling.
-   Application packaging for Linux and Windows.

**Deliverable:** A polished, standalone talkbox workstation.

**Acceptance criteria:**

1.  The user can operate the complete system from one application.
2.  Dexed's native editor is displayed successfully on both target
    platforms, subject to verified plugin compatibility.
3.  Hardware, MIDI, and audio status are visible.
4.  Configuration can be saved and restored.
5.  Missing devices or plugins do not prevent application startup.
6.  The application can recover from ordinary device
    disconnect/reconnect scenarios.
7.  The application is packaged with clear installation and usage
    instructions.

------------------------------------------------------------------------

## 8. Testing Strategy

Testing should be continuous rather than postponed until the final
phase.

### 8.1 Protocol/parser tests

-   Valid messages.
-   Partial messages split across reads.
-   Multiple messages in one read.
-   Invalid status/data bytes where applicable.
-   Malformed custom frames, if applicable.
-   Unexpected disconnect during a message.
-   Reconnection and stream resynchronization.
-   High-rate input and queue overflow behavior.

Use recorded firmware serial captures where possible so parser tests can
run without physical hardware.

### 8.2 MIDI tests

-   Note-on and note-off.
-   Velocity handling.
-   14-bit pitch bend and center value.
-   Control Change mapping.
-   Channel remapping.
-   Simultaneous keyboard and ESP32 input.
-   Merged and independent routing.
-   MIDI Panic.
-   Disconnect while notes are held.
-   Queue overload and recovery.

### 8.3 Plugin/audio tests

-   Plugin discovery.
-   Successful and unsuccessful plugin loading.
-   MIDI-to-plugin operation.
-   Audio output.
-   Plugin state save/restore.
-   Editor creation, resizing, closing, and reopening.
-   Audio device changes.
-   Supported and unsupported sample-rate/buffer combinations.
-   Sustained operation without audio dropouts under ordinary use.

### 8.4 Cross-platform tests

Maintain separate test runs for:

-   Linux Mint with the selected PipeWire/JACK-compatible configuration.
-   Linux Mint with ALSA fallback where supported.
-   Windows with WASAPI.
-   Windows with ASIO when a suitable driver is available.

Record platform-specific differences rather than assuming identical
backend behavior.

### 8.5 Manual hardware acceptance test

The final acceptance test should use the actual talkbox hardware:

1.  Connect the ESP32 and MIDI keyboard.
2.  Connect the intended audio output and talkbox amplifier.
3.  Launch the application.
4.  Load Dexed and restore a known working patch.
5.  Play notes from the keyboard.
6.  Move the joystick while notes are playing.
7.  Operate the rotary encoder.
8.  Confirm that pitch and modulation behavior match the configured
    mappings.
9.  Disconnect and reconnect the ESP32.
10. Disconnect the keyboard while notes are held.
11. Test MIDI Panic.
12. Save and restore the session.
13. Repeat on both operating systems.

------------------------------------------------------------------------

## 9. Project Inputs and Open Questions

The following items must be resolved or supplied during Phase 0. They
are intentionally not guessed in this specification.

### 9.1 Required files

-   [ ] `TalkboxWheelsSerial.ino` --- actual ESP32 firmware.
-   [ ] Any supporting firmware headers or libraries that define the
    serial protocol.
-   [ ] A serial log/capture from a normal operating session, if
    available.
-   [ ] Dexed plugin build/version information for Linux and Windows, if
    already selected.

### 9.2 Hardware and behavior questions

-   What exact serial protocol does the firmware transmit?
-   Which MIDI channels are currently used?
-   Which CC numbers represent the joystick and rotary encoder?
-   Does the encoder control modulation rate, depth, or another
    parameter?
-   Does the joystick transmit pitch bend on one axis or multiple axes?
-   What is the expected pitch-bend range in the synthesizer?
-   Is the talkbox audio input mono or stereo?
-   Which physical audio interface/output channel feeds the talkbox
    amplifier?
-   Is a particular audio interface expected to be used on both
    platforms?

### 9.3 Platform questions

-   Which Linux Mint release and JUCE version will be the initial
    development baseline?
-   Which Windows 11 versions must be supported?
-   Is external virtual MIDI output still required after the integrated
    VST3 host is complete, or is it primarily a Phase 1 compatibility
    feature?
-   If required on Windows, which virtual MIDI endpoint technology will
    be used and what are its deployment requirements?

### 9.4 Performance questions

-   What is the baseline input-to-audio latency on the current hardware?
-   What is the lowest stable audio buffer size on each platform?
-   What measurable latency target should be used for final acceptance?

------------------------------------------------------------------------

## 10. Implementation Guidelines for the Programming Agent

The implementation agent should follow these principles:

1.  **Inspect before assuming.** Read the actual firmware and establish
    the serial protocol before writing the final parser.
2.  **Use C++ and JUCE from the start.** Do not create a disposable
    Python or Rust MVP that must later be rewritten.
3.  **Build incrementally.** Each phase must compile and have testable
    acceptance criteria.
4.  **Keep modules separated.** Serial communication, MIDI routing,
    audio processing, plugin hosting, and UI should have clear
    responsibilities.
5.  **Protect the audio thread.** Never perform blocking I/O,
    allocation, disk access, plugin lifecycle work, or UI operations in
    the audio callback.
6.  **Prefer explicit behavior.** Document queue limits, overflow
    handling, reconnect behavior, note cleanup, and error states.
7.  **Test both platforms.** Do not assume Linux success implies Windows
    success or vice versa.
8.  **Use Dexed as the reference plugin.** Validate the actual target
    plugin early, but avoid hardcoding the host around one instrument.
9.  **Do not overbuild.** Implement only the functionality required for
    the current phase while preserving the planned architecture.
10. **Document decisions.** Record framework versions, build
    instructions, platform limitations, protocol details, and test
    results.
11. **Respect licensing.** Verify JUCE licensing requirements for the
    intended distribution model and comply with the VST3 SDK and
    third-party plugin licenses.
12. **Never claim unsupported compatibility.** Clearly distinguish
    tested functionality from theoretical support.

### Definition of done

The initial project is complete when the user can:

-   Launch one application on Linux Mint or Windows.
-   Connect the ESP32 talkbox controller.
-   Connect and use a USB MIDI keyboard.
-   Play a hosted native VST3 instrument.
-   Control expressive pitch and modulation from the talkbox hardware.
-   Hear the result through the intended talkbox audio output.
-   View the plugin's native editor where supported.
-   Save and restore a working session.
-   Recover safely from ordinary device disconnections.

The integrated workflow must not require Hairless MIDI, loopMIDI, or a
separate standalone synthesizer application.

------------------------------------------------------------------------

## 11. Final Project Vision

The goal is not to create a general-purpose DAW. It is to create a
focused, reliable instrument workstation built around the custom talkbox
hardware.

The application should feel like a single instrument: connect the
hardware, select a sound, configure the controls, and play.

The architecture should be robust enough to support additional MIDI
controllers and instruments in the future, without allowing those
possibilities to complicate the initial implementation.
