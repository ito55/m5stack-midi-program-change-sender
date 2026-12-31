# M5Stack MIDI Program Change Sender

A MIDI Program Change sender built with M5Stack Core2, Unit Encoder, and Unit MIDI.

The rotary encoder is used to select a General MIDI (GM) program number. Pressing the encoder sends the selected program number as a MIDI Program Change message.

## Overview

The sender provides a simple way to select and send MIDI Program Change messages using a rotary encoder.

- Rotate the encoder to select a GM program number.
- Press the encoder to send the selected program number.
- Display the currently selected program number.
- Display the last transmitted program number separately.

The supported GM program number range is **1–128**.

## Hardware

| Component | Product | SKU |
|---|---|---|
| Main unit | M5Stack Core2 v1.1 | - |
| Rotary encoder | M5Stack Unit Encoder | U135 |
| MIDI interface | M5Stack Unit MIDI | U187 |
| Expansion module | ExtPort for Core2 | - |

## Hardware Connections

Two independent communication interfaces are used.

### Unit Encoder

Connect Unit Encoder directly to PORT.A on Core2.

| Parameter | Value |
|---|---|
| Core2 port | PORT.A |
| Communication | I2C |
| SDA | GPIO32 |
| SCL | GPIO33 |
| I2C address | `0x40` |

### Unit MIDI

Connect Unit MIDI to PORT.C on ExtPort for Core2.

| Parameter | Value |
|---|---|
| Expansion module | ExtPort for Core2 |
| Port | PORT.C |
| Communication | UART |
| TX | GPIO13 |
| RX | GPIO14 |
| Baud rate | 31250 bps |

### Connection Diagram

```text
                 M5Stack Core2 v1.1
                         |
             +-----------+-----------+
             |                       |
          PORT.A                  ExtPort
             |                       |
        Unit Encoder              PORT.C
             |                       |
           I2C                    Unit MIDI
                                     |
                                  MIDI OUT
```

The encoder and MIDI interface use separate communication interfaces, allowing simultaneous operation.

## Operation

### Program Selection

The rotary encoder controls the currently selected GM program number.

| Action | Behavior |
|---|---|
| Rotate clockwise | Increment the selected number by 1 |
| Rotate counterclockwise | Decrement the selected number by 1 |
| Press encoder | Send the selected number via MIDI Program Change |

The selectable range is 1–128.

The value is clamped at the boundaries:

- Values below 1 are not allowed.
- Values above 128 are not allowed.
- The value does not wrap around at either boundary.

### Display

The Core2 display shows two independent values:

1. **Currently Selected Program**: The program number being selected with the rotary encoder.
2. **Last Sent Program**: The program number most recently transmitted via MIDI.

Keeping these values separate makes it possible to change the selection without immediately sending a MIDI message.

Before the first transmission, the last sent program is displayed as `None`.

## MIDI Program Change

The controller uses the standard MIDI Program Change message.

| Parameter | Value |
|---|---|
| MIDI message | Program Change |
| MIDI channel | 1 (initial setting) |
| GM program range | 1–128 |
| MIDI data byte range | 0–127 |

### Program Number Conversion

GM program numbers are conventionally displayed from 1 to 128, whereas MIDI Program Change data bytes use values from 0 to 127.

Therefore, the transmitted MIDI data byte is calculated as:

```text
MIDI Program Number = GM Program Number - 1
```

Examples:

| GM Program Number | MIDI Data Byte |
|---:|---:|
| 1 | 0 (`0x00`) |
| 2 | 1 (`0x01`) |
| 41 | 40 (`0x28`) |
| 43 | 42 (`0x2A`) |
| 74 | 73 (`0x49`) |
| 128 | 127 (`0x7F`) |

The MIDI status byte for channel 1 is `0xC0`.

## Software

Development environment:

| Item | Version / Configuration |
|---|---|
| Arduino IDE | 2.3.11 |
| Main framework | M5Unified |
| Encoder library | M5Unit-Encoder |
| MIDI communication | HardwareSerial |
| MIDI baud rate | 31250 |

## Project Status

**Specification phase**

The hardware configuration and basic operation have been defined. Arduino sketch implementation has not started yet.

Planned development steps:

- [ ] Initialize Core2 and display using M5Unified.
- [ ] Initialize Unit Encoder over I2C.
- [ ] Initialize Unit MIDI over UART.
- [ ] Implement program number selection (1–128).
- [ ] Implement encoder push detection.
- [ ] Implement MIDI Program Change transmission.
- [ ] Display the currently selected program number.
- [ ] Display the last sent program number.

## Design Principles

- Use M5Unified for Core2 initialization and display management.
- Keep encoder input and MIDI communication independent.
- Separate the selected program number from the last transmitted program number.
- Use GM program numbering (1–128) in the user interface.
- Convert GM program numbers to MIDI data bytes only when transmitting.