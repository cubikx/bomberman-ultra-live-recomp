# Makes the release zip that RecompLauncher installs: the committed project (no game files, nothing
# untracked), with recomplauncher.json and BombermanUltraLive.bat at the top.
#
#   powershell -ExecutionPolicy Bypass -File tools\release\make_release.ps1 v0.2.0 [output folder]
#
# Tag the commit first (git tag v0.2.0), then attach the zip to the GitHub release for that tag.
# Players' setup step rebuilds whatever the new release changed, so only tag changes they get.
param(
	[Parameter(Mandatory = $true)][string]$Version,
	[string]$OutDir = ''
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not $OutDir) { $OutDir = Join-Path $repo 'dist' }   # not in param(): Windows PowerShell has no $PSScriptRoot there
if ($Version -notmatch '^v\d+\.\d+\.\d+') { throw "Version looks like v1.2.3 (got '$Version')." }

Push-Location $repo
try {
	$dirty = git status --porcelain --untracked-files=no
	if ($dirty) { Write-Warning 'There are uncommitted changes; the zip only has what is committed.' }
	$ref = 'HEAD'
	git rev-parse -q --verify "refs/tags/$Version" > $null
	if ($LASTEXITCODE -eq 0) { $ref = "refs/tags/$Version" } else { Write-Warning "No tag $Version yet; packing HEAD." }
	New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
	$zip = Join-Path (Resolve-Path $OutDir) "bomberman-ultra-live-recomp-$Version-Windows-x64.zip"
	git archive --format=zip --prefix="bomberman-ultra-live-recomp-$Version/" -o $zip $ref
	if ($LASTEXITCODE -ne 0) { throw 'git archive failed.' }
	Write-Output "Wrote $zip"
} finally { Pop-Location }
