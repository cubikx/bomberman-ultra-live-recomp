# RecompLauncher support

How the port works with [RecompLauncher](https://github.com/elripalda/RecompLauncher), and how to
make a release it can install. The launcher's own guide is its
[DEVELOPERS.md](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md).

## How it works

The release can't hold a built `bomberman.exe`: the recompiled game code comes from the player's
copy. So the release is this project's source, and the player's PC builds the game during the
launcher's setup step.

| Launcher step | What runs |
| --- | --- |
| Easy Setup: the player picks their `.pkg` or `NPUB30051` folder | Checked by the launcher: title ID `NPUB30051` (from `PARAM.SFO`, or the package's content ID) |
| Setup (`prepare`) | `BombermanUltraLive.bat --prepare --game=<folder or .pkg> [--rpcs3=<folder>] [--xbox360=<folder or LIVE package>] [--get-rpcs3] [--install-tools] [--live-voice]`, which runs `tools/launcher/setup.ps1` |
| Play (`start`) | `recompdata/bin/bomberman.exe` (`{data}` is always `recompdata` in the game's folder) with `--game`, `--user` and `--live` in `{data}` and `--log {data}/logs/bomberman.log` (written only with `log_file = on` in settings.ini, the Log file setting); `BombermanUltraLive.bat` when the exe isn't there. The exe is a windowed program, so no console opens |

`{data}` is the game's `recompdata` folder (`RECOMPLAUNCHER_DATA`). Everything the port makes is in
it: `game\` (the copied game files), `generated\` (recompiled code), `bin\` (`bomberman.exe`), `live\`,
`user\` (settings, saves, profiles, trophies), `logs\` and `cache\`. `build\` exists only while
building.

`setup.ps1` installs a `.pkg` first (see below), checks the copy (title ID and version 01.04 from `PARAM.SFO`), copies it into
`{data}\game`, decrypts `EBOOT.BIN` into `{data}\game\USRDIR\EBOOT.elf` (see below), checks for the build tools (and with `--install-tools` installs what's missing
with winget), recompiles, builds with CMake and Ninja (`-DGENERATED_DIR={data}/generated`) for the PC's
Windows (a native ARM64 exe on an ARM64 PC, with Visual Studio's ARM64 tools; `--arch=x64|arm64`
overrides it), copies
`bomberman.exe` into `{data}\bin` and deletes `{data}\build`, and
makes the Bomberman LIVE files if given the 360 folder or package (`make_live.py` decrypts `default.xex`
in memory with `tools/media/xex.py`: the public Xbox 360 retail key and Windows' AES, no xextool). Each part has a stamp of what it was made
from (the recompiler and the ELF; the runtime sources and `CMakeLists.txt`; the 360 folder and
`tools/media`), so a run after an update redoes only what changed, and prints
`progress 1 Already built` when nothing did. `keeps_copy` lets the launcher run it after an update
without the player's copy: it uses `{data}\game`.

The build tree isn't kept: the library sources and object files are about 500 MB, against 13 MB
for the exe, so an install is about 200 MB instead of 700. The cost is that every update touching
the runtime or the recompiler builds from scratch (a few minutes, and the libraries' source
archives, about 25 MB, are downloaded again); the build stamp is kept in `bin\`. CMake fetches
the libraries as source archives checked against their SHA-256, not git clones, so the setup
step doesn't need Git.

### Decrypting EBOOT.BIN

The setup step runs RPCS3's command line, `rpcs3.exe --decrypt <copy of EBOOT.BIN>`, on a copy in
the temp folder, so the project holds no PS3 keys and the player's folder is never changed. This
game's `EBOOT.BIN` has a free NPDRM license (content ID `SET026-NPUB30051_00-BMANTRIALGAME001`,
license type 3), so RPCS3 needs no `.rap` and no firmware for it. The RPCS3 used is, in order:

1. the folder the player picked (`--rpcs3`, the optional `rpcs3` input);
2. the RPCS3 the game folder is installed in (`<RPCS3>\dev_hdd0\game\NPUB30051`);
3. with `--get-rpcs3` (the "Get RPCS3" tick, on by default): the latest
   `RPCS3/rpcs3-binaries-win` release, checked against its `.sha256`, unpacked with Windows'
   `tar.exe` into `{data}\cache\rpcs3` and deleted after decrypting. Older Windows 10 `tar.exe`
   can't open `.7z`; those players are told to install RPCS3 and pick its folder.

RPCS3 is started with `--allow-any-location` (and again without it, for versions that lack the
option), since it otherwise refuses to run from a temp or OneDrive folder.

Without any of them the step stops with `wrong-input rpcs3`, which reopens that row. A copy that
already has a decrypted `USRDIR\EBOOT.elf` is used as it is. `{data}\cache\eboot-decrypted-from.txt`
holds the hash of the `EBOOT.BIN` it came from, so reruns don't decrypt again.

### Installing the PSN package

Given a `.pkg`, `setup.ps1` checks its header (`\x7FPKG`, content ID with `NPUB30051`), then has
RPCS3 install it: `rpcs3 --allow-any-location --headless --installpkg <pkg>`, with no window, in
about a second. This always uses the download above in `{data}\cache\rpcs3` (so it needs
`--get-rpcs3`), never the player's RPCS3: theirs may be out of date or broken, and RPCS3
installs into its own `dev_hdd0`, which would add the game to their library. The installed
`dev_hdd0\game\NPUB30051` then goes through the folder steps (copy, decrypt with that same
download) and `cache\rpcs3` is deleted. RPCS3 0.0.43 and 0.0.44 crash
while closing after a headless install; the files are complete by then, so success is judged by
`PARAM.SFO` and `USRDIR\EBOOT.BIN` being there, and its output is kept out of the setup's.
`{data}\cache\pkg-installed-from.txt` holds the package's hash, so a rerun with the same package
doesn't install it again.

The official package (`UP0555-NPUB30051_00-BMANLICENSEGAME1`) is version 01.04 already. Its
`EBOOT.BIN` calls `sceNpDrmVerifyUpgradeLicense`, which the runtime answers with `CELL_OK`, the
licensed path, so it plays the full game like any other copy.

### Reading the Xbox 360 package

`tools/media/stfs.py` reads the files out of an STFS package (`LIVE`, `PIRS` or `CON`) as they
are stored, with no keys. `make_live.py` takes the three files it needs from it into a temp
folder. Only contiguous files, or fragmented ones in read-only packages, are read; Bomberman
LIVE's package is read-only with every file contiguous.

Exit codes the launcher explains to the player (`exit_codes`): 1 a fatal error in the game (the
log has it), 2 a bad launch option, 120 not built yet.

## Making a release

1. Commit, with the changelog entry. Only release changes players get: every release is a
   download and a rebuild for every player.
2. Tag it and make the zip:

   ```powershell
   git tag v0.2.0
   ```

   ```powershell
   powershell -ExecutionPolicy Bypass -File tools\release\make_release.ps1 v0.2.0
   ```

   This writes `dist\bomberman-ultra-live-recomp-v0.2.0-Windows-x64.zip` and `-Windows-arm64.zip`
   with `git archive`: only committed files, so no game data, with `recomplauncher.json` at the
   top. The two zips hold the same files. Setup builds for the PC it runs on, and RecompLauncher
   picks the zip whose name matches the PC. `-Arch x64` or `-Arch arm64` writes only one;
   `-Ref <tag>` packs another tag or commit under the version's name.
3. Push the tag and attach both zips to a GitHub release for it (`gh release create v0.2.0 dist\*.zip`).
   Mark test builds as pre-releases.
4. Submit the repo at https://recomplauncher.com/submit?platform=pc the first time, and once it's
   listed, change the README badge's link to its page (`https://recomplauncher.com/game/<id>`).

## Checking a change

- Validate `recomplauncher.json` against
  [the schema](https://recomplauncher.com/schema/recomplauncher.json).
- In RecompLauncher: Settings, Developers, Developer tools, then Add a build and pick an unpacked
  release folder. Its Developer tab lists problems.
- Run the setup step the way the launcher does, from an unpacked release:

  ```powershell
  $env:RECOMPLAUNCHER_DATA = "<release folder>\recompdata"; cmd /c "<release folder>\BombermanUltraLive.bat --prepare --game=<NPUB30051 folder>"
  ```

  Then run it again: it should print `progress 1 Already built` within seconds.

## Not done yet

- **Looks** are off. They were blocked by starting through `BombermanUltraLive.bat`; now that the
  launcher starts `bomberman.exe` itself they could be tried (`looks` in `recomplauncher.json`).
- **Linux / Steam Deck:** untested. The setup step needs Windows' build tools, so it won't work
  through Proton.
