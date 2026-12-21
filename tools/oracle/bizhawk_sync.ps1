# Pins the oracle's Saturn sync settings in local/tools/BizHawk-2.11.1/config.ini (Mednafen values of the Saturnus core):
#   -Cart     the cartridge in the slot (ss.cart): none | auto | backup | extram1 | extram4 | cs1ram16
#   -RtcDate  the internal clock at power-on (nyma.rtcinitialtime, a date; real time stays off: runs are deterministic)
# Usage: powershell -File tools/oracle/bizhawk_sync.ps1 [-Cart none] [-RtcDate 2026-12-15]
# Supra (owner, 2026-12-15): no cartridge (with one, the game first asks where to save, a screen the port does not
# have), and the clock at 2026-12-15 (the one date the port uses). run_trace.ps1 calls this before every run; run it
# by hand before a probe.
# A change to the pinned values alters every pass: bump ORACLE_FORMAT in trace.lua (tools/oracle/oracle_cache.py).
# -Config: another BizHawk folder's config.ini (run_trace.ps1 -Job N: local/tools/bizhawk_jobs/N/config.ini).
param([string]$Cart = "none", [string]$RtcDate = "2026-12-15", [string]$Config = "")
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$config = if ($Config) { $Config } else { Join-Path $repo "local\tools\BizHawk-2.11.1\config.ini" }
if (-not (Test-Path $config)) { throw "missing $config (run tools\setup_local.ps1, then start BizHawk once)" }
$text = [System.IO.File]::ReadAllText($config)
# The Saturn core's sync settings block: "MednafenValues": { ... } right after the NymaSyncSettings type line.
$rx = [regex]'(?s)("BizHawk\.Emulation\.Cores\.Consoles\.Sega\.Saturn\.Saturnus":\s*\{\s*"\$type":\s*"[^"]*NymaSyncSettings[^"]*",\s*"MednafenValues":\s*)\{[^{}]*\}'
if (-not $rx.IsMatch($text)) { throw "config.ini has no Saturnus sync settings block (start the game in BizHawk once)" }
$values = "{`n        `"ss.cart`": `"$Cart`",`n        `"nyma.rtcinitialtime`": `"$RtcDate`",`n        `"nyma.rtcrealtime`": `"0`"`n      }"
$new = $rx.Replace($text, { param($m) $m.Groups[1].Value + $values }, 1)
if ($new -ne $text) { [System.IO.File]::WriteAllText($config, $new) }
