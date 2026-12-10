# Changelog

Changes that matter to people building or playing the port, newest first, grouped by the date they
were committed.

## 2026-12-10

### Changed
- README: installing on Windows on ARM64 through RecompLauncher is listed as coming soon. For now
  the launcher installs the x64 version on ARM64 PCs, and its build fails there. On an ARM64 PC,
  use the manual install (`build.cmd Release arm64`).

## 2026-12-09

### Added
- Windows on ARM64 PCs (for example Snapdragon X laptops) are supported. RecompLauncher installs
  the new `…-Windows-arm64.zip` on them, and setting up builds a native ARM64 `bomberman.exe`.
  **Install the build tools** adds Visual Studio's MSVC ARM64 build tools; if you install the
  tools yourself, add that component (`Microsoft.VisualStudio.Component.VC.Tools.ARM64`). Setup
  (`BombermanUltraLive.bat --prepare`, or the launcher) builds for the PC's own Windows, even from
  an x64 program under emulation; `--arch=x64|arm64` overrides it. Nothing changes on x64 PCs.
- `tools/release/make_release.ps1` writes a `-Windows-x64.zip` and a `-Windows-arm64.zip` with
  the same files (`-Arch` writes only one, `-Ref` packs another tag or commit).

### Changed
- Windows on ARM64 (`build.cmd Release arm64`): the 2026-12-07 speed-ups build for ARM64 too,
  including parallel SPU jobs and the `usleep` and present fixes. The SPU operations that x64 sped
  up with SSE now use native NEON instructions instead of going through sse2neon: SHUFB and
  the byte shifts and rotates (one `tbl` each), quadword loads and stores (`rev32`), CNTB
  (`cnt`) and CFLTS. CFLTU is vectorized on ARM64 too. Results match x64's bit for bit. Tested
  on ARM64 hardware.

## 2026-12-08

### Changed
- README: proofread throughout. Each setting is now described once, under Features. The manual
  install is rewritten as step-by-step instructions, with the `BombermanUltraLive.bat` shortcut
  inside it. The README now says multiplayer is local only (no online or LAN play), and lists
  Linux / Steam Deck, Windows on Arm (ARM64) and online play as coming soon.

## 2026-12-07

### Performance at a glance
Estimates from `--benchmark` runs at `render_scale = 3`. Your numbers depend on your PC, but
the ratios should be similar.
- Matches, uncapped: about 3 to 5 times the frame rate (the busiest moments gain the most).
- Matches at 60 fps: a steady 60 instead of dips into the 50s or 40s, with about 90% of each
  frame left over.
- CPU use at 60 fps: about 60% lower (1.3 cores' worth of work down to about 0.55).
- Against RPCS3 on the same PC at the same resolution: about the same speed or up to 10 to 15%
  faster in matches, using fewer CPU cores (about 3 against 4 to 4.5 uncapped).

### Added
- `--benchmark`: sets `RSX_UNTHROTTLED` (no 60 Hz vblank pacing) and the IMMEDIATE present mode,
  and reports the average frame rate in the window title and every 5 s in the terminal. Game
  logic runs unthrottled too, so it is for measuring only. A driver profile that forces vsync
  still caps it at the display's refresh rate. Driver profiles apply per executable path, so a
  copy of `bomberman.exe` in another folder needs its own entry.

### Fixed
- Match slowdown (low 50s, 40s on some PCs, with many players and explosions on screen): the
  SPURS job chains that process characters and effects ran one job at a time on one host thread
  through slow recompiled SPU code. They now run in parallel with faster code (see Changed).
  Matches hold 60 fps with about 15 ms of each 16.7 ms frame spare.
- One host core stayed at ~95% for the whole session, even at 60 fps: `sys_timer_usleep` spun
  with yields for any sleep under 250 µs, and the game polls its command queue with `usleep(30)`.
  A thread that keeps making short sleeps back to back for 2 ms now really sleeps (Windows'
  high-resolution timer, ~0.5 ms steps) until it stops. Total CPU at 60 fps went from about 1.3
  cores to 0.55.
- The frame rate stopped at about the display's refresh rate even with vsync off: the presenter
  held the renderer's queue lock during a blocking present. It now presents on a second queue
  of the same family.

### Changed
- SPU jobs run in parallel: the jobs between two SYNC commands in a SPURS job chain are spread
  over up to 6 threads, the calling thread included. A chain falls back to running in order when
  one job's in/out buffer overlaps another job's DMA range. `SPURS_THREADS=<n>` sets the thread
  count (`1` runs jobs one after another as before).
- Faster SPU instructions: SHUFB and the byte shifts and rotates are one `pshufb` each, CNTB uses
  a vector nibble popcount, and CFLTS is vectorized (scalar fallback for scales outside
  -126 to 127).
- `recomp/spu_recompile.py`: only real entry points (branch targets, return addresses, code
  addresses in immediates and data, the instruction after an unconditional jump or STOP) become
  labels, so the compiler can optimize across the rest. The register file is passed as a
  `__restrict` pointer. Each program gets an entry-point bitmap, and a jump to an address that
  is not an entry point is interpreted until it reaches one. `--every-entry` restores the old
  output. If you build by hand, re-run the two `spu_recompile.py` commands from the README's
  Step 3, then build.
- The RSX thread yields for its first 2 ms of idle before it sleeps, so it picks up new
  commands sooner.

## 2026-12-05

### Added
- Customize Bomberman screen: the costume pieces you picked up since starting the game are
  shown at the top left, each with a NEW tag, so you no longer have to scroll through the
  head, face and body lists to find them. Up to 6 (at most 3 from each list); each profile and
  each controller's guest has its own. `show_new_costumes = off` in `settings.ini` (or New
  costume pieces: Original in RecompLauncher) keeps the original screen. An existing
  `settings.ini` gets the setting added on the next start.
- The game now starts full screen, borderless at your display's resolution, so higher
  `render_scale` settings show their detail straight away. Set `fullscreen = off` in `settings.ini`
  (or Display: Window in RecompLauncher) to start in a 1280x720 window instead. F11 and Alt+Enter
  still switch while playing. An existing `settings.ini` gets `fullscreen = on` added on the next
  start. RecompLauncher's Big Picture mode always starts full screen.
- `render_scale` takes steps of 0.5 from 1 to 4, so `render_scale = 1.5` renders at 1920x1080: sharper
  than 720p on a 1080p screen, and lighter than `2` on integrated graphics. RecompLauncher's
  Resolution setting has a new 1080p choice. Whole scales look the same as before.
- RecompLauncher support (`recomplauncher.json`): install the port from RecompLauncher, pick your
  `NPUB30051` folder (and optionally your Xbox 360 folder), and it decrypts `EBOOT.BIN` with
  RPCS3, installs any missing build tools, builds the game on your PC and starts it. You no longer
  decrypt `EBOOT.BIN` yourself: setting up uses the RPCS3 your game folder is installed in, an RPCS3
  folder you pick, or downloads RPCS3 just for this. Updates rebuild by themselves without asking for
  your copy again, and the game's settings show on its page in the launcher.
- `BombermanUltraLive.bat`: the same setup in one command without the launcher
  (`--prepare --game=<your NPUB30051 folder>`, optionally `--rpcs3=<folder>`, `--get-rpcs3` and
  `--install-tools`), then plain `BombermanUltraLive.bat`
  to play. It builds into `recompdata\` and keeps the game's output in `recompdata\logs\`. The
  README's step-by-step setup still works as before.
- Setting up (RecompLauncher or `BombermanUltraLive.bat --prepare`) takes the game's PSN package
  (`.pkg`) as well as an installed `NPUB30051` folder. It's installed and decrypted with the latest
  RPCS3, downloaded just for this and deleted afterwards, so your own RPCS3 is never used or
  changed for it.
- `log_file` in `settings.ini` (Log file on the game's page in RecompLauncher): `on` writes the
  game's messages to `logs\bomberman.log` and keeps the last five. Off by default; `--log <file>`
  says where the file goes.
- `tools/release/make_release.ps1` packs a release zip from the committed project, for anyone making
  their own release.
- Windows on ARM64 builds (for example Snapdragon X laptops): `build.cmd Release arm64` makes a
  native ARM64 `bomberman.exe` in `build\clang-Release-arm64`, on an ARM64 PC or cross-compiled on
  an x64 PC. It needs Visual Studio's "MSVC ARM64 build tools" component
  (`Microsoft.VisualStudio.Component.VC.Tools.ARM64`). Not yet tested on ARM64 hardware. The x64
  build is unchanged, and RecompLauncher / `BombermanUltraLive.bat` still build x64.
- README troubleshooting: what to do when Windows' Smart App Control blocks `bomberman.exe`
  (it can block the unsigned exe the build makes on your PC).

### Changed
- `render_scale = auto` now picks steps of 0.5 too: 1.5 (1920x1080) on a 1080p display instead of
  2, so it no longer renders more than the screen shows. 1440p still gets 2 and 4K 3; displays in
  between can now get 2.5 or 3.5 (a 1600-pixel-tall screen gets 2.5 instead of 3).
- A quieter console and log file: the smart CPU players' per-event notes (knockouts, getting
  caught by fire, bomb types) only show with `BOT_LOG=1`, and each bot's end-of-round summary still
  shows. The SPU job traces at startup only show with `SPURS_LOG=1`. The renderer's frame-rate line
  comes every 30 seconds instead of every 5. A message the game itself keeps repeating, such as its
  network retry when there is no PSN, shows three times and is then hidden.
- Bomberman LIVE files: `make_live.py` (and the RecompLauncher setup) now take the Xbox 360
  `default.xex` as it comes and decrypt it themselves, so there's no xextool step. A
  `default_dec.xex` you made before still works. They also take the game's Xbox Live Arcade
  package (the `LIVE` file) in place of a folder, so nothing needs extracting from it first.
- The RecompLauncher install takes about 200 MB instead of 700: once the game is built, the build
  files are deleted and `bomberman.exe` is kept in `recompdata\bin\`. An update that changes the
  game now builds it from scratch, which takes a few minutes. The build downloads its libraries as
  source archives (about 25 MB) instead of git clones, so setting up no longer needs Git.
- Computer players (`cpu_ai = smart`) play more like people:
  - They now and then back away from a player with much better power-ups, keeping about 5 tiles
    away for a few seconds (most often on Easy, least on Hard), and step away from anyone they've
    been right next to for a while instead of staying clumped together.
  - In a crowded fight they can only keep track of so many bombs close by (2 on Easy, 3 on Normal,
    4 on Hard). The rest they lose sight of until they look again, so they can walk into a blast
    they didn't expect.
  - Backing off, they sometimes head into a corner or dead end anyway, and they can still trap
    themselves with their own land mine. When that happens they try to get out over the mine.
  - With few power-ups they go after more first. They never stand around with nothing to do: they
    break blocks, explore, or wander, and in a tight space they wait in place instead of pacing.
  - Carrying land mines, they lay them where others walk, keep their last bomb slot for a better
    trap, and keep playing while their mines wait to be stepped on.
- The README notes that the smarter CPU players are ongoing development: they are still being
  tuned, so how they play will keep changing between releases.

### Fixed
- Starting on a GPU whose driver refuses the renderer's preferred CPU-readable memory (seen on
  Snapdragon X / Adreno with the ARM64 build) failed with `vkAllocateMemory ... failed (-3)`. The
  renderer now tries every suitable memory type, as a dedicated allocation too, and then smaller
  streaming buffers (down to 8 MB) before giving up. The log lists the GPU's memory heaps, types and
  budget, and the error message names the GPU and its memory types.
- The renderer now turns on Vulkan's BC texture support (`textureCompressionBC`), which the game's
  compressed textures need. It always worked on desktop drivers; a GPU without it now gets a clear
  message at start instead of undefined behaviour.
- No console window opens next to the game any more. RecompLauncher now starts `bomberman.exe`
  itself. Run from a terminal, the game still prints there.
- Closing the game no longer counts as a crash: it used to end with an error code (RecompLauncher
  said it "stopped itself after a serious error") every time.
- With `cpu_ai = smart`, the "Only CPU players are left" offer to go straight to the results now
  waits for you. A computer player's button press used to answer it at once. The computer
  players keep playing while it's up, as in the original game.
- The game no longer freezes while you drag its window around. The picture and controls keep
  going during the move.
- Computer players no longer stop dropping bombs when they still have a remote bomb out that they
  can no longer set off (after being knocked out in Most Frags, or after picking up another bomb
  type), or while one of their land mines waits to be stepped on.

## 2026-11-15

### Changed
- Computer players (`cpu_ai = smart`) no longer go after the costume pickup, the wardrobe icon that
  unlocks a costume piece. They walk around it at every difficulty, so it stays for the people
  playing, and only step on it when that's the one way out of a blast.
- Custom Arenas now need your own Xbox 360 copy: `tools/media/make_live.py` makes the Save
  Custom Settings screen in `live\` along with the Bomberman LIVE files, and it works with either
  `presentation`. Without it, Save Settings stays hidden as on the PS3. If you already have
  `live\`, run `make_live.py` once more to add the screen.

## 2026-11-01

### Added
- First import of the recompiler, runtime, tools and build scripts.
- README: a Features section, and the project's Bomberman ULTRA LIVE! name.

### Changed
- `render_scale` now defaults to `1` (1280x720, the PS3's resolution) on every display, so handhelds
  and older graphics cards aren't asked to render far more pixels than they show. `auto` and `2` to
  `4` are still available in `settings.ini`. A settings file that already has `render_scale` keeps
  its value; one without it gets `1`.
- README: new setup steps with winget and PowerShell commands, measured timings, how to update,
  `deploy.cmd` and more troubleshooting.

### Fixed
- The recompiler now works from a fresh clone. It used to read system function names from a
  git-ignored RPCS3 checkout, and without one the built game crashed on startup. The names this game
  imports are now in `recomp/import_names.txt`, and an unknown function stops the recompile with an
  error.
