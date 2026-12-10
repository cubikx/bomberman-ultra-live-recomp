# The setup step: BombermanUltraLive.bat --prepare runs this. RecompLauncher runs it with no window
# (see recomplauncher.json); you can run it yourself the same way.
#
#   --game=<folder>     your NPUB30051 folder (PARAM.SFO, USRDIR\...). Copied into the data folder, so
#                       later runs (after an update) work without it. Its USRDIR\EBOOT.BIN is
#                       decrypted with RPCS3, unless a decrypted USRDIR\EBOOT.elf is already there.
#   --game=<file.pkg>   or the game's PSN package: installed and decrypted with an RPCS3 downloaded
#                       into cache\ (needs --get-rpcs3; never your own RPCS3), then as above
#   --rpcs3=<folder>    optional: the RPCS3 to decrypt EBOOT.BIN with. Without it, the RPCS3 the game
#                       folder is installed in (...\dev_hdd0\game\NPUB30051) is used, if there is one.
#   --get-rpcs3         with no RPCS3 to use: download it from its GitHub releases into cache\,
#                       decrypt with it, and delete it again
#   --data=<folder>     where everything goes (default: RECOMPLAUNCHER_DATA, else recompdata\ in the project)
#   --install-tools     install the missing build tools with winget (accepting the Visual Studio
#                       Build Tools license, and those of LLVM, CMake, Ninja and Python)
#   --xbox360=<folder>  optional: your Xbox 360 files for the Bomberman LIVE look and Custom Arenas
#                       (default.xex as it comes, or default_dec.xex, and newmedia\; or the game's
#                       Xbox Live Arcade package, the LIVE file), made into live\ by
#                       tools\media\make_live.py, which decrypts default.xex itself
#   --live-voice        with --xbox360: download vgmstream from its GitHub releases for the voice
#   --arch=x64|arm64    what to build for (default: this PC's Windows, so ARM64 PCs get a native
#                       ARM64 bomberman.exe; that needs Visual Studio's MSVC ARM64 build tools,
#                       which --install-tools adds)
#
# Prints "progress <0-1> <text>" lines. Each part runs only when what it's made from changed, so a
# run after an update rebuilds only what the update touched; with nothing to do it prints
# "progress 1 Already built". A wrong file from the player ends with "wrong-input <id> <reason>"
# and exit code 2; any other failure ends with the reason on the last line and exit code 1.
#
# In the data folder:
#   game\        the game files (your NPUB30051 folder, with EBOOT.elf in place of EBOOT.BIN)
#   generated\   the recompiled game code (made from your copy: it stays on this PC)
#   bin\         bomberman.exe
#   build\       only while building: deleted once bomberman.exe is in bin\, which saves about 500 MB
#                (an update that changes the game builds it again from scratch, a few minutes)
#   live\       the optional Bomberman LIVE files
#   user\        settings, saves, profiles and trophies (made by the game)
#   logs\        the game's output (BombermanUltraLive.bat)
#   cache\       downloaded tools (vgmstream; RPCS3 while it decrypts) and the decryption stamp

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Console]::OutputEncoding = New-Object System.Text.UTF8Encoding($false)
$Inv = [Globalization.CultureInfo]::InvariantCulture

function Out-Line([string]$text) { [Console]::Out.WriteLine($text); [Console]::Out.Flush() }
# anything unexpected: its reason on the last line, where the launcher shows it
trap { Out-Line "Setup stopped: $($_.Exception.Message)"; exit 1 }
function Out-Progress([double]$p, [string]$text) { Out-Line ('progress {0} {1}' -f $p.ToString('0.###', $Inv), $text) }
function Stop-Setup([string[]]$lines) { foreach ($l in $lines) { Out-Line $l }; exit 1 }
function Stop-WrongInput([string]$id, [string]$reason) { Out-Line "wrong-input $id $reason"; exit 2 }

# Runs a program, passing its output on line by line (as text, never as PowerShell errors), and
# returns its exit code. $onLine may turn a line into something else; it returns $null to drop it.
function Invoke-Native([string]$exe, [string[]]$arguments, [scriptblock]$onLine = $null) {
	$saved = $ErrorActionPreference
	$ErrorActionPreference = 'Continue'
	try {
		& $exe @arguments 2>&1 | ForEach-Object {
			$line = "$_"
			if ($onLine) { $line = & $onLine $line }
			if ($null -ne $line) { Out-Line $line }
		}
		return $LASTEXITCODE
	} finally { $ErrorActionPreference = $saved }
}

# --- options -------------------------------------------------------------------------------------
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$Game = $null; $Xbox = $null; $Rpcs3 = $null; $InstallTools = $false; $Voice = $false; $GetRpcs3 = $false; $Arch = $null
$Data = $env:RECOMPLAUNCHER_DATA
for ($i = 0; $i -lt $args.Count; $i++) {
	$a = [string]$args[$i]
	if ($a -eq '--prepare') { }
	elseif ($a -match '^--game=(.*)$') { $Game = $Matches[1] }
	elseif ($a -eq '--game' -and $i + 1 -lt $args.Count) { $i++; $Game = [string]$args[$i] }
	elseif ($a -match '^--data=(.*)$') { $Data = $Matches[1] }
	elseif ($a -eq '--data' -and $i + 1 -lt $args.Count) { $i++; $Data = [string]$args[$i] }
	elseif ($a -match '^--xbox360=(.*)$') { $Xbox = $Matches[1] }
	elseif ($a -match '^--rpcs3=(.*)$') { $Rpcs3 = $Matches[1] }
	elseif ($a -eq '--get-rpcs3') { $GetRpcs3 = $true }
	elseif ($a -eq '--install-tools') { $InstallTools = $true }
	elseif ($a -eq '--live-voice') { $Voice = $true }
	elseif ($a -match '^--arch=(x64|arm64)$') { $Arch = $Matches[1].ToLowerInvariant() }
	else { Stop-Setup "Unknown option: $a" }
}
if (-not $Data) { $Data = Join-Path $Repo 'recompdata' }
# This PC's Windows, from the machine's own setting: an x64 PowerShell running under emulation on
# an ARM64 PC sees AMD64 in its process environment, but the machine value says ARM64.
$HostArch = if ([Environment]::GetEnvironmentVariable('PROCESSOR_ARCHITECTURE', 'Machine') -eq 'ARM64') { 'arm64' } else { 'x64' }
if (-not $Arch) { $Arch = $HostArch }
$Data = [IO.Path]::GetFullPath($Data)
$GameDir = Join-Path $Data 'game'
$Gen = Join-Path $Data 'generated'
$Build = Join-Path $Data 'build'
$LiveDir = Join-Path $Data 'live'
$Bin = Join-Path $Data 'bin'
$Exe = Join-Path $Bin 'bomberman.exe'
New-Item -ItemType Directory -Force -Path $Data | Out-Null

# --- stamps: what each part was made from --------------------------------------------------------
# A part is redone when its stamp differs. A stamp is removed before its part starts and written
# once it has finished, so a run that was cut off never looks finished.
function Get-StringHash([string]$text) {
	$sha = [Security.Cryptography.SHA256]::Create()
	return ([BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($text))) -replace '-', '')
}
function Get-FileSha([string]$path) {
	$sha = [Security.Cryptography.SHA256]::Create()
	$fs = [IO.File]::OpenRead($path)
	try { return ([BitConverter]::ToString($sha.ComputeHash($fs)) -replace '-', '') } finally { $fs.Close() }
}
function Get-TreeHash([string[]]$paths) {
	$lines = foreach ($p in $paths) {
		$base = (Get-Item (Join-Path $Repo $p)).FullName
		$files = if (Test-Path $base -PathType Leaf) { Get-Item $base } else { Get-ChildItem $base -Recurse -File | Where-Object { $_.FullName -notmatch '\\__pycache__\\' } }
		foreach ($f in $files) { $p + $f.FullName.Substring($base.Length) + '=' + (Get-FileSha $f.FullName) }
	}
	return Get-StringHash (($lines | Sort-Object) -join "`n")
}
function Test-Stamp([string]$dir, [string]$value) {
	$f = Join-Path $dir '.setup-stamp'
	return (Test-Path $f) -and ((Get-Content $f -Raw).Trim() -eq $value)
}
function Remove-Stamp([string]$dir) { Remove-Item (Join-Path $dir '.setup-stamp') -Force -ErrorAction SilentlyContinue }
function Write-Stamp([string]$dir, [string]$value) { Set-Content -Path (Join-Path $dir '.setup-stamp') -Value $value -Encoding ASCII }

# --- the player's copy ---------------------------------------------------------------------------
function Read-Sfo([string]$path) {
	$b = [IO.File]::ReadAllBytes($path)
	if ($b.Length -lt 20 -or $b[0] -ne 0 -or $b[1] -ne 0x50 -or $b[2] -ne 0x53 -or $b[3] -ne 0x46) { return $null }
	$keys = [BitConverter]::ToUInt32($b, 8); $values = [BitConverter]::ToUInt32($b, 12); $n = [BitConverter]::ToUInt32($b, 16)
	$r = @{}
	for ($k = 0; $k -lt $n; $k++) {
		$e = 20 + 16 * $k
		$ks = $keys + [BitConverter]::ToUInt16($b, $e); $ke = $ks
		while ($ke -lt $b.Length -and $b[$ke] -ne 0) { $ke++ }
		$fmt = [BitConverter]::ToUInt16($b, $e + 2); $len = [BitConverter]::ToUInt32($b, $e + 4)
		$at = $values + [BitConverter]::ToUInt32($b, $e + 12)
		$name = [Text.Encoding]::ASCII.GetString($b, $ks, $ke - $ks)
		if ($fmt -eq 0x0404) { $r[$name] = [BitConverter]::ToUInt32($b, $at) }
		else { $r[$name] = [Text.Encoding]::UTF8.GetString($b, $at, $len).TrimEnd([char]0) }
	}
	return $r
}

# --- decrypting EBOOT.BIN ------------------------------------------------------------------------
# RPCS3's own command line (rpcs3 --decrypt) does it, so no keys live in this project. This game's
# EBOOT.BIN has a free NPDRM license, so it needs no .rap from the player.
$MagicElf = '7F454C46'    # \x7FELF
$MagicSelf = '53434500'   # SCE\0
$DecryptStamp = Join-Path $Data 'cache\eboot-decrypted-from.txt'   # hash of the EBOOT.BIN that game\USRDIR\EBOOT.elf came from
function Get-Magic([string]$path) {
	$b = New-Object byte[] 4
	$fs = [IO.File]::OpenRead($path); try { [void]$fs.Read($b, 0, 4) } finally { $fs.Close() }
	return ([BitConverter]::ToString($b) -replace '-', '')
}
# The player's RPCS3: the folder they picked, or the one the game folder is installed in
# (<RPCS3>\dev_hdd0\game\NPUB30051).
function Find-Rpcs3 {
	if ($Rpcs3) {
		$exe = Join-Path ([IO.Path]::GetFullPath($Rpcs3)) 'rpcs3.exe'
		if (Test-Path $exe) { return $exe }
		if ((Test-Path $Rpcs3 -PathType Leaf) -and $Rpcs3 -match 'rpcs3\.exe$') { return [IO.Path]::GetFullPath($Rpcs3) }
		Stop-WrongInput 'rpcs3' 'No rpcs3.exe in that folder. Pick the folder RPCS3 is installed in.'
	}
	$d = $Game
	if (-not $d) { return $null }
	for ($k = 0; $k -lt 4; $k++) {
		$d = Split-Path $d -Parent
		if (-not $d) { break }
		$exe = Join-Path $d 'rpcs3.exe'
		if (Test-Path $exe) { return $exe }
	}
	return $null
}
# The latest RPCS3 for Windows from its GitHub releases, checked against its published SHA-256,
# unpacked into cache\rpcs3 (deleted again after decrypting).
function Get-Rpcs3([double]$at = 0.03) {
	Out-Progress $at 'Downloading RPCS3 (about 40 MB)'
	[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
	$dir = Join-Path $Data 'cache\rpcs3'
	$tmp = Join-Path ([IO.Path]::GetTempPath()) 'bomberman-rpcs3'
	try {
		$rel = Invoke-RestMethod -UseBasicParsing -Headers @{ 'User-Agent' = 'BombermanUltraLive-setup' } 'https://api.github.com/repos/RPCS3/rpcs3-binaries-win/releases/latest'
		$asset = $rel.assets | Where-Object { $_.name -like '*_win64_msvc.7z' } | Select-Object -First 1
		$sum = $rel.assets | Where-Object { $asset -and $_.name -eq "$($asset.name).sha256" } | Select-Object -First 1
		if (-not $asset -or -not $sum) { throw 'its latest release has no Windows download with a SHA-256' }
		Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
		New-Item -ItemType Directory -Force -Path $tmp | Out-Null
		$archive = Join-Path $tmp $asset.name
		Invoke-WebRequest -UseBasicParsing $asset.browser_download_url -OutFile $archive
		Invoke-WebRequest -UseBasicParsing $sum.browser_download_url -OutFile "$archive.sha256"
	} catch { Stop-Setup @("Couldn't download RPCS3: $($_.Exception.Message)", 'Check your internet connection and set up again, or install RPCS3 from https://rpcs3.net and pick its folder.') }
	$expected = ((Get-Content "$archive.sha256" -Raw).Trim() -split '\s+')[0]
	if ((Get-FileSha $archive) -ne $expected.ToUpperInvariant()) { Stop-Setup 'The RPCS3 download was damaged (its SHA-256 doesn''t match). Set up again.' }
	Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
	New-Item -ItemType Directory -Force -Path $dir | Out-Null
	$saved = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
	& "$env:SystemRoot\System32\tar.exe" -xf $archive -C $dir 2>&1 | Out-Null
	$ErrorActionPreference = $saved
	Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
	$exe = Get-ChildItem $dir -Filter rpcs3.exe -Recurse -Depth 2 -ErrorAction SilentlyContinue | Select-Object -First 1
	if (-not $exe) {
		Stop-Setup @('Couldn''t unpack RPCS3 (older Windows 10 versions can''t open .7z files).',
			'Install RPCS3 from https://rpcs3.net, then pick its folder on the setup screen and set up again.')
	}
	return $exe.FullName
}
# Decrypts a copy of EBOOT.BIN in the temp folder; returns the EBOOT.elf it made.
function Invoke-Decrypt([string]$exe, [string]$bin) {
	$work = Join-Path ([IO.Path]::GetTempPath()) 'bomberman-decrypt'
	Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
	New-Item -ItemType Directory -Force -Path $work | Out-Null
	$copy = Join-Path $work 'EBOOT.BIN'
	Copy-Item $bin $copy
	$out = Join-Path $work 'EBOOT.elf'
	$logDir = Join-Path (Split-Path $exe) 'log'   # a fresh RPCS3 complains without it
	if (-not (Test-Path $logDir)) { New-Item -ItemType Directory -Force -Path $logDir | Out-Null }
	# RPCS3 refuses to start from a temp or OneDrive folder unless told it may; RPCS3 versions
	# without that option are tried again without it.
	foreach ($extra in @('--allow-any-location ', '')) {
		$psi = New-Object Diagnostics.ProcessStartInfo $exe
		$psi.Arguments = "$extra--decrypt `"$copy`""
		$psi.WorkingDirectory = Split-Path $exe
		$psi.UseShellExecute = $false; $psi.CreateNoWindow = $true
		$psi.RedirectStandardInput = $true   # closed at once: RPCS3 asks for a key there when it can't decrypt
		$p = [Diagnostics.Process]::Start($psi)
		$p.StandardInput.Close()
		if (-not $p.WaitForExit(180000)) { try { $p.Kill() } catch { }; return $null }
		if ((Test-Path $out) -and (Get-Magic $out) -eq $MagicElf) { return $out }
	}
	return $null
}

# --- installing the PSN package ------------------------------------------------------------------
# RPCS3 installs it (rpcs3 --headless --installpkg), so again no keys live here. It installs into
# its own dev_hdd0, so it is always a fresh download in cache\rpcs3 (also used to decrypt, then
# deleted): never the player's RPCS3, which may be out of date and would get the game added.
$PkgStamp = Join-Path $Data 'cache\pkg-installed-from.txt'   # hash of the package game\ came from
$PkgRpcs3 = $null   # the downloaded RPCS3 that installed the package
# Installs the package with that RPCS3; returns the game folder it made.
function Install-Pkg([string]$exe, [string]$pkg) {
	$root = Split-Path $exe
	$logDir = Join-Path $root 'log'
	if (-not (Test-Path $logDir)) { New-Item -ItemType Directory -Force -Path $logDir | Out-Null }
	$target = Join-Path $root 'dev_hdd0\game\NPUB30051'
	foreach ($extra in @('--allow-any-location ', '')) {
		Remove-Item $target -Recurse -Force -ErrorAction SilentlyContinue
		$psi = New-Object Diagnostics.ProcessStartInfo $exe
		$psi.Arguments = "$extra--headless --installpkg `"$pkg`""
		$psi.WorkingDirectory = $root
		$psi.UseShellExecute = $false; $psi.CreateNoWindow = $true
		$psi.RedirectStandardInput = $true
		$psi.RedirectStandardOutput = $true; $psi.RedirectStandardError = $true   # kept out of the setup's output
		$p = [Diagnostics.Process]::Start($psi)
		$p.StandardInput.Close()
		[void]$p.StandardOutput.ReadToEndAsync(); [void]$p.StandardError.ReadToEndAsync()
		# RPCS3 may crash while closing after a headless install; the files are complete by then.
		if (-not $p.WaitForExit(600000)) { try { $p.Kill() } catch { }; return $null }
		if ((Test-Path (Join-Path $target 'PARAM.SFO')) -and (Test-Path (Join-Path $target 'USRDIR\EBOOT.BIN'))) { return $target }
	}
	return $null
}

Out-Progress 0.01 'Checking your copy of the game'
New-Item -ItemType Directory -Force -Path (Join-Path $Data 'cache') | Out-Null
$pkgHash = $null
if ($Game -and (Test-Path $Game -PathType Leaf)) {
	$Game = [IO.Path]::GetFullPath($Game)
	$head = New-Object byte[] 0x60
	$fs = [IO.File]::OpenRead($Game); try { [void]$fs.Read($head, 0, $head.Length) } finally { $fs.Close() }
	if ([BitConverter]::ToString($head, 0, 4) -ne '7F-50-4B-47') { Stop-WrongInput 'game' 'That file isn''t a PS3 package (.pkg). Pick the game''s .pkg, or its NPUB30051 folder.' }
	$contentId = [Text.Encoding]::ASCII.GetString($head, 0x30, 0x24).TrimEnd([char]0)
	if ($contentId.Length -lt 16 -or $contentId.Substring(7, 9) -ne 'NPUB30051') { Stop-WrongInput 'game' "That package is $contentId, not Bomberman ULTRA (NPUB30051, the North American PSN release)." }
	$pkgHash = Get-FileSha $Game
	if ((Test-Path $PkgStamp) -and ((Get-Content $PkgStamp -Raw).Trim() -eq $pkgHash) -and (Test-Path (Join-Path $GameDir 'USRDIR\EBOOT.elf'))) {
		$Game = $null; $pkgHash = $null   # installed from this package before: game\ is ready
	} else {
		Remove-Item $PkgStamp -Force -ErrorAction SilentlyContinue
		if (-not $GetRpcs3) {
			Stop-WrongInput 'game' 'Installing the game''s .pkg needs RPCS3, downloaded just for this: tick "Get RPCS3 to decrypt the game" on the setup screen, or pick the game''s installed NPUB30051 folder instead.'
		}
		$pkgFile = $Game
		$PkgRpcs3 = Get-Rpcs3 0.012
		Out-Progress 0.015 'Installing the game package with RPCS3'
		$Game = Install-Pkg $PkgRpcs3 $pkgFile
		if (-not $Game) {
			Remove-Item (Join-Path $Data 'cache\rpcs3') -Recurse -Force -ErrorAction SilentlyContinue
			Stop-Setup @("RPCS3 couldn't install $pkgFile.", 'Update RPCS3, or install the package in RPCS3 yourself (File, Install Packages) and pick the game''s NPUB30051 folder.')
		}
	}
}
if ($Game) {
	if (-not $pkgHash) { Remove-Item $PkgStamp -Force -ErrorAction SilentlyContinue }   # game\ comes from a folder now
	$Game = [IO.Path]::GetFullPath($Game)
	if (-not (Test-Path $Game -PathType Container)) { Stop-WrongInput 'game' "That isn't a folder. Pick your game's NPUB30051 folder." }
	$sfoPath = Join-Path $Game 'PARAM.SFO'
	$sfo = if (Test-Path $sfoPath) { Read-Sfo $sfoPath } else { $null }
	if (-not $sfo) { Stop-WrongInput 'game' 'No PARAM.SFO in that folder. Pick the NPUB30051 folder itself, the one holding PARAM.SFO and USRDIR.' }
	if ($sfo['TITLE_ID'] -ne 'NPUB30051') { Stop-WrongInput 'game' "That is $($sfo['TITLE_ID']), not Bomberman ULTRA (NPUB30051, the North American PSN release)." }
	if ($sfo['VERSION'] -and $sfo['VERSION'] -ne '01.04') { Stop-WrongInput 'game' "That copy is version $($sfo['VERSION']). The port needs version 01.04: install the game's update in RPCS3 first." }
	# A decrypted EBOOT.elf the player made is used as it is; otherwise EBOOT.BIN is decrypted below.
	$srcElf = Join-Path $Game 'USRDIR\EBOOT.elf'
	$srcBin = Join-Path $Game 'USRDIR\EBOOT.BIN'
	$haveElf = (Test-Path $srcElf) -and ((Get-Magic $srcElf) -eq $MagicElf)
	if (-not $haveElf) {
		if (-not (Test-Path $srcBin)) { Stop-WrongInput 'game' 'No USRDIR\EBOOT.BIN in that folder. Pick the whole NPUB30051 folder, as installed on your PS3 or in RPCS3.' }
		if ((Get-Magic $srcBin) -ne $MagicSelf) { Stop-WrongInput 'game' 'USRDIR\EBOOT.BIN is damaged. Copy the game folder from your PS3 or RPCS3 again.' }
	}
	if ($Game.TrimEnd('\') -ne $GameDir.TrimEnd('\')) {
		Out-Progress 0.02 'Copying the game files'
		$skip = @('EBOOT.BIN', 'Thumbs.db'); if (-not $haveElf) { $skip += 'EBOOT.elf' }
		$saved = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
		& robocopy $Game $GameDir /MIR /XF @skip /R:1 /W:1 /NFL /NDL /NJH /NJS /NP | Out-Null
		$rc = $LASTEXITCODE; $ErrorActionPreference = $saved
		if ($rc -ge 8) { Stop-Setup "Couldn't copy the game files from $Game to $GameDir (robocopy code $rc)." }
	}
	if ($haveElf) { Remove-Item $DecryptStamp -Force -ErrorAction SilentlyContinue }
	else {
		$binHash = Get-FileSha $srcBin
		$dstElf = Join-Path $GameDir 'USRDIR\EBOOT.elf'
		$current = (Test-Path $dstElf) -and (Test-Path $DecryptStamp) -and ((Get-Content $DecryptStamp -Raw).Trim() -eq $binHash)
		if (-not $current) {
			Remove-Item $DecryptStamp -Force -ErrorAction SilentlyContinue
			$rpcs3Exe = if ($PkgRpcs3) { $PkgRpcs3 } else { Find-Rpcs3 }
			$downloaded = $false
			if (-not $rpcs3Exe) {
				if (-not $GetRpcs3) {
					Stop-WrongInput 'rpcs3' 'EBOOT.BIN needs decrypting, and your game folder isn''t inside an RPCS3 install. Pick your RPCS3 folder here, or tick "Get RPCS3 to decrypt the game" on the setup screen.'
				}
				$rpcs3Exe = Get-Rpcs3; $downloaded = $true
			}
			Out-Progress 0.04 'Decrypting EBOOT.BIN with RPCS3'
			$made = Invoke-Decrypt $rpcs3Exe $srcBin
			if ($made) {
				Copy-Item $made $dstElf -Force
				Set-Content -Path $DecryptStamp -Value $binHash -Encoding ASCII
			}
			Remove-Item (Join-Path ([IO.Path]::GetTempPath()) 'bomberman-decrypt') -Recurse -Force -ErrorAction SilentlyContinue
			if ($downloaded) { Remove-Item (Join-Path $Data 'cache\rpcs3') -Recurse -Force -ErrorAction SilentlyContinue }
			if (-not $made) {
				Stop-Setup @("RPCS3 ($rpcs3Exe) couldn't decrypt USRDIR\EBOOT.BIN.",
					'Update RPCS3, or decrypt it yourself (RPCS3: Utilities, Decrypt PS3 Binaries) and put EBOOT.elf next to EBOOT.BIN.')
			}
		}
	}
}
if ($pkgHash) {
	# game\ has what the package installed: the RPCS3 that installed it is no longer needed
	Remove-Item (Join-Path $Data 'cache\rpcs3') -Recurse -Force -ErrorAction SilentlyContinue
	Set-Content -Path $PkgStamp -Value $pkgHash -Encoding ASCII
}
$Elf = Join-Path $GameDir 'USRDIR\EBOOT.elf'
if (-not (Test-Path $Elf)) { Stop-WrongInput 'game' 'Pick your NPUB30051 folder or the game''s .pkg to set the game up.' }

# --- what needs doing ----------------------------------------------------------------------------
$elfHash = Get-FileSha $Elf
$recompStamp = Get-StringHash ((Get-TreeHash @('recomp')) + $elfHash)
$buildStamp = Get-StringHash ($recompStamp + (Get-TreeHash @('runtime', 'CMakeLists.txt')))
if ($Arch -ne 'x64') { $buildStamp = Get-StringHash ($buildStamp + "|$Arch") }   # x64 stamps stay as they were
$liveStamp = $null
if ($Xbox) {
	$Xbox = [IO.Path]::GetFullPath($Xbox)
	if (Test-Path $Xbox -PathType Leaf) {
		# the game's Xbox Live Arcade package itself (a LIVE file): make_live.py reads it with stfs.py
		if ((Get-Magic $Xbox) -notin @('4C495645', '50495253', '434F4E20')) { Stop-WrongInput 'xbox360' 'That file isn''t an Xbox 360 package. Pick Bomberman LIVE''s package (the LIVE file in Content\0000000000000000\5841083F\000D0000) or the folder holding its default.xex.' }
	}
	elseif (-not ((Test-Path (Join-Path $Xbox 'default.xex')) -or (Test-Path (Join-Path $Xbox 'default_dec.xex')))) { Stop-WrongInput 'xbox360' 'No default.xex in that folder. Pick the folder holding Bomberman LIVE''s default.xex and newmedia folder.' }
	elseif (-not (Test-Path (Join-Path $Xbox 'newmedia\XUIResource2.xzp'))) { Stop-WrongInput 'xbox360' 'No newmedia\XUIResource2.xzp in that folder. Copy the game''s newmedia folder into it.' }
	$liveStamp = Get-StringHash ("$Xbox|$Voice|$elfHash|" + (Get-TreeHash @('tools\media')))
}
$needRecomp = -not ((Test-Stamp $Gen $recompStamp) -and (Test-Path (Join-Path $Gen 'ppu_funcs.h')))
$needBuild = $needRecomp -or -not ((Test-Stamp $Bin $buildStamp) -and (Test-Path $Exe))
$needLive = $liveStamp -and -not (Test-Stamp $LiveDir $liveStamp)
if (-not ($needRecomp -or $needBuild -or $needLive)) {
	Out-Progress 1 'Already built'
	exit 0
}

# --- build tools ---------------------------------------------------------------------------------
function Update-ToolPath {
	$env:Path = @(
		[Environment]::GetEnvironmentVariable('Path', 'Machine'), [Environment]::GetEnvironmentVariable('Path', 'User'),
		"$env:ProgramFiles\LLVM\bin", "$env:ProgramFiles\CMake\bin", "$env:LOCALAPPDATA\Microsoft\WinGet\Links"
	) -join ';'
}
# The Visual Studio component that builds for $Arch, and the vcvars script that sets it up: for
# ARM64, the native ARM64 tools on an ARM64 PC, otherwise the x64-hosted cross tools.
$VsComponent = if ($Arch -eq 'arm64') { 'Microsoft.VisualStudio.Component.VC.Tools.ARM64' } else { 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64' }
$Vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
function Find-Vcvars([string]$dir) {
	$names = if ($Arch -eq 'x64') { @('vcvars64.bat') } elseif ($HostArch -eq 'arm64') { @('vcvarsarm64.bat', 'vcvarsamd64_arm64.bat') } else { @('vcvarsamd64_arm64.bat') }
	foreach ($n in $names) {
		$f = Join-Path $dir "VC\Auxiliary\Build\$n"
		if (Test-Path $f) { return $f }
	}
	return $null
}
function Find-VsDir {
	if (-not (Test-Path $Vswhere)) { return $null }
	$dir = & $Vswhere -latest -products * -requires $VsComponent -property installationPath
	if ($dir -and (Find-Vcvars "$dir".Trim())) { return "$dir".Trim() }
	return $null
}
# Visual Studio installed with C++ but without the tools for $Arch: its folder, so its installer
# can add them.
function Find-VsWithout {
	if (-not (Test-Path $Vswhere)) { return $null }
	$dir = & $Vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
	if ($dir) { return "$dir".Trim() }
	return $null
}
function Find-Python {
	foreach ($cmd in @(@('py', '-3'), @('python'))) {
		if (-not (Get-Command $cmd[0] -ErrorAction SilentlyContinue)) { continue }
		$saved = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
		$pyArgs = @($cmd | Select-Object -Skip 1) + @('-c', 'import sys; sys.exit(0 if sys.version_info >= (3, 10) else 1)')
		& $cmd[0] @pyArgs 2>&1 | Out-Null
		$ok = $LASTEXITCODE -eq 0; $ErrorActionPreference = $saved
		if ($ok) { return , $cmd }
	}
	return $null
}
# Visual Studio's build environment (vcvars64, or the ARM64 one), brought into this process.
function Import-VsEnv([string]$vs) {
	$vcvars = Find-Vcvars $vs
	$saved = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
	$vars = & cmd /c "call `"$vcvars`" >nul 2>&1 && set" 2>&1
	$ErrorActionPreference = $saved
	foreach ($v in $vars) { if ("$v" -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] } }
}
# Each missing tool: its name and the winget package that brings it.
function Get-MissingTools {
	$missing = @()
	$script:VsDir = Find-VsDir
	if (-not $script:VsDir) {
		if ($Arch -eq 'arm64') { $missing += , @('Visual Studio 2022 Build Tools (Desktop development with C++, MSVC ARM64 build tools)', 'Microsoft.VisualStudio.2022.BuildTools') }
		else { $missing += , @('Visual Studio 2022 Build Tools (Desktop development with C++)', 'Microsoft.VisualStudio.2022.BuildTools') }
	}
	else { Import-VsEnv $script:VsDir }
	if (-not (Get-Command clang-cl -ErrorAction SilentlyContinue)) { $missing += , @('LLVM (clang-cl)', 'LLVM.LLVM') }
	if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { $missing += , @('CMake', 'Kitware.CMake') }
	if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) { $missing += , @('Ninja', 'Ninja-build.Ninja') }
	$script:Py = Find-Python
	if (-not $script:Py) { $missing += , @('Python 3.10 or newer', 'Python.Python.3.13') }
	return , $missing
}

Out-Progress 0.05 'Checking the build tools'
Update-ToolPath
$missing = Get-MissingTools
if ($missing.Count -gt 0 -and $InstallTools) {
	if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
		Stop-Setup @('winget is missing, so the build tools can''t be installed for you.',
			"Install them yourself, then set up again: $(($missing | ForEach-Object { $_[0] }) -join ', ').",
			'Links: https://github.com/cubikx/bomberman-ultra-live-recomp#what-you-need')
	}
	$n = 0
	foreach ($t in $missing) {
		Out-Progress (0.05 + 0.05 * $n / $missing.Count) "Installing $($t[0]) (Windows may ask for permission)"
		$wg = @('install', '--id', $t[1], '-e', '--accept-package-agreements', '--accept-source-agreements', '--disable-interactivity')
		if ($t[1] -eq 'Microsoft.VisualStudio.2022.BuildTools') {
			$vsAdd = '--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended'
			if ($Arch -eq 'arm64') {
				$vsAdd += " --add $VsComponent"
				$have = Find-VsWithout
				if ($have) {
					# Visual Studio is there without the ARM64 tools: winget would only say it's
					# installed already, so its own installer adds them
					$installer = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\setup.exe'
					[void](Invoke-Native $installer @('modify', '--installPath', $have, '--add', $VsComponent, '--passive', '--wait', '--norestart'))
					$n++
					continue
				}
			}
			$wg += @('--override', "--passive --wait $vsAdd")
		} else { $wg += '--silent' }
		[void](Invoke-Native 'winget' $wg { param($l) if ($l -match '\S' -and $l -notmatch '^[\s\-\\|/]+$|[\u2580-\u259F]') { $l } else { $null } })
		$n++
	}
	Update-ToolPath
	$missing = Get-MissingTools
}
if ($missing.Count -gt 0) {
	$names = ($missing | ForEach-Object { $_[0] }) -join ', '
	if ($InstallTools) {
		$vsHint = if ($Arch -eq 'arm64') { 'If Visual Studio is installed without them, open Visual Studio Installer and add "Desktop development with C++" and "MSVC ARM64 build tools".' }
			else { 'If Visual Studio is installed without C++, open Visual Studio Installer and add "Desktop development with C++".' }
		Stop-Setup @("Still missing after installing: $names.", $vsHint,
			'Restart your PC if a tool was just installed, then set up again.')
	}
	Stop-Setup @("Missing: $names.",
		'Tick "Install the build tools" on the setup screen to install them, or install them yourself (README, "What you need"), then set up again.')
}

# --- recompile -----------------------------------------------------------------------------------
$PyExe = $Py[0]; $PyPre = @($Py | Select-Object -Skip 1) + '-I'
if ($needRecomp) {
	Out-Progress 0.12 'Recompiling the game code (about a minute)'
	Remove-Stamp $Gen
	if (Test-Path $Gen) { Remove-Item $Gen -Recurse -Force }
	New-Item -ItemType Directory -Force -Path $Gen | Out-Null
	$spu = Join-Path $Gen 'spu'
	$steps = @(
		@((Join-Path $Repo 'recomp\recompile.py'), $Elf, $Gen),
		@((Join-Path $Repo 'recomp\spu_recompile.py'), $Elf, '0x1A1F00', '42240', '0x1000', '0x1010', 'job_1a1f00', $spu),
		@((Join-Path $Repo 'recomp\spu_recompile.py'), $Elf, '0x18D280', '0x14370', '0x3000', '0x3080', 'multistream', $spu)
	)
	$n = 0
	foreach ($s in $steps) {
		$rc = Invoke-Native $PyExe ($PyPre + $s)
		if ($rc -ne 0) {
			if ($n -eq 0) { Stop-WrongInput 'game' 'The game code could not be recompiled from that copy. The port needs version 01.04 of the game, decrypted from that version''s EBOOT.BIN.' }
			Stop-Setup "Recompiling the game code stopped with code $rc."
		}
		$n++
		Out-Progress (0.12 + 0.13 * $n / $steps.Count) 'Recompiling the game code'
	}
	Write-Stamp $Gen $recompStamp
}

# --- build ---------------------------------------------------------------------------------------
if ($needBuild) {
	Out-Progress 0.26 'Preparing the build (downloads SDL, Vulkan headers and other libraries, about 25 MB)'
	Remove-Stamp $Bin
	# Always a clean build: build\ is deleted after each one anyway, and what an earlier run left
	# (cut off, or an older version that kept build\) is not reused.
	if (Test-Path $Build) { Remove-Item $Build -Recurse -Force }
	$clang = (Get-Command clang-cl).Source -replace '\\', '/'
	$cfg = @('-S', $Repo, '-B', $Build, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
		"-DCMAKE_C_COMPILER=$clang", "-DCMAKE_CXX_COMPILER=$clang", "-DGENERATED_DIR=$($Gen -replace '\\', '/')")
	if ($Arch -eq 'arm64') { $cfg += @('-DCMAKE_C_COMPILER_TARGET=aarch64-pc-windows-msvc', '-DCMAKE_CXX_COMPILER_TARGET=aarch64-pc-windows-msvc') }
	$rc = Invoke-Native 'cmake' $cfg
	if ($rc -ne 0) { Stop-Setup @("Setting up the build stopped with code $rc.", 'If it says a download failed, check your internet connection and set up again.') }
	$script:lastPct = -1
	$rc = Invoke-Native 'cmake' @('--build', $Build) {
		param($l)
		if ($l -match '^\[(\d+)/(\d+)\]') {
			$pct = [int](100 * [int]$Matches[1] / [int]$Matches[2])
			if ($pct -ne $script:lastPct) {
				$script:lastPct = $pct
				return ('progress {0} Building the game ({1}%)' -f (0.3 + 0.62 * $pct / 100).ToString('0.###', $Inv), $pct)
			}
			return $null
		}
		return $l
	}
	$built = Join-Path $Build 'bomberman.exe'
	if ($rc -ne 0 -or -not (Test-Path $built)) { Stop-Setup "The build stopped with code $rc. The lines above say why." }
	New-Item -ItemType Directory -Force -Path $Bin | Out-Null
	Copy-Item $built $Exe -Force
	Write-Stamp $Bin $buildStamp
	# The rest of build\ (library sources, object files: about 500 MB) is only needed to build again.
	Out-Progress 0.92 'Cleaning up the build files'
	Remove-Item $Build -Recurse -Force -ErrorAction SilentlyContinue
}

# --- Bomberman LIVE files (optional) -------------------------------------------------------------
if ($needLive) {
	Out-Progress 0.93 'Making the Bomberman LIVE files from your Xbox 360 copy'
	New-Item -ItemType Directory -Force -Path $LiveDir | Out-Null
	Remove-Stamp $LiveDir
	$live = @((Join-Path $Repo 'tools\media\make_live.py'), $Xbox, '--ps3', $GameDir, '--out', $LiveDir)
	if ($Voice) {
		$vg = Join-Path $Data 'cache\vgmstream\vgmstream-cli.exe'
		if (-not (Test-Path $vg)) {
			Out-Progress 0.94 'Downloading vgmstream for the voice'
			$zip = Join-Path ([IO.Path]::GetTempPath()) 'vgmstream-win64.zip'
			try {
				Invoke-WebRequest -UseBasicParsing 'https://github.com/vgmstream/vgmstream/releases/latest/download/vgmstream-win64.zip' -OutFile $zip
				Expand-Archive -Path $zip -DestinationPath (Split-Path $vg) -Force
			} catch { Stop-Setup "Couldn't download vgmstream: $($_.Exception.Message)" }
		}
		$live += @('--vgmstream', $vg)
	} else { $live += '--no-voice' }
	$rc = Invoke-Native $PyExe ($PyPre + $live)
	if ($rc -ne 0) { Stop-Setup "Making the Bomberman LIVE files stopped with code $rc. The lines above say why." }
	Write-Stamp $LiveDir $liveStamp
}

Out-Progress 1 'Ready to play'
exit 0
