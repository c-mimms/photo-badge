# Android app

An optional phone app for the badge. The badge and its computer tools work without it. It does the same jobs as the tools, over Bluetooth:

- **Library:** see what is on the badge, open it, stop it or delete it.
- **Add:** crop a photo, cut a clip from a video, write words, or add one of the sample programs. You can also share a photo or video to the app from another app.
- **Code:** write an Arduino sketch on the phone and tap Run. The app compiles it, sends it to the badge and starts it. If the sketch has a mistake, the app shows the line. If the sketch uses `Serial`, you can read its text and type back. The editor colours the code, has keys for the symbols that phone keyboards hide, and has a help screen you can search. Tap a function there to put it in your sketch. The app comes with 15 examples, from a name tag to a digital pet, and works without a computer.
- **Draw:** draw with a finger and see it on the badge as you go.
- **Controls:** brightness, sleep, restart and power off, plus two tools that use the badge and the phone together:
  - **Camera remote:** the badge shows what the phone camera sees. Tap the badge to take a photo. The phone saves it in the album Photo Badge. The app must stay open.
  - **Find my phone:** the badge shows hot or cold as you walk around. Tap it to make the phone ring, even on silent. Turn on "Stay connected in the background" so that it works while the app is closed. After you restart the phone, open the app once.

It needs a 64-bit ARM phone with Android 13 or later, and the Nearby devices permission. The camera remote needs the Camera permission, and the finder needs permission to show notifications. It does not use the internet. The badge has no password, so anyone in range with this app can change it.

> **Status:** the app builds, and its packing and storage code passed on a real badge over USB. Its screens and its compiler work on an Android 15 emulator that reached a real badge through a computer. It also works over Bluetooth on a Pixel 7 Pro with Android 17.

## Build it

The build also uses [../arduino](../arduino) and the sample programs in [../../programs](../../programs), so keep the whole repository. Run these commands from its top folder.

You need the Android software kit and Java 17. First get the compiler that the app runs on the phone. This downloads 58 MB from https://github.com/jvitkauskas/pi32v2-llvm and checks it:

```bash
sh extras/android/get-compiler.sh
```

Then build the app:

```bash
cd extras/android && ./gradlew :app:assembleDebug
```

The app lands in `extras/android/app/build/outputs/apk/debug/app-debug.apk`. The code that does not depend on Android is in `extras/android/core`. You can test it against a badge on USB; see [Check.kt](core/src/check/kotlin/Check.kt).
