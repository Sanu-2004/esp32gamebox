# PIXEL-32

PIXEL-32 is an offline handheld for the original ESP32-WROOM-32. One firmware image contains the launcher, settings, high scores, and 30 games. The SDL2 simulator runs the same C11 games and draws the same 128 × 64 monochrome framebuffer.

## ESP32 wiring

Use the original ESP32 DevKit V1 / WROOM-32. Disconnect USB before wiring. Match the labels on each module and use the ESP32 GPIO numbers.

| Part | ESP32 connections |
|---|---|
| SH1106 OLED (128 × 64, I²C) | VCC → 3V3, GND → GND, SDA → GPIO21, SCL → GPIO22 |
| Left joystick | VCC → 3V3, GND → GND, X → GPIO34 (ADC1_CH6), Y → GPIO35 (ADC1_CH7), SW → GPIO14 |
| Right joystick | VCC → 3V3, GND → GND, X → GPIO32 (ADC1_CH4), Y → GPIO33 (ADC1_CH5), SW → GPIO18 |
| START | One switched contact → GPIO25, other switched contact → GND |
| SELECT | One switched contact → GPIO26, other switched contact → GND |

```text
               SH1106 OLED

       LEFT STICK      RIGHT STICK
           (L3)            (R3)

             SELECT      START
```

Use a common ground and power the OLED and both joystick modules at 3.3 V. If the OLED module lacks I²C pull-ups, connect a 4.7 kΩ resistor from SDA to 3V3 and another from SCL to 3V3. The firmware enables internal pull-ups for the four active-low switches.

## Build and flash the firmware

Use the original ESP32 target and ESP-IDF 5.4.x. The release build was verified with ESP-IDF 5.4.3. The project uses a 4 MiB flash layout with a 3 MiB factory slot and no OTA or additional filesystem partition. The remaining 960 KiB above the application slot is unallocated.

Run the commands from the repository root. Set the target on the first build. Close serial monitors before opening the port. Run `flash_id` first and confirm at least 4 MiB of physical flash before running `flash monitor`. Replace the example port with the one your board uses.

### Windows (ESP-IDF PowerShell)

```powershell
idf.py -B build/firmware set-target esp32
idf.py -B build/firmware build
python -m esptool --chip esp32 --port COM3 --no-stub flash_id
idf.py -B build/firmware -p COM3 -b 115200 flash monitor
```

### Linux

```sh
source "$HOME/esp/esp-idf/export.sh"
idf.py -B build/firmware set-target esp32
idf.py -B build/firmware build
python -m esptool --chip esp32 --port /dev/ttyUSB0 --no-stub flash_id
idf.py -B build/firmware -p /dev/ttyUSB0 -b 115200 flash monitor
```

These commands install the bootloader, partition table, and application. Press Ctrl+] to close the monitor. Use `idf.py -B build/firmware size size-components` to inspect firmware size.

### Manual app-only update

Use this option on an ESP32 that already has the PIXEL-32 partition table. It writes the factory app at `0x10000` and preserves the NVS settings and high scores. Hold **BOOT**, tap **EN/RESET**, then release **BOOT** to enter download mode. Select the command for your OS after confirming flash capacity.

**Windows PowerShell**

```powershell
python -m esptool --chip esp32 --port COM3 --baud 115200 --before no_reset --after hard_reset --no-stub write_flash --flash_size 4MB --no-compress 0x10000 build/firmware/pixel32.bin
```

**Linux**

```sh
python -m esptool --chip esp32 --port /dev/ttyUSB0 --baud 115200 --before no_reset --after hard_reset --no-stub write_flash --flash_size 4MB --no-compress 0x10000 build/firmware/pixel32.bin
```

Wait for `Hash of data verified` before disconnecting USB. If the board stays in download mode, tap EN/RESET with BOOT released.

If COM3 reports packet errors and this workspace contains the local bring-up helper, run `python -u build/manual/pixel32_hardware_update.py --manual --paced` and enter download mode when prompted. The helper checks the board identity and firmware hash recorded for that bring-up.

Hold SELECT at startup for the input smoke screen. `idf.py -B build/firmware menuconfig` exposes the SH1106 column offset (0–4, default 2), 100 kHz I²C fallback, game arena size, and an option to always open the smoke screen. See the [board test checklist](docs/hardware.md).

## Build the simulator and tests

On Fedora, the build needs a C compiler, CMake, and SDL2 2.0.18 or newer development headers. The Linux build was verified with GCC 12.2 and SDL2 2.26.5 on Debian 12. Use the standalone desktop CMake project for both simulator and tests.

```sh
cmake -S desktop -B build/desktop -DCMAKE_BUILD_TYPE=Debug -DPIXEL_WITH_SDL=ON
cmake --build build/desktop -j
ctest --test-dir build/desktop --output-on-failure
./build/desktop/pixel32_sim
```

The deterministic headless build runs without SDL2 or ESP-IDF.

```sh
cmake -S desktop -B build/host-tests -DCMAKE_BUILD_TYPE=Debug -DPIXEL_WITH_SDL=OFF
cmake --build build/host-tests -j
ctest --test-dir build/host-tests --output-on-failure
```

Use `-DPIXEL_SANITIZERS=ON` with a GCC or Clang toolchain that supplies the AddressSanitizer and UndefinedBehaviorSanitizer runtimes. The SDL test uses its dummy video driver. `pixel32_sim --verify <existing-folder>` also writes 128 × 64 BMP snapshots for the launcher, all 30 starting boards, and two frames of the screensaver.

## Play

| Control | Keyboard | System use |
|---|---|---|
| Left stick | WASD | Up/down browses games and menus. Left/right changes category or adjusts the selected setting. |
| Right stick | Arrow keys | Game action or aim, as shown on the info screen. |
| L3 | Q | Confirm in system menus. |
| R3 | E | Settings from the launcher. Rules from a game's info screen. |
| START | Enter | Info, launch, pause, and confirm. |
| SELECT | Backspace | Back or change category. In a game, tap for controls or hold 1.5 seconds for the system menu. |

SDL game controllers use the corresponding sticks, stick clicks, Start and Back. The simulator goes neutral on focus loss and ignores controls still held when focus returns until they are released. The pre-play screen shows each game's objective, controls, and best result. Press R3 to read the rules and move LS to switch between Rules and Controls. SELECT also opens the guide during play and freezes the current game while you read. In games with selectable modes, use LS left/right on the info screen.

After 60 seconds of idle browsing, the display shows a rotating 3D PIXEL-32 logo. Press a button or move a stick to return to the same screen. The first gesture only wakes the display. Games and their pause and help screens stay visible.

Open Settings with R3 from the launcher or from the pause menu. Use LS left/right on Brightness or Orientation to adjust the OLED level or flip between 0° and 180°. Changes preview immediately and save when you leave Settings. The simulator previews brightness using the gray level of lit pixels.

During calibration, release both sticks, then move all four axes through their full travel. Press START, return to center, review the values, and press START again to save. SELECT skips or cancels. Use Settings to change axis inversion or deadzone. The diagnostics screen has an input page and a timing/memory page, selected with LS left/right.

Restart and Retry reuse the seed and selected mode. Launching from the launcher draws a fresh seed. Sokoban and BLADE resume from the latest completed stage recorded for that game. SIGNAL LOST advances difficulty on successful extraction. Active positions, projectiles, and timers are kept in RAM until the game exits.

- [Game list, controls, and mechanics](docs/games.md)
- [Architecture and storage](docs/architecture.md)
- [Verification results and open items](PROGRESS.md)

The font, previews, and game graphics are original project code. SDL2 is an external dependency distributed under the [zlib license](https://github.com/libsdl-org/SDL/blob/release-2.32.10/LICENSE.txt). ESP-IDF is distributed under [its own license terms](https://github.com/espressif/esp-idf/blob/v5.4.3/LICENSE).

