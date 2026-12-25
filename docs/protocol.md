# Host protocol

The same messages work over USB and Bluetooth.

**USB:** device `4c4a:4a55`. It offers a serial port and a faster bulk interface.
**Bluetooth:** name `QZ001(BLE)`, service `0xAF30`. Write to `ae01` and read replies from notifications on `ae02`.

## Message format

Every message, in both directions, has this shape:

| Bytes | Meaning |
|---|---|
| 1 | Always `B5` |
| 1 | Command |
| 2 | Payload length, low byte first, 8,192 at most |
| 0 to 8,192 | Payload |

Numbers have their low byte first, except colours. Colours are 16 bits (5 red, 6 green, 5 blue) with the high byte first. Most commands reply with one status byte: 0 is success, `FF` is an unknown command, `FE` means a program is running and the badge is busy.

## Commands

| Code | Payload | Effect and reply |
|---|---|---|
| `01` | Anything | Sends the payload back |
| `02` | None | Information, listed below |
| `10` | x, y, width, height, colour (16 bits each) | Fills a rectangle |
| `11` | x, y, width, height, then pixels | Draws raw pixels. Replies when the rectangle is full |
| `12` | 1 | Turns on the hardware display driver. Replies with 1 if it is on |
| `13` | Command byte, data | Sends a raw command to the display |
| `14` | Level | Sets the brightness |
| `15` | Pixels | More pixels for `11` |
| `16` | Last-piece byte, x, y, width, height (16 bits each), flags, data | Draws compressed pixels. Replies after the last piece. Flags: 1 is block compression, 2 is LZ4 |
| `20` | Address (32 bits), length (16) | Reads memory |
| `21` | Address (32), data | Writes memory in the program area |
| `22` | Address (32), argument (32) | Runs code at that address and replies with its result |
| `30` | Address (32), length (16) | Reads flash in the library area |
| `31` | Address (32) | Erases a 4,096-byte library sector |
| `32` | Address (32), data | Writes flash in the library area |
| `33` | None | Reads the library again. Replies with the number of items |
| `34` | Item number | Opens an item. Replies when the item ends |
| `35` | First item number | Lists items |
| `40` | None | Restarts into the chip's download mode |
| `41` | None | Restarts |
| `42` | None | Powers off |
| `43` | 0 or 1, or nothing | Sets or reads automatic sleep |
| `44` | 1 or 0, or nothing | Shows the library or the QR screen, or reads the current mode |
| `45` | None, or minutes | Trial builds only (`BADGE_TRIAL 1`): keeps running, for good or for that long. Other builds answer `FF` |
| `46` | None | Stops the running program |
| `47` | Text | Gives the running program this text as `Serial` input |

The badge also sends messages by itself: `80` for a button event, `81` for a touch, `90` for a message from a program, and `91` for text that a program writes to `Serial`. The USB serial port gets that text without the message format. A host that sent its last command over Bluetooth or the bulk interface also gets `91` messages.

> `20`, `21` and `22` have no password, and neither does anything else. Anyone in Bluetooth range can connect, read memory and run code on the badge.

## Reply to `02`

| Offset | Size | Meaning |
|---|---|---|
| 0 | 2 | Firmware interface version |
| 2 | 4 | Screen width and height |
| 6 | 8 | Program area address and size |
| 14 | 8 | Library start and end in flash |
| 22 | 2 | Raw reading of pin PB2 |
| 24 | 1 | Hardware display driver on |
| 25 | 1 | Number of library items |
| 26 | 1 | Mode |
| 27 | 1 | Sleep on |
| 28 | 4 | Address of the program function table |
| 32 | 2 | Largest payload |
| 34 | 2 | Averaged raw battery reading |
| 36 | 1 | Battery flags |
| 37 | 4 | Seconds since the badge started |
| 41 | 1 | Bluetooth signal strength in dBm, signed, 0 without a connection |

## Library items

The library uses flash from `0x250000` to `0x7E0000`, which is 5,696 KB. Each item starts on a 4,096-byte sector with a 64-byte header:

| Size | Meaning |
|---|---|
| 4 | `BDG1` |
| 4 | Kind: 1 program, 2 raw photo, 3 raw video, 4 compressed photo or video |
| 4 | Data length |
| 4 | Sequence number. The highest is the newest |
| 24 | Name |
| 4 | Frames per second |
| 4 | Number of frames. A compressed item with one frame is a photo |
| 16 | Unused |

The tools write the header last, so an interrupted upload leaves no broken item.

## Compression

A frame is split into bands of 360 × 16 pixels. Each 4 × 4 block of pixels becomes 8 bytes: two colours, and a 2-bit choice for each pixel. That is a quarter of the raw size. LZ4 then shrinks the result further. The source is [badge_codec.c](../firmware/src/badge_codec.c).
