# Runs Supra's oracle gates (compare.py) on the current build; prints each gate's exit code and region lines.
# Usage: powershell -File tools/oracle/gates.ps1 [-Only "heat300,res200"] [-Exe local/build/msvc-release/src/app/supra.exe]
# Each gate's oracle passes are cached by key and start from the savestate checkpoints (D0003). docs/STATUS.md says
# what each gate shows and which debts its masks name. Every gate passes; masks/<gate>.tsv give each mask's reason.
# -Jobs N: before comparing, the oracle passes no cache holds yet are recorded N at a time (tools/oracle/oracle_jobs.py,
# run_trace.ps1 -Job; 4 by default, sized to this 16-thread, 32 GB machine); 1 records them one at a time as before.
# The passes are kept in local/oracle/cache (tools/oracle/oracle_cache.py, D0003): any gate reads any pass of its
# stream, the passes of one input script, scene, watch and pokes from one checkpoint are recorded as one BizHawk run,
# and an edit of the oracle scripts invalidates nothing unless ORACLE_FORMAT is bumped. The last line counts the
# BizHawk starts of this run (0 when every pass is cached). The run stops first when the scripts' code changed since
# tools/oracle/oracle_format.txt (`oracle_cache.py check`).
# -Migrate DIR: record nothing and compare nothing; move each gate's passes from the per-gate folders used before
# 2026-12-18 into the cache, where their old key (made with the three scripts as they were, copied in DIR) matches.
# -ColdCount: record nothing; print how many BizHawk runs these gates need from an empty cache, before and after
# merging (the dump frames come from the cached events passes).
param([string]$Only = "", [string]$Exe = "local/build/msvc-release/src/app/supra.exe", [int]$Jobs = 4,
      [string]$Migrate = "", [switch]$ColdCount)
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
Set-Location $repo
& py -I tools/oracle/oracle_cache.py check
if ($LASTEXITCODE) { exit 1 }
$launches0 = [int](& py -I -c "import sys; sys.path.insert(0, 'tools/oracle'); import oracle_cache; print(oracle_cache.launches())")
$S = "00000001/00000001/432b6ef6/0000001c"  # the car select's state (the race gates' pokes happen there)
$S5 = "$S/00000000"
$pokes = "--poke-at $S5=060425d4:4=0x412 --poke-at $S5=0600620c:4=1 --poke-at $S5=06006230:4=1"
$race = "--input-align local/oracle/race5/scenes.tsv $pokes"
$race7 = "--input-align local/oracle/race7/scenes.tsv $pokes"  # race7: oracle run past REPLAY to 16500
$sc3 = "06006200:4,06006204:4,06075804:4"
$sc4 = "$sc3,060630bc:4"
$sc5 = "$sc4,0600677c:4"
$title = @("--input", "tools/oracle/inputs/to_title.inp", "--input-offset", "1308", "--scene", $sc3)
$toRace = @("--input", "tools/oracle/inputs/to_race.inp")
$m = "tools/oracle/masks/"
$gates = @(
  @{ n = "gate0s_2"; a = @("--event", "00000000/00000001+2", "--port-lag", "2", "--scene", "06006200:4,06006204:4", "--masks", "${m}title2.tsv") },
  @{ n = "title"; a = @("--event", "00000000/00000001/0606d04a/00000024+10", "--port-lag", "2", "--scene", $sc4, "--input-offset", "1310", "--input", "tools/oracle/inputs/to_title.inp", "--masks", "${m}vdp1state.tsv") },
  @{ n = "title_gate3"; a = @("--event", "00000000/00000001/0606d2b4+11", "--fields", "2300", "--frames", "3900") + $title + @("--masks", "${m}title2.tsv", "--vdp1-lag", "2") }
)
foreach ($k in 301, 529, 1601) {
  $am = "${m}attract.tsv,${m}vdp1state.tsv"
  if ($k -eq 1601) { $am += ",${m}sweep.tsv" }
  $gates += @{ n = "attract$k"; a = @("--event", "00000000/00000001/0606d2b4+$k", "--fields", "$(2290 + $k)", "--frames", "$(3921 + $k)") + $title + @("--masks", $am, "--vdp1-lag", "0") }
}
# The fourth attract cycle, mode 3 (0x0606F224, the 8-car demo race; its shot script runs 0x0606E712, 0x0606EB5E.. and
# 0x0606EFDA.., code Ghidra made no functions of): port field 10924, oracle 13309 (a 47-frame load against 5 fields),
# so paired by the mode's pass counter, at oracle frames whose counter step holds a whole pass (masks/attract3.tsv;
# +362 lands mid-draw: title equal, the M2E matrices and the VDP1 list not).
foreach ($k in 242, 302) {
  $gates += @{ n = "attract3_$k"; a = @("--event", "00000000/00000001/0606d2b4#4+$k", "--fields", "$(10950 + $k)", "--frames", "$(13350 + $k)") + $title + @("--pass", "0607588c:4", "--port-lag", "0", "--masks", "${m}attract.tsv,${m}vdp1state.tsv,${m}attract3.tsv", "--vdp1-lag", "0") }
}
$gates += @{ n = "menu30"; a = @("--event", "00000000/00000001/0606d04a/00000008+30", "--fields", "1800", "--frames", "3400") + $toRace + @("--scene", $sc4, "--port-args", "--input-align local/oracle/race2/scenes.tsv", "--port-lag", "2", "--masks", "${m}menu.tsv", "--vdp1-lag", "2") }
$gates += @{ n = "carsel30"; a = @("--event", "$S+30", "--fields", "2100", "--frames", "3650") + $toRace + @("--scene", $sc4, "--port-args", "--input-align local/oracle/race2/scenes.tsv --poke-at $S=060425d4:4=0x412 --poke-at $S=0600620c:4=1 --poke-at $S=06006230:4=1", "--port-lag", "2", "--masks", "${m}carsel.tsv", "--vdp1-lag", "2") }
$gates += @{ n = "race3p30"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000003+30", "--fields", "3000", "--frames", "5000") + $toRace + @("--scene", $sc5, "--port-args", $race, "--port-lag=-2", "--masks", "${m}race.tsv", "--vdp1-lag", "0") }
foreach ($k in 300, 1000, 2500) {
  $gates += @{ n = "heat$k"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000003+$k", "--fields", "$(2900 + $k)", "--frames", "$(5170 + $k)") + $toRace + @("--scene", $sc5, "--port-args", $race, "--port-lag=-2", "--masks", "${m}race.tsv", "--vdp1-lag", "0") }
}
foreach ($k in 300, 3000) {
  $gates += @{ n = "r1go$k"; a = @("--event", "00000001/00000005/3aad19e4/ffec0000/00000000+$k", "--fields", "$(7249 + $k)", "--frames", "$(9832 + $k)") + $toRace + @("--scene", $sc5, "--port-args", $race, "--port-lag=-2", "--masks", "${m}race.tsv,${m}round1.tsv", "--vdp1-lag", "0") }
}
$gates += @{ n = "res200"; a = @("--event", "00000001/00000007/432b6ef6/ffec0000/00000004+200", "--fields", "10800", "--frames", "13500") + $toRace + @("--scene", $sc5, "--port-args", $race, "--port-lag=-2", "--masks", "${m}race.tsv", "--vdp1-lag", "0") }
$gates += @{ n = "over60"; a = @("--event", "00000001/00000009/432b6ef6/ffec0000/00000004+60", "--fields", "11300", "--frames", "14000") + $toRace + @("--scene", $sc5, "--port-args", $race7, "--port-lag=-23", "--masks", "${m}race.tsv,${m}gameover.tsv", "--vdp1-lag", "0") }
# REPLAY YES (to_replay.inp, oracle run replay2 for the alignment, from power-on to 22800): the game replays the
# heat and Round 1 with LIVE.BIN's camera. Its set-up passes through scene 1 steps 0-4 again, and step 0
# (0x0601AB78) reseeds 0x0600620C / 0x06006230 from the pass counter (B0005, as at the car select): the oracle's 6 is
# poked at step 4. The heat's go state occurs three times (the set-up passes through it), the replay's is #3; the
# replay's passes outlast two frames more often than the live race's (B0008), so both gates pair by the pass counter.
$R4 = "00000001/00000004/432b6ef6/ffec0000/00000004"
$replay = "--input-align local/oracle/replay2/scenes.tsv $pokes --poke-at $R4=0600620c:4=6 --poke-at $R4=06006230:4=6"
$rm = "${m}race.tsv,${m}round1.tsv,${m}drive.tsv,${m}replay.tsv"
$toReplay = @("--input", "tools/oracle/inputs/to_replay.inp", "--pass", "060425d4:4", "--scene", $sc5, "--port-args", $replay, "--port-lag=-2", "--masks", $rm, "--vdp1-lag", "0")
$gates += @{ n = "replayheat300"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000000#3+300", "--fields", "13500", "--frames", "15000") + $toReplay }
$gates += @{ n = "replayr1_1500"; a = @("--event", "00000001/00000005/3aad19e4/ffec0000/00000000#2+1500", "--fields", "18000", "--frames", "20800") + $toReplay }
$gates += @{ n = "menu2_30"; a = @("--event", "00000000/00000001/0606d04a/00000008/00000004+30", "--fields", "11800", "--frames", "14400") + $toRace + @("--scene", $sc5, "--port-args", $race7, "--port-lag", "0", "--masks", "${m}menu.tsv,${m}race.tsv", "--vdp1-lag", "2") }
# The driven Championship (drive.inp, the autopilot's recording; D0004): the heat at countdown + K and its finish,
# Round 1 at go + K and its finish. --input-delay 3: the presses line up with the cars (the race's 2-field lag) and
# the oracle's pad latch. In the race the port's passes read the buttons the oracle's passes latched (B0008: run
# --counter with drive8's counters.tsv), and --pass pairs the dumps by the pass counter, as the oracle's passes
# sometimes outlast two fields. Alignment run (local/, remake it if missing): run_trace.ps1 -Name drive8 -Frames
# 32000 -InputFile tools/oracle/inputs/drive.inp -Scene $sc5 -Counter "060425d4:4@00000001/00000005" -CounterPads
# "06006610:2,06006612:2" -FromState auto -Before 5000. race5 / race7 likewise with to_race.inp (-Frames 6000 /
# 16500, no -Counter).
$drive = @("--input", "tools/oracle/inputs/drive.inp", "--pass", "060425d4:4")
$dargs = "--input-align local/oracle/drive8/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 $pokes"
$dm = "${m}race.tsv,${m}round1.tsv,${m}drive.tsv"
foreach ($k in 300, 1000, 2000) {
  $gates += @{ n = "dheat$k"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000003+$k", "--fields", "$(2900 + $k)", "--frames", "$(5170 + $k)") + $drive + @("--scene", $sc5, "--port-args", $dargs, "--port-lag=-2", "--masks", $dm, "--vdp1-lag", "0") }
}
# The heat's finish + 30. --pass pairs every driven gate by the pass counter, so all take the race's --port-lag -2.
$gates += @{ n = "dheatend"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000001+30", "--fields", "5000", "--frames", "7100") + $drive + @("--scene", $sc5, "--port-args", $dargs, "--port-lag=-2", "--masks", $dm, "--vdp1-lag", "0") }
# Round 1 driven at go + K and its finish + 30 (equal since the pass-by-pass input, B0008).
foreach ($k in 300, 1500, 3400) {
  $gates += @{ n = "dr1go$k"; a = @("--event", "00000001/00000005/3aad19e4/ffec0000/00000000+$k", "--fields", "$(6600 + $k)", "--frames", "$(9050 + $k)") + $drive + @("--scene", $sc5, "--port-args", $dargs, "--port-lag=-2", "--masks", $dm, "--vdp1-lag", "0") }
}
$gates += @{ n = "dr1end"; a = @("--event", "00000001/00000005/3aad19e4/ffec0000/00000001+30", "--fields", "10200", "--frames", "12600") + $drive + @("--scene", $sc5, "--port-args", $dargs, "--port-lag=-2", "--masks", $dm, "--vdp1-lag", "0") }
# Rounds 2 and 3 driven at go + K and their finish + 30 (Round 2: go port 10508 / oracle 14028, GOAL 4th; Round 3:
# go about 16080 / 19986, GOAL 2nd; finishes the same pass, B0008). Since the native driver (D0005) the port's sound
# fades pass fields in 0x06020486's wait (B0010), so the port runs ~270-400 fields later than before: --fields has
# 800 to spare. Between the rounds SRCRSLTU shows each round's result inside scene step 5 (no scene change).
foreach ($r in @(@{ n = 2; c = "ffebf382"; f = 11250; o = 14250; ef = 15500; eo = 18600 },
                 @{ n = 3; c = "fff16368"; f = 16750; o = 20200; ef = 21000; eo = 24400 })) {
  foreach ($k in 300, 2000, 4000) {
    $gates += @{ n = "dr$($r.n)go$k"; a = @("--event", "00000001/00000005/3aad19e4/$($r.c)/00000000+$k", "--fields", "$($r.f + $k)", "--frames", "$($r.o + $k)") + $drive + @("--scene", $sc5, "--port-args", $dargs, "--port-lag=-2", "--masks", $dm, "--vdp1-lag", "0") }
  }
  $gates += @{ n = "dr$($r.n)end"; a = @("--event", "00000001/00000005/3aad19e4/$($r.c)/00000001+30", "--fields", "$($r.ef)", "--frames", "$($r.eo)") + $drive + @("--scene", $sc5, "--port-args", $dargs, "--port-lag=-2", "--masks", $dm, "--vdp1-lag", "0") }
}
# A round's result screen ("NEXT STARTING GRID", race phase 4 after Round 1 and after Round 2; SRCRSLTU in step 5)
# + 300. Its countdown 0x06006400 (0xF0, one step a pass, set by 0x06088E98) starts one race pass later in the port
# than in the oracle (the screen's load, B0006), so the gates pair by the countdown, as dchamp800 does: lag 0, the
# VDP1 list the previous pass built.
foreach ($r in @(@{ n = 1; c = "ffec0000"; f = 10600; o = 12900 }, @{ n = 2; c = "ffebf382"; f = 16000; o = 18900 })) {
  $gates += @{ n = "dnext$($r.n)_300"; a = @("--event", "00000001/00000005/3aad19e4/$($r.c)/00000004#2+300", "--fields", "$($r.f)", "--frames", "$($r.o)", "--input", "tools/oracle/inputs/drive.inp", "--pass", "06006400:4", "--scene", $sc5, "--port-args", $dargs, "--port-lag", "0", "--masks", $dm, "--vdp1-lag", "2") }
}
# The Championship won (step 7 from port 21105 / oracle 25619): NAME ENTRY + 800 (left to time out: "A......"), the
# Championship results (1st) + 2900; then REPLAY NO, GAME OVER + 60 and the main menu + 30, as over60 and menu2_30.
$dtail = @("--input", "tools/oracle/inputs/drive.inp", "--scene", $sc5, "--port-args", $dargs)
# NAME ENTRY is paired by its countdown 0x0600626C (from 0x352, one step a pass; 0x16073xxx): at + 200 the oracle is
# still loading the screen (B0006) and its timer has not started, so dchamp800 takes the port's field where the
# timer reaches the oracle's value (--pass on the timer; lag 0: the oracle's dump is on the timer's change frame,
# and the VDP1 list is the one the previous pass built, --vdp1-lag 2).
$gates += @{ n = "dchamp800"; a = @("--event", "00000001/00000007/432b6ef6/fff16368/00000004+800", "--fields", "22900", "--frames", "26600") + $dtail + @("--pass", "0600626c:4", "--port-lag", "0", "--masks", $dm, "--vdp1-lag", "2") }
$gates += @{ n = "dchamp2900"; a = @("--event", "00000001/00000007/432b6ef6/fff16368/00000004+2900", "--fields", "25000", "--frames", "28700") + $dtail + @("--port-lag=-2", "--masks", $dm, "--vdp1-lag", "0") }
$gates += @{ n = "dover60"; a = @("--event", "00000001/00000009/432b6ef6/fff16368/00000004+60", "--fields", "26700", "--frames", "29050") + $dtail + @("--port-lag=-23", "--masks", "$dm,${m}gameover.tsv", "--vdp1-lag", "0") }
$gates += @{ n = "dmenu2_30"; a = @("--event", "00000000/00000001/0606d04a/00000008/00000004+30", "--fields", "26900", "--frames", "29400") + $dtail + @("--port-lag", "0", "--masks", "${m}menu.tsv,$dm", "--vdp1-lag", "2") }
# TIME ATTACK driven (tattack.inp: the autopilot's five laps, NAME ENTRY with input, REPLAY NO; alignment run tattack4,
# run_trace.ps1 -Name tattack4 -Frames 22000 -InputFile tools/oracle/inputs/tattack.inp -Scene $sc5 -FromState auto
# -Before 4700 -Counter "060425d4:4@00000001/00000005" -CounterPads "06006610:2,06006612:2"). Its car select
# (SRCSCAVU, state $T) takes the oracle's seeds: pass counter 0x41C, 0x0600620C / 0x06006230 = 3 (oracle run
# tattack_seed). The go state's first occurrence is in the set-up, the race's is #2.
$T = "00000001/00000001/0606d04a/0000001c/00000000"
$targs = "--input-align local/oracle/tattack4/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $T=060425d4:4=0x41c --poke-at $T=0600620c:4=3 --poke-at $T=06006230:4=3"
$T2 = "00000001/00000001/432b6ef6/ffec0000/00000004"  # the car select again after REPLAY NO: step 0 reseeds (B0005)
$targs += " --poke-at $T2=0600620c:4=4 --poke-at $T2=06006230:4=4"
$tm = "$dm,${m}tattack.tsv"
$ta = @("--input", "tools/oracle/inputs/tattack.inp", "--scene", $sc5, "--port-args", $targs)
foreach ($g in @(@{ n = "ta_go300"; e = "00000000#2+300"; f = 4500; o = 5800 }, @{ n = "ta_go4000"; e = "00000000#2+4000"; f = 7600; o = 9500 },
                 @{ n = "ta_end"; e = "00000001+30"; f = 11200; o = 13700 })) {
  $gates += @{ n = $g.n; a = @("--event", "00000001/00000005/ffffffff/ffec0000/$($g.e)", "--fields", "$($g.f)", "--frames", "$($g.o)") + $ta + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $tm, "--vdp1-lag", "0") }
}
# NAME ENTRY with input (Right x2 from A, Right, gas; "D" times out), paired by its countdown 0x0600626C as dchamp800.
# The port's screen starts 82 fields earlier after step 7 than the oracle's (the oracle loads it, B0006) and the
# presses follow step 7's event, so they land later in the port's screen: the gates sit after the last press (+ 800,
# between the presses, has the oracle one letter on: 'C' against 'B').
foreach ($k in 1000, 1400) {
$gates += @{ n = "ta_name$k"; a = @("--event", "00000001/00000007/432b6ef6/ffec0000/00000004+$k", "--fields", "12600", "--frames", "15600") + $ta + @("--pass", "0600626c:4", "--port-lag", "0", "--masks", $tm, "--vdp1-lag", "2") }
}
$gates += @{ n = "ta_res3000"; a = @("--event", "00000001/00000007/432b6ef6/ffec0000/00000004+3000", "--fields", "14200", "--frames", "17100") + $ta + @("--port-lag=-2", "--masks", $tm, "--vdp1-lag", "0") }
$gates += @{ n = "ta_over60"; a = @("--event", "00000001/00000009/432b6ef6/ffec0000/00000004+60", "--fields", "14700", "--frames", "17900") + $ta + @("--port-lag=-23", "--masks", "$tm,${m}gameover.tsv", "--vdp1-lag", "0") }
$gates += @{ n = "ta_carsel2_30"; a = @("--event", "00000001/00000001/ffffffff/ffec0000/00000004#2+30", "--fields", "15200", "--frames", "18400") + $ta + @("--port-lag", "2", "--masks", "$tm,${m}carsel.tsv", "--vdp1-lag", "2") }
# VS RACE (to_vs.inp: both players take the defaults, then hold the gas from the go; alignment run vs3,
# run_trace.ps1 -Name vs3 -Frames 7000 -InputFile tools/oracle/inputs/to_vs.inp -Scene $sc5 -FromState auto
# -Before 3700 -Counter "060425d4:4@00000001/00000005" -CounterPads "06006610:2,06006612:2"). Its VS RACE screen
# (state $T) takes the oracle's seeds: pass counter 0x43A, 0x0600620C / 0x06006230 = 1 (B0005). The oracle loads
# through much of that screen and runs 11 passes fewer there (B0005), so the grid ($VG) takes the oracle's counter
# too, 0x5D3, and the race is paired by it.
$VG = "00000001/00000005/ffffffff/ffec0000/00000004"
$vargs = "--input-align local/oracle/vs3/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $T=060425d4:4=0x43a --poke-at $T=0600620c:4=1 --poke-at $T=06006230:4=1 --poke-at $VG=060425d4:4=0x5d3"
$vs = @("--input", "tools/oracle/inputs/to_vs.inp", "--scene", $sc5, "--port-args", $vargs)
$vm = "${m}menu.tsv,${m}vs.tsv"
$gates += @{ n = "vs_carsel30"; a = @("--event", "$T+30", "--fields", "1300", "--frames", "3800") + $vs + @("--port-lag", "2", "--masks", "$vm,${m}carsel.tsv,${m}tattack.tsv", "--vdp1-lag", "2") }
# The race at go + 300 and + 1400 (+ 900 and + 1000 catch the oracle's VDP1 list half built in a slow pass, B0008;
# their RAM is equal).
foreach ($k in 300, 1400) {
  $gates += @{ n = "vs_go$k"; a = @("--event", "00000001/00000005/ffffffff/ffec0000/00000000#2+$k", "--fields", "$(2600 + $k)", "--frames", "$(5500 + $k)") + $vs + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", "$vm,${m}race.tsv,${m}tattack.tsv,${m}round1.tsv,${m}drive.tsv", "--vdp1-lag", "2") }
}
# VS RACE with both players steering (vsdrive.inp: to_vs.inp's menus, then trace.lua's autopilot for both cars,
# `p2=1`, run vsd1; alignment run vsd2 replays it with no autopilot, identical: run_trace.ps1 -Name vsd2 -Frames 13000
# -InputFile tools/oracle/inputs/vsdrive.inp -Scene $sc5 -Counter "060425d4:4@00000001/00000005" -CounterPads
# "06006610:2,06006612:2"). Three laps from the go (5393) to the finish (race phase 1 at 10535); the results at 10989.
$vdargs = $vargs.Replace("local/oracle/vs3/", "local/oracle/vsd2/")
$vsd = @("--input", "tools/oracle/inputs/vsdrive.inp", "--scene", $sc5, "--port-args", $vdargs)
$vdm = "$vm,${m}race.tsv,${m}tattack.tsv,${m}round1.tsv,${m}drive.tsv"
foreach ($k in 300, 2000, 4500) {
  $gates += @{ n = "vsd_go$k"; a = @("--event", "00000001/00000005/ffffffff/ffec0000/00000000#2+$k", "--fields", "$(2600 + $k)", "--frames", "$(5500 + $k)") + $vsd + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $vdm, "--vdp1-lag", "2") }
}
$gates += @{ n = "vsd_end"; a = @("--event", "00000001/00000005/ffffffff/ffec0000/00000001+30", "--fields", "8000", "--frames", "10600") + $vsd + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $vdm, "--vdp1-lag", "2") }
$gates += @{ n = "vsd_res200"; a = @("--event", "00000001/00000007/ffffffff/ffec0000/00000001+200", "--fields", "8600", "--frames", "11300") + $vsd + @("--port-lag=-2", "--masks", $vdm, "--vdp1-lag", "0") }
# RECORDS (to_records.inp: the tables, Right / Down / Z, then B; alignment run rec3) and OPTIONS (to_options.inp:
# every setting changed, KEY CONFIG and SOUND entered and changed, EXIT; alignment run opt3). Their screens are
# TITLEUSA's, so the masks are the menu's leftovers (menu.tsv, vs.tsv) and options.tsv.
$S0 = "00000000/00000001/0606d04a"
$om = "${m}menu.tsv,${m}vs.tsv,${m}options.tsv"
$rec = @("--input", "tools/oracle/inputs/to_records.inp", "--scene", $sc5, "--port-args", "--input-align local/oracle/rec3/scenes.tsv")
foreach ($g in @(@{ n = "rec30"; e = "00000010/00000000+30" }, @{ n = "rec500"; e = "00000010/00000000+500" },
                 @{ n = "rec1100"; e = "00000010/00000000+1100" }, @{ n = "rec1450"; e = "00000010/00000000+1450" },
                 @{ n = "rec_menu30"; e = "00000008/00000000#2+30" })) {
  $gates += @{ n = $g.n; a = @("--event", "$S0/$($g.e)", "--fields", "3300", "--frames", "5600") + $rec + @("--port-lag", "0", "--masks", $om, "--vdp1-lag", "2") }
}
$opt = @("--input", "tools/oracle/inputs/to_options.inp", "--scene", $sc5, "--port-args", "--input-align local/oracle/opt3/scenes.tsv")
foreach ($g in @(@{ n = "opt30"; e = "0000000a/00000000+30" }, @{ n = "opt850"; e = "0000000a/00000000+850" },
                 @{ n = "opt_keys200"; e = "0000000d/00000000+200" }, @{ n = "opt2_30"; e = "0000000a/00000000#2+30" },
                 @{ n = "opt_sound250"; e = "0000001a/00000000+250" }, @{ n = "opt3_30"; e = "0000000a/00000000#3+30" },
                 @{ n = "opt_menu30"; e = "00000008/00000000#2+30" })) {
  $gates += @{ n = $g.n; a = @("--event", "$S0/$($g.e)", "--fields", "3600", "--frames", "6000") + $opt + @("--port-lag", "2", "--masks", $om, "--vdp1-lag", "2") }
}
# CAR SET UP (to_setup.inp: NEW CAR as CAR 1, AlfaRomeo 155V6Ti AT, three sliders moved, SAVE CAR1 YES, EXIT;
# alignment run setup5). The set-up is kept in RAM (LAST MODIFIED shows it); the save-RAM file is unchanged by the
# main menu, so these are RAM gates: the CAR SELECT page, the editor, the sliders moved, after the save, the menu.
$setup = @("--input", "tools/oracle/inputs/to_setup.inp", "--scene", $sc5, "--port-args", "--input-align local/oracle/setup5/scenes.tsv")
foreach ($g in @(@{ n = "setup30"; e = "00000014/00000000+30" }, @{ n = "setup700"; e = "00000014/00000000+700" },
                 @{ n = "setup1200"; e = "00000014/00000000+1200" }, @{ n = "setup1720"; e = "00000014/00000000+1720" },
                 @{ n = "setup_menu30"; e = "00000008/00000000#2+30" })) {
  $gates += @{ n = $g.n; a = @("--event", "$S0/$($g.e)", "--fields", "3700", "--frames", "6400") + $setup + @("--port-lag", "2", "--masks", $om, "--vdp1-lag", "2") }
}
# A race with that set-up car (setrace.inp: to_setup.inp, then CHAMPIONSHIP, the car select on car code 0, USE A SET
# UP CAR yes, CAR 1; the heat driven by the autopilot, run setr6; alignment run setr7 replays it with no autopilot,
# identical: run_trace.ps1 -Name setr7 -Frames 11400 -InputFile tools/oracle/inputs/setrace.inp -Scene $sc5 -Counter
# "060425d4:4@00000001/00000005" -CounterPads "06006610:2,06006612:2"). The car select takes the oracle's seeds there
# (pass counter 0x8FA, B0005). Go 8213, the heat's finish 10056.
$sr = "--input-align local/oracle/setr7/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $S5=060425d4:4=0x8fa --poke-at $S5=0600620c:4=1 --poke-at $S5=06006230:4=1"
$sra = @("--input", "tools/oracle/inputs/setrace.inp", "--scene", $sc5, "--port-args", $sr)
$srm = "$om,${m}race.tsv,${m}round1.tsv,${m}drive.tsv"
foreach ($k in 300, 1500) {
  $gates += @{ n = "setr_go$k"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000000#2+$k", "--fields", "$(6000 + $k)", "--frames", "$(8300 + $k)") + $sra + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $srm, "--vdp1-lag", "0") }
}
# The ARCADE SIDE (arcade.inp: Right on the title flips 0x06004E5B to 0, every other script plays the SATURN SIDE,
# the title's default; then CHAMPIONSHIP, the first car, AT, and the heat driven by the autopilot, run arc1; alignment
# run arc2 replays it with no autopilot, identical: run_trace.ps1 -Name arc2 -Frames 9000 -InputFile
# tools/oracle/inputs/arcade.inp -Scene $sc5 -Counter "060425d4:4@00000001/00000005" -CounterPads
# "06006610:2,06006612:2"). Seeds as the Saturn side's ($pokes). Go 5115, the heat's finish 6996.
$aa = @("--input", "tools/oracle/inputs/arcade.inp", "--scene", $sc5, "--port-args", "--input-align local/oracle/arc2/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 $pokes")
$gates += @{ n = "arc_menu30"; a = @("--event", "00000000/00000001/0606d04a/00000008/00000000+30", "--fields", "1800", "--frames", "3400") + $aa + @("--port-lag", "2", "--masks", "${m}menu.tsv,${m}vs.tsv", "--vdp1-lag", "2") }
foreach ($k in 300, 1500) {
  $gates += @{ n = "arc_go$k"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000000#2+$k", "--fields", "$(2900 + $k)", "--frames", "$(5200 + $k)") + $aa + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", "${m}race.tsv,${m}round1.tsv,${m}drive.tsv", "--vdp1-lag", "0") }
}
$gates += @{ n = "arc_end"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000001+30", "--fields", "4800", "--frames", "7100") + $aa + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", "${m}race.tsv,${m}round1.tsv,${m}drive.tsv", "--vdp1-lag", "0") }
# A Championship with OPTIONS changed (optrace.inp: to_options.inp's settings, HARD, 3 laps, boost, damage and time
# compare on, then CHAMPIONSHIP; the heat and Round 1 driven by the autopilot, run uoptr1; alignment run optr2 replays
# it with no autopilot, identical: run_trace.ps1 -Name optr2 -Frames 16000 -InputFile tools/oracle/inputs/optrace.inp
# -Scene $sc5 -Counter "060425d4:4@00000001/00000005" -CounterPads "06006610:2,06006612:2"). The car select's seeds are
# the oracle's (0x871, 0, 0). Heat go 7710, finish 9495; Round 1 (0x060066A8 = 3 laps) go 11485.
$oa = @("--input", "tools/oracle/inputs/optrace.inp", "--scene", $sc5, "--port-args", "--input-align local/oracle/optr2/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $S5=060425d4:4=0x871 --poke-at $S5=0600620c:4=0 --poke-at $S5=06006230:4=0")
$orm = @("--pass", "060425d4:4", "--port-lag=-2", "--masks", "${m}race.tsv,${m}round1.tsv,${m}drive.tsv,${m}m2epass.tsv", "--vdp1-lag", "0")
$gates += @{ n = "optr_go300"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000000#2+300", "--fields", "6600", "--frames", "8100") + $oa + $orm }
$gates += @{ n = "optr_heatend"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000001+30", "--fields", "8100", "--frames", "9600") + $oa + $orm }
foreach ($k in 300, 2500) {
  $gates += @{ n = "optr_r1go$k"; a = @("--event", "00000001/00000005/3aad19e4/ffec0000/00000000+$k", "--fields", "$(10000 + $k)", "--frames", "$(11600 + $k)") + $oa + $orm }
}
$gates += @{ n = "setr_end"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000001+30", "--fields", "7200", "--frames", "10200") + $sra + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $srm, "--vdp1-lag", "0") }
# The bonus content (owner, 2026-12-16): the unlock bytes 0x06004E14..17 set to 01 01 04 04 (both sides' last round
# won, both levels shown) at the first-run screens' ARE YOU SURE, in the oracle (--oracle-poke, run_trace.ps1 -Poke)
# and the port (--poke-at) alike: a replay-layer shortcut, before the front end's set-up reads them (0x06064B80). The
# Saturn menu's EXHIBITION RACE, the arcade menu's EXPERT MODE and GRAND PRIX; the car select's X car (SEGA RACING
# PROTO) and Z car (Toyota Celica GT-Four, Z on the Supra); a race with each (Boomtown circuit, the Championship's
# heat) and GRAND PRIX on Urban Circuit. Each race's car-select seeds are the oracle's (runs bseed_*).
$B0 = "00000000/00000001/0606d04a/00000029/00000000=06004e14:4=0x01010404"
$bn = @{
  exh = @{ seed = "0x444"; m = 3; align = "bon_exh" }
  gp  = @{ seed = "0x462"; m = 1; align = "bon_gp" }
  z   = @{ seed = "0x412"; m = 1; align = "bon_z" }
}
function Get-BonusArgs($k) {
  $b = $bn[$k]
  $pa = "--input-align local/oracle/$($b.align)/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $B0 --poke-at $S5=060425d4:4=$($b.seed) --poke-at $S5=0600620c:4=$($b.m) --poke-at $S5=06006230:4=$($b.m)"
  return @("--input", "tools/oracle/inputs/bonus_$k.inp", "--scene", $sc5, "--oracle-poke", $B0, "--port-args", $pa)
}
$bm = "${m}race.tsv,${m}round1.tsv,${m}drive.tsv,${m}bonus.tsv"
# The car select gates align on its sub-step 0x06006210 too (a sixth scene word; runs bon_exh6, bon_z6): the oracle loads
# the screen for longer (B0006), so the X / Z press lands on the same sub-step 5 field on both sides.
$sc6 = "$sc5,06006210:4"
$S6 = "$S5/00000000"
$B6 = "00000000/00000001/0606d04a/00000029/00000000/00000000=06004e14:4=0x01010404"
function Get-BonusSelArgs($k) {
  $b = $bn[$k]
  $pa = "--input-align local/oracle/$($b.align)6/scenes.tsv --input-delay 3 --poke-at $B6 --poke-at $S6=060425d4:4=$($b.seed) --poke-at $S6=0600620c:4=$($b.m) --poke-at $S6=06006230:4=$($b.m)"
  return @("--input", "tools/oracle/inputs/bonus_$k.inp", "--scene", $sc6, "--oracle-poke", $B6, "--port-args", $pa)
}
$gates += @{ n = "bon_menu30"; a = @("--event", "00000000/00000001/0606d04a/00000008/00000000+30", "--fields", "1800", "--frames", "3400") + (Get-BonusArgs "z") + @("--port-lag", "2", "--masks", "${m}menu.tsv,${m}vs.tsv", "--vdp1-lag", "2") }
$gates += @{ n = "bon_amenu30"; a = @("--event", "00000000/00000001/0606d04a/00000008/00000000+30", "--fields", "1800", "--frames", "3400") + (Get-BonusArgs "gp") + @("--port-lag", "2", "--masks", "${m}menu.tsv,${m}vs.tsv", "--vdp1-lag", "2") }
$gates += @{ n = "bon_xsel"; a = @("--event", "$S5/00000005+120", "--fields", "2400", "--frames", "4300") + (Get-BonusSelArgs "exh") + @("--port-lag", "1", "--masks", "${m}carsel.tsv", "--vdp1-lag", "1") }
$gates += @{ n = "bon_zsel"; a = @("--event", "$S5/00000005+350", "--fields", "2400", "--frames", "4300") + (Get-BonusSelArgs "z") + @("--port-lag", "1", "--masks", "${m}carsel.tsv,${m}bonus.tsv", "--vdp1-lag", "1") }
foreach ($k in 300, 1500) {
  $gates += @{ n = "bon_xgo$k"; a = @("--event", "00000001/00000005/432b6ef6/0000001c/00000000#2+$k", "--fields", "$(5500 + $k)", "--frames", "$(5700 + $k)") + (Get-BonusArgs "exh") + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $bm, "--vdp1-lag", "0") }
  $gates += @{ n = "bon_gpgo$k"; a = @("--event", "00000001/00000005/432b6ef6/fff16368/00000000#2+$k", "--fields", "$(6000 + $k)", "--frames", "$(6200 + $k)") + (Get-BonusArgs "gp") + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $bm, "--vdp1-lag", "0") }
  $gates += @{ n = "bon_zgo$k"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000000#2+$k", "--fields", "$(5500 + $k)", "--frames", "$(5700 + $k)") + (Get-BonusArgs "z") + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $bm, "--vdp1-lag", "0") }
}
$gates += @{ n = "bon_zend"; a = @("--event", "00000001/00000005/3aad19e4/7ffffeff/00000001+30", "--fields", "8100", "--frames", "8300") + (Get-BonusArgs "z") + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $bm, "--vdp1-lag", "0") }
# The dated events of GLOBAL NET EVENT (D0010; modes 4, 5 and 6): 0x06006BF9, what the button code on OPTIONS sets,
# poked to 1 at ARE YOU SURE on both sides, and X, Y or Z held on the menu's confirm (event_1/2/3.inp). Alignment runs
# evap1 and evap3 (trace.lua's autopilot; the scripts hold its presses) and ev2 (the gas and a weave over the cones).
$BE = "00000000/00000001/0606d04a/00000029/00000000=06006bf9:1=0x01"
function Get-EventArgs($n, $align) {
  $pa = "--input-align local/oracle/$align/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $BE --poke-at $S5=060425d4:4=0x444 --poke-at $S5=0600620c:4=3 --poke-at $S5=06006230:4=3"
  return @("--input", "tools/oracle/inputs/event_$n.inp", "--scene", $sc5, "--oracle-poke", $BE, "--port-args", $pa, "--pass", "060425d4:4", "--port-lag=-2", "--masks", $bm, "--vdp1-lag", "0")
}
# The first point is go + 300 for Christmas and + 400 for the others, and the results' + 400, not + 200: the port's dump is
# one pass back (--port-lag -2), and April's cars 5 and 6 change places on the pass after + 300's and SRCRSLT fills its
# table on the one after + 200's. At + 400 Christmas's 0x060417E8 steps the same way and 0x06046ECC, the last drawn car's
# colour pair, is an earlier car of the same pass on the oracle (B0003, as masks/title2.tsv).
foreach ($k in 300, 1500, 3000) {
  $gates += @{ n = "ev1_go$k"; a = @("--event", "00000001/00000005/432b6ef6/0000001c/00000000#2+$k", "--fields", "$(5600 + $k)", "--frames", "$(5850 + $k)") + (Get-EventArgs 1 "evap1") }
}
foreach ($k in 400, 1500, 3000) {
  $gates += @{ n = "ev2_go$k"; a = @("--event", "00000001/00000005/432b6ef6/ffec0000/00000000#2+$k", "--fields", "$(5450 + $k)", "--frames", "$(5680 + $k)") + (Get-EventArgs 2 "ev2") }
  $gates += @{ n = "ev3_go$k"; a = @("--event", "00000001/00000005/432b6ef6/0000001c/00000000#2+$k", "--fields", "$(5450 + $k)", "--frames", "$(5690 + $k)") + (Get-EventArgs 3 "evap3") }
}
foreach ($e in @{ e = 1; f = 9700 }, @{ e = 3; f = 9540 }) {
  $gates += @{ n = "ev$($e.e)_res400"; a = @("--event", "00000001/00000007/432b6ef6/0000001c/00000004+400", "--fields", "$($e.f)", "--frames", "$($e.f)") + (Get-EventArgs $e.e "evap$($e.e)") }
}
# The pit stop (Round 1, lap 1: the wheels on the pit lane's attribute 7 start 0x060320E4's task, 0x06030780 draws the
# crew): pit.inp, the autopilot hugging the left edge (run pitr1; alignment run pit2 replays it with no autopilot,
# identical: run_trace.ps1 -Name pit2 -Frames 11800 -InputFile tools/oracle/inputs/pit.inp -Scene $sc5 -Counter
# "060425d4:4@00000001/00000005" -CounterPads "06006610:2,06006612:2"). Round 1's go oracle 9156 / port about 6790;
# the pit scene from go + 1715, the tyre change about + 2000.
$pa = @("--input", "tools/oracle/inputs/pit.inp", "--scene", $sc5, "--port-args", "--input-align local/oracle/pit2/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 $pokes")
foreach ($k in 1800, 2100) {
  $gates += @{ n = "pit$k"; a = @("--event", "00000001/00000005/3aad19e4/ffec0000/00000000+$k", "--fields", "$(7100 + $k)", "--frames", "$(9500 + $k)") + $pa + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", "$dm,${m}pit.tsv", "--vdp1-lag", "0") }
}
# The Championships won with --debug-win (D0007: each race ends with the player first at the end of lap 1, the same
# write at the same event in the oracle, --oracle-poke debug-win, and the port, --debug-win 1): dwin_sat.inp /
# dwin_arc.inp (the menus, then the autopilot's presses of runs dw_sat / dw_arc; alignment runs dw_sat2 / dw_arc2 replay
# them with no autopilot, identical: run_trace.ps1 -Name dw_sat2 -Frames 36000 -InputFile tools/oracle/inputs/dwin_sat.inp
# -Scene $sc5 -Counter "060425d4:4@00000001/00000005" -CounterPads "06006610:2,06006612:2" -DebugWin). The game's own
# code then runs the rest: Round 1's finish (GOAL WINNER 1st), Round 3's, GRAND CHAMPION and FINAL STANDINGS with the
# unlock write (0x0601DD3A: 0x06004E15 on the Saturn side, 0x06004E14 on the arcade side; 0x06004E17 / E16 = 1 before),
# the EXTRA ROUND on Urban Circuit (the CD block's sector buffer as spare RAM, src/game/lib_cdc.cpp), the ending's drive
# with the staff roll, NAME ENTRY, the Championship results, REPLAY NO, GAME OVER, the main menu (EXHIBITION RACE on
# the Saturn side, GRAND PRIX on the arcade side) and the save. Oracle frames / port fields of each event: Saturn side
# R1 finish 10684 / 8309, Round 3's 18393 / 15253, its results (phase 4 #2) 18577 / 15437, the extra round's go 20529 /
# 17032 and finish 22523 / 19028, the ending's drive 23852 / 19971, step 7 28986 / 25037, the menu 32296 / 28100; the
# arcade side 130-350 frames later.
foreach ($d in @(@{ n = "dws"; s = "sat"; f = 0; o = 0 }, @{ n = "dwa"; s = "arc"; f = 320; o = 260 })) {
  $dw = @("--input", "tools/oracle/inputs/dwin_$($d.s).inp", "--scene", $sc5, "--oracle-poke", "debug-win", "--port-args", "--input-align local/oracle/dw_$($d.s)2/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 $pokes --debug-win 1")
  $dwm = "$dm,${m}dwin.tsv"
  if ($d.s -eq "arc") { $dwm += ",${m}dwarc.tsv" }
  $race = @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $dwm, "--vdp1-lag", "0")
  $gates += @{ n = "$($d.n)_r1end"; a = @("--event", "00000001/00000005/3aad19e4/ffec0000/00000001+30", "--fields", "$(8800 + $d.f)", "--frames", "$(11100 + $d.o)") + $dw + $race }
  # GRAND CHAMPION, then FINAL STANDINGS (+700), before the EXTRA ROUND's set-up (the unlock write comes at its end,
  # +1030 port / +1090 oracle, after the oracle's longer load has begun: menu30 and the save gate check the bytes).
  $gates += @{ n = "$($d.n)_champ700"; a = @("--event", "00000001/00000005/3aad19e4/fff16368/00000004#2+700", "--fields", "$(16500 + $d.f)", "--frames", "$(19700 + $d.o)") + $dw + @("--pass", "060425d4:4", "--port-lag", "0", "--masks", $dwm, "--vdp1-lag", "0") }
  $gates += @{ n = "$($d.n)_xend"; a = @("--event", "00000001/00000005/3aad19e4/fff16368/00000001#2+30", "--fields", "$(19500 + $d.f)", "--frames", "$(23000 + $d.o)") + $dw + $race }
  # No gate on the ending's drive and staff roll itself: it runs on a counter started before the podium's load
  # (0x060460D8, one a field), which the oracle spends 61 more fields in (B0006), so the whole ending is shifted and
  # neither pairing (the pass counter or 0x060460D8) lines its pictures up. res2600 and menu30 check what it leaves.
  $gates += @{ n = "$($d.n)_res2600"; a = @("--event", "00000001/00000007/432b6ef6/fff16368/00000002+2600", "--fields", "$(28000 + $d.f)", "--frames", "$(32000 + $d.o)") + $dw + @("--port-lag=-2", "--masks", "$dwm,${m}dwend.tsv", "--vdp1-lag", "0") }
  $gates += @{ n = "$($d.n)_menu30"; a = @("--event", "00000000/00000001/0606d04a/00000008/00000002+30", "--fields", "$(28600 + $d.f)", "--frames", "$(32800 + $d.o)") + $dw + @("--port-lag", "0", "--masks", "${m}menu.tsv,$dwm,${m}dwend.tsv", "--vdp1-lag", "2") }
}
# The won Championship's other unlocks (D0007), each from the state a won game leaves just below it (the unlock bytes
# poked at the first-run ARE YOU SURE, as $B0), so the game's own write runs: EXHIBITION won (dwin_exh.inp, 00 01 00 01
# -> E17 = 2 at 0x0601E73C, CONGRATULATIONS! NOW YOU GET SEGA RACING PROTO!, then the X car on the car select).
# Alignment run uexh3; seeds at the first car select 0x444 / 3, at the second (race phase 1 left over) 0xDA0 / 7.
$UE = "00000000/00000001/0606d04a/00000029/00000000=06004e14:4=0x00010001"
$S5b = "$S/00000001"
$dwe = @("--input", "tools/oracle/inputs/dwin_exh.inp", "--scene", $sc5, "--oracle-poke", "$UE;debug-win", "--port-args", "--input-align local/oracle/uexh3/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $UE --poke-at $S5=060425d4:4=0x444 --poke-at $S5=0600620c:4=3 --poke-at $S5=06006230:4=3 --poke-at $S5b=060425d4:4=0xda0 --poke-at $S5b=0600620c:4=7 --poke-at $S5b=06006230:4=7 --debug-win 1")
$dwem = "$bm,${m}dwin.tsv"
$XE = "00000001/00000005/432b6ef6/0000001c"  # EXHIBITION keeps the car select's third word through its race
$gates += @{ n = "dwe_end"; a = @("--event", "$XE/00000001+30", "--fields", "7500", "--frames", "7800") + $dwe + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $dwem, "--vdp1-lag", "0") }
$gates += @{ n = "dwe_congrats500"; a = @("--event", "$XE/00000001+500", "--fields", "7800", "--frames", "8300") + $dwe + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", "$dwem,${m}trophy.tsv,${m}dwexh.tsv", "--vdp1-lag", "0") }
# No car select gate here: the X car's select screen is bon_xsel's (aligned on the sub-step, which this run's scene
# key lacks: at + 350 the port's turntable and blink are a sub-step apart, B0006); dwe_xgo300 races the X car.
$gates += @{ n = "dwe_xgo300"; a = @("--event", "$XE/00000000#3+300", "--fields", "14300", "--frames", "14700") + $dwe + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $dwem, "--vdp1-lag", "0") }
# The EXPERT Championship won (dwin_exp.inp, 01 00 02 00: EXPERT MODE on the arcade menu): 0x0601DA9C sets E16 = 3
# (oracle 18146), then after the ending 0x06028D68's CONGRATULATIONS! (the trophy, MASTER OF ARCADE SIDE; E16 = 4,
# 28370), NAME ENTRY, EXPERT MODE RESULTS, REPLAY NO and the menu (32798). Alignment run uexp3; seeds 0x444 / 3.
$UP = "00000000/00000001/0606d04a/00000029/00000000=06004e14:4=0x01000200"
$dwpArgs = "--input-align local/oracle/uexp3/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $UP --poke-at $S5=060425d4:4=0x444 --poke-at $S5=0600620c:4=3 --poke-at $S5=06006230:4=3 --debug-win 1"
$dwp = @("--input", "tools/oracle/inputs/dwin_exp.inp", "--scene", $sc5, "--oracle-poke", "$UP;debug-win", "--port-args", $dwpArgs)
$dwpm = "$dm,${m}dwin.tsv,${m}dwarc.tsv"
# MASTER OF SATURN SIDE (dwin_sms.inp, 00 01 00 03 poked: D0007 amended): the no-input Championship (over60's gated
# path, Round 1 retired), and at GAME OVER 0x06028D68 shows the trophy (E17 = 4, oracle 13125), A at 13600, the
# results, REPLAY NO (the save), GAME OVER and the menu. Alignment run ums4; seeds 0x412 / 1 ($pokes).
$UM = "00000000/00000001/0606d04a/00000029/00000000=06004e14:4=0x00010003"
$dsmArgs = "--input-align local/oracle/ums4/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $UM $pokes"
$dsm = @("--input", "tools/oracle/inputs/dwin_sms.inp", "--scene", $sc5, "--oracle-poke", $UM, "--port-args", $dsmArgs)
$dsmm = "$dm,${m}dwin.tsv,${m}dwend.tsv"
$gates += @{ n = "dsm_trophy300"; a = @("--event", "00000001/00000007/3aad19e4/ffec0000/00000004+300", "--fields", "11500", "--frames", "13500") + $dsm + @("--port-lag", "0", "--masks", "$dsmm,${m}trophy.tsv", "--vdp1-lag", "0") }
$gates += @{ n = "dsm_res300"; a = @("--event", "00000001/00000007/432b6ef6/ffec0000/00000004+300", "--fields", "12200", "--frames", "14200") + $dsm + @("--port-lag=-2", "--masks", $dsmm, "--vdp1-lag", "0") }
$gates += @{ n = "dsm_menu30"; a = @("--event", "00000000/00000001/0606d04a/00000008/00000004+30", "--fields", "12900", "--frames", "15200") + $dsm + @("--port-lag", "0", "--masks", "${m}menu.tsv,$dsmm", "--vdp1-lag", "2") }
$gates += @{ n = "dwp_r1end"; a = @("--event", "00000001/00000005/3aad19e4/ffec0000/00000001+30", "--fields", "9200", "--frames", "11400") + $dwp + @("--pass", "060425d4:4", "--port-lag=-2", "--masks", $dwpm, "--vdp1-lag", "0") }
$gates += @{ n = "dwp_trophy300"; a = @("--event", "00000001/00000007/3aad19e4/fff16368/00000002+300", "--fields", "25500", "--frames", "28700") + $dwp + @("--port-lag", "0", "--masks", "$dwpm,${m}dwend.tsv,${m}trophy.tsv", "--vdp1-lag", "0") }
$gates += @{ n = "dwp_res2600"; a = @("--event", "00000001/00000007/432b6ef6/fff16368/00000002+2600", "--fields", "28800", "--frames", "32200") + $dwp + @("--port-lag=-2", "--masks", "$dwpm,${m}dwend.tsv", "--vdp1-lag", "0") }
$gates += @{ n = "dwp_menu30"; a = @("--event", "00000000/00000001/0606d04a/00000008/00000002+30", "--fields", "29400", "--frames", "32900") + $dwp + @("--port-lag", "0", "--masks", "${m}menu.tsv,$dwpm,${m}dwend.tsv", "--vdp1-lag", "2") }
# Save-RAM gates (tools/oracle/bupcmp.py): the game's saves against the oracle's, byte for byte, after a save. The
# masks: the save's date (minutes since 1980, header +0x1A; the port's clock runs behind the oracle's by its shorter
# loads, B0011) and BizHawk's trailer (its RTC at the run's exit).
$bupMask = "9a-9e:the save's date (B0011),8000-800c:BizHawk's RTC at exit"
# TIME ATTACK's new course record ("D......", 2'07"446) saved at step 8 (oracle 17455-17599), checked back at the car select.
$gates += @{ n = "ta_save"; bup = $true; a = @("--input", "tools/oracle/inputs/tattack.inp", "--frames", "18200", "--fields", "15000", "--scene", $sc5, "--port-args", $targs, "--mask", $bupMask) }
# The bonus content's unlock bytes (poked as the bon_* gates do) saved with OPTIONS' EXIT, as a won game's would be.
$gates += @{ n = "bon_save"; bup = $true; a = @("--input", "tools/oracle/inputs/to_options.inp", "--frames", "6000", "--fields", "3700", "--scene", $sc5, "--oracle-poke", $B0, "--port-args", "--input-align local/oracle/opt3/scenes.tsv --poke-at $B0", "--mask", $bupMask) }
# The won Championships' saves (--debug-win, as dws_* / dwa_*): the records, NAME ENTRY's and the unlock bytes the
# game wrote, checked at the main menu.
foreach ($d in @(@{ n = "dws"; s = "sat"; f = 0; o = 0 }, @{ n = "dwa"; s = "arc"; f = 320; o = 260 })) {
  $gates += @{ n = "$($d.n)_save"; bup = $true; a = @("--input", "tools/oracle/inputs/dwin_$($d.s).inp", "--frames", "$(32500 + $d.o)", "--fields", "$(28200 + $d.f)", "--scene", $sc5, "--oracle-poke", "debug-win", "--port-args", "--input-align local/oracle/dw_$($d.s)2/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 $pokes --debug-win 1", "--mask", $bupMask) }
}
# EXHIBITION won (dwin_exh.inp): E17 = 2 and the race's records, saved after REPLAY NO (step 8, oracle 11365), checked
# at the main menu before the second EXHIBITION.
$gates += @{ n = "dwe_save"; bup = $true; a = @("--input", "tools/oracle/inputs/dwin_exh.inp", "--frames", "12300", "--fields", "12000", "--scene", $sc5, "--oracle-poke", "$UE;debug-win", "--port-args", "--input-align local/oracle/uexh3/scenes.tsv --input-delay 3 --counter 060425d4:4@00000001/00000005 --poke-at $UE --poke-at $S5=060425d4:4=0x444 --poke-at $S5=0600620c:4=3 --poke-at $S5=06006230:4=3 --debug-win 1", "--mask", $bupMask) }
# The EXPERT Championship won (dwin_exp.inp): E16 = 4 and the records, saved after REPLAY NO, checked at the menu.
$gates += @{ n = "dwp_save"; bup = $true; a = @("--input", "tools/oracle/inputs/dwin_exp.inp", "--frames", "33000", "--fields", "29400", "--scene", $sc5, "--oracle-poke", "$UP;debug-win", "--port-args", $dwpArgs, "--mask", $bupMask) }
# MASTER OF SATURN SIDE (dwin_sms.inp): E17 = 4 saved after REPLAY NO, checked at the menu.
$gates += @{ n = "dsm_save"; bup = $true; a = @("--input", "tools/oracle/inputs/dwin_sms.inp", "--frames", "15300", "--fields", "12900", "--scene", $sc5, "--oracle-poke", $UM, "--port-args", $dsmArgs, "--mask", $bupMask) }
# OPTIONS' settings saved at its EXIT (oracle 5653), checked back at the main menu.
$gates += @{ n = "opt_save"; bup = $true; a = @("--input", "tools/oracle/inputs/to_options.inp", "--frames", "6000", "--fields", "3700", "--scene", $sc5, "--port-args", "--input-align local/oracle/opt3/scenes.tsv", "--mask", $bupMask) }
if ($Only) { $want = $Only -split ","; $gates = @($gates | Where-Object { $want -contains $_.n }) }
$failed = 0
# The gates' --fields were set when the port's input clock replayed the longitude's Start through the nationality
# screens (src/app/main.cpp, "frames already played"); those screens now last as long as the oracle's, about 800
# fields more before the main menu, so every port run gets this slack (a run stops at its event's field anyway).
$fieldSlack = 1000
function Get-GateArgs($g) {
  $a = @($g.a)
  for ($i = 0; $i -lt $a.Count - 1; $i++) { if ($a[$i] -eq "--fields") { $a[$i + 1] = "$([int]$a[$i + 1] + $fieldSlack)" } }
  return $a
}
if ($Migrate) {
  $bad = 0
  foreach ($g in $gates) {
    $tool = if ($g.bup) { "tools/oracle/bupcmp.py" } else { "tools/oracle/compare.py" }
    $a = Get-GateArgs $g
    & py -I $tool --exe $Exe @a --name $g.n --migrate $Migrate | Select-String "migrate:" | ForEach-Object { "$_" }
    if ($LASTEXITCODE) { $bad++ }
  }
  "$bad of $($gates.Count) gates left with a pass to record"
  exit 0
}
if ($ColdCount) {
  $plan = Join-Path $env:TEMP "supra_oracle_cold_$PID.jsonl"
  Remove-Item $plan -ErrorAction SilentlyContinue
  $env:SUPRA_ORACLE_COLD = "1"
  foreach ($g in $gates | Where-Object { -not $_.bup }) {
    $a = Get-GateArgs $g
    & py -I tools/oracle/compare.py --exe $Exe @a --name $g.n --oracle-plan $plan | Out-Null
  }
  Remove-Item Env:\SUPRA_ORACLE_COLD
  & py -I tools/oracle/oracle_jobs.py --count $plan
  "save-RAM gates: $(@($gates | Where-Object { $_.bup }).Count) BizHawk runs (one each); checkpoints: tools/oracle/checkpoints.tsv"
  Remove-Item $plan -ErrorAction SilentlyContinue
  exit 0
}
if ($Jobs -gt 1) {
  # Two rounds: the event passes first, then the dump passes (a dump's frame comes from its event pass). The save-RAM
  # gates (bupcmp.py) read the shared folder's written-back save, so they stay in the loop below.
  $plan = Join-Path $env:TEMP "supra_oracle_plan_$PID.jsonl"
  foreach ($round in 1, 2) {
    Remove-Item $plan -ErrorAction SilentlyContinue
    foreach ($g in $gates | Where-Object { -not $_.bup }) {
      $a = Get-GateArgs $g
      & py -I tools/oracle/compare.py --exe $Exe @a --name $g.n --oracle-plan $plan | Out-Null
    }
    if (Test-Path $plan) { & py -I tools/oracle/oracle_jobs.py --jobs $Jobs $plan | Select-String "oracle jobs:|FAILED" | ForEach-Object { "$_" } }
  }
  Remove-Item $plan -ErrorAction SilentlyContinue
}
foreach ($g in $gates) {
  $tool = if ($g.bup) { "tools/oracle/bupcmp.py" } else { "tools/oracle/compare.py" }
  $a = Get-GateArgs $g
  $out = & py -I $tool --exe $Exe @a --name $g.n 2>&1
  $code = $LASTEXITCODE
  if ($code) { $failed++ }
  "=== $($g.n): exit $code"
  $out | Select-String "^region|^vdp1 list|^event|^pass|rror" | ForEach-Object { "  $_" }
}
"$failed of $($gates.Count) gates differ"
$launches1 = [int](& py -I -c "import sys; sys.path.insert(0, 'tools/oracle'); import oracle_cache; print(oracle_cache.launches())")
"$($launches1 - $launches0) BizHawk runs"
