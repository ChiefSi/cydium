# Project Plan: Multi-Scene Display for the CYD

Status (2026-12-07): the renderer, the scene framework, the menu and settings
are done, and five scenes run: **Dwarves** (a game), **Colliders**,
**Space**, **Aquarium** and **Countryside** (simulations). Phase 1 of the
roadmap below (shared foundations: events, menu paging, sprite pipeline) is
in; Phase 2 has Space and a first Aquarium, with the traffic junction still
to do; and Phase 4's `iso` component is in, with a first Countryside on it.

## Overview

Firmware for the ESP32-2432S028R ("Cheap Yellow Display", CYD), written in C++
on **plain ESP-IDF** (no Arduino layer). It runs pixel-art scenes at the
panel's full native resolution, one at a time, chosen from a touch menu.

There are two kinds of scene:

- **Simulations** are ambient: they run on their own, respond to touch, and
  have random **events** that can also be triggered by hand.
- **Games** have their own goals and progress (levels, a score). They don't
  need events, though a game may have some where they fit. An autopilot can
  play them, so they still work as an ambient display.

| Scene | Kind | State |
| --- | --- | --- |
| Dwarves | game | done: generated levels, autopilot, six skills, lava, cave scenery |
| Colliders | simulation | done: grab and throw balls; collisions split the slower one |
| Space | simulation | parallax stars, seven kinds of drifting planet, galaxies and clusters, nine kinds of ship, six events |
| Aquarium | simulation | 11 kinds of sea life coming and going, kelp, bubbles, three foods, three events |
| Traffic junction | simulation | to do |
| Countryside (isometric) | simulation | first version: river, farm, fields, tractor, sheep, day and night; no events yet |
| Cityscape (isometric) | simulation | to do |

## Requirements

1. **Scenes:** the simulations and games above. All art and level design is
   original. Dwarves has Lemmings-style mechanics (small creatures that walk,
   fall, dig and build) but never that game's name, sprites or levels.
2. **Menu** (an on-screen icon and the BOOT button) to choose the scene,
   change settings, and run the scene's actions.
3. **Simulation events** that occur at random and can be triggered by hand.
4. **Native resolution:** 240×320, or 320×240 in landscape, with a 256-colour
   palette per scene.
5. **microSD** for editable settings, saved state, optional assets and
   screenshots. Everything works without a card.
6. **Plain ESP-IDF**, built in a container; no Arduino core.
7. **Runs on a PC too:** the same image runs in an emulator, and the
   hardware-free code has host unit tests.

## Hardware

### ESP32-2432S028R

| Part | Detail |
| --- | --- |
| Module | ESP32-WROOM-32, 240 MHz dual core, no PSRAM |
| Flash | 4 MB |
| RAM | 520 KB SRAM; about 110 KB free heap while a scene runs, largest block ~100 KB |
| Display | 2.8" ILI9341, 240×320, SPI |
| Touch | XPT2046 resistive |
| Storage | microSD slot |
| Other | LDR light sensor, RGB LED, speaker header, BOOT button |

### Pin map and peripheral allocation

| Function | Pins | ESP-IDF peripheral |
| --- | --- | --- |
| TFT | MISO 12, MOSI 13, SCLK 14, CS 15, DC 2, RST none | `SPI2_HOST` (HSPI, IO_MUX pins) |
| microSD | CS 5, SCK 18, MISO 19, MOSI 23 | `SPI3_HOST` (VSPI, IO_MUX pins) |
| Touch (XPT2046) | CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36 | GPIO bit-bang (no SPI host left) |
| Backlight | 21, active high | LEDC PWM |
| Light sensor (LDR) | 34, input only | ADC1 channel 6 (`esp_adc` oneshot) |
| RGB LED | 4 (R), 16 (G), 17 (B), active low | LEDC PWM (optional) |
| BOOT button | 0, usable as an input after boot | GPIO input with pull-up |
| Speaker | 26 | DAC / LEDC (optional, out of scope for now) |

### Known quirks

Clones vary, so verify these on each board:

- **Colour inversion, panel orientation and red/blue order** differ between
  panels. Inversion is a menu setting; the others are Kconfig options, found
  with the diagnostic image (`./build.sh --target diagnostic`).
- **Touch axes and range** differ. The diagnostic image calibrates and prints
  Kconfig lines to paste into `sdkconfig.defaults`.
- **The light sensor reads backwards:** a lower ADC value means a brighter
  room. Use `ADC_ATTEN_DB_0` for usable range.
- **CH340 USB:** some fail above 115200 baud. On the development board the
  automatic reset into download mode fails from Windows, so flashing uses
  `--manual-boot` (BOOT + RST by hand), with nothing holding the serial port
  open while the buttons are pressed.

## Toolchain

- **Build in a container** (Podman or Docker) with `./build.sh`; ESP-IDF is
  never installed on the host. `IDF_VERSION` in `Containerfile` pins it
  (v6.1.1). Linux, WSL2 and Windows (Git Bash with Podman Desktop) hosts work.
- `./build.sh` builds the firmware and the **emulator**: the same `src/`
  project for IDF's `linux` target, with the screen on a local web page and
  the mouse as touch. `--test` runs the host unit tests, `--target NAME`
  builds an image in `src/apps/NAME/` (e.g. `diagnostic`), and `--flash` /
  `--console` use esptool and pyserial from `.venv`.
- **Managed components** are declared in `idf_component.yml` files, with
  each project's `dependencies.lock` committed.
- **Partitions:** NVS, a 3 MB factory app and 960 KB of LittleFS (`storage`,
  unused so far). No OTA.
- **Host tests:** `src/test/` (Unity from ESP-IDF, plain CMake) covers the
  hardware-free code: `gfx`, touch mapping, `sim`, every scene, and the PNG
  converter.

## Rendering at native resolution

- **Layers:** two indexed (1 byte per pixel) layers at 240×320, each in 4
  strips of 80 rows (~19 KB), allocated once at boot. The background holds
  scenery; the foreground holds moving things, with index 0 transparent.
  The same strips are reinterpreted for landscape.
- **Palette:** 256 RGB565 entries per scene, stored byte-swapped for the
  ILI9341. The renderer looks colours up as it composites, so a palette
  change only needs the affected areas redrawn: lava, water and lights can
  be animated by cycling palette entries cheaply.
- **Output:** 16-row chunks composited (foreground over background, through
  the palette) into two DMA buffers and sent with `esp_lcd`, one while the
  next is composited. Only chunks with dirty rows are sent. 40 MHz SPI: a
  full frame takes ~31 ms, so full-screen animation caps at ~30 fps.
- **Overlays** (the menu) draw straight into the output chunks, so they need
  no layer of their own.
- **Drawing:** the project's own `gfx::Canvas` (pixels, lines, rectangles,
  circles, 8-bit blits, an 8×8 font with scaling and alignment).
- **RAM budget:** layers ~154 KB, DMA buffers 15 KB, scene state ≤ ~50 KB
  (only the active scene is in memory), Wi-Fi during a time sync ~40–50 KB.

## Software architecture

```
src/
  main/app_main.cpp      init order, input task, render loop, scene list
  components/
    board/               pin map, backlight PWM, BOOT button, light sensor
    buildinfo/           product name and version
    display/             esp_lcd ILI9341, orientation, Renderer, overlays
    emulator/            linux target: web page screen, mouse as touch, flash file
    gfx/                 layers, canvas, palette, font (hardware-free)
    settings/            registry of bool, enum and slider settings in NVS
    sim/                 Simulation interface, Manager, Surface, Rng (hardware-free)
    sims/                one component per scene: colliders, space, dwarves
    touch/               bit-banged XPT2046, calibration, touch_map.h (hardware-free)
    ui/                  menu overlay, icon
  apps/diagnostic/       panel and touch diagnostic image
  test/                  host unit tests
```

`board`, `display` and `touch` have `*_linux.cpp` variants for the emulator.
Everything in `gfx`, `sim` and `sims` stays free of IDF driver headers so it
builds for the host tests.

### Tasks

| Task | Core | Job |
| --- | --- | --- |
| main (render loop) | 1 | input events → menu or scene → `step()` → composite and send dirty chunks, ~30 fps |
| `input` | 1 | samples touch (press, moves while held, release) and the BOOT button; posts to a queue |
| system (planned) | 0 | SD mount and remount, light sensor, time sync |

The render loop owns the layers and the active scene; other tasks talk to it
through queues.

### Scene interface

A scene draws through a `sim::Surface` (both layers, the palette, dirty
tracking, the area the menu icon covers) and gets a seedable `sim::Rng`, so it
runs unchanged in host tests and the emulator.

- `name()`, `description()`: for the menu.
- `begin(ctx)`: sets up the palette and draws the scene; also called again
  after an orientation change. `end()` frees what `begin()` allocated.
- `step(ctx, dt_ms)`: advances and draws the changes.
- `touch(ctx, phase, x, y)`: press, move and release of each touch the menu
  didn't take (by default a press is passed on as `tap()`).
- `action_count()`, `action_name(i)`, `action(ctx, i)`: things the menu
  offers to do to the running scene (Dwarves: Next level).

Only one scene is in memory at a time. Switching scenes calls `end()` and
then the new scene's `begin()`. The chosen scene is saved and restored at
boot.

### Menu and settings

- Opened with the icon (a corner, chosen in settings) or the BOOT button;
  closes after 10 s without a touch. A touch belongs to whatever it started
  on, the menu or the scene.
- Top page: Simulation, Settings, About, then the running scene's actions.
- Settings are grouped (Display, Dwarves) and are checkboxes, choices or
  sliders, saved in NVS as they change. Defaults come from Kconfig.

## Events (simulations)

Games are not required to have events.

- A simulation lists its events (`sim::Event`: name, minimum gap, weight)
  and starts one when asked (`start_event()`); `event_running()` says when
  it is still playing out.
- The Manager's `EventScheduler` (hardware-free, unit-tested) picks a random
  event by weight at a random interval around a mean set by the **Events**
  setting (Off; Low ~2 min; Normal 45 s; High 15 s), respecting each event's
  minimum gap.
- A trigger by hand goes through the same scheduler, ignoring the gap:
  every simulation with events gets a **?** button (drawn by the menu
  overlay in a bottom corner) that starts one at random by weight, and the
  menu's Events page starts a chosen one. A scene may also trigger its own
  (`ctx.events->trigger()`).
- The menu shows the started event's name as a toast.
- One event at a time; a trigger during one waits for it.

| Simulation | Events |
| --- | --- |
| Colliders | new ball |
| Space | meteor shower, comet, supernova, hyperspace, planet killer, warp away |
| Aquarium | feeding, shark pass, plankton bloom |
| Traffic junction | emergency vehicle (cars pull over), rush hour, breakdown, rain |
| Countryside | harvest, storm, hot-air balloon, season change |
| Cityscape | fireworks, power cut, crane construction, parade |

## Scenes

### Dwarves (game)

Levels are generated as a stack of floors in a cave. Each floor's way down,
and every obstacle on it, is a challenge with a known fix (dig, build over a
stalagmite or granite boulder or across a gap or lava pit, bash through a
column to the floor above, let a ladder down a deep drop, wall off an abyss
or lavafall then dig). Each level is checked by playing it with the autopilot
before it is shown. The autopilot plays unless the user touched the screen
in the last 20 s. Settings: Difficulty, Lava, Walls, Contrast.

### Colliders (simulation)

Balls on a dark grid. Grab one, drag it and let go to throw it. When two
collide the slower one splits into two smaller, faster halves; a ball
divides at most four times, and the last division pops it. A held ball never
splits. Its event, New ball, adds one.

### Space (simulation)

Stars drifting in three parallax layers behind two planets that drift
slowly (a new one comes in when one has gone; stars hide behind them). A
planet is one of seven looks (gas giant, ocean world, rocky, ice giant,
ice, desert, toxic), each three materials in eight shades, with its
surface from 3D value noise; it is rendered once into a cached image (about
29 KB for both, allocated in begin()) and copied as it drifts. Ships cross
now and then: original designs in classic sci-fi archetypes (interceptor,
shuttle, hauler, wedge-shaped capital ship, flying saucer, organic alien
ship, cube ship), never copies of a franchise's ships or names; they are drawn by
`sims/space/tools/make_ships.py` and converted with the sprite pipeline. A
tap toggles warp. Behind the stars are one to three deep-sky objects
(spiral, barred spiral, elliptical and irregular galaxies; globular and
open clusters), fixed and redrawn wherever a planet moves over them; a
hyperspace jump brings new ones. Events: meteor shower, comet, supernova, hyperspace (a jump to a new view, with one flash
to white and back: full-screen redraws tear on the panel, so the effect
keeps them to two) and planet killer (inspired by sci-fi superweapons: a
beam from off screen turns a planet into a cloud of debris; no station or
franchise design) and warp away (an exploration ship or a scrappy freighter,
original designs in the spirit of well-known sci-fi ships but not copies of
them, flies in, stops and jumps away).

### Aquarium (simulation)

A tank of still water in dithered depth bands, crossed by faint beams of
light from the surface, over sand with pebbles and two rocks (all on the
background layer; no full-screen colour cycling, which would tear). Kelp
sways, bubbles rise from an air stone, and 11 kinds of sea life (sprites
by `sims/aquarium/tools/make_fish.py`, all drawn at double size so they
read on the panel) come and go from the sides, so only 11 to 16 are in
view at once, and get about in their own ways: tetras in three colours
school, each colour around its own drifting point (arriving and leaving
together); clownfish, goldfish and a pufferfish steer between places;
prawns jet in pulses; seahorses hover by the kelp; a starfish (at most
one, very slow), a lobster and hermit crabs walk the sand, pausing. A tap drops one of three foods (red flakes,
green flakes, yellow pellets), which sinks; each kind eats only the foods
it likes, so they spread out: swimmers catch it on the way down, crawlers
pick it off the sand. The pufferfish blows up into a spiny ball now and
then. Events: feeding (all three foods sprinkled along the surface), shark
pass (a large shark; swimmers keep out of a danger zone ahead of its snout,
darting up, down or aside, and the pufferfish blows up) and plankton
bloom (drifting specks some swimmers graze on).

### Traffic junction (simulation)

A crossroads with a light cycle, queuing cars and pedestrians. A tap
changes a light.

### Isometric (simulations)

- The shared `iso` component (hardware-free, host-tested):
  - `Projection`: world (u, v, z) in tiles to the screen and back; 32×16
    tiles, 8 px per step of height; depth is u + v.
  - `Map` (up to 32×32 tiles, each a kind and a height) and
    `draw_terrain()`, which draws it back to front, each tile's top and the
    sides where the ground in front is lower, colouring every pixel through
    the scene's `Terrain` (so tops can carry field rows, ripples, flowers).
  - `fill_poly()` / `fill_shaded()`: convex polygons that tile without gaps
    or overlaps; `box()` and `roof()` for buildings and vehicles built from
    boxes.
  - `Props`: static things (trees, houses) kept back to front and drawn
    once on the background layer; anything moving is drawn on the
    foreground, and `cover()` draws again over it the props in front of it,
    so it can pass behind them.
  - `Daylight`: the palette tinted for the time of day (darker and bluer at
    night, warmer at dawn and dusk), with glowing colours (lit windows) that
    fade to their night colour instead. It steps every 10 minutes of
    twilight, each step a whole-screen redraw.
  - A square map must be about 28 tiles across to cover the screen in
    either orientation, but the screen only shows a band along its diagonal
    (u − v within about ±7 in portrait, ±10 in landscape): lay scenes out
    along it.
- **Countryside** (first version): a river with banks across the top,
  meadow beyond it, a farmhouse and a barn in their yard in the middle, a
  track out past a low hill, three fields (wheat, green crops, ploughed
  earth) and trees. A tractor works a field row by row by day; six sheep
  wander and graze, and come to grass that is tapped. A day passes in 12
  minutes (until the clock drives it), and the farmhouse windows light up
  at night. Next: events (harvest, storm, hot-air balloon, season change).
- **Cityscape:** buildings, roads with cars, windows lit at night.

### Assets

Small sprites can be text art in the code (as in Dwarves). Larger art (fish,
ships, cars, tiles) goes through the sprite pipeline: `cyd_add_sprite()` in a
component's CMakeLists converts a PNG sheet at build time
(`src/tools/png2sprite.py`) into a `gfx::Sprite`: equal-width frames of
pixel values 1..n (0 transparent) plus their n colours, which a scene loads
into a block of its palette. Later, sheets may be replaceable from SD.

## Storage (planned)

- **LittleFS** (`storage` partition) at `/fs` for saved state per scene.
- **NVS** holds the settings (single bytes) and the active scene.
- **SD card** (optional) at `/sd` on `SPI3_HOST`: a settings override that
  can be edited on a PC, replacement assets, and **screenshots** (the layers
  and palette, converted on a PC), mainly to review art as the panel shows
  it. The firmware runs fully without a card and retries the mount
  occasionally.

## Clock (planned)

Optional Wi-Fi time sync (`esp_netif_sntp`, a POSIX timezone), with Wi-Fi
stopped after each sync to free its RAM; the build time as a fallback. It
drives day/night tinting and an optional clock overlay.

## Roadmap

Each step ships on its own.

1. **Shared foundations** (done): events for simulations (scheduler,
   toasts, Events setting and menu page; Colliders' New ball is the first
   event), menu paging, and the sprite pipeline.
2. **Simulations:** Space and Aquarium (first versions done), then
   Traffic junction; each with touch, events and tests.
3. **Clock:** time sync, overlay, day/night tint.
4. **Isometric:** the `iso` component (done) and a first Countryside; then
   Countryside's events and Cityscape.
5. **SD card:** settings override, assets, screenshots.

Any time: display settings (backlight level, saturation, auto-brightness from
the light sensor).

## Risks and open questions

1. **RAM:** about 110 KB is free while a scene runs, with ~50 KB for its
   state. Wi-Fi needs 40–50 KB while it syncs, so it runs only briefly.
2. **Frame rate:** a full-screen redraw takes ~31 ms at 40 MHz SPI. Keep
   scenery on the background layer, animate through the palette in small
   regions, and rely on dirty chunks.
3. **Palette limits:** gradients band on the panel at 256 colours (both
   demo scenes lost theirs); prefer flat colours, texture and dithering.
4. **Asset size:** isometric sprite sheets may be large; keep the embedded
   set small and put higher-detail packs on SD.
5. **Board variation:** inversion, orientation, colour order and touch
   differ between clones; all are settings or Kconfig options.
6. **Colours on the panel** differ from a PC screen; check art on the board,
   and expose a setting where a choice is close (as Dwarves' Contrast).
