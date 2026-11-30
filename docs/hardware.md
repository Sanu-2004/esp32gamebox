# Hardware and bring-up

Use GPIO numbers on the original ESP32 DevKit V1 / WROOM-32. Use USB for power and programming.

| Part | Connection |
|---|---|
| 1.3-inch SH1106 OLED | VCC → 3V3, GND → GND, SDA → GPIO21, SCL → GPIO22 |
| Left joystick | VCC → 3V3, GND → GND, X → GPIO34/ADC1_CH6, Y → GPIO35/ADC1_CH7, SW → GPIO14 |
| Right joystick | VCC → 3V3, GND → GND, X → GPIO32/ADC1_CH4, Y → GPIO33/ADC1_CH5, SW → GPIO18 |
| START | GPIO25 to GND |
| SELECT | GPIO26 to GND |

```text
+----------------------------------------------+
|            +--------------------+            |
|            |   SH1106 128 × 64 |            |
|            +--------------------+            |
|  LEFT STICK                    RIGHT STICK   |
|     (L3)                           (R3)      |
|               SELECT     START              |
+----------------------------------------------+
```

Keep one common ground. Power both joystick modules at 3.3 V to keep their analog output within the ESP32 input range. Check that the OLED's I²C pull-ups go to 3.3 V. If the module has no pull-ups, use external resistors such as 4.7 kΩ. The firmware enables internal pull-ups on the four active-low switches. GPIO34 and GPIO35 are analog inputs with no internal pull-up. Verify continuity across the switched sides of four-leg tactile switches before connecting them.

## Manual acceptance

1. With power disconnected, verify wiring and display voltage. Use `esptool flash_id` with the actual serial port to confirm the capacity before running the firmware flash command.
2. Hold SELECT during startup, check the smoke screen border and diagonal marks, and verify that both outer columns are visible. If necessary, adjust GPIO-independent orientation in Settings or change the column offset in `menuconfig`. For a blank screen, check serial for address probe results, pull-ups, and bus errors before trying the slower bus mode.
3. Exercise all axes and tap all four switches in diagnostics. The indicator under each switch lights while it is pressed. Use LS left or right for the timing page. Hold SELECT for 1.5 seconds to leave. On first boot this opens calibration. After calibration, check neutral and both endpoints. Correct reversed directions in Settings.
4. Browse all 30 games and exercise launch, pause, controls, restart, and exit using only the wired controls. Confirm both stick clicks and open the Rules guide with R3 from the info screen. Let the launcher sit for 60 seconds, verify the rotating logo, and check that the first input only dismisses it.
5. In Settings verify brightness changes across the range and 0°/180° rotation. Save a display setting and a high score, power cycle, and verify both. Recheck after a score reset.
6. Run ECHO, Horde Survivor, Raycast Dungeon, and TIME DEBT for several minutes, including repeated switches. Record the heap minimum, largest internal block, stack high-water, arena peak, display I/O time, actual FPS, and catch-up drops from diagnostics and serial logs. Aim for at least 32 KiB of free internal heap at the observed minimum.

If esptool cannot enter download mode automatically, hold the board's BOOT button, tap EN/RESET, then release BOOT. Close other serial monitors before opening the port. On a board that already has the PIXEL-32 partition table, the following example updates only the factory application after manual download-mode entry. Use the verified port and firmware build directory for your board. [Espressif boot-mode guide](https://docs.espressif.com/projects/esptool/en/release-v4/esp32/advanced-topics/boot-mode-selection.html#manual-bootloader)

```powershell
python -m esptool --chip esp32 --port COM3 --baud 115200 --before no_reset --after hard_reset write_flash 0x10000 build/firmware/pixel32.bin
```

The controller is probed at 0x3C, then at 0x3D if the first address does not acknowledge. Failed connections are retried at three-second intervals. The ESP-IDF 5.4.3 address probe already runs at 100 kHz. A probe timeout calls for checking the wiring and pull-ups first. The firmware logs idle SDA and SCL levels on connection failures. Both should read high on an idle bus. The slow configuration offers weak internal pull-ups as a bring-up option. Use proper pull-ups to 3.3 V for the final wiring. The SH1106 command sequence assumes the module's internal DC–DC circuit. Check the module's power configuration, offset, and orientation on the actual board. [SH1106 controller datasheet](https://www.hpinfotech.ro/SH1106.pdf)

If a display transfer fails during a game, the round freezes in place while the firmware reconnects. The firmware redraws the frozen game and automatically resumes once the OLED receives the complete frame. For repeated timeouts, check the OLED power, ground, and short SDA/SCL leads with USB disconnected. The 100 kHz option in `idf.py -B build/firmware menuconfig` can help on a marginal bus and uses a slower display refresh. The game simulation still runs at 60 Hz. [Espressif I²C wiring and pull-ups](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/api-reference/peripherals/i2c.html)

The firmware uses Espressif's I²C master, ADC oneshot, GPIO, and internal heap APIs. [I²C](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/api-reference/peripherals/i2c.html) · [ADC oneshot](https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/api-reference/peripherals/adc_oneshot.html) · [GPIO](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-reference/peripherals/gpio.html) · [Heap](https://docs.espressif.com/projects/esp-idf/en/release-v5.4/esp32/api-reference/system/mem_alloc.html)

