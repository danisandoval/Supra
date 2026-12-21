# Runs tools/oracle/trace.lua in BizHawk once and waits for it to exit. The only way to run the oracle on the game.
# Usage: powershell -File tools/oracle/run_trace.ps1 -Name <run name> [-Frames 3600] [-InputFile local/oracle/x.inp]
#          [-Dumps "300,600"] [-ShotEvery 300] [-Scene "060a001c:4,060aa807:1"] [-Watch "..."] [-Disc local/x.chd]
#          [-Wav]
# Output: local/oracle/<run name>/ (derived from the game; local/ is gitignored).
# -Scene: the game's own state words (trace.lua SPE_TRACE_SCENE), once the main loop is mapped.
# -Disc: default the first .chd in local/.
# The cached passes are keyed on trace.lua's ORACLE_FORMAT, not on this file: bump it there when a change here alters
# what a pass records (the save RAM pinning, the settings passed on), then `py -I tools/oracle/oracle_cache.py
# fingerprint` (gates.ps1 stops until the fingerprint matches).
param(
    [Parameter(Mandatory = $true)][string]$Name,
    [int]$Frames = 3600,
    [string]$InputFile = "",  # not $Input: that name is PowerShell's automatic pipeline variable
    [string]$Dumps = "",
    [int]$ShotEvery = 0,
    [string]$Inject = "",  # "<first>-<last>:<file>[;...]": probe files (tools/oracle/vdp1probe.py) written each frame
    [string]$Scene = "",
    [string]$Watch = "",   # "060a8c61:1,060aa994:2": watch.tsv logs each change of these work RAM-H values
    # "060425d4:4@00000001/00000005": counters.tsv, the game's passes keyed by state for run --input-align (B0008)
    [string]$Counter = "",
    # "06006610:2,06006612:2": the buttons each pass latched, as columns of counters.tsv (played by run --input-align)
    [string]$CounterPads = "",
    [string]$Disc = "",
    # Savestate checkpoints (tools/oracle/states.py): -FromState local/oracle/states/<name> starts from that state
    # (its frame count comes with it; input and dumps keep their absolute frames), or "auto" with -Before F: the
    # latest valid state of this input script below frame F (power-on when there is none). -SaveState
    # "<frame>:local/oracle/states/<name>" saves one (states.py make writes its key).
    [string]$FromState = "",
    [int]$Before = 0,
    [string]$SaveState = "",
    # The player's autopilot (trace.lua SPE_TRACE_AUTOPILOT): "on" or "look=3,dead=0.03,..."; it writes
    # autopilot.inp (its presses, replayable without it) and autopilot.tsv.
    [string]$Autopilot = "",
    # -Wav: the oracle's audio as local/oracle/<Name>/audio.wav (BizHawk's WAV writer, --dump-type wave), the reference
    # for each sound step (D0005). It starts with the run (power-on, or the state's frame with -FromState) and stops
    # one frame before -Frames, so the file is closed before trace.lua ends the run.
    [switch]$Wav,
    # -Job N (N >= 1): run in local/tools/bizhawk_jobs/N, a copy of the BizHawk folder made on first use, with its own
    # config.ini, SaveRAM folder and lock, so N runs can go at once (tools/oracle/oracle_jobs.py, gates.ps1 -Jobs).
    # 0, the default: the shared folder, one run at a time on the machine.
    [int]$Job = 0,
    # -Poke "STATE=ADDR:SIZE=VALUE;...": trace.lua SPE_TRACE_POKE, the oracle's side of supra run --poke-at (set when
    # the run first enters STATE). The bonus content gates use it for the unlock bytes.
    [string]$Poke = "",
    # -DebugWin: each race won at the player's first finish-line crossing (the poke item "debug-win", which -Poke can
    # also carry; the port's run --debug-win 1; D0007).
    [switch]$DebugWin
)
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$out = "local/oracle/$Name"
New-Item -ItemType Directory -Force (Join-Path $repo $out) | Out-Null
Remove-Item (Join-Path $repo "$out/result.txt") -ErrorAction SilentlyContinue
$env:SPE_TRACE_OUT = $out
$env:SPE_TRACE_FRAMES = "$Frames"
$env:SPE_TRACE_INPUT = $InputFile
$env:SPE_TRACE_DUMPS = $Dumps
$env:SPE_TRACE_SHOT_EVERY = "$ShotEvery"
$env:SPE_TRACE_INJECT = $Inject
$env:SPE_TRACE_SCENE = $Scene
$env:SPE_TRACE_WATCH = $Watch
$env:SPE_TRACE_COUNTER = $Counter
$env:SPE_TRACE_COUNTER_PADS = $CounterPads
if ($FromState -eq "auto") {
    if ($Before -le 0) { throw "-FromState auto needs -Before <frame>" }
    $FromState = (& py -I (Join-Path $PSScriptRoot "states.py") pick --input "$InputFile" --before $Before | Select-Object -Last 1)
    if ($FromState) { "from state $FromState" } else { "no valid state below frame $Before`: from power-on" }
}
if ($FromState -and $Inject) { throw "-FromState with -Inject: the probe must start from power-on" }
$env:SPE_TRACE_LOAD_STATE = $FromState
$env:SPE_TRACE_SAVE_STATE = $SaveState
$env:SPE_TRACE_AUTOPILOT = $Autopilot
$env:SPE_TRACE_POKE = $Poke
if ($DebugWin) { $env:SPE_TRACE_POKE = (@($Poke, "debug-win") | Where-Object { $_ }) -join ";" }
if ($Disc -eq "") {
    $found = Get-ChildItem (Join-Path $repo "local") -Filter *.chd -File -ErrorAction SilentlyContinue | Sort-Object Name | Select-Object -First 1
    if (-not $found) { throw "no .chd in local/ (pass -Disc)" }
    $Disc = $found.FullName
} else {
    $Disc = (Resolve-Path $Disc).Path
}
# The game's save RAM is pinned: every run starts from local/oracle/saveram/baseline.bin (internal backup +
# cartridge as BizHawk stores them), the same image the port's backup library loads. Each game makes its own baseline
# once (docs/NEW_PORT.md, day 1) and never changes it afterwards.
$bizhawk = Join-Path $repo "local\tools\BizHawk-2.11.1"
$lockName = "Global\SaturnPortOracleRun"
if ($Job -gt 0) {
    # A job's own BizHawk: a full copy (BizHawk writes into its folder: config.ini, SaveRAM, caches), made once. Its
    # config's paths are relative (./Saturn), so the copy is self-contained.
    $shared = $bizhawk
    $bizhawk = Join-Path $repo "local\tools\bizhawk_jobs\$Job"
    if (-not (Test-Path (Join-Path $bizhawk "EmuHawk.exe"))) {
        New-Item -ItemType Directory -Force $bizhawk | Out-Null
        & robocopy $shared $bizhawk /E /NFL /NDL /NJH /NJS /NP /XD (Join-Path $shared "Saturn\SaveRAM") | Out-Null
        if ($LASTEXITCODE -ge 8) { throw "copying BizHawk to $bizhawk failed ($LASTEXITCODE)" }
    }
    $lockName = "Global\SaturnPortOracleRun_" + [System.BitConverter]::ToString(
        [System.Security.Cryptography.SHA1]::Create().ComputeHash([System.Text.Encoding]::UTF8.GetBytes($bizhawk.ToLower()))).Replace("-", "").Substring(0, 16)
}
$saveDir = Join-Path $bizhawk "Saturn\SaveRAM"
$baseline = Join-Path $repo "local\oracle\saveram\baseline.bin"
if (-not (Test-Path $baseline)) { throw "missing $baseline (the pinned save RAM; docs/NEW_PORT.md)" }
$exe = Join-Path $bizhawk "EmuHawk.exe"
$lua = Join-Path $repo "tools\oracle\trace.lua"
# One oracle run at a time on this machine: BizHawk's save RAM file and config are shared, so a second EmuHawk
# could start from the first one's written-back saves. Waits for any other run_trace.ps1 (from any worktree or repo).
# A -Job run waits only for its own folder's lock.
$lock = New-Object System.Threading.Mutex($false, $lockName)
$t0 = Get-Date
try {
    try { [void]$lock.WaitOne() } catch [System.Threading.AbandonedMutexException] { }
    $mine = Get-Process EmuHawk -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($bizhawk + "\", [System.StringComparison]::OrdinalIgnoreCase) }
    if ($mine) { throw "an EmuHawk is already running from $bizhawk outside run_trace.ps1" }
    # No cartridge in the slot, the clock at 2026-12-15 (owner, 2026-12-15; bizhawk_sync.ps1's defaults).
    & (Join-Path $PSScriptRoot "bizhawk_sync.ps1") -Config (Join-Path $bizhawk "config.ini")
    New-Item -ItemType Directory -Force $saveDir | Out-Null
    # BizHawk names the save file after the image.
    $saveName = [System.IO.Path]::GetFileNameWithoutExtension($Disc) + ".SaveRAM"
    Copy-Item $baseline (Join-Path $saveDir $saveName) -Force
    $bizArgs = @("`"$Disc`"", "--lua=`"$lua`"")
    if ($Wav) {
        $wavPath = Join-Path $repo "$out\audio.wav"
        Remove-Item $wavPath -ErrorAction SilentlyContinue
        $bizArgs += @("--dump-type=wave", "--dump-name=`"$wavPath`"", "--dump-length=$($Frames - 1)")
    }
    $p = Start-Process -FilePath $exe -ArgumentList $bizArgs -PassThru
    $p.WaitForExit()
} finally {
    $lock.ReleaseMutex()
    $lock.Dispose()
}
$result = Get-Content (Join-Path $repo "$out/result.txt") -ErrorAction SilentlyContinue
"{0}: {1} in {2:n0} s" -f $Name, ($result -join " "), ((Get-Date) - $t0).TotalSeconds
