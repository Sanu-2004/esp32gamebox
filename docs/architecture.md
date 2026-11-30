# Architecture

- `components/pixel_core` owns the scene machine, fixed-step clock, input, renderer, storage codec, and portable SH1106 page transport.
- `components/pixel_games` owns the const registry, one C module per game, and shared combat logic. Every game receives normalized input without system buttons. Its mutable state is zeroed and aligned in the arena. Destruction and arena reset run on the owner task. A game requests a deferred result from the engine.
- `components/pixel_platform_esp32` owns I²C, ADC1, GPIO, microsecond time, NVS, and RAM/stack statistics. One FreeRTOS owner task advances the engine and processes one OLED page per loop. It yields each loop and releases the framebuffer after processing all eight pages, including clean pages it skips.
- `desktop` provides SDL2 and deterministic in-memory backends. Both use shared C sources and the exact page-organized framebuffer format.

The fixed step is 60 Hz with an integer microsecond accumulator, a 250 ms elapsed clamp, and at most four updates per iteration. The 400 kHz display targets 30 presentations per second. The 100 kHz fallback budgets 125 ms per frame to keep simulation and input responsive when most pages change. The next render waits if the OLED still holds the framebuffer. The next simulation tick and input sample remain independently scheduled. OLED FPS uses the interval between completed presentations. Button debounce is 20 ms and SELECT's long threshold is 1,500 ms. Start, select, and held stick actions are suppressed across scene changes until release or neutral.

The 64 KiB arena is a single internal, byte-accessible allocation on ESP32. Main, page history, and exact screen framebuffer have fixed ownership. Game entities, replay tracks, pathfinding queues, and undo entries have bounded capacity. Shared combat drops a new spawn or shot when its pool is full. ECHO evicts its oldest recording when promoting a sixth echo. TIME DEBT overwrites its oldest personal snapshot.

Idle browsing uses a 60-second monotonic clock based on sampled buttons and stick motion above the direction release threshold. The screensaver covers the current menu and draws a perspective-projected 3D wordmark into the regular framebuffer. Wake input is consumed and held controls must return to neutral. An active run, calibration, and diagnostics stay visible. Game rules and controls live in the const game definitions and use the same two-page guide before and during play.

## Saved records

The versioned 400-byte binary record encodes calibration, display settings, and slots indexed by stable game ID. It uses little-endian integers and a checksum, so malformed or incompatible data falls back to defaults. ESP32 writes and commits `record` in the `pixel32` NVS namespace. The simulator writes a unique temporary file in its working directory and replaces `pixel32.dat` after the write succeeds. The headless backend keeps the blob in memory. Scores prefer higher values and timed victories prefer lower values. Best-run seeds and stage counts are stored with the record.

Settings commit when leaving the menu. Scores and extraction progression commit when a run ends. Sokoban and BLADE also record a checkpoint when a stage is cleared. The score reset asks for confirmation and keeps calibration and display settings. Bad NVS initialization leaves flash intact. In SIGNAL LOST, purchases made in the dock apply immediately for that expedition and become persistent only after the next successful extraction.

