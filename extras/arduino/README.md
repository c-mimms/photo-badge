# Arduino support

An optional add-on. The badge and its computer tools work without it.

You can write sketches in the Arduino IDE and upload them over USB. A sketch is stored in the library under its own name, so it stays on the badge. Press both bottom buttons to leave it.

This works on a Mac today. It needs badge firmware version 2 or later.

1. Download `pi32v2-llvm-23.1.8-1-macos-arm64.tar.xz` from the [compiler's release page](https://github.com/jvitkauskas/pi32v2-llvm/releases) and unpack it.
2. From the top folder of this repository, run `sh extras/arduino/install.sh /path/to/pi32v2-llvm-23.1.8-1-macos-arm64`.
3. Restart the Arduino IDE. Choose the board **Photo Badge** and the badge's port.
4. Open **File > Examples > PhotoBadge** and upload one of the 13 examples.

To test the examples on a Mac without a badge, run `sh extras/arduino/test/test.sh`. It needs ffmpeg.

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
| Screen | `Screen`, with the function names of the Adafruit GFX library. See [Screen.h](hardware/photobadge/br28/cores/badge/Screen.h). The picture appears after `loop()`, in `delay()`, or when you call `Screen.show()`. |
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
