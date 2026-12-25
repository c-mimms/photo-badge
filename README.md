# photo-badge

Replacement firmware and tools for a cheap round Bluetooth photo badge, model DZBJ-QZ002 (Bluetooth name `DZBJ-QZ001`).

The badge ships as a picture frame that a phone app fills with photos. This project replaces its firmware. The badge now runs small programs, plays short videos, shows photos, and takes drawings live from a computer over USB or Bluetooth.

- [NARRATIVE.md](NARRATIVE.md): what we did, in order, including the firmware that killed the badge and how we recovered it.
- [docs/protocol.md](docs/protocol.md): the commands the new firmware accepts.

> **Risk:** flashing this can leave the badge dark. It happened to us. You need the recovery hardware described below to be sure of getting back. We have tested everything on one badge only.

## Hardware

| Part | What it is |
|---|---|
| Processor | Jieli BR28 family (AC701N), two cores plus a low-power core, 192 MHz |
| Screen | 360 × 360 round AMOLED, ICNA3310B controller |
| Touch | Yes |
| Buttons | Three: one on top, two at the bottom |
| Flash | 8 MB |
| USB | USB-C, 12 Mbit per second |
| Battery | Yes. It charges over USB through its own charging circuit |
| Speaker and microphone | The stock firmware offers both over USB. We heard nothing from the speaker and recorded only zeros from the microphone |

![The badge open, with the back of the screen above the circuit board and battery](docs/images/inside-open.jpg)

![The circuit board: the large chip marked JL is the Jieli processor, and the smaller square chip near the two screen connectors is the touch controller](docs/images/inside-board.jpg)

The large chip marked JL is the processor. The smaller square chip below the two ribbon connectors appears to be the touch controller.

## What works

- An idle screen with a QR code that links here.
- A library of programs, photos and videos, newest first, stored on the badge. It has 5,696 KB of space.
- Uploads over USB or Bluetooth.
- Live drawing from a computer. Compressed video ran at 12 to 43 frames per second over USB. The rate depends on how well the picture compresses.
- Bluetooth transfers at 47 to 55 kB per second. Our earlier patched copy of the stock firmware reached 25 to 28.
- Programs that draw at 18 to 30 frames per second, measured on ten samples.
- Arduino sketches, uploaded over USB from the Arduino IDE.
- Sleep after 60 seconds, if turned on. Buttons wake the badge.
- A way back into the chip's download mode by command, so a working build needs no extra hardware to update.

## What does not work yet

- Touch does not wake the badge from sleep.
- Holding the button to power off is written but not confirmed by hand.
- Power off at low battery is written but we have never seen it trigger.
- The build is still a trial build. It returns to download mode 120 seconds after it starts unless you press a button, touch the screen, or send a "keep running" command.

## Buttons

| Where | Action | Result |
|---|---|---|
| QR screen | Any button | Open the library |
| QR screen | Hold top for 0.8 seconds | Turn sleep on or off |
| Library | Bottom buttons | Move up or down |
| Library | Top button | Open the item |
| Inside an item | Both bottom buttons | Back to the library |
| Any time | Hold the up button for 2 seconds | Power off (not confirmed) |

## Use the tools

We ran these on a Mac with Apple silicon. You need Python 3, `ffmpeg`, `libusb` (from Homebrew) and, for Bluetooth, [Bleak](https://github.com/hbldh/bleak). Build the picture encoder once:

```bash
cc -O2 -shared -o tools/rwenc.dylib tools/rwenc.c
```

Then:

```bash
python3 tools/rw.py list
```

```bash
python3 tools/rw.py add programs/xmas/globe.bin
```

```bash
python3 tools/rw.py add clip.mp4 NAME 24 4
```

The last two numbers are frames per second and length in seconds. Fewer frames per second is the best way to save space: 10 instead of 15 cuts a clip by about a third. A third number, from 0 to about 20, sets how much small change in colour to ignore. The default is 8, and higher makes smaller files. `rw.py open NAME` starts an item and `rw.py rm NAME` deletes it. The tool uses USB when the badge is plugged in, and Bluetooth when it is not. For Bluetooth, run it with `uv run --no-project --with bleak python tools/rw.py list`.

`tools/rwbulk.py` looks for `libusb` in `/opt/homebrew/lib`. Change that line on other systems.

## Android app

The app in [android](android) does the same jobs from a phone, over Bluetooth:

- **Library:** see what is on the badge, open it, stop it or delete it.
- **Add:** crop a photo, cut a clip from a video, write words, or add one of the sample programs. You can also share a photo or video to the app from another app.
- **Code:** write an Arduino sketch on the phone and tap Run. The app compiles it, sends it to the badge and starts it. If the sketch has a mistake, the app shows the line. If the sketch uses `Serial`, you can read its text and type back. The app comes with three examples and works without a computer.
- **Draw:** draw with a finger and see it on the badge as you go.
- **Controls:** brightness, sleep, restart and power off.

It needs a 64-bit ARM phone with Android 13 or later, and the Nearby devices permission. It does not use the internet. The badge has no password, so anyone in range with this app can change it.

> **Status:** the app builds, and its packing and storage code passed on a real badge over USB. Its screens and its compiler work on an Android 15 emulator that reached a real badge through a computer. We have not yet tested its Bluetooth connection on a phone.

You need the Android software kit and Java 17. First get the compiler that the app runs on the phone. This downloads 58 MB from https://github.com/jvitkauskas/pi32v2-llvm and checks it:

```bash
sh android/get-compiler.sh
```

Then build the app:

```bash
cd android && ./gradlew :app:assembleDebug
```

The app lands in `android/app/build/outputs/apk/debug/app-debug.apk`. The code that does not depend on Android is in `android/core`. You can test it against a badge on USB; see [Check.kt](android/core/src/check/kotlin/Check.kt).

## Use it with Arduino

You can write sketches in the Arduino IDE and upload them over USB. A sketch is stored in the library under its own name, so it stays on the badge. Press both bottom buttons to leave it.

This works on a Mac today. It needs badge firmware version 2 or later.

1. Download `pi32v2-llvm-23.1.8-1-macos-arm64.tar.xz` from the [compiler's release page](https://github.com/jvitkauskas/pi32v2-llvm/releases) and unpack it.
2. Run `sh arduino/install.sh /path/to/pi32v2-llvm-23.1.8-1-macos-arm64`.
3. Restart the Arduino IDE. Choose the board **Photo Badge** and the badge's port.
4. Open **File > Examples > PhotoBadge** and upload one.

```cpp
void setup() {
  Screen.setTextSize(4);
  Screen.printCentered("Hello", 164);
}

void loop() {
  if (Screen.touched()) {
    Screen.fillCircle(Screen.touchX(), Screen.touchY(), 10, COLOR_ORANGE);
  }
}
```

| Part of the badge | How a sketch uses it |
|---|---|
| Screen | `Screen`, with the function names of the Adafruit GFX library. See [Screen.h](arduino/hardware/photobadge/br28/cores/badge/Screen.h). The picture appears after `loop()`, in `delay()`, or when you call `Screen.show()`. |
| Touch | `Screen.touched()`, `Screen.touchX()`, `Screen.touchY()` |
| Buttons | `digitalRead(BUTTON_UP)`, `BUTTON_DOWN`, `BUTTON_TOP`. A pressed button reads `HIGH`, or `LOW` after `pinMode(pin, INPUT_PULLUP)`. |
| `LED_BUILTIN` | A dot near the bottom of the screen, because the badge has no light. |
| `Serial` | The USB port, and the phone app if it started the sketch. `printf()` goes there too. |

The limits:

- A sketch can use 48 KB for its code and fixed variables. An empty sketch takes about 5 KB. `malloc()` can use about 75 KB more. We measured that with a sketch that asked until the badge refused. The core keeps 24 KB back for the badge itself.
- One picture can hold 256 colours. After that, the nearest one is used. `Screen.fillScreen()` starts a new set.
- Redrawing the whole screen takes 25 ms, so about 40 frames per second at most. We measured 20 redraws of one large circle. Small changes are faster: a 60 by 60 square takes 1 ms.
- There are no spare pins, so `analogRead()` and `analogWrite()` stop with an error that says so. `tone()` does too, because the badge has no working speaker.
- Libraries that need pins, Wi-Fi or a particular chip do not work. Bluetooth is not available to sketches yet.

## Write a program in C

A program is one C file that calls a small table of functions: draw, read the buttons, read the touch screen, wait. [paint.c](programs/paint.c) is the shortest complete example at 36 lines. The function table is `struct badge_api` in [badge.h](firmware/src/badge.h). A program can use up to 48 KB.

Try it on a Mac first. This runs the program for 1,500 frames against a pretend badge and saves six pictures to `/tmp/ps`:

```bash
sh programs/host/test.sh eye
```

Then compile it for the badge. The compiler is [pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm), release `pi32v2-23.1.8-1`:

```bash
PI32V2=/path/to/pi32v2-llvm/bin sh programs/build.sh eye
```

The samples are `eye`, `sand`, `orbit`, `life`, `plasma` and `paint`, plus five Christmas ones in [programs/xmas](programs/xmas).

![The five Christmas programs](programs/xmas/programs-preview.png)

## Build the firmware

This part is not a one-command build. The firmware is our code compiled into Jieli's AC701N software kit, and we cannot include three things:

- **Jieli's kit.** Get it from [Jieli's GitLab](https://gitlab.zh-jieli.com/soundbox/novisualization/ac701n_soundbox_sdk). We used version 1.4.3beta2.
- **The stock firmware.** Dump it from your own badge. You also need the dump to go back.
- **The screen's start-up commands.** They come from the stock firmware. `firmware/gen_init.py` turns a text list of them into `init_table.h`.

The outline, inside a Linux machine with the kit at `/work/sdk` and the compiler at `/work/tc`:

1. `firmware/build/setup.sh` puts the open compiler where the kit expects Jieli's own. It uses the drop-in tool from [pi32v2-isa](https://github.com/jvitkauskas/pi32v2-isa), and a C library built from [picolibc](https://github.com/picolibc/picolibc).
2. Copy `firmware/src` to `apps/soundbox/badge` in the kit.
3. `firmware/patch.py` edits the kit: it adds our files and changes the USB, Bluetooth and linker settings.
4. `trim.sh`, `fixld.sh`, `fixcpu.sh` and `fix_asm_floats.py` work around differences between the two compilers.
5. `firmware/build/build.sh` compiles and writes `app.bin`.
6. `noret.py` and `nonalloc.py` look for two compiler problems that stopped earlier builds from starting.
7. `firmware/pack.py` places `app.bin` in a copy of your own flash dump.
8. `firmware/sim` runs the start-up code in a simulator. It skips the second core, so a pass does not prove that the badge will start.

## Flash and recover

`recovery/badge.py` reads and writes the flash. It runs on Linux. We used a virtual machine on the Mac because macOS blocks this kind of USB access ([run-vm.sh](recovery/run-vm.sh)). It needs the `sg3_utils` package, `br28loader.bin` from [jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool) in the same folder, and the helpers made by `recovery/ram/build.sh`.

```bash
python3 recovery/badge.py backup before.bin
```

```bash
python3 recovery/badge.py flash new.bin
```

It only writes sectors that differ, checks each one, and carries on where it stopped if the badge drops off. It never writes below address 0xB000, where the boot loader lives. **Make a backup first and keep it.** Backups contain any photos on the badge, so do not share them.

The badge must be in download mode, where it appears as USB device `4c4a:3442`. There are three ways in:

- **Stock firmware:** send the USB command 0xFC0A. `badge.py` does this for you.
- **This firmware:** send command 0x40.
- **Firmware that will not start:** use an ESP32, as below.

### The ESP32 recovery rig

When the chip powers on, code in its permanent memory listens for a key (0x16EF) on the USB data wires. An ESP32 can send that key.

Parts: an ESP32 board, two [SparkFun USB-C breakout boards](https://github.com/sparkfun/USB-C-Breakout), a breadboard, jumper wires, two USB-C cables and a USB hub.

| From | To |
|---|---|
| Computer board VBUS | Badge board VBUS |
| Computer board GND | Badge board GND |
| Computer board D+ | Badge board D+ |
| Computer board D− | Badge board D− |
| ESP32 pin 25 | D+ |
| ESP32 pin 26 | D− |
| ESP32 GND | GND |

![The recovery rig: an ESP32 and two red USB-C breakout boards on a breadboard](docs/images/recovery-rig.jpg)

Follow the table for the wiring, not the photo. Some wires in the photo are loose.

Leave the CC pins unconnected. **Keep the ESP32's data pins off VBUS.** VBUS carries 5 volts and the pins expect 3.3. Before you connect a computer, run the checks in `recovery/esp32`: `shorttest` for each board, `wiretest` for the cable, and `preflight` for the finished wiring.

1. Load `usbkey` on the ESP32.
2. Unplug the computer board's cable.
3. Press the ESP32's BOOT button once. The light turns solid.
4. Plug the cable back in. The light blinks when the badge answers.

`badge.py` should already be running and waiting. The first thing it does is turn off a reset that otherwise appears to drop the badge after about 2 seconds.

## What is in each folder

| Folder | Contents |
|---|---|
| `tools` | Computer-side tools for this firmware, and their tests |
| `programs` | Sample programs, Christmas set, and a Mac test harness |
| `android` | The phone app |
| `arduino` | Board support and examples for the Arduino IDE |
| `firmware` | Our firmware source, the packer, build fixes and the simulator |
| `recovery` | Flash tool, ESP32 sketches and RAM helpers |
| `stock` | Tools for the original firmware's Bluetooth protocol |
| `docs` | Protocol reference |

## Credits

This project depended on other people's published work.

**Jieli chips**

- [kagaimiq/jl-uboot-tool](https://github.com/kagaimiq/jl-uboot-tool): the download-mode protocol, the scrambling methods, the BR28 loader and the description of the USB key. `recovery/mengli.py`, `firmware/enc.py` and `firmware/sfc.py` follow its code.
- [kagaimiq/jielie](https://github.com/kagaimiq/jielie): notes on Jieli chips and file formats.
- [ElectronicCats/jieli-ble-badge-research](https://github.com/ElectronicCats/jieli-ble-badge-research): custom firmware on a related badge, and the way to decrypt its flash. It showed that this was possible.
- [jvitkauskas/pi32v2-llvm](https://github.com/jvitkauskas/pi32v2-llvm) and [jvitkauskas/pi32v2-isa](https://github.com/jvitkauskas/pi32v2-isa): the open compiler, the disassembler and the instruction simulator that ours builds on.
- [Jieli's AC701N soundbox kit](https://gitlab.zh-jieli.com/soundbox/novisualization/ac701n_soundbox_sdk): the base system, USB and Bluetooth code.

**Recovery**

- [dagnazty/fm1-esp32-unbrick](https://github.com/dagnazty/fm1-esp32-unbrick): an ESP32 recovery for a related Jieli chip. Two facts from it got our sender working: the data wires can be the other way round, and the chip needs USB-style timing pulses to keep waiting.
- [axAilotl's BR35 notes](https://gist.github.com/axAilotl/281060607374d4db06b9fc5ad89899d6): a second independent report of the same method.
- [SparkFun USB-C Breakout](https://github.com/sparkfun/USB-C-Breakout): the boards and their design files.

**General tools:** [ArduinoCore-avr](https://github.com/arduino/ArduinoCore-avr), [picolibc](https://github.com/picolibc/picolibc), [Bleak](https://github.com/hbldh/bleak), [LZ4](https://github.com/lz4/lz4), [libusb](https://github.com/libusb/libusb), [QEMU](https://www.qemu.org), [Alpine Linux](https://alpinelinux.org), [FFmpeg](https://ffmpeg.org) and [qrencode](https://github.com/fukuchi/libqrencode).

## Licence

Our own code is under the [MIT licence](LICENSE). The Arduino text and stream files are under LGPL 2.1. Notices for the code we adapted are in [THIRD_PARTY.md](THIRD_PARTY.md). This repository contains no stock firmware and no Jieli binaries. `firmware/patch.py` quotes short lines of the Jieli kit so that it can find where to edit.

We are not connected with Jieli or with the badge's maker.
