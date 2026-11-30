# PIXEL-32 — Complete implementation brief for AI coding agents

## 0. Your assignment

Act as the lead embedded C engineer, gameplay programmer, and test engineer. Implement PIXEL-32: a complete offline handheld gaming console, with one firmware image containing a reusable 2D game engine, a graphical game launcher, persistent settings/high scores, and 30 playable games. The physical controls and display are fixed below. This document is the source of truth; read it in full before editing code.

**This is an implementation task, not a request for a design-only response.** Inspect the repository, create or extend real source files, build, run tests, fix defects, and document what works. If the repository is empty, initialize the project. Work incrementally through the milestones, but do not stop after scaffolding, a plan, or one example game. Every required game must have actual playable gameplay, a win/loss or scoring loop, a restart path, and working launcher integration. Do not use empty stubs, fake tests, placeholder game screens, or fabricated build/hardware results. Keep existing working code where compatible with this brief. Do not overwrite unrelated user changes.

If an execution/session limit prevents full completion, leave the repository buildable, write a precise status and remaining work in `PROGRESS.md`, and report the exact next milestone. Never claim the full project is complete unless verified. Continue autonomously through safe implementation decisions; ask only when a real blocker cannot be resolved from the repository or these requirements. Do not flash a physical device, erase flash, install system-wide software, or push remote changes without the user's permission. Provide the commands instead.

## 1. Fixed hardware and wiring

Target: original ESP32 (Xtensa, ESP32-WROOM-32 / DevKit V1), not ESP32-S3/C3 or ESP8266. Assume 4 MiB flash and no PSRAM, but detect actual flash capacity and verify it before physical flashing. CPU up to 240 MHz. The nominal 520 KiB SRAM is not all available as heap. The game system must operate within measured available internal RAM.

- One 1.3-inch SH1106 OLED, 128 x 64 visible pixels, monochrome, four-pin I2C module (assumed).
- Two analog joysticks, each with 3V3, GND, XPIN, YPIN, SW; two analog axes and one click switch per joystick.
- Exactly two separate momentary push buttons: SELECT and START. The two joystick switches are L3 and R3, giving four digital inputs total.
- No ABXY, shoulder buttons, buzzer, speaker, SD card, extra display, battery circuitry, internet service, or additional controller hardware required. USB power and programming are sufficient. No Wi-Fi/Bluetooth in the initial firmware.

| Component | Terminal | ESP32 connection |
|---|---|---|
| OLED | VCC | 3V3 |
| OLED | GND | GND |
| OLED | SDA | GPIO21 |
| OLED | SCL | GPIO22 |
| Left joystick | 3V3 | 3V3 |
| Left joystick | GND | GND |
| Left joystick | XPIN | GPIO34 / ADC1_CH6 |
| Left joystick | YPIN | GPIO35 / ADC1_CH7 |
| Left joystick | SW | GPIO14 |
| Right joystick | 3V3 | 3V3 |
| Right joystick | GND | GND |
| Right joystick | XPIN | GPIO32 / ADC1_CH4 |
| Right joystick | YPIN | GPIO33 / ADC1_CH5 |
| Right joystick | SW | GPIO18 |
| START | contact 1 / contact 2 | GPIO25 / GND |
| SELECT | contact 1 / contact 2 | GPIO26 / GND |

Use GPIO numbers, not physical header positions. All grounds are common. Power joystick modules at 3.3 V; never apply 5 V analog output to the ESP32. For the assumed OLED module, use 3.3 V and ensure its I2C pull-ups connect to 3.3 V. If the module lacks I2C pull-ups, use suitable external pull-ups (e.g. 4.7 kΩ); internal pull-ups alone may be insufficient at 400 kHz. GPIO34 and GPIO35 are input-only and have no internal pull-ups; that is fine for analog axes. Configure SW, START, SELECT as active-low inputs with internal pull-ups. On a four-leg tactile switch choose contacts on opposite switched sides, verifying continuity rather than assuming leg orientation. No button series resistors are required for this wiring.

Physical placement (front view, not to scale, not pin order):

```text
+------------------------------------------------------+
|                 +------------------+                 |
|                 |  SH1106 128 x 64 |                 |
|                 +------------------+                 |
|     LEFT STICK                         RIGHT STICK   |
|       (L3)                                (R3)       |
|                 [SELECT]    [START]                  |
+------------------------------------------------------+
```

Both sticks should be reachable by the thumbs. Place START and SELECT centrally below the screen to reduce accidental presses. Do not require simultaneous stick motion and the same stick click for mandatory gameplay; alternatives/latching/auto-fire should make such actions practical. Document board-specific axis inversion and OLED orientation as settings, not rewiring requirements.

## 2. Technology and repository

Use C11 for all firmware and shared game code; ESP-IDF 5.4.x is the reference SDK (a compatible newer installed 5.x is acceptable if tested and documented). Use the ESP-IDF CMake build, FreeRTOS, modern I2C master driver, ADC oneshot driver, GPIO, esp_timer and NVS. Do not introduce Arduino, C++, Rust, a heavyweight game framework or external RTOS abstraction. Implement the SH1106 framebuffer driver and core game engine in project code. A small appropriately licensed font or SDL2 desktop dependency is acceptable; record license notices. No copyrighted game assets, ROMs, commercial source code, or copied sprite sheets. All games are original compact reimplementations/inspired-by variants; use original sprites and names where appropriate.

Desktop simulator: shared engine and game logic compiled on Linux with SDL2, software pixel scaling and keyboard/controller input; no ESP headers in portable code. A headless backend for tests must build without SDL2 or ESP-IDF. SDL2 simulator is a required deliverable, not an extra hardware requirement.

Suggested structure (adapt to existing repository if justified):

```text
AGENTS.md
README.md
PROGRESS.md
CMakeLists.txt                    # ESP-IDF project entry
sdkconfig.defaults
partitions.csv
main/                             # app_main, ESP startup glue
components/
  pixel_core/                     # portable engine and public headers
    include/pixel/
    src/                          # renderer, input, game loop, arena, RNG, math
  pixel_games/                    # one .c module per game + registry
    src/
  pixel_platform_esp32/           # I2C OLED, ADC, GPIO, timer, NVS, diagnostics
desktop/
  CMakeLists.txt                  # standalone host build
  platform_sdl.c
  platform_headless.c
  main.c
assets/                           # tiny original 1-bit assets; compiled const
tests/                           # portable unit/integration tests (no ESP SDK)
docs/                            # wiring, controls, architecture, testing
```

Each module must have a clear responsibility and explicit CMake dependencies. Register all source modules explicitly or through a reliable build mechanism. Use fixed-width integer types, bounds checks, `const` ROM data, sensible naming, and short focused functions. Avoid per-frame malloc/free and large stack arrays. Do not duplicate game logic across backends. Keep public headers self-contained and avoid unnecessary global variables.

## 3. Display and rendering

Implement `sh1106_init`, `sh1106_set_contrast`, `sh1106_set_orientation`, `sh1106_present`, and clean error handling. Use 7-bit I2C address 0x3C by default; probe 0x3C and 0x3D at startup or provide an override. Default bus 400 kHz with a configurable 100 kHz fallback. Use finite transaction timeouts; log failures without continuously spamming serial. If neither address responds, report a clear hardware error and allow retry or safe idle, not an endless busy loop.

The SH1106 controller has 132 columns of RAM, of which the module exposes 128. Typical visible-column offset is 2; make this configurable (0–4). Use page addressing (8 pages, 8 vertical pixels per byte), set page and low/high column address commands for each transfer, command control byte 0x00, data control byte 0x40. Do not copy SSD1306 horizontal-address-mode commands blindly. Implement the module's appropriate initialization (display off, multiplex 63, start line/offset, segment/COM direction, normal display, contrast, clock, power/DC-DC as appropriate, display on). Verify on actual hardware; document orientation options and test borders to detect column offset errors. Do not claim a generic init sequence is guaranteed for all SH1106 boards.

Framebuffer: `uint8_t pixels[1024]`, index `x + 128 * (y >> 3)`, bit `1u << (y & 7)`. Clip every operation to 0..127 / 0..63, including negative coordinates. Provide clear, set/get pixel, invert pixel, horizontal/vertical line, Bresenham line, rectangle/fill, circle/fill, triangle, 1-bit sprite blit (transparent/opaque/XOR as appropriate), text, number rendering, text measurement, clipping rectangle, and camera/world-to-screen helpers. Use a compact 3x5 and/or 5x7 font with needed ASCII. All assets `static const`, no full RGB buffers on ESP32. Use patterns, outlines, solid fills and brief flashes rather than colors to identify entities. Avoid relying on rapid flicker or text too tiny to read.

Frame presentation: compare to a previous 1 KiB buffer or track dirty pages/ranges; send full changed pages initially, optionally optimize contiguous spans. Full frame at 400 kHz requires roughly 23 ms of wire time before overhead, so 30 FPS is a target rather than a guarantee. Use 20–30 FPS fallback if bus timings demand it; never change game speed with display frame rate. Desktop must render the same 1-bit framebuffer, nearest-neighbor scale (e.g. 6x), black background and readable white pixels. No extra virtual screen space for game mechanics.

## 4. Input contract and system controls

Read four ADC1 channels via `adc_oneshot` at a regular cadence (target 100 Hz or more as feasible), with suitable attenuation for the joystick voltage range. The ESP32 ADC may saturate near the supply rails; use measured raw endpoints, not an assumption that 0–4095 maps linearly to 0–3.3 V. Sample/average or use a short median filter to reduce noise. Do not use blocking delays for debounce or calibration. Maintain measured min, center, max per axis; normalize each side of center separately, clamp to [-1,+1], invert configured axes, then apply radial deadzone (~0.18, adjustable) and rescale magnitude. Define positive X right and positive Y down in logical screen coordinates. Provide optional digital 4-/8-way direction conversion with hysteresis (e.g. enter 0.55, release 0.35), deterministic tie-breaking, and held-direction repeat for menus (initial 300 ms, then 120 ms). Avoid diagonal speed boost by normalizing direction vectors where appropriate.

Calibrate at first boot via guided UI: release sticks for neutral sampling, move both sticks through full travel, return to center, review/save. Provide defaults and a skip/recalibrate option; reject invalid or tiny ranges. Store valid calibration in NVS. Allow inversion of all axes and adjustable deadzone. Never silently recenter a held stick. A diagnostic screen displays raw ADC values, normalized axes, digital switches and frame timing.

All four digital switches: active low, software debounce approximately 20 ms using monotonic timestamps. Track `held`, `pressed`, `released`, hold duration, and one-shot long press. Preserve transitions between simulation ticks and deliver each edge only once. Prevent held inputs from leaking between launcher, pause overlay and games; wait for release before accepting a new confirm/action. Never allow one held button to repeatedly open/close a menu. START and SELECT are reserved to the system and are never required as gameplay buttons.

```c
// Illustrative contract; refine without changing semantics.
typedef struct { bool held, pressed, released, long_pressed; uint32_t held_ms; } Button;
typedef struct { float x, y; Button click; } Stick;
typedef struct { Stick left, right; Button start, select; } InputState;
```

Universal behavior:
- Launcher: left stick up/down selects games; left/right changes category (or cycles category with SELECT short release); START or L3 confirms/launches; SELECT backs out of submenus.
- Gameplay: START press opens pause; START press resumes when pause overlay is on Resume/default state. SELECT short release during gameplay opens a compact controls/help overlay (does not change game state); SELECT held 1.5 s opens system menu once. Suppress short action after long press. Pause freezes simulation and game timers, not input/rendering. Never make a game intercept these controls.
- Pause/system menu: Resume, Restart, Controls, Settings, Exit to Launcher. Left stick navigates, START or L3 confirms, SELECT returns. Restart/Exit require confirmation if progress would be lost. Restart destroys and recreates active game state with documented same/new seed policy.
- Game over or victory: show score/result, high score where applicable, Retry and Exit options. START confirms, SELECT returns; clear any button held when entering result scene.
- Each game uses only left stick, right stick, L3 and R3. Display exact game controls on a pre-play info page; optional controls must have an alternative or not be necessary to complete the game.

Simulator keyboard defaults: WASD left stick, arrow keys right stick, Q=L3, E=R3, Enter=START, Backspace=SELECT; optionally support SDL gamepad sticks/clicks. Handle focus loss by clearing input to neutral. Document mappings.

## 5. Engine architecture and execution model

One persistent engine instance, one active game. All game code and immutable assets reside in the single application image; allocate only the active game's mutable state. Do not put large mutable state arrays in each game's static globals (they accumulate in BSS even while inactive). The launcher is an engine scene, not an OS or separate executable. No dynamic firmware loading, runtime scripting, or flashing a game individually.

Create a hardware abstraction (`PlatformOps` or similar): time, input sample, present framebuffer, load/save settings and high scores, logging/diagnostics. ESP32, SDL and headless backends implement it. Portable engine owns clock, fixed tick, scene transitions, active game, renderer, input state and arena. Games receive only the necessary context; they must not call ESP GPIO, I2C, FreeRTOS or SDL directly.

Use a fixed simulation step (e.g. 60 Hz) and an independently paced display (target 30 Hz). Use monotonic microseconds, an accumulator, limit elapsed-time spikes and cap catch-up (e.g. 4 ticks per render) with diagnostic tracking; no infinite catch-up or unbounded loop. Edge input consumed at most once, held axes available each tick. Time-critical gameplay uses integer tick counts or fixed delta; never `delay()` or busy-wait in game logic. If synchronous I2C makes input/update timing poor, use a bounded double-buffer display worker or adjust presentation cadence; do not prematurely introduce multitasking. Yield to FreeRTOS; avoid watchdog starvation. All game state changes on one owner task. If a worker is introduced, it only owns its buffer/IO, with explicit synchronization and no access to active game state.

Provide portable utilities: seeded PRNG (e.g. xorshift32 with nonzero seed), bounded random sampling, vectors, clamp, interpolation, AABB/circle/segment collisions, swept or substep collision for fast objects, tile grid and flood fill/BFS, compact bitsets, particle pool, timers/cooldowns, text UI, camera, sprites and simple animation. Use bounded entity arrays and free-slot/pool allocation, deterministic update order, explicit despawn policy at capacity. Use fixed point or floats based on measurement; ESP32 can handle simple float math. Use squared distances and precomputed lookup tables only when useful. Do not implement a full ECS, physics engine or RTOS scheduler unnecessarily.

Game interface example (actual signatures may evolve consistently):

```c
typedef struct GameContext GameContext;
typedef struct Renderer Renderer;
typedef struct GameDef {
    uint16_t id;                // permanent ID for saves
    const char *title;
    const char *category;
    const char *description;
    const char *controls;
    size_t state_size;
    size_t state_align;
    bool (*init)(GameContext *, void *state, uint32_t seed);
    void (*update)(GameContext *, void *state, const InputState *, float dt);
    void (*render)(const GameContext *, const void *state, Renderer *);
    void (*destroy)(GameContext *, void *state);
} GameDef;
```

Use a `const GameDef *const registry[]`, stable IDs listed below, no dynamic registration. Every game has a clear initial state, update, render, finish/retry and destroy behavior. Engine-level `game_finish(score, outcome)` or equivalent requests a deferred transition; games must not free themselves or switch scenes in their update callback. Render should not mutate simulation state or consume simulation RNG. On launch: clear pending events, reset arena, allocate zeroed aligned state, call init, handle failure gracefully, then activate. On exit: call destroy, stop/cancel any owned resources, invalidate pointers, reset arena, return to launcher. Pause retains state; restart follows normal cleanup/init path. No game-specific tasks in baseline.

### Memory budgets and flash

- Target a 64 KiB reusable game arena allocated once from internal 8-bit-accessible RAM (or aligned static storage only if linker/RAM measurements justify it). Support alignment, integer-overflow-safe size arithmetic, zero allocation, high-water tracking and clean failure. No per-object free required. Reset only after game teardown. Allow configuration to reduce or increase budget based on measurements; never assume 64 KiB allocation always succeeds. No PSRAM required.
- Aim for active game <=64 KiB including snapshots, maze data, entities and temporary scratch; leave headroom in arena. Shared renderer ~2 KiB including optional previous buffer. Keep task stack and global data modest; monitor minimum stack and free heap. Aim to retain at least 32 KiB free internal heap at worst observed point, with a reasonable largest free block; report actual values and adjust rather than treating estimate as guaranteed. No unbounded allocations or recursion on ESP32.
- Custom 4 MiB partition table, no OTA for this baseline: `nvs` at 0x9000 size 0x6000, `phy_init` at 0xF000 size 0x1000 (only if needed; reserving is fine), `factory` at 0x10000 size 0x300000 (3 MiB), remaining 0xF0000 unallocated or a documented optional data partition. This assumes default partition-table offset 0x8000. Verify offsets/non-overlap/alignment with ESP-IDF tooling. No need for SPIFFS/LittleFS; NVS covers settings and scores. Set custom partition table and 4 MiB flash in `sdkconfig.defaults`; verify detected actual chip capacity before flash. This sacrifices conventional dual-slot OTA.
- Aim for firmware under 2 MiB with all 30 games enabled; hard limit is configured 3 MiB app slot. Measure actual `.bin`, `idf.py size`, `size-components` and map-file sections; optimize based on data. Do not claim estimates are actual sizes. Build release with size optimization and disable unused networking/debug features as appropriate, while retaining useful diagnostics.
- Track `heap_caps_get_free_size`, minimum free, largest free block (internal/8-bit), task stack high-water, arena high-water, frame time and display errors. Report boot and per-game results in diagnostics and test docs.

## 6. Launcher, UI, persistence

Boot: initialize platform and storage, show a short nonblocking PIXEL-32 splash, calibrate if needed, then launcher. A startup diagnostic option (e.g. SELECT held at boot) may open settings, without using reset/boot strap pins. If calibration or NVS is corrupt, fall back safely with a clear warning. Never require internet.

Main screen fits 128x64: 7–9 px title header (`PIXEL-32` + index), ~42 px content area with selected game title, category, compact original 32x24 preview or small list, footer `START:PLAY SEL:CAT` (or fitting abbreviations). Use actual font measurement, wrap/truncate text gracefully, and avoid overlap. Categories: Classic, Puzzle, Arcade, Action, Simulation, Original, plus All. Maintain selection across returning from games. Provide per-game info screen (controls, objective, best score), category browsing, settings and diagnostics. A straightforward text list is acceptable if previews are implemented as tiny original icons and space is constrained. Do not build animated demos of all games in background.

Settings: display contrast, orientation, axis inversion, deadzone, calibration, view/reset scores with confirmation, about/diagnostics. No audio menu because no buzzer. Store compact versioned records in NVS (`pixel32` namespace, keys within NVS length limits); use permanent numerical game IDs. Record best score/time, completed stages and only small unlocks/progression where a game calls for it. Best times compare lower-is-better; scores higher-is-better. Keep RAM dirty flags and commit on meaningful changes, result screens or menu exit, not each frame. Handle missing/corrupt data and write errors gracefully. Do not erase all device NVS automatically unless explicitly approved; use namespace-specific reset where possible. Desktop stores equivalent records in a local versioned file using safe temp-and-rename writes. Headless uses in-memory storage. Full mid-game save/resume is not required; document this. Save procedural seed for optional replay where applicable.

## 7. Required games — implement all 30

All game specs below are intentionally compact versions designed for 128x64. Do not attempt full commercial ports. Use procedural content and original simple graphics. Prefer clear silhouettes and readable HUD (usually top 7–9 px with remaining gameplay area; full-screen games may overlay corners). All games must support the universal pause, restart, help and exit system. Use stable IDs exactly as given. For each game implement a short tutorial/info text, initial difficulty, progressive difficulty, clear end or repeatable win/score loop, and a meaningful test of its distinctive mechanic. LS=left stick, RS=right stick, L3/R3=stick click. Stick directions use edge/repeat where needed. No extra buttons.

### 01 — Snake (Classic)
- Goal: eat food, grow and beat high score; wall or body collision loses. Grid ~31x13 at 4 px/cell, HUD outside grid. Start length 3, speed ramps with food.
- LS digital 4-way direction, reject direct reversal; RS/L3/R3 unused. Queue one legal turn per movement step. Use a circular array of occupied cells and occupancy bitset; permit moving into a vacating tail on non-growth steps. Spawn food only on free cells using bounded sampling or scan. Full board wins. Score food count.
- Test reversal, tail exception, growth, no free-cell win, food never on body.

### 02 — Tetris-style Blocks (Classic)
- Goal: clear rows and survive falling blocks. 10x20 board at 3 px/cell (30x60) with side HUD for score, next and hold. Seven tetromino types, seeded 7-bag, lock delay, simple documented wall kicks and ghost outline.
- LS left/right shifts, down soft drops; RS left/right flick rotates counterclockwise/clockwise (edge/repeat), L3 holds/swaps once per piece, R3 hard drops. Spawn collision ends game. Clear complete rows and compact board. Gravity accelerates every 10 lines; score singles/doubles/triples/quads.
- Test rotation near walls, row compaction, 7-bag, hold limit, top-out and hard drop.

### 03 — Pong (Classic)
- Goal: first to 7 points, solo vs adjustable AI or local two-player using the same device. LS Y moves left paddle, RS Y moves right in two-player; in solo AI uses bounded reaction speed. Choose mode with L3/R3 on info/pre-game screen or LS and confirm L3. Serve automatically after short countdown.
- Ball reflects off walls/paddles; vary bounce angle by impact offset, clamp speed, ensure it cannot tunnel. Score when ball passes a side; reset rally. Solo best streak/wins.
- Test reflection, scoring once, speed cap, AI reachability.

### 04 — Breakout (Classic)
- LS X moves paddle, R3 launches attached ball; after losing a ball auto-serve after countdown or click. Three lives, bricks arranged in rows, stage clears advance to harder layout. Ball collision with paddle and bricks, angle from paddle hit, bounded speed. Use grid bricks and swept/substep movement. Score bricks and stages.
- Test one brick removed per valid impact, life loss, last brick transition.

### 05 — Space Invaders (Classic)
- LS X moves ship, RS up auto-fires while held, R3 fires as alternate. L3 optional shield burst with cooldown. Invader grid moves horizontally, steps down at edges, periodically shoots; destructible shields optional. Player bullets remove invaders; enemy bullets or invasion of bottom cost lives/end. Waves accelerate. Score enemies/waves.
- Test formation edge reversal/down step, bullet collisions, wave clear.

### 06 — Pac Maze (Classic)
- Compact original 15x7 or larger scrolling tile maze, connected corridors, dots, power pellets, up to 3 ghosts. LS 4-way movement with buffered turns at junctions. No mandatory clicks. Ghosts alternate chase/scatter and frightened states using bounded BFS or junction heuristic. Power pellet temporarily reverses danger. Clear all dots to advance; 3 lives. Score dots/ghosts.
- Test all dots reachable, turns buffered, power timing, ghost collision states.

### 07 — Flappy Flyer (Classic)
- R3 or upward LS flick flaps; gravity, vertical velocity cap, scrolling paired obstacle columns with reachable gaps. Pass gap = point; collide or leave bounds = game over. Increase speed gradually and keep minimum viable gap based on physics. Original bird icon.
- Test one score per pipe, gap generation bounds, collision and flap edge.

### 08 — Doodle Jump-style Jumper (Arcade)
- LS X moves horizontally; automatic bounce when landing from above on platforms. Optional RS aim or R3 boost with limited charge, not needed to play. Horizontal wrap, camera follows rising player, procedural platforms generated above with attainable spacing. Crumbling/moving platforms at higher difficulty. Falling below viewport loses. Score maximum height.
- Test downward-only landing, reachable generation, camera and recycling.

### 09 — 2048 (Puzzle)
- 4x4 board rendered as numbers (4 columns ~30 px each, 4 rows ~13 px), LS directional edge moves tiles. Merge identical neighbors once per move in direction order; add 2 (90%) or 4 (10%) only after valid move. Win at 2048 with optional continue; no moves ends. L3 optional undo of one move including RNG state if implemented. Score merge totals.
- Test [2,2,2,2] -> [4,4,0,0], no double merge, unchanged move no spawn, full board loss.

### 10 — Minesweeper (Puzzle)
- Grid ~15x9, each cell 6 px; LS moves cursor (repeat), L3 reveals, R3 toggles flag. First reveal always safe (prefer safe neighboring region when feasible). Place fixed mine count using seeded sampling, flood fill zeros with bounded queue. Show numbers 1–8, flags, covered cells and mine count. Reveal all non-mines wins, mine reveal loses; best time.
- Test first-click safety, correct adjacency, flood-fill bounds, flags and win.

### 11 — Sokoban (Puzzle)
- LS moves on tile grid, pushes one crate at a time into free space; L3 undo (bounded history), R3 optional level restart via confirmation or hint. Include at least 10 original small levels validated as solvable, or generate via reverse pulls from solved layouts and verify. Goals outlined, crates filled, player distinct. All crates on goals wins; track moves and level progression.
- Test illegal double-push, undo, target completion, solvability of included levels.

### 12 — Frogger-style Crossing (Arcade)
- LS 4-way grid hop, repeat limited to deliberate timing. Road lanes with moving hazards, river lanes with floating platforms, safe rows. Landing on river without platform loses; attached platform carries player. Reach marked home slots to complete stage; three lives, increase speeds. Score homes/stages.
- Test lane wrapping, carry, collision, distinct homes and stage completion.

### 13 — Asteroids (Arcade)
- LS X rotates ship, LS up thrusts, inertia and wrap; RS points in a firing direction and auto-fires beyond deadzone (optional classic forward shot R3). L3 hyperspace/boost with cooldown. Asteroids split into smaller rocks; bounded pools, spawn away from player. Three lives with respawn invulnerability, clear waves. Score rocks.
- Test wrap collision, split at capacity, fire cooldown, respawn protection.

### 14 — Maze Escape (Puzzle)
- LS 4-way moves one cell at a time. L3 toggles optional sprint, R3 uses limited hint (penalize score). Generate a perfect maze with iterative randomized DFS using explicit bounded stack, walls as four-bit flags, reciprocal wall removal. Start and exit connected, preferably choose distant exit using BFS. Begin 15x7 full-screen, larger scrolling maps later (e.g. up to 31x15), optional fog mode and time limit as separate difficulty. Hint uses BFS shortest path; save seed and best time. Reach exit wins; next level new seed.
- Test every cell reachable, no invalid boundary openings, reciprocal walls, perfect maze edge count N-1, deterministic seed, exit reachable across many seeds. No recursion required.

### 15 — Battle City-style Tanks (Action)
- LS drives tank, RS aims and auto-fires, L3 boost, R3 special shot with cooldown. Tile arena: destructible brick, solid walls, friendly base. Enemy tanks navigate with simple BFS/waypoints and shoot. Protect base while surviving waves; base destroyed or lives exhausted loses. Clear waves advances. Score enemy kills and base health.
- Test wall destructibility, base hit, tank collision, bounded path search.

### 16 — Lunar Lander (Simulation)
- LS X rotates craft, LS up controls thrust proportional to deflection, L3 optional stabilizer consumes fuel. Gravity, velocity, angular motion; generated terrain with guaranteed landing pad. Land within pad, upright and below horizontal/vertical speed limits to win; hard impacts crash. Fuel depletes only on thrust; score remaining fuel and landing quality. Multiple terrain stages.
- Test gravity/thrust, safe vs unsafe landings, fuel limits and pad generation.

### 17 — Pocket Artillery (Simulation)
- Turn-based two tanks on destructible heightmap terrain, solo AI or local pass-and-play. LS X adjusts angle, RS Y adjusts power; R3 fires once, L3 cycles 2–3 weapon types (standard, heavy, optional split). Show angle/power/wind/HP. Projectile gravity and wind, crater modifies heightmap, explosion damages by radius, tanks settle on new terrain. Turn changes after resolution, bounded shot lifetime; first defeated tank loses. AI samples limited trajectories; no endless calculation.
- Test projectile arc, crater bounds, damage falloff, one turn per shot, AI termination.

### 18 — Vector Arena (Geometry Wars / Robotron-inspired; Action)
- LS movement, RS directional auto-fire, L3 dash, R3 emergency bomb with limited charges. Arena 128x~55, enemy archetypes chase, charge and shoot; spawn from edges away from player, wave timer and gradual difficulty. Bounded bullets/enemies/particles; visual patterns distinguish types. HP or lives; score kills/waves. Aim independent from movement, no mandatory extra buttons.
- Test aim direction/deadzone, bullet cooldown, dash invulnerability, spawn safety/capacity.

### 19 — Downwell-style Descent (Action)
- Vertical scrolling shaft with platforms, enemies and hazards. LS X moves, RS down auto-fires downward while airborne, R3 alternate shot, L3 short jump from platform (or wall kick if designed). Gravity; shots give small recoil, limited ammo refills on safe landing. Procedural chunks must include accessible landings and safe routes. Kill enemies by shooting or stomping, collect pickups, choose upgrades between depth stages. HP depletion loses; score depth/kills.
- Test landing/refill, shot recoil/ammo, reachable chunks, camera recycling.

### 20 — Horde Survivor (Vampire Survivors/Brotato-inspired; Action)
- LS movement, automatic nearest-enemy attack if RS neutral; RS overrides aim, L3 dash, R3 optional special cooldown. Enemies spawn in waves, drop XP; collect to level up and choose 1 of 3 upgrades with LS and L3 confirm on frozen upgrade overlay. At least 6 meaningful upgrades (damage, fire rate, speed, piercing, range, healing/HP). Survive a 5-minute run or endless after victory. Bounded enemies and pickups; combine pickups at capacity instead of unlimited growth.
- Test upgrade application once, pause during choice, spawn caps, victory timer.

### 21 — Raycast Dungeon (Wolfenstein-inspired; Action)
- First-person 2.5D raycaster with 2D tile world, 128 columns or 64 rays doubled for performance. LS Y forward/back, LS X strafe, RS X rotate; L3 interacts with doors/picks up keys, R3 shoots; optional RS Y unused. DDA grid raycast with bounded steps, perpendicular distance correction, simple stipple/stripe wall shading, depth buffer for enemy sprites; collision against map tiles. Maze has reachable key/exit, 1–3 enemy types, health/ammo pickups. Reach exit alive wins. No true 3D meshes or textures required.
- Test DDA axis-aligned rays, distance correction, wall collision, occlusion, key/door progression.

### 22 — Stilltime (Superhot-inspired; Action)
- LS moves, RS aims/auto-fires, L3 short dodge, R3 optional single-shot mode toggle or reload. World advances only when player moves/aims or shoots, with small idle time scale (e.g. 0.05) to prevent deadlock; player and system UI remain responsive. Enemies and bullets use scaled time consistently. One-hit or small-HP encounters, 5 compact procedural/handmade arenas. Clear room advances; hit loses/restarts. Score time/levels.
- Test time scale stationary/moving/shooting, slow projectile movement, no pause-time leakage.

### 23 — Portal Link (Portal-inspired 2D; Puzzle)
- Top-down tile puzzles rather than full 3D. LS moves, RS aims cardinal/8-way cursor, L3 places portal A, R3 portal B on designated surfaces. Both portals linked; entering one exits at other, orientation transforms movement; cooldown until leaving exit prevents oscillation. Push crates onto switches, cross hazards/gaps, unlock exit. At least 8 original solvable levels including portal-only route, crate/switch and one-way obstacle. Track moves/time. Optional aim latching allows release stick before click.
- Test invalid portal placement, link activation, exit safety, no immediate reentry, level solvability.

### 24 — ECHO (Original; time-loop twin-stick shooter)
- Goal: survive waves while using and avoiding your own past actions. LS moves, RS aims/auto-fires, L3 dash, R3 spends energy to delete oldest echo. Every 10 seconds, the completed interval becomes an echo that repeatedly replays that interval while the real player continues. Echo shots can hurt enemies AND the real player, but real shots cannot hurt self. Echo bodies are intangible, with dotted sprites; limit to 5 echoes and remove oldest at cap. A new interval starts immediately, not a reset of the arena.
- Store actual sampled positions and quantized aim/fire-event bits at ~30 Hz (300 samples/interval), including dash positions if relevant; do not store entire world or replay raw input against changed collisions. Interpolate render positions or advance replay index at fixed cadence; spawn a shot only once for each recorded fire event on each playback cycle. Echo bullets obey current arena collision rules. Use a ring/pool of bounded tracks; budget e.g. 6 bytes/sample x 300 x 6 tracks = ~10.8 KiB, verify actual struct packing. Echo removal must not leave stale references. Enemies spawn away from player. Victory after 6 intervals/60 seconds, optional endless mode. Score survival and kills.
- Test exact 10 s boundary, recorded trajectory replay, friendly-fire collision, single fire event per replay sample, echo cap/eviction, pause freezes recording and playback, no stale pointer after reset.

### 25 — ABYSS (Original; sonar exploration horror)
- Goal: retrieve 3 artifacts in a dark underwater cave and return to the starting airlock. LS moves submarine with mild inertia, RS points a short flashlight cone (latch last direction), L3 sonar, R3 torpedo along last aim. Oxygen, battery, hull, ammo. Sonar consumes energy, expands a circular reveal wave, marks cave walls/items/creatures briefly, and alerts enemies within hearing radius. Flashlight and sonar are intentionally the only ways to see most of the cave; display nearby collision warning to prevent unfair unseen hazards.
- Generate connected cave/tile map with bounded random walk or maze plus rooms; verify reachable artifacts and return path with BFS, add safe starting zone. Use explored/visible flags and per-tile expiry or pulse-time math; render only current illumination plus optional dim/stipple memory. Enemies have wander/investigate/chase/retreat states; update path occasionally, not every frame. Oxygen budget must allow plausible round trip. Provide scattered battery/oxygen pickups if needed. Win at airlock with all artifacts; lose if oxygen or hull reaches zero. Score loot and remaining resources.
- Test connectivity, sonar reveal radius/expiry, sonar attraction, resource bounds, return-to-airlock win and oxygen failure.

### 26 — BLADE (Original; timing-based boss combat)
- Goal: defeat 3 bosses in order without grinding. Side-view arena with player and boss silhouettes, health and posture bars. LS X moves; LS up optional jump if needed, RS flick attacks left/right or uses directional slash; L3 dodge, R3 parry. Attack direction can be latched; never require pressing a moving stick to parry. Telegraph enemy windups visually (e.g. outline, weapon pose, distinct warning glyph), no sound required. Keep player input responsive while animating.
- Explicit FSM for player and boss: idle, windup, active, recovery, stagger, dead; fixed-tick frame data and hitbox windows. Parry has short active window (~100–150 ms starting value), dodge has limited i-frames, both have recovery/cooldown. Distinguish normal/parryable from unblockable/dodge-only attacks using distinct symbols. Successful parry increases boss posture; break posture triggers stagger and next attack execution or automatic finisher. Bosses: Guardian (slow telegraphed strikes), Duelist (two/three-hit combos), Sentinel (phase change, ranged shockwave). Increase difficulty via patterns, not unreadable speed. Checkpoint/retry each boss, score wins and time. No mandatory extra buttons.
- Test hit once per attack, parry boundaries, i-frames, posture break, phase transition, telegraph always precedes active hit, boss victory.

### 27 — TETHER (Original; two-body physics puzzle)
- LS controls body A, RS controls body B independently; L3/R3 toggle each body's anchor/brake (optional for early levels). Bodies linked by elastic energy cable. Both must reach marked exit(s). Cable tension increases beyond rest length and breaks above threshold sustained ~0.3 s; tension indicator visible. Cable can cross/activate line switches, trap simple enemies or pull light objects; walls block bodies. Use spring-damper with fixed dt, capped force and bounded velocity; resolve circle/tile collision after motion. Start with a straight cable (no wrapping around obstacles) and explicitly design levels so cable can pass designated walls or cannot cross solid walls according to one documented consistent rule. Do not claim realistic rope physics.
- At least 10 original levels: simple synchronized movement, narrow paths, two pressure switches, cable switch, anchor/pull, moving hazards. Ensure solo play with two sticks possible; optional two-player sharing. Restart on break/hazard. Score time/levels.
- Test tension bounds, break delay, anchor behavior, segment/switch collision, both exits required, level layouts solvable.

### 28 — TIME DEBT (Original; time manipulation survival)
- LS moves, RS aims/auto-fires, L3 toggles freeze (limited max duration), R3 rewinds personal position/velocity up to 2 seconds to a valid recorded location. Every second of enemy time prevented adds debt (e.g. 1s freeze = 1s at 2x enemy speed later); rewind adds a fixed or proportional debt. After freeze ends, repay automatically during a short enforced fast-world phase; no new freeze during repayment, maximum debt cap, UI shows debt and phase. Player movement and UI remain normal; enemy/bullet simulation uses scaled time and collision substeps. Use explicit NORMAL/FREEZE/REPAY states.
- Maintain bounded ring of player-only snapshots (position, velocity and timestamp at 30 Hz); do not rewind enemies, score, RNG, ammo or pickups, which would create exploits. If past position is blocked or invalid, select closest safe snapshot or reject without charging. Rewind cannot restore health or erase debt. Survival arena with escalating enemies, 90-second win, optional endless; score kills/time.
- Test debt accounting, freeze/repayment transitions, speed scaling, bounded snapshot wrap, safe rewind, pause does not change debt, no health/item duplication.

### 29 — SIGNAL LOST (Original; space extraction survival)
- LS moves, RS aims/auto-fires, L3 interacts with loot/doors/extraction (context-sensitive and visible prompt), R3 dash or emergency ability. Explore abandoned station rooms from a docking bay. Limited suit battery/fuel, health, ammo and inventory capacity. Collect cargo and return to bay to extract; death loses that run's cargo but retains previously banked resources. Explicitly distinguish carried and banked loot. Optional early extraction after minimum goal, better rewards for deeper rooms.
- Generate bounded connected room graph with corridors and tile obstacles; verify paths from dock to loot, avoid enemy spawns at dock. Use scrolling tile camera or room-at-a-time view; keep map small (e.g. 7–12 rooms). Enemy FSM (patrol/chase/attack), simple loot rarity, consumable pickups. Between runs offer 3–4 upgrades (health, battery, inventory, weapon) paid from banked loot; persist only progression and best score after successful extraction. Goal: extract target value, unlock next difficulty, or clear 3 expeditions. No external backend.
- Test map connectivity, inventory cap, extraction commits once, death does not bank cargo, upgrade cost and persistence, safe dock.

### 30 — ORBITAL (Original; gravity combat)
- LS controls thrust vector, RS aims projectile direction, R3 fires (or RS auto-fire with R3 weapon burst), L3 boost. Ship retains momentum with slight drag if needed. Planets exert gravity proportional to mass and inverse squared distance, with minimum radius/softening and acceleration cap to avoid singularities. Bullets and enemies obey same planet field. Use semi-implicit Euler at fixed timestep, optional substeps for high speeds; collide against planet radius. Bounded arena wrap or hard bounds, document consistent choice. Fuel for thrust/boost; orbiting/coasting costs little/no fuel. Enemies pursue with limited thrust, spawn safely. Clear enemy waves, collect fuel, avoid planetary collision. Score kills/waves and remaining fuel.
- Test finite acceleration near center, symmetric pull, fuel consumption, trajectory bending, collision, bounds and wave progression.

## 8. Earlier brainstorm ideas — expansion pack (optional after all 30 are complete)

These seven additional ideas appeared in the broader brainstorming, but are outside the agreed 30-game baseline. Do not sacrifice correctness or memory to add them before the baseline passes acceptance. If explicitly asked to implement the expansion, add stable IDs 31–37 and extend tests/launcher/docs. No extra hardware.

| ID / game | Controls | Minimal implementation |
|---|---|---|
| 31 Precision Dash (Celeste-like) | LS move, L3 jump, RS direction latched, R3 dash | Tile platformer with coyote time, jump buffer, one air dash refilled on ground, spikes and 8 short rooms. Reach exits; reset quickly on death. |
| 32 One Hit (Hotline Miami-like) | LS move, RS auto-fire/aim, L3 interact, R3 dodge | Top-down rooms, one-hit combat, sight/hearing AI, ammo pickups, fast retry, clear all enemies in room. |
| 33 Tiny Transit (Mini Metro-like) | LS cursor, RS route/cycle, L3 add connection, R3 remove | Growing graph of stations, route capacity and trains, passengers by destination; overcrowding timer ends run. |
| 34 Worm Artillery | LS angle, RS power, L3 select unit/weapon, R3 fire | Reuse artillery terrain/physics with 2–3 units per team, turn timers, HP, pass-and-play or bounded AI. |
| 35 Starship Crisis (FTL-like) | LS select subsystem, RS select target, L3 assign crew/power, R3 confirm attack | Compact subsystem grid, energy budget, enemy attack, repair/fire events, room-to-room progression. |
| 36 Tiny Miner (Terraria-like) | LS move, RS aim tile, L3 mine, R3 place | Small procedural 2D tile world, mining resources, inventory, basic crafting and hazards; reach resource goal. |
| 37 City Dash (mini GTA-like) | LS drive, RS aim/navigation, L3 interact, R3 boost/brake | Top-down scrolling road grid, timed delivery missions, traffic avoidance and simple pursuit, score deliveries. |

## 9. Implementation milestones — execute in order, keep builds working

1. **Repository and tooling:** inspect existing files, check compiler/SDK/SDL2 availability; pin/document supported versions. Create build structure, platform interface, headless test runner, warnings and README skeleton. Build a trivial host target and ESP image if SDK exists. Record unavailable tooling rather than pretending it ran.
2. **Hardware foundation:** implement ESP display, input and timing, NVS, framebuffer/test patterns and diagnostics. Add SDL2 and headless backends. Hardware smoke mode draws borders, diagonal lines, text, 4 joystick axes and 4 button states; allow exit to launcher. Compile host and ESP targets. Physical testing is a user step unless device access is explicitly authorized.
3. **Engine and launcher:** arena, input events, fixed-tick simulation, registry, pause/help/result scenes, settings, score persistence, rendering primitives. Implement Snake and Tetris first as vertical slices to validate lifecycle. Add Maze Escape to validate shared RNG/BFS. Test repeated game switches and pause/resume before growing game list.
4. **Complete classics/puzzles (IDs 01–14):** implement remaining games, unit tests, playthrough checks and controls descriptions. Test on exact 128x64 simulator view. No placeholders in enabled registry.
5. **Advanced arcade/simulation (IDs 15–23):** reusable projectile/collision/tile utilities, pathfinding, procedural maps and raycaster. Test entity limits and frame budget.
6. **Original games (IDs 24–30):** implement each distinctive mechanic, difficulty, clear finish/retry and stress tests; keep all states inside arena. Pay special attention to replay/time mechanics and deterministic tests.
7. **Integration and optimization:** all 30 visible and playable in one build; settings/high scores across restarts; run full host tests, sanitizers, release ESP build, measure flash and RAM. Optimize only measured bottlenecks. Fix blockers before claiming done.
8. **Delivery:** README setup, pinout/placement, complete game controls and mechanics, architecture, actual build sizes, limitations, manual hardware checklist, `PROGRESS.md` status, reproducible commands. Include exact files changed and tests actually executed in final agent response. Optional expansion only after baseline.

## 10. Build, test and verification requirements

Provide simple commands that work from repository root (adjust paths if existing layout differs; document any changes). Reference environment: Linux/Fedora desktop and ESP-IDF 5.4.x.

```bash
# ESP-IDF shell, after installing SDK according to official documentation
source "$HOME/esp/esp-idf/export.sh"   # example path; use actual installed path
idf.py set-target esp32
idf.py build
idf.py size
idf.py size-components
# User runs these only after verifying wiring and selecting actual serial port:
idf.py -p /dev/ttyUSB0 flash monitor
# Exit monitor with Ctrl+]

# Linux simulator (SDL2 development headers required)
cmake -S desktop -B build/desktop -DCMAKE_BUILD_TYPE=Debug -DPIXEL_WITH_SDL=ON
cmake --build build/desktop -j
./build/desktop/pixel32_sim

# Headless tests; no SDL2 or ESP-IDF required
cmake -S desktop -B build/host-tests -DCMAKE_BUILD_TYPE=Debug -DPIXEL_WITH_SDL=OFF
cmake --build build/host-tests -j
ctest --test-dir build/host-tests --output-on-failure
```

Define these CMake options/targets (or document exact equivalents). Offer `PIXEL_SANITIZERS=ON` for AddressSanitizer and UndefinedBehaviorSanitizer on supported host compilers. Use `-Wall -Wextra` plus useful warnings; avoid blanket suppression, do not force third-party warnings to errors. A headless deterministic test executable must be runnable without a display.

### Automated test matrix

- Renderer: edge pixels, negative clipping, last page/column, text bounds, sprite transparency and framebuffer guard bytes. Compare known bit patterns and simple golden framebuffer checksums.
- SH1106 transport: mocked byte transactions for page/column offset and data bytes; fail/retry handling. Hardware electrical validation remains manual.
- Input: axis asymmetry, deadzone, inversion, invalid calibration, hysteresis, debounce bounce sequences, hold/long-press once, no edge duplication across fixed ticks, held-input scene suppression.
- Arena: alignment, zeroing, overflow rejection, exhaustion, reset, high-water and repeated allocation; ensure all game state allocations are valid and under budget.
- Timing: fake monotonic clock, catch-up cap, pause freezes game ticks, resume avoids large delta, display cadence independent of simulation.
- Persistence: missing/corrupt/version mismatch, best-score compare, best-time compare, reset confirmation, mocked failed writes, stable IDs; no per-frame writes.
- Registry: 30 unique permanent IDs, valid title/controls/lifecycle, launch each and verify meaningful rendering/state change, pause/resume/restart/exit. No empty or duplicate implementations. Repeated switches (>=100 cycles across registry) under sanitizers with stable arena/heap behavior.
- Game-specific tests from Section 7. Use seeded fixtures and scripted input. Include at least one test per game's win/loss or scoring path and its signature mechanic; don't just check that it initializes. Validate procedural map connectivity/reachability across >=100 seeds where applicable. Stress entities at maximum capacity and random input for each game without out-of-bounds/NaN/UB. For Tetris, mines, maze, puzzle levels, include targeted invariant tests. For ECHO/TIME DEBT, test precise tick accounting and bounded history wrap.
- Visual simulator: verify readable HUD, no text overlap, distinct monochrome sprites, no offscreen critical controls; capture representative screenshots only if actually run. Test menu navigation using only the six physical control groups (two axes pairs plus four switches) and corresponding keyboard mappings.
- Build all games in release firmware, verify application image fits partition and report code/data/BSS breakdown. If ESP-IDF not installed, report build as unverified, but do not stop portable implementation. Do not invent a firmware binary or size.

### Manual ESP32 acceptance checklist (user-operated unless authorized)

1. With power disconnected, verify wiring by GPIO number and common ground; connect via USB. Confirm display module supports 3.3 V. Check actual flash capacity from boot log/tooling; no erase without explicit consent.
2. Boot and see splash/launcher or calibration. OLED border visible at all 4 sides, correct orientation/offset, no wrapping or corruption. If blank, check address, wiring, pull-ups and reset/init settings.
3. Run input diagnostics: neutral near zero, axes move correctly, full travel near +/-1, no idle drift, all 4 clicks/buttons recognized, no stuck buttons or double triggers. Recalibrate/invert axes as needed.
4. Browse all 30 games, launch each, play, pause, restart, exit, and verify START/SELECT always work. Check both joystick actions in twin-stick games. Confirm game controls are readable and match documentation.
5. Power cycle after saving settings/high score; verify persistence. Confirm no unexpected NVS data loss.
6. Play demanding games ECHO, Horde Survivor, Raycast Dungeon and TIME DEBT for several minutes; observe actual FPS, heap minima, largest free block, task stack, arena usage, no resets/watchdog or visible gameplay speed changes. Run repeated switching. Record numbers and any issues.

## 11. Definition of done

The baseline is complete only when all of the following are true (mark items as passed, failed or not run, not presumed):

- One ESP32 application image with 30 working registered games, engine, launcher and settings; no need to reflash between games. Build fits the configured app partition.
- All code uses only the specified SH1106 and two joysticks + START/SELECT; no unavailable input/hardware dependency. Pins match Section 1.
- SDL2 simulator uses the same portable game logic and exact monochrome resolution; headless test suite runs with no hardware.
- All games implement the specified core mechanics, readable controls and objective, score/result, pause, restart, exit, deterministic behavior where relevant. Original games retain their signature mechanic, not generic reskins.
- Mutable game state is bounded and reusable; no game-specific per-frame heap churn, unbounded entities, known memory leaks, watchdog starvation or unresolved serious sanitizer findings.
- Actual host/ESP build/test results documented, including failed/unavailable tests and physical verification pending if hardware was not connected. A firmware that compiles but has not run on the board must be described as untested on hardware.
- README covers wiring/placement, setup/flash commands, game list/controls, simulator, architecture, storage, diagnostics and known limitations. `PROGRESS.md` accurately lists finished and unfinished work.

## 12. Reference documentation

Consult these primary technical references when implementing drivers. Use the documentation corresponding to the SDK actually installed; do not assume a 6.x API is identical to 5.x. The SH1106 module's board-specific wiring, column offset and electrical behavior still require verification.

- ESP-IDF 5.4 GPIO: https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-reference/peripherals/gpio.html
- ESP-IDF 5.4 ADC oneshot: https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/api-reference/peripherals/adc_oneshot.html
- ESP-IDF 5.4 I2C: https://docs.espressif.com/projects/esp-idf/en/v5.4/esp32/api-reference/peripherals/i2c.html
- ESP-IDF 5.4 heap allocation: https://docs.espressif.com/projects/esp-idf/en/release-v5.4/esp32/api-reference/system/mem_alloc.html
- SH1106 controller datasheet: https://www.sino-lcd.com/upload/default/20231213/845d5fa7135c349d3be244fecf4c41ec.pdf

**Begin implementation now.** Read repository state, establish the build/test loop, and execute the milestones. Prefer a small reliable engine with 30 complete games over an unnecessarily complex engine with unfinished gameplay. Keep the fixed hardware and universal controls unchanged unless the user explicitly requests a revision.
