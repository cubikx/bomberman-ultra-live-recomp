# Bomberman ULTRA LIVE! recomp for Windows

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

**Bomberman ULTRA LIVE!** is a native Windows port of *Bomberman ULTRA* (PS3, PlayStation Network release `NPUB30051`,
version 01.04). The PS3 game code is recompiled to C++ and runs with its own graphics
(Vulkan), audio, input and save system. No emulator is involved.

The project contains **no game files**. You need your own copy of the PS3 game, and
optionally your own copy of the Xbox 360 game *Bomberman LIVE* for the "Bomberman LIVE"
look (see [Optional: Bomberman LIVE](#optional-bomberman-live)).

---

## Features

This port does more than run the game natively. It adds features the PS3 release never had.
The switches named below are in `user\settings\settings.ini`.

**Sharper picture**
- Renders at up to 4x the PS3's 1280x720 (5120x2880). The default is the PS3's own resolution; raise
  it with `render_scale`, or set it to `auto` to pick a scale to suit your display.
- Moves the match status bar up so it no longer covers the top of the arena (`hud_raise`).
- Starts full screen (`fullscreen = off` for a window); F11 or Alt+Enter switches while playing.

**Player profiles**
- Named profiles keep each person's costume and stats, and follow them to whichever controller
  they use. Controllers remember their profile.
- Open the profile menu any time with the PS / Guide button or F1. A controller joining at Player
  Select is prompted to select/create a profile.
- Profile select screen allows players to 'grab' profile from another controller before the match 
  begins.
- Profiles are locked during a match, and a disconnected controller frees its profile.

**Smarter CPU players** (`cpu_ai = smart`, the default)
- Ongoing development: they are still being tuned, so how they play will keep changing between
  releases.
- More realistic / human-like play. CPU players no longer bumble around aimlessly.
- Easy, Normal and Hard adjusts their awareness and aggression. They will make mistakes based on 
  their difficulty level as well.
- They leave the costume pickup for the people playing.
- Don't like it? Set `cpu_ai = original` for the game's original CPU players.

**Xbox 360 Features**
- Custom Arenas, restored from the Xbox 360 version: save up to 3 setups of arena, rules and
  power-ups, then pick them at Arena Select. (Requires XBOX 360 game files)
- An optional Bomberman LIVE look, using your own Xbox 360 copy: its logo, title screen, voice,
  A/B/X/Y prompts and wording (`presentation`). (Requires XBOX 360 game files)

**Additional Features**
- Costume pickups no longer get skipped when their spot is covered by a block
  (`aggressive_costume_spawns`).
- Customize Bomberman screen: the costume pieces you picked up this session are shown at the
  top left, each with a NEW tag (`show_new_costumes`).
- Xbox, PlayStation and other SDL-supported controllers, or the keyboard (`keyboard`).
- Quit from a controller: hold L2 + R2 + Select + Start for 1 second, then confirm (`exit_combo`).
- No "not connected to PSN" popup on Player Select.
- Saves, settings and trophies are plain files in `user\`, so they are easy to back up or reset.
- Trophies unlock for the person who earned them, with a notice in the game and a page in the
  profile menu.

**Not yet implemented:** 
- Online play. The game's PSN features are switched off, so this is currently local multiplayer only.

---

## The easy way: RecompLauncher

[RecompLauncher](https://recomplauncher.com) installs, builds and updates the port for you:

1. In RecompLauncher, install **Bomberman ULTRA LIVE!**.
2. On the setup screen, pick the game's PSN package (`.pkg`), or your `NPUB30051` folder as
   installed on your PS3 or in RPCS3 (`dev_hdd0\game\NPUB30051`). It must be version 01.04.
   Setting up installs and decrypts it for you with RPCS3. A `.pkg` always uses the latest RPCS3,
   downloaded just for this and deleted afterwards. A folder uses the RPCS3 it's in, an RPCS3
   folder you pick, or that download. Optionally pick your Xbox 360 copy too, for
   [Bomberman LIVE](#optional-bomberman-live): the game's Xbox Live Arcade package (the `LIVE` file
   in `Content\0000000000000000\5841083F\000D0000`) or a folder as in Step A.
3. Tick **Install the build tools** (it installs only what your PC is missing) and press Set Up.
   The game is built on your PC from your copy: 5 to 15 minutes the first time.
4. Press Play. The game's settings are on its page in the launcher too.

Updates are rebuilt by themselves, without asking for your copy again. The build files are deleted
once the game is built, so it takes about 200 MB of disk space. Your settings, saves and
trophies are in the game's `recompdata\user\` folder (**Saves and settings** on its page).

**Without RecompLauncher, in one command:** once the tools from [What you need](#what-you-need) are
installed, `BombermanUltraLive.bat` does the decrypting and Steps 3 and 4 into `recompdata\` in
this folder, and then starts the game. Give it your game's `.pkg` or its folder, for example RPCS3's:

```powershell
.\BombermanUltraLive.bat --prepare "--game=C:\RPCS3\dev_hdd0\game\NPUB30051"
```

```powershell
.\BombermanUltraLive.bat
```

Options for the first command:
- `"--rpcs3=<folder>"`: the RPCS3 to decrypt a game folder with, when the folder isn't inside one.
- `--get-rpcs3`: download RPCS3 from its GitHub releases just for this. Needed for a `.pkg`.
- `--install-tools`: install the missing tools with winget.
- `"--xbox360=<folder or LIVE package>" --live-voice`: make the Bomberman LIVE files as well.

---

## What you need

**To play**
- Windows 10 or 11, 64-bit
- A graphics card with Vulkan support (any NVIDIA / AMD / Intel GPU from the last ~10 years)
- A controller (Xbox, PlayStation or other SDL-supported pad) or the keyboard

**To build** (all free; install these once)
- [Visual Studio 2022 Build Tools](https://visualstudio.microsoft.com/downloads/) with the
  **Desktop development with C++** workload
- [LLVM](https://github.com/llvm/llvm-project/releases) (provides `clang-cl`; the code needs clang)
- [CMake](https://cmake.org/download/) 3.24 or newer (on `PATH`)
- [Ninja](https://github.com/ninja-build/ninja/releases) (on `PATH`)
- [Python](https://www.python.org/downloads/) 3.10 or newer (on `PATH` as `python`)
- [Git](https://git-scm.com/download/win) (on `PATH`; to get this project and its updates)

To install them all from PowerShell, run these one at a time:

```powershell
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

```powershell
winget install --id LLVM.LLVM -e
```

```powershell
winget install --id Kitware.CMake -e
```

```powershell
winget install --id Ninja-build.Ninja -e
```

```powershell
winget install --id Python.Python.3.13 -e
```

```powershell
winget install --id Git.Git -e
```

Then open a **new** PowerShell window, so it sees the new tools, and check that each of these
prints a version:

```powershell
cmake --version; ninja --version; python --version; git --version
```

The build needs an internet connection the first time: CMake downloads SDL3, the Vulkan headers,
volk, glslang, Dear ImGui and stb.

---

## Setting up for the first time

Run the commands in PowerShell. After Step 1, all paths are relative to this project folder
(the one containing `build.cmd`), and your terminal should be in that folder.

### Step 1: Get this project

```powershell
git clone https://github.com/cubikx/bomberman-ultra-live-recomp.git
```

```powershell
cd bomberman-ultra-live-recomp
```

### Step 2: Put the PS3 game files in `NPUB30051\`

1. Take the game's `NPUB30051` folder from your PS3 (or from your installed PSN copy). If you
   have it as a `.zip` / `.7z`, **extract it**. The game cannot read it from an archive.
2. Place it in this project folder, so you get:

   ```
   NPUB30051\
     ICON0.PNG
     PARAM.SFO
     TROPDIR\
     USRDIR\
       EBOOT.BIN
       media.zip
       Bman.bnk
   ```

3. **Decrypt the executable.** `USRDIR\EBOOT.BIN` is encrypted; the port needs the decrypted
   `EBOOT.elf` next to it. In [RPCS3](https://rpcs3.net/): **Utilities → Decrypt PS3 Binaries**,
   select `USRDIR\EBOOT.BIN`. RPCS3 writes `EBOOT.elf`; make sure it ends up as
   `NPUB30051\USRDIR\EBOOT.elf`. No `.rap` license file is needed for this game's executable.
   From PowerShell, the same is: `& <RPCS3 folder>\rpcs3.exe --decrypt NPUB30051\USRDIR\EBOOT.BIN`.

   When done, `NPUB30051\USRDIR\EBOOT.elf` must exist. The game must be **version 01.04**.

### Step 3: Recompile the game code

Run these three commands (under a minute in total):

```powershell
python -I recomp/recompile.py NPUB30051/USRDIR/EBOOT.elf game/generated
```

```powershell
python -I recomp/spu_recompile.py NPUB30051/USRDIR/EBOOT.elf 0x1A1F00 42240 0x1000 0x1010 job_1a1f00 game/generated/spu
```

```powershell
python -I recomp/spu_recompile.py NPUB30051/USRDIR/EBOOT.elf 0x18D280 0x14370 0x3000 0x3080 multistream game/generated/spu
```

This writes C++ files to `game\generated\`. These files come from your copy of the game, so
they stay on your PC. Only re-run the commands if the recompiler changes.

### Step 4: Build

```powershell
cmd /c ".\build.cmd Release"
```

This takes about 4 minutes on a 16-thread CPU, and longer on slower ones. The game ends up in
`build\clang-Release\bomberman.exe`. The build also links, in that folder:

| In `build\clang-Release\` | Points to | Holds |
|---|---|---|
| `game\` | `NPUB30051\` | the PS3 game files |
| `user\` | `user\` | your settings, saves, trophies (created on first start) |
| `live\` | `live\` | the optional Bomberman LIVE files |

### Step 5: Play

```powershell
.\build\clang-Release\bomberman.exe
```

On the first start the game creates `user\`:

```
user\
  settings\settings.ini   all options, with explanations (edit with any text editor)
  profiles\               player profiles
  saves\                  save data
  trophies\               unlocked trophies
  cache\                  files the game rebuilds by itself (safe to delete)
```

Deleting any one of these folders resets just that part; the game starts cleanly without it.

**Updating:** to get a newer version of this project, run `git pull`, then repeat Step 3 and
Step 4.

**Sharper picture:** the game renders at a multiple of the PS3's 1280x720, set by `render_scale`
in `settings.ini`, from `1` to `4` in steps of `0.5`. The default, `1`, is the PS3 look. `1.5`
(1920x1080) suits a 1080p screen or a laptop's integrated graphics; `2` to `4` are sharper and
need a faster graphics card; `auto` picks the smallest scale that fills your largest display
(1080p: `1.5`, 1440p: `2`, 4K: `3`). Restart the game
after changing it. The picture is scaled to the window, so higher scales show their detail full
screen (the default; `fullscreen = off` starts in a 1280x720 window instead).

**Benchmark:** `bomberman.exe --benchmark` runs as fast as your PC allows, with no 60 fps cap
and no vsync, and shows the frame rate in the window title (with `fullscreen = off`) and every
5 seconds in the terminal you started it from. The game itself runs faster too, so it's for
measuring, not playing. A graphics driver setting that forces vsync still caps it: turn vsync
off for `bomberman.exe` in your driver's control panel to see the full speed.

**Costume pickups:** the wardrobe icon (it unlocks a costume piece) appears about a minute
into local matches of 2 minutes or more. The original game skips it whenever its spot is
still covered by a block; this port keeps trying other spots
(`aggressive_costume_spawns = on`). Set it to `off` for the original behaviour.

**New costume pieces:** Customize Bomberman shows the pieces the player on that controller
picked up since the game started, at the top left of the screen with a NEW tag under each,
so you don't have to scroll through the head, face and body lists to find them. It shows up
to 6 (at most 3 from each list) and only displays them: pick them in the lists as usual.
Each profile (and each controller's guest) keeps its own list until you quit the game
(`show_new_costumes = on`). Set it to `off` for the original screen.

**Status bar:** in a match, the bar with the player heads, wins and clock sits higher than
in the original game, so it no longer covers the top of the arena (`hud_raise = 36`, in
pixels of 720). Set it to `0` for the original position.

---

## Controls

**Controllers** work as on the PS3. Xbox pads: A = Cross, B = Circle, X = Square,
Y = Triangle, LB/RB = L1/R1, LT/RT = L2/R2, Back = Select.

**Keyboard** (player 1; by default only while no controller is connected, see `keyboard` in
`settings.ini`):

| Key | Button | | Key | Button |
|---|---|---|---|---|
| Arrow keys | D-pad | | Enter | Start |
| Z or Space | Cross | | Backspace | Select |
| X or Esc | Circle | | Q / W | L1 / R1 |
| A | Square | | 1 / 2 | L2 / R2 |
| S | Triangle | | | |

**Other keys and buttons**

| | |
|---|---|
| F1, or the PS / Guide button | Profile menu: pick or create who is playing, see trophies |
| F11, or Alt+Enter | Full screen on / off |
| Hold L2 + R2 + Select + Start for 1 s | "Quit game?" (LT + RT + Back + Start on Xbox pads) |

---

## Optional: Bomberman LIVE

The PS3 game is the PS3 version of the Xbox 360 game *Bomberman LIVE*. With your own 360
copy, the port can look and sound like the 360 version: its logo and title screen, the spoken
"Bomberman Live!", A/B/X/Y button icons, the 360 controller picture and the 360 wording. The
game content (14 arenas, all modes and costumes, up to 7 players on one PC) stays that of the
PS3 version.

The same steps also give you Custom Arenas: the Save Custom Settings screen (Power-Up
Settings, then Save Settings) is made from your 360 copy too. It works with either look, and
without it the Save Settings button stays hidden as on the PS3.

### Step A: Put the Xbox 360 game files in `xbox360\`

1. From your 360 copy, take `default.xex` and the `newmedia` folder. Extract them if they are
   in an archive. `default.xex` can stay as it is: `make_live.py` decrypts it by itself.
   Have the game's Xbox Live Arcade package instead (the `LIVE` file in
   `Content\0000000000000000\5841083F\000D0000`)? Skip this step and give `make_live.py` that
   file in Step C: it reads the package itself.
2. Place them in this project folder, so you get:

   ```
   xbox360\
     default.xex
     newmedia\
       XUIResource2.xzp
       music.xwb
   ```

   (Other files in the folder are ignored. A `default_dec.xex` made with xextool before works too.)

### Step B: Get vgmstream (for the voice)

The 360 voice is in Xbox audio format (XMA); [vgmstream](https://github.com/vgmstream/vgmstream/releases)
decodes it. Download `vgmstream-win64.zip` and extract it to `tools\ref\vgmstream\`, so that
`tools\ref\vgmstream\vgmstream-cli.exe` exists.

### Step C: Make the Bomberman LIVE files

```powershell
python -I tools/media/make_live.py
```

This converts the 360 files and writes 23 files to `live\` (pictures, text in 7 languages,
the Save Custom Settings screen and the voice). It does not change your game files. If `live\` is ever lost, run the command
again: it makes exactly the same files from the originals.

Options, if your files are elsewhere: `python -I tools/media/make_live.py <360 folder or LIVE package>
--ps3 <PS3 game folder> --out <folder> --vgmstream <vgmstream-cli.exe>`, or `--no-voice` to
make everything except the voice.

### Step D: Switch it on

In `user\settings\settings.ini`, set:

```ini
presentation = live
```

Start the game. Set it back to `ultra` for the PS3 look; Custom Arenas stay available with
either setting. The first start after switching
takes a few seconds longer while the game rebuilds its files in `user\cache\`.

---

## Making a separate folder to play from

The build folder works for playing, but it is full of build files and its `game`, `user` and
`live` are links back into the project. For a clean game folder (to play from, or to copy to
another PC), make a new folder, for example `bomberman\`, holding only:

```
bomberman\
  bomberman.exe   from build\clang-Release\
  game\           copy of NPUB30051\ (EBOOT.BIN and Thumbs.db are not needed)
  live\           optional: copy of live\
  user\           optional: copy of user\ to keep your settings, saves and trophies
                  (leave out user\cache\; it is rebuilt). Created on first start if missing.
```

Copy real folders, not the links from the build folder. After a new build, copying
`bomberman.exe` again is enough. `.\deploy.cmd Release <folder>` does this for you: it copies the
exe, `game\` and `live\`, and leaves any `user\` there alone (the default folder is
`..\bomberman`). Other locations can be given with `--game <folder>`,
`--user <folder>` and `--live <folder>`.

---

## Troubleshooting

- **"Game files not found"**: `game\USRDIR\EBOOT.elf` is missing next to the exe (or
  `NPUB30051\USRDIR\EBOOT.elf` in this project). See [Step 2](#step-2-put-the-ps3-game-files-in-npub30051).
- **`recompile.py` says "unknown system functions"**: your `EBOOT.elf` is not version 01.04 of the game.
- **Build stops with "Run the recompiler first"**: do [Step 3](#step-3-recompile-the-game-code).
- **`cmake` is "not recognized" after installing it**: open a new PowerShell window. If it is still
  not found, run the installer from [cmake.org](https://cmake.org/download/) and choose to add CMake
  to the system `PATH`.
- **Build stops with "Build with clang / clang-cl"**: install LLVM; `build.cmd` looks for
  `clang-cl` on `PATH` and in `C:\Program Files\LLVM\bin`.
- **Still Bomberman ULTRA after setting `presentation = live`**: the `live\` folder is empty or
  missing. Run [Step C](#step-c-make-the-bomberman-live-files); the game's log says
  `media: presentation = live, but ... has no files` in this case.
- **`make_live.py` says "vgmstream-cli not found"**: do [Step B](#step-b-get-vgmstream-for-the-voice),
  or add `--no-voice`.
- **Windows says "Smart App Control blocked an app that may be unsafe"**: `bomberman.exe` is built
  on your own PC, so it isn't signed, and Smart App Control can block any unsigned program it
  hasn't seen before. Every rebuild is a new file, so one build may run and the next be blocked.
  Smart App Control has no way to allow a single program. To play, turn it off: Windows Security,
  App & browser control, Smart App Control settings, Off. On recent Windows 11 updates you can turn
  it back on later, but it will block new builds again.
- **Slow or stuttering on an older graphics card**: make sure `render_scale` is `1` in
  `user\settings\settings.ini`.
- **Settings got messed up**: delete `user\settings\settings.ini`; it is recreated with the
  defaults on the next start.
