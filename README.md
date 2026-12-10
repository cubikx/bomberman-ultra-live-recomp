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

This port does more than run the game natively: it adds features the PS3 release never had.
The settings named below are in `user\settings\settings.ini`; restart the game after changing one.

**Sharper picture**
- Renders at a multiple of the PS3's 1280x720, set by `render_scale`: from `1` (the default, the
  PS3 look) to `4` (5120x2880), in steps of `0.5`. `1.5` (1920x1080) suits a 1080p screen or a
  laptop's integrated graphics; `2` to `4` are sharper but need a faster graphics card. `auto`
  picks the smallest scale that fills your largest display (1080p: `1.5`, 1440p: `2`, 4K: `3`).
- Starts full screen, where higher scales show their detail; `fullscreen = off` starts in a
  1280x720 window instead. F11 or Alt+Enter switches while playing.
- In a match, the status bar (player heads, wins and clock) sits higher than in the original, so
  it no longer covers the top of the arena (`hud_raise = 36`, in pixels of 720; `0` for the
  original position).

**Player profiles**
- Named profiles keep each person's costume and stats, and follow them to whichever controller
  they use. Controllers remember their profile.
- Open the profile menu at any time with the PS / Guide button or F1. A controller that joins at
  Player Select is asked to pick or create a profile.
- On the profile screen, a player can take over a profile from another controller before the
  match begins.
- Profiles are locked during a match, and a disconnected controller frees its profile.

**Smarter CPU players** (`cpu_ai = smart`, the default)
- More realistic / human-like play. CPU players no longer bumble around aimlessly.
- Easy, Normal and Hard set how aware and aggressive they are, and how often they make mistakes.
- They leave the costume pickup for the human players.
- Ongoing development: they are still being tuned, so how they play may be adjusted between
  releases.
- Set `cpu_ai = original` for the game's original CPU players.

**From the Xbox 360 version** (needs your own Xbox 360 copy; see
[Optional: Bomberman LIVE](#optional-bomberman-live))
- Custom Arenas: save up to 3 setups of arena, rules and power-ups, then pick them at Arena
  Select.
- An optional Bomberman LIVE look: the 360 logo, title screen, voice, A/B/X/Y prompts and
  wording (`presentation`).

**Costumes**
- The wardrobe icon (it unlocks a costume piece) appears about a minute into local matches of
  2 minutes or more. The original game skips it whenever its spot is still covered by a block;
  this port keeps trying other spots (`aggressive_costume_spawns = on`; `off` for the original
  behaviour).
- The Customize Bomberman screen shows the pieces the player on that controller picked up since
  the game started, at the top left with a NEW tag under each, so you don't have to scroll
  through the head, face and body lists to find them. It shows up to 6 (at most 3 from each
  list); you still pick them in the lists as usual. Each profile (and each controller's guest)
  keeps its own list until you quit the game (`show_new_costumes = on`; `off` for the original
  screen).

**Also**
- Works with Xbox, PlayStation and other SDL-supported controllers, or the keyboard (`keyboard`).
- Quit from a controller: hold L2 + R2 + Select + Start for 1 second, then confirm (`exit_combo`).
- No "not connected to PSN" popup on Player Select.
- Saves, settings and trophies are plain files in `user\`, so they are easy to back up or reset.
- Trophies unlock for the person who earned them, with a notice in the game and a page in the
  profile menu.

**Multiplayer** is local only: up to 7 players on the same PC, each with a controller (or one on
the keyboard). There is no online or LAN play.

**Coming soon**
- Linux and Steam Deck support. For now the port runs on Windows only.
- Windows on Arm (ARM64) through RecompLauncher. The ARM64 build works, but for now install it
  with the [manual install](#manual-install).
- Online play. The game's PSN features are switched off, so for now there is no play over the
  internet or a local network.

---

## The easy way: RecompLauncher

[RecompLauncher](https://recomplauncher.com) installs, builds and updates the port for you
(on x64 PCs; ARM64 support through RecompLauncher is coming soon, so on an ARM64 PC use the
[manual install](#manual-install) for now):

1. In RecompLauncher, install **Bomberman ULTRA LIVE!**.
2. On the setup screen, pick the game's PSN package (`.pkg`), or your `NPUB30051` folder as
   installed on your PS3 or in RPCS3 (`dev_hdd0\game\NPUB30051`). It must be version 01.04.
   Setting up installs and decrypts it for you with RPCS3. A `.pkg` always uses the latest RPCS3,
   downloaded just for this and deleted afterwards. A folder uses the RPCS3 it's in, an RPCS3
   folder you pick, or that download. Optionally pick your Xbox 360 copy too, for
   [Bomberman LIVE](#optional-bomberman-live): the game's Xbox Live Arcade package (the `LIVE` file
   in `Content\0000000000000000\5841083F\000D0000`) or a folder as in
   [Step A](#step-a-put-the-xbox-360-game-files-in-xbox360).
3. Tick **Install the build tools** (it installs only what your PC is missing) and press Set Up.
   The game is built on your PC from your copy: 5 to 15 minutes the first time.
4. Press Play. The game's settings are on its page in the launcher too.

Updates are built automatically, without asking for your copy again. The build files are deleted
once the game is built, so it takes about 200 MB of disk space. Your settings, saves and
trophies are in the game's `recompdata\user\` folder (**Saves and settings** on its page).

Not using RecompLauncher? Follow the [manual install](#manual-install) below.

---

## What you need

**To play**
- Windows 10 or 11, on a 64-bit x86 (x64) PC or a Windows on Arm (ARM64) PC such as a Snapdragon X
  laptop. On ARM64 the game is built as a native ARM64 program. RecompLauncher support for ARM64
  is coming soon: until then, use the [manual install](#manual-install) on an ARM64 PC.
- A graphics card with Vulkan support (any NVIDIA / AMD / Intel GPU from the last ~10 years)
- A controller (Xbox, PlayStation or other SDL-supported pad) or the keyboard

**To build** (all free; install these once)
- [Visual Studio 2022 Build Tools](https://visualstudio.microsoft.com/downloads/) with the
  **Desktop development with C++** workload (on an ARM64 PC, also the **MSVC ARM64 build tools**
  component, `Microsoft.VisualStudio.Component.VC.Tools.ARM64`)
- [LLVM](https://github.com/llvm/llvm-project/releases) (provides `clang-cl`; the code needs clang)
- [CMake](https://cmake.org/download/) 3.24 or newer (on `PATH`)
- [Ninja](https://github.com/ninja-build/ninja/releases) (on `PATH`)
- [Python](https://www.python.org/downloads/) 3.10 or newer (on `PATH` as `python`)
- [Git](https://git-scm.com/download/win) (on `PATH`; to get this project and its updates)

To install them all with winget, run these in PowerShell, one at a time:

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

Then close PowerShell and open a **new** window, so it finds the new tools. Check that each of
these prints a version number:

```powershell
cmake --version; ninja --version; python --version; git --version
```

The build needs an internet connection the first time: CMake downloads SDL3, the Vulkan headers,
volk, glslang, Dear ImGui and stb.

---

## Manual install

Install everything in [What you need](#what-you-need) first. Run every command below in
PowerShell. From Step 2 on, PowerShell must be in the project folder (the one containing
`build.cmd`); Step 1 takes you there.

### Step 1: Get this project

Download the project, then go into its folder:

```powershell
git clone https://github.com/cubikx/bomberman-ultra-live-recomp.git
```

```powershell
cd bomberman-ultra-live-recomp
```

> **Shortcut:** `BombermanUltraLive.bat` can do Steps 2 to 4 for you. Give it your game's `.pkg`
> or its `NPUB30051` folder (for example RPCS3's):
>
> ```powershell
> .\BombermanUltraLive.bat --prepare "--game=C:\RPCS3\dev_hdd0\game\NPUB30051"
> ```
>
> It decrypts the game, recompiles and builds it into `recompdata\` in the project folder
> (5 to 15 minutes the first time). After that, start the game with:
>
> ```powershell
> .\BombermanUltraLive.bat
> ```
>
> Add any of these to the `--prepare` command when you need them:
> - `"--rpcs3=<folder>"`: the RPCS3 folder to decrypt with, when your game folder isn't inside one.
> - `--get-rpcs3`: download RPCS3 from its GitHub releases just for this. Needed for a `.pkg`.
> - `--install-tools`: install any missing build tools with winget.
> - `"--xbox360=<folder or LIVE package>" --live-voice`: also make the
>   [Bomberman LIVE](#optional-bomberman-live) files.
>
> To update later, run `git pull`, then the `--prepare` command again.

### Step 2: Add the PS3 game files

You need the game's `NPUB30051` folder, **version 01.04**. RPCS3 shows the version in its game
list.

1. Find the folder:
   - **In RPCS3:** `dev_hdd0\game\NPUB30051` inside your RPCS3 folder. If you only have the
     `.pkg`, install it first with **File → Install Packages/Raps/Edats**.
   - **On a PS3:** `dev_hdd0/game/NPUB30051`, copied to your PC (for example over FTP).
   - **In a `.zip` / `.7z`:** extract it first. The game can't read it from an archive.
2. Copy the folder into the project folder, so you have:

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

3. Decrypt the game's executable, `USRDIR\EBOOT.BIN`. The port needs the decrypted copy,
   `EBOOT.elf`, next to it. No `.rap` license file is needed. Either:
   - in [RPCS3](https://rpcs3.net/), choose **Utilities → Decrypt PS3 Binaries** and select
     `NPUB30051\USRDIR\EBOOT.BIN`, or
   - run this, with your RPCS3 folder in place of `C:\RPCS3`:

     ```powershell
     & C:\RPCS3\rpcs3.exe --decrypt NPUB30051\USRDIR\EBOOT.BIN
     ```

4. Check that `NPUB30051\USRDIR\EBOOT.elf` now exists. If RPCS3 saved it somewhere else, move it
   there.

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

They write C++ files to `game\generated\`. These files are made from your copy of the game, so
keep them on your PC and don't share them.

### Step 4: Build

```powershell
cmd /c ".\build.cmd Release"
```

On an ARM64 PC, build with `cmd /c ".\build.cmd Release arm64"` instead. The game is then in
`build\clang-Release-arm64\`, where the build also creates the links below.

This takes about 4 minutes on a 16-thread CPU, longer on slower ones. When it finishes, the game
is `build\clang-Release\bomberman.exe`. The build also creates these links in that folder:

| In `build\clang-Release\` | Points to | Holds |
|---|---|---|
| `game\` | `NPUB30051\` | the PS3 game files |
| `user\` | `user\` | your settings, saves, trophies (created on first start) |
| `live\` | `live\` | the optional Bomberman LIVE files |

If the build stops with an error, see [Troubleshooting](#troubleshooting).

### Step 5: Play

Start the game:

```powershell
.\build\clang-Release\bomberman.exe
```

On the first start, the game creates the `user\` folder:

```
user\
  settings\settings.ini   all options, with explanations (edit with any text editor)
  profiles\               player profiles
  saves\                  save data
  trophies\               unlocked trophies
  cache\                  files the game rebuilds by itself (safe to delete)
```

Deleting one of these folders resets just that part; the game starts cleanly without it. For
what the main settings do, see [Features](#features).

To play again later, run the same command, or see
[Making a separate folder to play from](#making-a-separate-folder-to-play-from).

### Updating

In the project folder, get the new version, then repeat [Step 3](#step-3-recompile-the-game-code)
and [Step 4](#step-4-build):

```powershell
git pull
```

Your `NPUB30051\` and `user\` folders are kept.

### Benchmark

`bomberman.exe --benchmark` runs as fast as your PC allows, with no 60 fps cap
and no vsync, and shows the frame rate in the window title (with `fullscreen = off`) and every
5 seconds in the terminal you started it from. The game itself runs faster too, so it's for
measuring, not playing. A graphics driver setting that forces vsync still caps it: turn vsync
off for `bomberman.exe` in your driver's control panel to see the full speed.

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

*Bomberman ULTRA* is the PS3 version of the Xbox 360 game *Bomberman LIVE*. With your own 360
copy, the port can look and sound like the 360 version: its logo and title screen, the spoken
"Bomberman Live!", A/B/X/Y button icons, the 360 controller picture and the 360 wording. The
game content (14 arenas, all modes and costumes, up to 7 players on one PC) stays that of the
PS3 version.

The same steps also give you Custom Arenas: the Save Custom Settings screen (Power-Up
Settings, then Save Settings) is made from your 360 copy too. It works with either look.
Without the 360 files, the Save Settings button stays hidden, as on the PS3.

### Step A: Put the Xbox 360 game files in `xbox360\`

1. From your 360 copy, take `default.xex` and the `newmedia` folder. Extract them if they are
   in an archive. `default.xex` can stay as it is: `make_live.py` decrypts it by itself.
   If you have the game's Xbox Live Arcade package instead (the `LIVE` file in
   `Content\0000000000000000\5841083F\000D0000`), skip this step and give that file to
   `make_live.py` in Step C: it reads the package itself.
2. Place them in this project folder, so you get:

   ```
   xbox360\
     default.xex
     newmedia\
       XUIResource2.xzp
       music.xwb
   ```

   (Other files in the folder are ignored. A `default_dec.xex` you made earlier with xextool also
   works.)

### Step B: Get vgmstream (for the voice)

The 360 voice is in Xbox audio format (XMA); [vgmstream](https://github.com/vgmstream/vgmstream/releases)
decodes it. Download `vgmstream-win64.zip` and extract it to `tools\ref\vgmstream\`, so that
`tools\ref\vgmstream\vgmstream-cli.exe` exists.

### Step C: Make the Bomberman LIVE files

```powershell
python -I tools/media/make_live.py
```

This converts the 360 files and writes 23 files to `live\` (pictures, text in 7 languages,
the Save Custom Settings screen and the voice). It does not change your game files. If `live\`
is ever lost, run the command again: it makes exactly the same files from the originals.

Options, if your files are elsewhere: `python -I tools/media/make_live.py <360 folder or LIVE package>
--ps3 <PS3 game folder> --out <folder> --vgmstream <vgmstream-cli.exe>`, or `--no-voice` to
make everything except the voice.

### Step D: Switch it on

In `user\settings\settings.ini`, set:

```ini
presentation = live
```

Then start the game. The first start after switching takes a few seconds longer while the game
rebuilds its files in `user\cache\`. Set it back to `ultra` for the PS3 look; Custom Arenas stay
available with either setting.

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
`..\bomberman`). To keep the folders somewhere else, start `bomberman.exe` with
`--game <folder>`, `--user <folder>` and `--live <folder>`.

---

## Troubleshooting

- **"Game files not found"**: `game\USRDIR\EBOOT.elf` is missing next to the exe (or
  `NPUB30051\USRDIR\EBOOT.elf` in this project). See [Step 2](#step-2-add-the-ps3-game-files).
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
- **Slow or stuttering on an older graphics card**: set `render_scale` to `1` (not `auto`) in
  `user\settings\settings.ini`.
- **Settings got messed up**: delete `user\settings\settings.ini`; it is recreated with the
  defaults on the next start.
