# Fills local/ with what a port needs besides the disc image, with no other project on the machine:
#   - BizHawk 2.11.1 (the oracle), from its official GitHub release, SHA-256 checked, into local/tools/BizHawk-2.11.1/;
#   - the owner's Saturn BIOS, from this kit's `local-files` branch, SHA-256 checked, into local/bios/ and BizHawk's
#     Firmware folder (owner, 2026-12-09: the branch is never merged into main and never pushed to a port's repo);
#   - SDL3 and libchdr need nothing here: the first configure fetches them, pinned by commit and SHA-256
#     (cmake/Sdl3.cmake, cmake/Libchdr.cmake), into local/deps/.
# Usage: powershell -File tools/setup_local.ps1 [-Kit <kit repository URL or path>]
# Safe to run again: whatever is already in place and correct is kept.
param(
    [string]$Kit = "https://github.com/danisandoval/Saturn-Port-Engine.git"
)
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path "$PSScriptRoot\..").Path
$local = Join-Path $repo "local"

$BizHawkUrl = "https://github.com/TASEmulators/BizHawk/releases/download/2.11.1/BizHawk-2.11.1-win-x64.zip"
$BizHawkSha = "DD7CBD5E205B09C5BCE6AFABC4F8AA525ACC0BBEB9753B198A8DB3FE6A5E5717"
$BiosName = "Sega Saturn BIOS (USA).bin"
$BiosSha = "96E106F740AB448CF89F0DD49DFBAC7FE5391CB6BD6E14AD5E3061C13330266F"

function Test-Sha($path, $want) { (Test-Path $path) -and ((Get-FileHash $path -Algorithm SHA256).Hash -eq $want) }

# BizHawk
$bizhawk = Join-Path $local "tools\BizHawk-2.11.1"
if (Test-Path (Join-Path $bizhawk "EmuHawk.exe")) {
    "BizHawk: in place ($bizhawk)"
} else {
    $dl = Join-Path $local "tools\dl"
    New-Item -ItemType Directory -Force $dl | Out-Null
    $zip = Join-Path $dl "BizHawk-2.11.1-win-x64.zip"
    if (-not (Test-Sha $zip $BizHawkSha)) {
        "BizHawk: downloading the official 2.11.1 release (98 MB) ..."
        curl.exe -sSL --fail -o $zip $BizHawkUrl
        if ($LASTEXITCODE -ne 0) { throw "BizHawk download failed ($BizHawkUrl)" }
    }
    if (-not (Test-Sha $zip $BizHawkSha)) { throw "BizHawk zip SHA-256 is not the pinned ${BizHawkSha}: not used" }
    Expand-Archive -Path $zip -DestinationPath $bizhawk -Force
    "BizHawk: unpacked to $bizhawk (SHA-256 checked)"
}

# BIOS
$bios = Join-Path $local "bios\$BiosName"
if (Test-Sha $bios $BiosSha) {
    "BIOS: in place"
} else {
    New-Item -ItemType Directory -Force (Split-Path $bios) | Out-Null
    "BIOS: fetching the local-files branch of $Kit ..."
    git -C $repo fetch --quiet --no-tags $Kit local-files
    if ($LASTEXITCODE -ne 0) { throw "cannot fetch the local-files branch from $Kit" }
    # cmd's redirect keeps the bytes exactly (PowerShell's would re-encode them).
    cmd /c "git -C `"$repo`" cat-file blob `"FETCH_HEAD:bios/$BiosName`" > `"$bios`""
    if (-not (Test-Sha $bios $BiosSha)) {
        Remove-Item $bios -ErrorAction SilentlyContinue
        throw "BIOS from local-files does not match the pinned SHA-256 $BiosSha"
    }
    "BIOS: fetched to $bios (SHA-256 checked)"
}
$firmware = Join-Path $bizhawk "Firmware"
New-Item -ItemType Directory -Force $firmware | Out-Null
if (-not (Test-Sha (Join-Path $firmware $BiosName) $BiosSha)) { Copy-Item $bios $firmware -Force }
"BIOS: in BizHawk's Firmware folder"
"Next: scripts\build.cmd msvc-release quick (the first configure fetches SDL3 and libchdr, pinned)"
