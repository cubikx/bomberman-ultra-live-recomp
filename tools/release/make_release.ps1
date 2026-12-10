# Makes the release zips that RecompLauncher installs: the committed project (no game files, nothing
# untracked), with recomplauncher.json and BombermanUltraLive.bat at the top.
#
#   powershell -ExecutionPolicy Bypass -File tools\release\make_release.ps1 v0.2.0 [output folder] [-Arch x64|arm64] [-Ref <tag or commit>]
#
# Writes one zip per Windows architecture, bomberman-ultra-live-recomp-<version>-Windows-x64.zip
# and -Windows-arm64.zip (or only the one -Arch names). Their contents are the same: the player's
# setup step builds for the PC it runs on. The names are how RecompLauncher picks the file for a PC.
#
# Tag the commit first (git tag v0.2.0), then attach the zips to the GitHub release for that tag.
# -Ref packs another tag or commit under that version's name.
# Players' setup step rebuilds whatever the new release changed, so only tag changes they get.
param(
	[Parameter(Mandatory = $true)][string]$Version,
	[string]$OutDir = '',
	[ValidateSet('x64', 'arm64', 'all')][string]$Arch = 'all',
	[string]$Ref = ''
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $OutDir) { $OutDir = Join-Path $repo 'dist' }   # not in param(): Windows PowerShell has no $PSScriptRoot there
if ($Version -notmatch '^v\d+\.\d+\.\d+') { throw "Version looks like v1.2.3 (got '$Version')." }

Push-Location $repo
try {
	$dirty = git status --porcelain --untracked-files=no
	if ($dirty -and -not $Ref) { Write-Warning 'There are uncommitted changes; the zip only has what is committed.' }
	if ($Ref) {
		git rev-parse -q --verify "$Ref^{commit}" > $null
		if ($LASTEXITCODE -ne 0) { throw "No tag or commit $Ref." }
	} else {
		$Ref = 'HEAD'
		git rev-parse -q --verify "refs/tags/$Version" > $null
		if ($LASTEXITCODE -eq 0) { $Ref = "refs/tags/$Version" } else { Write-Warning "No tag $Version yet; packing HEAD." }
	}
	New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
	$arches = if ($Arch -eq 'all') { @('x64', 'arm64') } else { @($Arch) }
	foreach ($a in $arches) {
		$zip = Join-Path (Resolve-Path $OutDir) "bomberman-ultra-live-recomp-$Version-Windows-$a.zip"
		git archive --format=zip --prefix="bomberman-ultra-live-recomp-$Version/" -o $zip $Ref
		if ($LASTEXITCODE -ne 0) { throw 'git archive failed.' }
		Write-Output "Wrote $zip"
	}
} finally { Pop-Location }
