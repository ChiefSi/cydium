# Review to-do

Open items from the work on 2026-11-20: the simulation framework, the
emulator, the BOOT button fix and Dwarves. Tick items off as they are done.

## Git

- [x] `feat/walkers` (`c1f3a23`) is committed but not merged to `main` or
      pushed. Merged with the rope ladder (`39ca7ad`) on 2026-12-07.
- [ ] Review the merged work. `gh` isn't installed, so these went to `main`
      by local `--no-ff` merges with no pull request:
  - [ ] simulation framework: `db8706f` (merge `4e6f6bd`)
  - [ ] emulator: `385d4c7` (merge `7a42df0`)
  - [ ] BOOT button fix: `ee9e762` (merge `24cf29e`)
  - [ ] Dwarves: `c1f3a23` (merge `39ca7ad`)
  - [ ] Windows build and flashing: `a084b34` (merge `a5528b3`)
  - [ ] Dwarves rope ladder: `a7184f5` (merge `39ca7ad`)

## Check on the board

Only the board can show display, touch and timing behaviour; the emulator
isn't timing-accurate.

- [ ] Simulations: switching between Colliders, Space and Dwarves redraws
      cleanly with the right palette.
- [ ] The chosen simulation survives a reboot.
- [ ] Rotating while each simulation runs restarts it correctly (Dwarves
      starts a new level).
- [ ] Space: frame rate in the serial log (most chunks are dirty), and a
      tap toggles warp.
- [ ] Colliders: grabbing a ball by touch on the resistive panel, throwing
      it (speed and direction kept), splitting and popping; the touch's
      release arrives 100 ms after lifting.
- [ ] Colliders: frame rate with many small balls (up to 64).
- [ ] Events: the toast is readable and clear of the menu icon; random New
      balls appear at the Events frequency; the menu's Events page.
- [ ] Menu paging: More on the top page (5 rows in landscape) and on pages
      that overflow.
- [x] Sprite pipeline: first real use of cyd_add_sprite() in the firmware
      build (Space's ships).
- [ ] Aquarium: the creatures read at double size; the kelp reads green;
      the three foods tell apart; water bands, light beams and sand on the
      panel; frame rate with everything moving.
- [ ] Countryside: the terrain colours and field rows on the panel; the
      sheep and tractor read at this size; the day/night steps (each a
      whole-screen redraw) at dusk and dawn.
- [ ] Panel tearing: no frame sync, so fast full-screen motion tears (worst
      in portrait, where this panel refreshes across the screen). Try
      `CONFIG_CYD_LCD_PCLK_MHZ=60` or `80` in sdkconfig.defaults (TFT pins are
      on IO_MUX): a faster transfer narrows the tear; keep the fastest that
      stays stable.
- [ ] Space: the ships read at their size on the panel; planets' shading and
      dithering; the four events; frame rate during a meteor shower.
- [ ] Touch and display still behave normally after the emulator refactor
      (code moved into `display/orientation.cpp` and
      `touch/calibration.cpp`; the input task's core is now chosen in code).
- [ ] BOOT opens and closes the menu reliably, with no double triggers.
- [ ] Dwarves: the pause when a level starts while the autopilot checks it
      (expected well under 100 ms).
- [ ] Dwarves: frame rate with many dwarves on screen.
- [ ] Dwarves: picking a dwarf by touch on the resistive panel (nearest
      within 12 px).
- [ ] Dwarves: the 10 px sprites are readable on the panel.
- [ ] Heap in the serial log while Dwarves runs.
- [ ] Dwarves ladder: the rope coil on a carrier's back, the ladder
      unrolling and dwarves climbing down are readable on the panel.
- [ ] Dwarves scenery: stalagmites, columns, granite (boulders, outcrops,
      floors), rough floors (0-2 px) and stalactites look natural on the
      panel.
- [ ] Menu: the Dwarves Lava and Walls sliders are easy to set by touch.
- [ ] Dwarves granite: pick the Contrast step that reads best on the panel
      and make it the default (Normal now).
- [ ] Menu: Next level skips at once (the pause while it checks a level).
- [ ] Dwarves backdrop: the cave texture is subtle and doesn't hide dwarves.
- [ ] Dwarves obstacles: basher and wall builder sprites and icons, lava
      colour cycling (only the lava areas are redrawn) and its frame-rate
      cost, burning dwarves and their ash, on the panel.

## Check in a browser

- [ ] Emulator page: clicks, the BOOT button and `B` key, zoom, backlight
      and invert. So far it has only been driven with `curl`.
- [x] Under WSL2, open the page from a Windows browser.

## Decisions to confirm

- [ ] Dwarves tuning: splat height 56 px, logic at 20 Hz, spawn every
      2–3 s, 10–20 dwarves per level.
- [ ] Dwarves level ends: early as soon as the target can't be reached;
      after 60 s without progress once all are out; and after 8 minutes.
- [ ] Dwarves art and palette (original sprites; blue clothes, random hair).
- [x] Dwarves ladder tuning: unrolls 4 rows and is climbed 2 px per tick;
      a carrier lets it down at the first ledge it walks off, however low.
      Accepted after trying it in the emulator on 2026-12-07.
- [ ] Dwarves obstacles: about 60% of floors get an obstacle (two on
      floors with 150 px to spare); a third are bash columns up to the
      floor above, a third lava pits (only where dwarves never turn back); 45% of
      wall-then-dig hazards are lavafalls. Exploders are no longer in any
      plan, only spares.
- [ ] The Dwarves Difficulty default (Medium) is hard-coded in
      `settings.cpp`; other setting defaults come from Kconfig.

## Known limitations and follow-ups

- [ ] The menu's Simulation page doesn't scroll: landscape fits 5 rows, so a
      6th simulation needs paging (TODO in `ui/menu.cpp`).
- [ ] Dwarves: landscape levels have only about 3 floors, so they are simpler
      than portrait ones.
- [ ] Dwarves: about 2% of generated levels fail the autopilot check and are
      skipped. If 64 seeds in a row failed, an unchecked level would be
      shown.
- [ ] Dwarves: no random events yet (PLAN Phase 5).
- [ ] Dwarves: when the autopilot picks Retry or New after a lost level, it
      doesn't show a cursor for it.
- [ ] Emulator: IDF's `linux` target is still a preview feature.
- [ ] Emulator workarounds that depend on IDF internals; recheck on an IDF
      upgrade:
  - [ ] `emulator/static_link.cpp` stands in for `dlsym(RTLD_NEXT, ...)`
        for `ftruncate` (esp_partition) and `select` (FreeRTOS).
  - [ ] `src/CMakeLists.txt` strips the `--coverage` that `nvs_flash` adds
        on linux.
  - [ ] `emulator/emulator.cpp` provides `esp_timer_get_time()`, which IDF
        leaves out on linux.
- [ ] Emulator: heap figures in its log are meaningless.
