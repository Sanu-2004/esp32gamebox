# PIXEL-32 progress

All 30 games are implemented in the shared engine, SDL2 simulator, and one ESP32 image. COM3 now runs the flash-verified 400 kHz build that freezes the game during an OLED dropout and automatically resumes the same round after the display recovers.

| Milestone | Status |
|---|---|
| 1. Repository and tooling | Passed. Standalone host and original ESP32 builds work with the tested tools below. |
| 2. Hardware foundation | Passed compilation, mocked SH1106 transport and NACK recovery tests, and a physical 400 kHz OLED probe and first frame transfer with the I²C recovery build. The user verified both sticks and all four buttons. The full border and calibration checks remain open. |
| 3. Engine and launcher | Passed calibration, menu navigation, held-control suppression, between-tick stick flick delivery, pause/help, catch-up, storage failures, score reset, and arena tests. Idle screensaver, guides for all 30 games, display settings, and pausing a round during a display interruption passed host verification. |
| 4. IDs 01–14 | Passed targeted headless checks for all 14 games. This includes Sokoban solutions and maze generation. |
| 5. IDs 15–23 | Passed targeted headless checks for all nine games. This includes Stilltime flick fire, raycaster checks, and a scripted victory through all eight Portal Link rooms. |
| 6. IDs 24–30 | Passed targeted headless checks for replay, sonar, combat, tether reachability, time debt, extraction, and gravity. |
| 7. Integration and optimization | Passed release ESP32 builds, linked-registry verification, Linux and Windows host tests, ASan/UBSan, and SDL framebuffer readback. Board boot metrics are recorded below. |
| 8. Delivery | README, controls, architecture, measured sizes, and the hardware checklist are available. |

## Verification run

| Build or check | Result |
|---|---|
| Debian 12 Linux x86-64, GCC 12.2.0 | Debug headless CTest passed with SDL disabled. Release SDL2 2.26.5 CTest passed portable, SDL framebuffer/navigation, and desktop disk storage tests. See `build/linux-display-features-verification.txt`. |
| Windows x64, MinGW GCC 16.2.0 and SDL2 2.32.10 | Headless and SDL builds passed. SDL software readback verified the launcher, all 30 starting boards, screensaver frames, and dimmed pixels at 180° rotation. Scripted keyboard input verified the info and guide pages for all 30 games, pause/help, and suppression of held SELECT on focus loss and return. Desktop disk storage verified save and replacement, display settings and score reload, and missing, oversize, and corrupt records. |
| Windows x64, LLVM-MinGW Clang 23.1.6 | Headless CTest passed with ASan and UBSan and recovery disabled. |
| Portable gameplay suite | All 30 mechanic tests passed. It ran 120 seeded load, pause, resume, restart, play, and exit cycles with a 9,864-byte arena peak. It also checked 110 seeds each for Maze Escape, Minesweeper, Raycast Dungeon, ABYSS, and SIGNAL LOST. Portal Link and Sokoban use scripted solution checks. TETHER uses a bounded two-body reachability check. |
| Sustained host gameplay | Added 18,000 update steps per title for ECHO, Horde Survivor, Raycast Dungeon, and TIME DEBT in `tests/test.c`. The tests retry through the result screen and assert stable arena use and zero dropped ticks across five simulated minutes per title. Linux and Windows headless and SDL2 suites passed, including ASan and UBSan on Windows. |
| SDL visual review | Saved and inspected the launcher and all 30 starting boards in the previous pass. Captured 33 software-renderer readbacks in this pass and inspected the two screensaver frames in `build/screens/display-features/screensaver.png`. Full manual campaigns remain open. |
| ESP-IDF 5.4.3, Xtensa GCC 14.2.0 | Size-optimized ESP32 builds passed for 400 kHz, 100 kHz, and 100 kHz with weak internal pull-ups. All three ELFs contain 30 game definitions. ESP-IDF verified the partition table and application capacity. The default image checksum and validation hash passed. |
| Physical ESP32 acceptance | The automatic-resume 400 kHz build flashed, verified, and completed an OLED frame. The short serial recheck captured no game launches or further display interruptions. Live automatic resume remains to be observed. The earlier 400 kHz I²C recovery build passed user checks for controls, screensaver wake, and display settings persistence. |

## OLED I²C stall fix and COM3 retest

ESP-IDF 5.4.3's synchronous driver could wait indefinitely for the bus after a NACK, even when called with a finite transfer timeout. The firmware build now compiles a project-local copy of the affected source with a yielding, tick-bounded wait. If the bus stays busy for the configured timeout, the driver sets the timeout status and resets the controller. The OLED retry path also attempts bus recovery when SDA is low and SCL is released. The SDK installation, watchdog configuration, hardware wiring, and 400 kHz default are unchanged. [Espressif's upstream fix](https://github.com/espressif/esp-idf/commit/0cac6d3780e427c96d6e5f2d978f261f14f586c6)

The new host regression executes the same recovery code with a mock bus and scheduler. It checks a released bus, delayed release, permanent busy state, zero wait, and tick wraparound. Windows and Debian Linux headless and SDL2 runs passed, as did the Windows ASan and UBSan run. The 400 kHz build and both 100 kHz variants built successfully. The default firmware linked the recovery path and all 30 games, and passed the image integrity and partition checks. See `build/linux-i2c-recovery-verification.txt`.

COM3 matched the ESP32-D0WD-V3 rev. 3.1 and reported 4 MiB before the write. The paced 115,200-baud ROM write and hash verification passed. Only the factory app sectors from `0x10000` through `0x52FFF` were written. The bootloader, partition table, and NVS remained outside that range. The board reported the expected ELF hash prefix `90232c59`, detected the SH1106 at `0x3C`, and completed the first frame in 28,319 µs of I²C time. At boot it reported 231,464 bytes free and minimum internal heap, a largest free block of 110,592 bytes, and a 4,728-byte main-task stack high-water mark.

The flash and first boot are in `build/hardware-com3-i2c-recovery-flash.log`. The 125-second passive capture in `build/hardware-com3-i2c-recovery-monitor.log` recorded five first-frame completions across boot and recovery, 23 diagnostics readings, and zero watchdog events. Several I²C timeouts were followed by successful reprobes and complete frames. After recovery, diagnostics showed 28–31 OLED FPS and zero dropped simulation ticks. The specific busy-after-NACK branch was exercised by the host regression. The serial capture showed no activation of that branch.

| Physical check | User-confirmed result |
|---|---|
| Controls | Passed. Both joysticks and all four buttons (L3, R3, START, and SELECT) work. |
| Screensaver wake | Passed. Waking the screensaver returns to the same game selection. |
| Display settings persistence | Passed. Brightness and orientation both survived a USB power cycle. |

Changed files in this pass are `CMakeLists.txt`, `cmake/esp_idf_i2c_timeout.cmake`, `components/pixel_platform_esp32/i2c_nack_recovery.inc`, `components/pixel_platform_esp32/platform_esp32.c`, `desktop/CMakeLists.txt`, `tests/test_i2c_nack.c`, and `PROGRESS.md`.

## Protect rounds during OLED interruptions

The user reported intermittent freezes during play. The earlier serial capture showed an I²C timeout at 48.653 s and a successful SH1106 reprobe at 51.659 s, consistent with the configured three-second retry interval. The game previously kept ticking during that interval. The precise cause of the latest freeze still needs a serial trace from the event. See `build/hardware-com3-i2c-recovery-monitor.log`.

The first round-protection build paused the active round and retained its state after a display failure. The ESP32 reported the display as visible after a full framebuffer transfer. This version showed **ROUND PAUSED** and required a fresh START press to resume. The 400 kHz and both 100 kHz firmware variants built and passed the image integrity checks. Windows headless and SDL2 suites passed, including the headless ASan and UBSan run. Debian Linux SDL2 CTest also passed. The regression covered a three-second outage, input through recovery, and repeated failures. See `build/linux-display-pause-verification.txt`.

For repeated electrical timeouts, inspect OLED power and ground, the SDA/SCL connections, and the 3.3 V pull-ups. The 100 kHz fallback is available with the same round protection. See [hardware bring-up](docs/hardware.md). [Espressif guidance on pull-ups and bus speed](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/api-reference/peripherals/i2c.html)

Changed files are `components/pixel_core/include/pixel/platform.h`, `components/pixel_core/include/pixel/engine.h`, `components/pixel_core/src/engine.c`, `components/pixel_platform_esp32/platform_esp32.c`, `desktop/platform_headless.c`, `desktop/platform_headless.h`, `desktop/platform_sdl.c`, `tests/test.c`, `docs/hardware.md`, and `PROGRESS.md`.

### 100 kHz COM3 play test

The 270,912-byte 100 kHz app passed image integrity checks and was written to the factory slot on the known ESP32-D0WD-V3 rev. 3.1. The ROM reported 4 MiB of physical flash and verified the write. Only the factory app sectors from `0x10000` through `0x52FFF` were written. The bootloader, partition table, and NVS were outside that range. The installed ELF hash prefix is `166bf53b`. The application image SHA-256 is `b524092a0b9fa33c9fd3abb2c851370b728a4cd154f515a6ed51f26bf0a8b0d5`.

The SH1106 acknowledged at `0x3C` at 100 kHz. The first completed framebuffer took 101,372 µs of I²C time. The headless CTest suite passed again before the play check. See `build/hardware-com3-100khz-round-pause-flash.log`.

During ORBITAL (game 30), a timeout at 60.416 s triggered the display pause at 60.422 s. The first recovery frame completed at 63.536 s, about 3.1 seconds later. A second pause at 66.688 s and the result at 92.894 s occurred during the same game launch. A fresh START press is the only way out of the recovery pause, so the trace confirms that gameplay resumed and reached a result without restarting the game. Confirmation of the on-screen score and position is pending.

The 100 kHz bus still experienced intermittent dropouts. At 72.806 s the driver reported a busy bus after NACK and reset the controller. The OLED completed another frame at 78.935 s after reprobe. Over the 165-second capture window, COM3 recorded 12 hardware timeouts, 15 busy-after-NACK controller resets, 9 automatic round pauses across ORBITAL and Snake, 11 completed frames after reconnect, and zero watchdog events. ORBITAL diagnostics reported about 8 FPS when display output was healthy and zero dropped simulation ticks when the result appeared. Further display stability checks should focus on OLED power, wiring, and pull-ups. See `build/hardware-com3-100khz-round-pause-play.log`.

### Restore 400 kHz with round protection

The user reported that 100 kHz made play impractical and that games often opened to the display interruption screen. COM3 was restored to the standard 400 kHz build with the same round-pause and START resume behavior. The 270,928-byte factory app was hash-verified after flashing, and the saved-data partition was outside the write range. The boot reported the expected ELF hash prefix `8e2ef737`. The OLED acknowledged at `0x3C` and completed a frame in 28,371 µs of I²C time. Both headless tests passed again. See `build/hardware-com3-400khz-round-pause-restore.log`.

The 55-second follow-up capture recorded a Snake launch with 28 OLED FPS, five automatic round pauses, five completed frames after reconnect, and zero watchdog events. Repeated pauses during the same launch indicate that START returned to the existing round between interruptions. The last interruption was still in recovery when capture ended. Display timeouts persist at 400 kHz. See `build/hardware-com3-400khz-round-pause-recheck.log`.

### Automatic resume after OLED recovery

The engine now retains the current game scene during a dropout. Simulation freezes until the OLED completes a framebuffer transfer, then automatically resumes the same round. The engine discards elapsed outage time and queued controls to prevent a jump in gameplay or a stray button action. Pause and resume events remain available in the serial log.

The host regression confirmed an unchanged game framebuffer and timer during the outage, automatic resume, a discarded catch-up interval, repeated interruptions, and ordinary manual pause afterward. Windows headless and SDL2 tests passed, including ASan and UBSan on the headless suite. Debian Linux SDL2 CTest passed. The default 400 kHz build and both 100 kHz variants passed image verification. The default binary contains the automatic-resume log message and omits the old display interruption text. See `build/linux-display-auto-resume-verification.txt`.

Two automatic download-mode attempts ended before writing. Manual download-mode entry succeeded, and COM3 verified the 270,800-byte factory application. Only the app sectors were written. The board booted with the expected ELF hash prefix `f49ec5c3`, found the OLED at `0x3C` at 400 kHz, and completed its first frame in 28,380 µs. See `build/hardware-com3-display-auto-resume-flash-manual.log`.

The 60-second passive recheck saw no game launch, display interruption, or watchdog event. Automatic resume passed the host regression and remains to be exercised in a live round on this build. See `build/hardware-com3-display-auto-resume-play.log`.

Changed tracked files are `components/pixel_core/include/pixel/engine.h`, `components/pixel_core/src/engine.c`, `tests/test.c`, `docs/hardware.md`, and `PROGRESS.md`.

## Earlier COM3 acceptance on 2026-11-30

COM3 matched the previously recorded ESP32-D0WD-V3 rev. 3.1 and reported 4 MiB of physical flash before writing. The first ROM write stopped at about 59% with an invalid serial packet. A 512-byte block retry received no response to the first data block. The successful retry kept the standard 1,024-byte ROM blocks and paced the USB serial packets at 115,200 baud. Esptool verified the factory app at `0x10000`. The write affected only the factory app sectors from `0x10000` through `0x51FFF`. The bootloader, partition table, and NVS were outside that range.

That application file was 270,288 bytes with SHA-256 `21efd7ae2c22fb9e47c1922dbef3c89e1398d2f7deae6116d627862390824775`. The ESP32 rebooted into that build and reported ELF hash prefix `548502f64`. Boot diagnostics reported 231,596 bytes of free internal heap, the same minimum, a largest block of 110,592 bytes, and a 4,728-byte main-task stack high-water mark.

| Check | Result |
|---|---|
| OLED startup probe | Recovered. At the first boot, GPIO21 and GPIO22 read low. A subsequent retry reached idle-high levels but neither address acknowledged. After COM3 reconnected, the log showed a transaction timeout before the SH1106 acknowledged at `0x3C` at 400 kHz. The first completed frame took 28,047 µs of I²C time. |
| Sustained OLED output | Failed. The watchdog reported that CPU 0's idle task was starved, with the main task stuck during an SH1106 page write. Backtraces at 78–118 seconds decoded to the ESP-IDF 5.4.3 `s_i2c_send_commands` busy-wait for the bus after a NACK, via `i2c_master_transmit`, `write_oled`, and `sh1106_present_page`. That wait stayed active past the configured transfer timeout. A later reconnect produced another complete frame in 28,048 µs, followed by another I²C hardware timeout. |
| OLED border, controls, and calibration | Carried forward to the I²C recovery build. |
| Screensaver and wake | Carried forward to the I²C recovery build. |
| Display settings after a power cycle | Carried forward to the I²C recovery build. The app-only flash preserved the NVS region. |

The I²C recovery retest above records the later hardware results. See the [manual acceptance checklist](docs/hardware.md).

See `build/hardware-2026-11-30-com3-auto.log`, `build/hardware-2026-11-30-com3-retry.log`, `build/hardware-2026-11-30-com3-paced.log`, `build/hardware-2026-11-30-com3-oled-recheck.log`, `build/hardware-2026-11-30-com3-oled-reconnect.log`, `build/hardware-2026-11-30-com3-acceptance-monitor.log`, and `build/hardware-2026-11-30-com3-acceptance-after-stall.log`.

## Screensaver, game guides, and display settings

The screensaver starts after 60 seconds in idle browsing screens. It draws a perspective-projected PIXEL-32 wordmark, consumes the first button press or stick motion, and restores the screen and selection. Active games and their menus stay visible. R3 on a game info screen opens its Rules page. The guide also opens from gameplay help and the pause menu, with the simulation frozen while the player reads. Brightness and Orientation preview immediately and save on Settings exit using the existing save format. The SDL simulator applies a matching change in pixel intensity. The hardware setting uses the SH1106 contrast register.

The headless suite covered activity postponing the timer, button and stick wake suppressing menu actions, returning to the same guide page, and help freezing an active game. It measured every guide against the 128 × 64 text layout. Live settings changes and saved settings reload passed, along with mocked contrast and orientation packets for the SH1106.

Changed source files are `components/pixel_core/include/pixel/engine.h`, `components/pixel_core/sources.cmake`, `components/pixel_core/src/engine.c`, `components/pixel_core/src/idle_logo.c`, `components/pixel_core/src/idle_logo.h`, `components/pixel_games/src/game.h`, the 30 game modules listed in the source manifest, `desktop/platform_headless.c`, `desktop/platform_headless.h`, `desktop/platform_sdl.c`, and `tests/test.c`. Updated documentation is `README.md`, `docs/architecture.md`, `docs/games.md`, `docs/hardware.md`, and `PROGRESS.md`.

## Software completion pass

A stick flick sampled between simulation ticks now reaches the next tick once, even if the stick returns to neutral. Stilltime's single-shot mode accepts that flick direction. The SDL simulator clears pending actions when focus is lost and waits for held controls to be released on return. Each desktop save uses its own temporary file before replacing the previous record. Portal Link's one-way gates now control access to the crate and exit chambers, and its scripted solution advances through the normal result path.

Files changed in this pass are `components/pixel_core/include/pixel/input.h`, `components/pixel_core/src/input.c`, `components/pixel_games/src/portals.c`, `components/pixel_games/src/stilltime.c`, `desktop/CMakeLists.txt`, `desktop/platform_sdl.c`, `tests/test.c`, `README.md`, `docs/architecture.md`, `docs/games.md`, and `PROGRESS.md`.

## Earlier board bring-up

The first COM3 attempt returned access denied. The port opened after the user freed it. A read-only capacity check reported 4 MiB before flashing. Esptool verified the written bootloader, partition table, and application hashes. Only the sectors used by those three images were erased. The NVS partition was outside those ranges.

The initial 264,160-byte application timed out during SH1106 address probing. Later attempts to connect automatically sometimes received normal firmware boot text during synchronization. Once COM3 was held open and manual download-mode entry was observed, the temporary RAM stub upload still failed before writing. A second manual entry worked with the ROM loader at 115200 baud, using `--no-stub` and `--no-compress`.

The earlier 264,400-byte application had SHA-256 `d29b209081f8aa34b9ced4852c58c94e8b50b6940e8fa0ea9b047cc11e280f46`. Esptool verified the data written to the factory application at `0x10000`. The bootloader, partition table, and NVS remained outside the updated range. The boot log reported ELF SHA prefix `48acbb91b`, matching the selected image. The SH1106 acknowledged at `0x3C` at startup and the first framebuffer transfer completed with 28,049 µs of measured I²C time. See `build/hardware-com3-rom-flash.log` and `build/hardware-com3-manual-boot.log`.

At boot, after reserving the 64 KiB game arena, the updated application reported 231,620 bytes of free internal heap, a minimum of 231,620 bytes, a 110,592-byte largest block, and a 4,720-byte main-task stack high-water mark. Those are startup readings. The measured minimum during demanding games is still open.

The follow-up fixes hold a submitted framebuffer until the OLED pump processes all eight pages, report FPS from completed presentations, and keep the smoke screen open while tapping any of the four switches. The headless regressions cover a busy display, independent simulation ticks, and the four smoke-screen indicators. An OLED connection failure now reports the SDK error and the idle SDA/SCL logic levels. The separate 100 kHz bring-up configuration can enable weak internal pull-ups for diagnosis.

Further board acceptance includes browsing and launching all 30 games and recording loaded metrics for ECHO, Horde Survivor, Raycast Dungeon, and TIME DEBT. See [hardware bring-up](docs/hardware.md).

## ESP32 firmware measurements

Default build location is `build/firmware`. This table combines the application binary size with `idf.py size`, `idf.py size-components`, and the linked ELF sections.

| Measurement | Bytes |
|---|---:|
| Default app binary | 270,800 |
| 100 kHz fallback app binary | 270,816 |
| 100 kHz bring-up app binary with internal pull-ups | 270,816 |
| Factory app partition | 3,145,728 |
| Flash code | 162,360 |
| Flash data including app descriptor | 51,000 |
| IRAM code and vectors | 48,746 |
| Initialized DRAM | 8,548 |
| DRAM BSS | 5,296 |

The default image leaves 2,874,928 bytes free in the factory slot. Its SHA-256 is `eef389411cc43c607bbfb0ff984ae30357067f854942b6db0e529a7e060ed896`. The simulator arena peak is a host measurement. Board startup readings are recorded with each respective flash.

The 100 kHz configuration targets eight display presentations per second to keep the 60 Hz simulation responsive on full-page transfers. The default targets 30 displays per second. Both use a single owner and one OLED page transfer per loop. Actual rates and elapsed-time drops depend on the module and need measurement during board acceptance.

## Source manifest

- Root build and configuration files are `CMakeLists.txt`, `cmake/esp_idf_i2c_timeout.cmake`, `sdkconfig.defaults`, `partitions.csv`, and `.gitignore`.
- `main/` contains `CMakeLists.txt` and `main.c`.
- `components/pixel_core/` contains `CMakeLists.txt`, `sources.cmake`, headers `engine.h`, `input.h`, `platform.h`, `render.h`, `sh1106.h`, `storage.h`, `support.h`, and sources `engine.c`, `idle_logo.c`, `idle_logo.h`, `input.c`, `previews.h`, `renderer.c`, `sh1106.c`, `storage.c`, and `support.c`.
- `components/pixel_platform_esp32/` contains `CMakeLists.txt`, `Kconfig`, `i2c_nack_recovery.inc`, `platform_esp32.c`, and `platform_esp32.h`.
- `components/pixel_games/` contains `CMakeLists.txt`, `sources.cmake`, `game.h`, `combat.c`, `combat.h`, `registry.c`, and the game sources `abyss.c`, `artillery.c`, `asteroids.c`, `blade.c`, `blocks.c`, `breakout.c`, `crossing.c`, `debt.c`, `descent.c`, `echo.c`, `flappy.c`, `horde.c`, `invaders.c`, `jumper.c`, `lander.c`, `maze.c`, `mines.c`, `orbital.c`, `pacmaze.c`, `pong.c`, `portals.c`, `raycast.c`, `signal.c`, `snake.c`, `sokoban.c`, `stilltime.c`, `tanks.c`, `tether.c`, `tiles2048.c`, and `vector.c`.
- `desktop/` contains `CMakeLists.txt`, `platform_headless.c`, `platform_headless.h`, and `platform_sdl.c`. `tests/test.c` is the portable harness. `tests/test_i2c_nack.c` exercises the driver timeout.
- Docs are `README.md`, `PROGRESS.md`, `docs/architecture.md`, `docs/games.md`, and `docs/hardware.md`. The original `AGENTS.md` is intact.

