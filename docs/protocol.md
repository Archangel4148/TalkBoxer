# Serial protocol

Source: `Provided Firmware Code/TalkboxWheelsSerial.ino`.

The sketch's own comment is the contract: every byte on the port is MIDI. It never prints logs. The parser in `FirmwareProtocolParser` implements this document. It does not time messages, smooth them, or invent running status.

## Port

- USB CDC on an ESP32-C3. Arduino setting: USB CDC On Boot enabled.
- `Serial.begin(115200)`. The CDC device ignores the baud rate. Open the port at 115200 anyway so the setting matches the bridge the board was built for.
- `Serial.setTxTimeoutMs(0)`. A host that is not reading does not stall the firmware.
- `(bool)Serial` follows DTR. It only changes the LED and the OLED (`WAITING` versus `MIDI OK`). Bytes are written either way. The host should still assert DTR when it opens the port so the hardware display matches.
- Linux device nodes are typically `/dev/ttyACM*`. Windows shows a COM port. Those are the common names, not the only ones.
- Holding the joystick button for 4 seconds runs calibration on the board. That routine blocks for about 14 seconds and sends nothing. A gap of that length is not a disconnect.

The checked-in sketch has a stray `a` on the `BTN_PIN` line and will not compile. Treat a capture from the flashed board as the confirmation that this document still matches the chip. Do not reflash this file until that character is removed.

## Messages

`sendMidi()` writes exactly three bytes:

```text
status | MIDI_CH, data1, data2
```

`MIDI_CH` is 0, so the status bytes on the wire are `0xE0` and `0xB0` (MIDI channel 1). The parser also accepts pitch bend and control change on any other channel, in case that constant changes.

There is no header, length, checksum, SysEx, or running status. A data byte that arrives while no message is in progress is dropped, not treated as a repeat of the previous status.

### Pitch bend — joystick Y axis (GPIO3)

```text
0xE0, value & 0x7F, (value >> 7) & 0x7F
```

`value` is an integer from 0 to 16383. Center is 8192, which is the bytes `00 40`. This is ordinary 14-bit MIDI pitch bend (LSB then MSB). The stick is one axis. The firmware already applies a deadzone, end margin, and a smoothing step before it encodes the value.

### Control change — mod wheel potentiometer (GPIO4)

```text
0xB0, 0x01, value
```

`value` is 0..127. Controller 1 is the standard mod wheel. The saved Dexed patch used this as pitch modulation, not as a tremolo-rate control. The joystick button is not a MIDI message.

No other status bytes are produced.

## Timing

The loop sends at most one message every 2 ms. If pitch and mod both changed, pitch is sent and mod waits for a later slot. Once a second both values are forced out again even if they did not change.

While the stick is moving, pitch can keep winning that slot, so mod-wheel updates may pause until pitch holds still. The host cannot reconstruct controller values that were never transmitted.

A quiet board still refreshes about once a second. The stream is small: at most about 500 messages per second, 3 bytes each.

## How the parser recovers

Messages are not framed. Slicing the stream into groups of three stays wrong forever after a single lost byte. The parser instead:

1. Starts a message only on pitch bend (`0xEn`) or control change (`0xBn`).
2. Takes the next two bytes only if each is below `0x80`.
3. If a new status byte arrives early, discards the incomplete message, counts a resync, and processes the new status.
4. Drops any other status byte, and drops data bytes that are not inside a message.

`reset()` clears a partial message and the counters. Call it when the port closes or reopens.

## Synthetic capture

`tests/data/sample_session.bin` is hand-built from the rules above, for `talkbox-decode` and for reading the format. It is not a recording from the board.

| Bytes | Meaning |
| --- | --- |
| `E0 00 40` | Pitch bend, channel 1, center 8192 |
| `B0 01 40` | CC 1, value 64 |
| `E0 7F 7F` | Pitch bend, channel 1, 16383 |
| `B0 01 00` | CC 1, value 0 |
