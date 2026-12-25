# What we did

This is a first draft: a plain record of the steps, in order, with the mistakes left in.

"I" is the badge's owner. "Claude" is Claude Code, the AI coding tool that wrote the code and ran most of the commands. I did everything that needed hands. All times are US Eastern, December 2026.

**Short version:** we replaced the stock firmware on a Bluetooth photo badge over seven days, December 18 to 24. Our first full firmware would not start and left the badge dead. I built a small USB rig with an ESP32 to force the chip into its recovery mode, and we restored it. The second version started on its sixth flash.

## December 18: finding out what it is

1. I plugged the badge into my Mac and asked what software it ran, and whether we could replace it.
2. The Mac could not read it at first. macOS blocked the device while the screen was locked. After that, several replugs failed with error `0xe00002bc`.
3. The Mac then identified the maker of the chip: Jieli Technology, USB device `4c4a:4155`.
4. The download page for the badge's phone app was dead. I installed the app from the Play Store on my phone, and Claude copied it off the phone over wireless debugging.
5. The app's code was readable JavaScript. It showed how the app sends pictures over Bluetooth.
6. Claude wrote a sender. The first attempt failed because the badge had left pairing mode. The second sent a test pattern in 58 pieces, and the badge acknowledged all 58. The pattern appeared on the screen.
7. The badge only accepted connections in pairing mode, which I had to start by hand. That was the first reason to want different firmware.
8. A search found no published work on this badge. Electronic Cats had put custom firmware on a related one, so we read their repository.
9. The badge showed "updating" when it was plugged in. Claude had told me that it appeared as a plain USB device. That was wrong. It appeared as a disk, a speaker and a microphone. I heard nothing from the speaker, and the microphone recorded only zeros.

## December 18 and 19: reading the firmware over USB

1. macOS blocked raw commands to the badge, so we ran a small Linux virtual machine and passed the badge through to it.
2. The first Jieli command, 0xFC0A, made the badge drop off USB. Claude took this for a failure and suggested that the USB route was closed. I told it to keep going.
3. We tested again with a control: four minutes of doing nothing, then ordinary disk commands. The badge stayed connected through both. It dropped only after the Jieli command.
4. The drop was the badge restarting into the chip's built-in download mode, where it has a different USB identity (`4c4a:3442`). The virtual machine had been set up to accept only the first one.
5. In that mode we read all 8 MB of flash twice. Each read took 11 seconds, and the two copies were identical.
6. The first attempts to decrypt the firmware failed. Electronic Cats' decryption tool showed the right method. The address had to be counted from where the code area starts, which is 0xB000 on this badge.
7. The disassembly came to 439,824 lines and 5,273 functions. It gave us the screen controller, the buttons, the Bluetooth commands and the battery handling.

## December 19: running our own code

1. We loaded a small program into the badge's memory through download mode, and it ran. Nothing was written to flash.
2. Tests that drew on the screen hung every time. The upload script only worked for programs of up to 512 bytes. Longer ones had to be sent in 512-byte pieces, so the badge had been running garbage.
3. One test crashed the badge and the screen stayed dark after I unplugged it. I asked if it was bricked. A long press of the power button brought it back.
4. We tried the first flash write: a one-character change to the Bluetooth name, from QZ001 to QZ002. First the loader program did not run, because its file was already scrambled and our script scrambled it again.
5. With that fixed, the write had no effect. The loader's erase command erased nothing. Claude suggested updating over Bluetooth. I said USB was the proper way and that it should work.
6. The cause was write protection in the flash chip. A small program in memory turned it off. The write then worked and matched when we read it back.

## December 19 and 20: patching the stock firmware

1. We built a version that would act as a USB drive. We never flashed it, because I decided that drawing on the screen live over Bluetooth was more useful.
2. The first live version drew a frame in 10.6 seconds, at about 25 kB per second. Claude had estimated 100 to 160. The stock screens also kept drawing over ours.
3. The second version stopped the stock screens from drawing. Its colours were wrong because the two bytes of each pixel were in the wrong order. A frame still took 9.5 seconds, at 28 kB per second.
4. Every flash brought a surprise. I stopped the patching and asked for a proper map of the stock firmware from a second AI coding tool.
5. The map explained the surprises. The badge has two separate Bluetooth services, and all three of our "keep Bluetooth on" patches had changed the wrong one.
6. A second pass checked the first, and found that about a quarter of the key details it checked were wrong. After that we checked every claim against the code before we used it.
7. I decided to stop changing the stock firmware and replace it. The new one would run programs, show photos and videos, and use a QR code as its idle screen.

## December 20: the bad firmware

1. We built the new firmware from Jieli's software kit with an open compiler. The kit expects Jieli's own compiler and Windows tools, so this needed a C library, changes to the linker script and assembler input, and our own packaging script.
2. Claude's design said to test the ESP32 recovery method **before** this flash. We did not do that.
3. I approved the flash. It finished at about 20:18. It changed 138 sectors, and every one matched when read back.
4. The badge did nothing. The screen stayed dark, and it did not appear on USB. The buttons did not help.
5. The data was written correctly. The firmware itself was bad, and it stopped before it reached any code that could answer us.
6. Claude's first explanation was that our code had switched off the badge's own power through two pins. That was wrong. The stock firmware sets the same two pins the same way.

The usual way into download mode needs working firmware. One way was left. When the chip powers on, code in its permanent memory listens for a key on the USB data wires. We needed hardware to send it.

## December 20 to 23: planning the hardware

1. The first plan meant cutting up USB cables.
2. Claude then added a relay module that it had not mentioned before. I asked for something easier.
3. The final parts were two SparkFun USB-C breakout boards at $5.25 each, a breadboard, jumper wires and an ESP32 I already had. The new parts came to about $21.

## December 23: building the rig and getting an answer

1. I soldered the headers on the breakout boards. Claude wrote a test program for the ESP32 that lights its LED when a board has no shorts. Both boards passed.
2. I wired the two boards together with the ESP32 on the data wires, and put a USB hub between the rig and the Mac.
3. The first tries did nothing. The ESP32 was sending, and the badge never answered.
4. We tested the wiring. The data wires were good. The 5-volt wire looked broken, but I had a test wire on the wrong pin.
5. The next log showed one data wire held high, and the ESP32 could no longer read back its own signal. I had connected the Mac's 5-volt wire to a data pin by accident. Those pins expect 3.3 volts. The ESP32 pins still worked when we tested them. We added a wiring check to run before connecting power.
6. I asked Claude for more evidence that the method was right. Two things came out of that. The theory about the power pins was wrong, as described above. Also, a published recovery for a related chip used the two data wires the other way round, and said that the ESP32 must imitate USB timing pulses or the chip stops waiting.
7. Claude changed the sender to try both wire orders and to send the pulses. At my suggestion we left the Mac out and powered the badge from a wall charger.
8. At about 23:12 the ESP32's light blinked as soon as I plugged in the charger. The chip had answered.

## December 23: connected, then gone after two seconds

1. We joined the Mac to the data wires. At 23:17:42 the Mac saw the badge in download mode. It then dropped off.
2. The same thing happened on each try. The badge answered, appeared for about two seconds, and left before the restore could write anything. From my side the only sign was the blinking light, and it did not show whether the restore was running.
3. We tried these fixes:
   - Linux waits one second before it uses a new disk. We removed the wait. It was not enough.
   - Claude thought that the chip's watchdog timer was restarting it, and turned that off. The badge still left after two seconds, having read 50 of the 138 sectors.
   - We changed the restore to carry on from where it stopped. The next connection restored 3 sectors.
4. Several more tries never reached the virtual machine at all. We restarted it.
5. I asked for a second agent to study the firmware and the kit for anything that would drop the connection. Its main suspect was a reset that is meant for a long button press, and that is also tied to USB power.
6. Meanwhile I noticed that the ESP32's light no longer turned solid when I pressed the button. The badge was already in download mode, running on its battery. It had stayed there for more than two minutes with the cable out. That fitted the idea that USB power was involved.
7. We made the restore turn that reset off first. A few more tries did not connect. The one at 23:57:58 did, and it held. The remaining 135 sectors were written in 11.5 seconds.
8. The badge started by itself with the older firmware.

The connection held once we turned the reset off, so it is the likely cause. We did not repeat the experiment to prove it.

## December 24: why the first version failed

We found two faults:

1. **A compiler setting.** It made 37 functions lose the address they should return to.
2. **Our packaging script.** The flash holds a chain of files after the main program. Our program was 561,028 bytes and the stock one is 1,185,220, and the script broke the chain when the size changed. The firmware could not find the program for its low-power core.

Claude wrote a simulator that runs the start-up code on a computer. It also gave the new version two safety features: a record of crashes that survives a restart, and a rule that sends the badge to download mode after several failed starts.

I told Claude to flash without asking, since we now had a tested recovery method, and went to sleep.

## December 24: the second version, flash by flash

| Time | Build | Result |
|---|---|---|
| About 01:51 | First | Did not start. It returned to download mode by itself, but stayed only 1.5 to 4 seconds at a time. The virtual machine also crashed |
| About 02:15 | Added the crash record | Did not start. The record showed that the second core had no memory set aside for its stack |
| About 02:26 | Fixed the stack | The badge went dark |
| About 08:24 | Better watchdog | The badge went dark again |
| About 08:45 | Fixed the link fault | Returned to download mode after 22 seconds |
| About 09:00 | Fixed the flash read fault | **Started** |

- **The 02:26 build was dark for six hours.** Claude had also turned off the USB power reset in that build. It was the only thing we had seen restart a hung badge. When I woke up I held the buttons and the badge came back.
- **The link fault.** One section of start-up code was missing a flag, so the linker worked out wrong addresses for its calls.
- **The flash read fault.** A function that runs while flash is paused read a value stored in flash. The compiler had put the value there.

The rig was not needed for any of this. At about 09:10 I saw the QR code on the screen. I pressed both bottom buttons and the library opened.

## December 24: making it useful

1. **Programs crashed the badge.** The chip limits which addresses may run code. We added the program area.
2. **USB did not work.** Another chip pin shares a wire with one of the USB data wires and was holding it high.
3. **USB lost data.** The hardware holds two packets, and our code read only one each time.
4. **The processor ran at 24 MHz** instead of 192.
5. **USB video** went from 2.4 frames per second to between 12 and 43, once frames were compressed.
6. **Bluetooth** went from 6.4 kB per second to between 47 and 55, after changes to the radio settings.
7. **USB dropped at random.** Claude first blamed sleep. There were three causes: I had unplugged it, the plug was loose, and there was a real fault in our USB code. The fault is fixed.
8. **Touch does not wake the badge.** Claude reported this as fixed. I tried it and it was not. Buttons do wake it.
9. **The battery charges.** The raw battery reading rose from 761 to 766 in six minutes on USB, with the chip's built-in charger turned off. A separate circuit on the board must be charging it.
10. **Samples.** We added programs that react to touch and buttons, made compression the default, and loaded a Christmas set over Bluetooth. The four Christmas animations took 353 seconds to send.

## Where it stands

The new firmware runs. At that point it was a trial build that returned to download mode after two minutes unless someone used it. Power off by button, touch wake and low-battery power off are not finished or not confirmed. The [README](README.md) has the current list, and credits the projects that made this possible.
