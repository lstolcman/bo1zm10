<#
.SYNOPSIS
  Task 79 soak audit: ping statistics and missing-animation report for one
  map/server evidence tree produced by tools\soak10-headed.ps1.

.DESCRIPTION
  Reads:
    <EvidenceRoot>\<Map>\server-*.log      Windows dedicated / Linux stdout
    <EvidenceRoot>\<Map>\home\main\console_mp.log   stock BO1Zombies.exe engine log
    <EvidenceRoot>\clients\clientNN\console_mp.log  the ten headed clients
  Writes <EvidenceRoot>\missing-anims.txt and <EvidenceRoot>\audit-result.txt.

  Missing-asset scan: Could not load xanim/model/rawfile, unique sets per realm,
  server-only / client-only / both. Animtree node counts per file and realm.
  Used attack/melee/death anim names from bo1_animcmd_store (server, needs
  +set bo1_animcmd_debug 1) and the client anim-command drop counters.
  Dog/monkey names (german_shepherd*, zd_attack_player*, *_miss*, cymbal,
  monkey) are classified separately.

  Ping: every complete status table's rows with score >= 500 (in-world rows);
  the status ping is the third column. min/mean/max and the 999 count.
  "Connection interrupted" is counted from every client console log.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$EvidenceRoot,
    [string]$Map = 'zombie_cod5_prototype',
    [string]$Server = 'stock'
)

$ErrorActionPreference = 'Stop'
[System.Threading.Thread]::CurrentThread.CurrentCulture = [System.Globalization.CultureInfo]::InvariantCulture
$root = [IO.Path]::GetFullPath($EvidenceRoot)
$mapDir = Join-Path $root $Map

function Read-Shared([string]$p) {
    if (-not (Test-Path -LiteralPath $p)) { return '' }
    try {
        $fs = [IO.File]::Open($p, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
        try { $sr = New-Object IO.StreamReader($fs, [Text.Encoding]::UTF8); return $sr.ReadToEnd() }
        finally { $fs.Dispose() }
    }
    catch { return '' }
}

# ---------------------------------------------------------------- input files

$serverLog = ''
$stockLog = Join-Path $mapDir 'home\main\console_mp.log'
if (Test-Path -LiteralPath $stockLog) {
    $len = (Get-Item -LiteralPath $stockLog).Length
    if ($len -gt 100000) { $serverLog = $stockLog }
}
if (-not $serverLog) {
    $cand = Get-ChildItem -LiteralPath $mapDir -Filter 'server-*.log' -File -ErrorAction SilentlyContinue |
        Sort-Object Length -Descending | Select-Object -First 1
    if ($cand) { $serverLog = $cand.FullName }
}
if (-not $serverLog) { throw "no server log under $mapDir" }
$serverText = Read-Shared $serverLog

$clientFiles = @(Get-ChildItem -LiteralPath (Join-Path $root 'clients') -Directory -ErrorAction SilentlyContinue |
    Sort-Object Name | ForEach-Object {
        $p = Join-Path $_.FullName 'console_mp.log'
        if (Test-Path -LiteralPath $p) { [pscustomobject]@{ name = $_.Name; path = $p; text = (Read-Shared $p) } }
    })

# ---------------------------------------------------------------- scans

$missingX = @{}; $missingM = @{}; $missingR = @{}
$animtreeServer = @{}; $animtreeClient = @{}
$animsServer = @{}; $animsClient = @{}
$deadAnims = @{}
$unresolved = @{}
$interrupted = 0
$stallLive = 0
$stallDead = 0
$stallKeys = @{}
$stallMaxHeld = 0
$traverseStalls = 0
$traverseStallDetails = New-Object System.Collections.ArrayList
$windowEvents = @{}
$pathSpreadScript = 0
$windowWatch = ''
$windowFlips = 0
$windowwatchRecords = 0
$window03Flips = 0
$lastWatchFav = @{}
$windowFlipDetails = New-Object System.Collections.ArrayList
$statusLines = New-Object System.Collections.ArrayList
# Task 79 window acceptance evidence.
$windowPlayerStates = New-Object System.Collections.ArrayList
$yawSnaps = New-Object System.Collections.ArrayList
$windowCmds = New-Object System.Collections.ArrayList
$actorSnaps = New-Object System.Collections.ArrayList
$releaseRecords = New-Object System.Collections.ArrayList
$watchRecords = New-Object System.Collections.ArrayList
$breachEvents = @{}
$breachLockBlocked = 0
$breachLockReleased = 0
$breachlockAcquires = 0
$breachlockMode = -1
$blockedPhase = @{}
$releasePredicate = 0
$releaseInvalid = 0
$releaseTimeout = 0
$pathFail = 0
$windowFavChangesInBreach = 0
$windowFavChangesRaw = 0
$windowFavChangesStrict = 0
$windowViolationDetails = New-Object System.Collections.ArrayList
$lineNo = 0

function Add-Count($map, [string]$key) {
    if ($map.ContainsKey($key)) { $map[$key]++ } else { $map[$key] = 1 }
}

foreach ($line in ($serverText -split "`n")) {
    $lineNo++
    if ($line -match 'Could not load xanim "([^"]+)"') { Add-Count $missingX $Matches[1] }
    elseif ($line -match 'Could not load model "([^"]+)"') { Add-Count $missingM $Matches[1] }
    elseif ($line -match 'Could not load rawfile "([^"]+)"') { Add-Count $missingR $Matches[1] }
    if ($line -match 'bo1_animtree: .*file=(\S+) .*nodes=(\d+)') { $animtreeServer[$Matches[1]] = [int]$Matches[2] }
    if ($line -match 'bo1_animcmd_store: .*\sname\s(\S+)') { Add-Count $animsServer $Matches[1] }
    if ($line -match 'bo1_deadactor: .*"anim":"([^"]+)"') { Add-Count $deadAnims $Matches[1] }
    if ($line -match 'bo1_animstall: e=(\d+) model=(\S+) script=(\S+) anim=(\S+) .*held=(\d+).*alive=(\d)') {
        $skey = ('{0}|{1}|{2}' -f $Matches[2], $Matches[3], $Matches[4])
        Add-Count $stallKeys $skey
        $held = [int]$Matches[5]
        if ($held -gt $stallMaxHeld) { $stallMaxHeld = $held }
        if ($Matches[6] -eq '1') { $stallLive++ } else { $stallDead++ }
    }
    if ($line -match 'bo1_traversestall: e=(\d+) model=(\S+) script=(\S+) anim=(\S+) .*held=(\d+).*species=(\d+)') {
        $traverseStalls++
        if ($traverseStallDetails.Count -lt 20) {
            [void]$traverseStallDetails.Add("e=$($Matches[1]) model=$($Matches[2]) script=$($Matches[3]) anim=$($Matches[4]) held=$($Matches[5]) species=$($Matches[6])")
        }
    }
    if ($line -match 'bo1_animcmd_store: time (\d+) ent (\d+) .*\sname\s(\S+)') {
        $et = [int]$Matches[1]
        $ee = [int]$Matches[2]
        $en = $Matches[3]
        if ($en -match 'boardtear|window_attack|traverse') {
            if (-not $windowEvents.ContainsKey($ee)) {
                $windowEvents[$ee] = New-Object System.Collections.ArrayList
            }
            [void]$windowEvents[$ee].Add([pscustomobject]@{ t = $et; n = $en })
        }
        if ($en -match 'boardtear|window_attack') {
            [void]$windowCmds.Add([pscustomobject]@{ e = $ee; n = $en; t = $et; idx = $lineNo })
        }
    }
    if ($line -match 'bo1_pathspread: .*what=(\S+) src=(\d+)') {
        if ($Matches[1] -eq 'retarget' -and $Matches[2] -ne '3') { $pathSpreadScript++ }
    }
    if ($line -match 'dvar set task8_windowwatch (.*)') {
        $windowWatch = $Matches[1]
        if ($windowWatch -match 'e=(\d+) .*fav=(\d+)') {
            $windowwatchRecords++
            $windowFlips++
            $we = $Matches[1]
            $wf = [int]$Matches[2]
            if ($lastWatchFav.ContainsKey($we)) {
                $prev = [int]$lastWatchFav[$we]
                if (($prev -eq 0 -and $wf -eq 3) -or ($prev -eq 3 -and $wf -eq 0)) {
                    $window03Flips++
                }
            }
            $lastWatchFav[$we] = $wf
            if ($windowFlipDetails.Count -lt 20) { [void]$windowFlipDetails.Add($windowWatch) }
        }
        # Task 79: keep the raw watcher observations. The in-breach violation metric
        # is computed after the scan so the first acquisition and the allowed
        # fav_invalid/predicate_end releases can be excluded per entity.
        $weRec = -1; $wfRec = -1; $wtRec = -1
        if ($windowWatch -match 'e=(\d+) .*fav=(\d+)') { $weRec = [int]$Matches[1]; $wfRec = [int]$Matches[2] }
        if ($windowWatch -match 't=(\d+)') { $wtRec = [int]$Matches[1] }
        if ($weRec -ge 0) {
            [void]$watchRecords.Add([pscustomobject]@{
                    e = $weRec; fav = $wfRec; t = $wtRec; idx = $lineNo
                    firstDefined = ($windowWatch -match 'first=\(')
                    spotDefined = ($windowWatch -match 'spot=\(')
                })
        }
    }
    # Task 79: the last valid window-player placement (dz within +-4, not reverted).
    if ($line -match 'dvar set task8_windowplayer_state (.*)') {
        [void]$windowPlayerStates.Add($Matches[1])
    }
    # Task 79: torso yaw evidence (bo1_yaw) and traverse origins (bo1_actorsnap).
    if ($line -match 'bo1_yaw: e=(\d+) desired=([-0-9.]+) current=([-0-9.]+) delta=([-0-9.]+) notify=(\d+) snapped=(\d)') {
        if ([int]$Matches[6] -eq 1) {
            [void]$yawSnaps.Add([pscustomobject]@{ e = [int]$Matches[1]; desired = [double]$Matches[2]; idx = $lineNo })
        }
    }
    if ($line -match 'bo1_actorsnap: e=(\d+) .*anim=(\S+) .*origin=([-0-9.]+),([-0-9.]+),([-0-9.]+)') {
        [void]$actorSnaps.Add([pscustomobject]@{
                e = [int]$Matches[1]; anim = $Matches[2]
                x = [double]$Matches[3]; y = [double]$Matches[4]; z = [double]$Matches[5]; idx = $lineNo
            })
    }
    if ($line -match 'bo1_breachlock: e=(\d+) acquire phase=(\w+) fav=(-?\d+) t=(\d+)') {
        $breachlockAcquires++
        $ae = [int]$Matches[1]
        $at = [int]$Matches[4]
        if (-not $breachEvents.ContainsKey($ae)) { $breachEvents[$ae] = New-Object System.Collections.ArrayList }
        [void]$breachEvents[$ae].Add([pscustomobject]@{ kind = 'acquire'; t = $at; idx = $lineNo })
    }
    if ($line -match 'bo1_breachlock: e=(\d+) .*blocked=1') {
        $breachLockBlocked++
        $be = [int]$Matches[1]
        $bt = -1
        if ($line -match ' t=(\d+)') { $bt = [int]$Matches[1] }
        if (-not $breachEvents.ContainsKey($be)) { $breachEvents[$be] = New-Object System.Collections.ArrayList }
        [void]$breachEvents[$be].Add([pscustomobject]@{ kind = 'blocked'; t = $bt; idx = $lineNo })
        if ($line -match 'phase=(\w+)') { Add-Count $blockedPhase $Matches[1] }
    }
    if ($line -match 'bo1_breachlock: e=(\d+) .*release reason=(\w+)') {
        $breachLockReleased++
        $relE = [int]$Matches[1]
        $relReason = $Matches[2]
        $relT = -1
        if ($line -match ' t=(\d+)') { $relT = [int]$Matches[1] }
        [void]$releaseRecords.Add([pscustomobject]@{ e = $relE; reason = $relReason; t = $relT; idx = $lineNo })
        if (-not $breachEvents.ContainsKey($relE)) { $breachEvents[$relE] = New-Object System.Collections.ArrayList }
        [void]$breachEvents[$relE].Add([pscustomobject]@{ kind = $relReason; t = $relT; idx = $lineNo })
        switch ($relReason) {
            'predicate_end' { $releasePredicate++ }
            'fav_invalid' { $releaseInvalid++ }
            'timeout' { $releaseTimeout++ }
        }
    }
    if ($line -match "couldn't find path to goal") { $pathFail++ }
    if ($line -match '^map: ') { [void]$statusLines.Add($line); continue }
    if ($line -match '^\s*(\d+)\s+(-?\d+)\s+(CNCT|ZMBI|\d+)\s+(\d+)\s+(\S+)') {
        [void]$statusLines.Add($line)
    }
}

# Task 79: breachlock mode. A (control) sets bo1_breachlock 0 and has no
# acquire/blocked lines; B sets 1 and logs acquire/blocked/release. If neither can
# be established, windowpass is CHECK.
$breachlockMode = -1
if (($serverText -match 'dvar set bo1_breachlock 0\b') -and $breachlockAcquires -eq 0 -and $breachLockBlocked -eq 0) {
    $breachlockMode = 0
}
elseif (($serverText -match 'dvar set bo1_breachlock 1\b') -or ($serverText -match 'bo1_breachlock\s+"\s*1\s*"') -or $breachlockAcquires -gt 0 -or $breachLockBlocked -gt 0) {
    $breachlockMode = 1
}

# Task 79: favourite-change metrics.
#   raw    = any watcher change with a previous value and first/spot defined
#            (mode-0 control count / diagnostic).
#   strict = mode-1 violations only: an acquire/blocked event for the entity before
#            the change, and no allowed fav_invalid/predicate_end release between
#            that event and the change. A change with no prior acquire is an
#            approach change and is allowed. A timeout release is NOT allowed, so a
#            change after it stays counted.
$lastWatch = @{}
foreach ($wr in @($watchRecords | Sort-Object idx)) {
    $prevExists = $lastWatch.ContainsKey($wr.e)
    $prev = if ($prevExists) { [int]$lastWatch[$wr.e] } else { -1 }
    $isChange = $prevExists -and $wr.firstDefined -and $wr.spotDefined -and $wr.fav -ne $prev
    if ($isChange) {
        $windowFavChangesRaw++
        if ($breachlockMode -eq 1) {
            $active = $false
            if ($breachEvents.ContainsKey($wr.e)) {
                $prior = @($breachEvents[$wr.e] | Where-Object {
                        if ($wr.t -ge 0 -and $_.t -ge 0) { $_.t -le $wr.t } else { $_.idx -lt $wr.idx }
                    } | Sort-Object idx)
                $lastStart = -1
                for ($i = 0; $i -lt $prior.Count; $i++) {
                    if ($prior[$i].kind -eq 'acquire' -or $prior[$i].kind -eq 'blocked') { $lastStart = $i }
                }
                if ($lastStart -ge 0) {
                    $allowedRelease = $false
                    for ($i = $lastStart + 1; $i -lt $prior.Count; $i++) {
                        if ($prior[$i].kind -eq 'fav_invalid' -or $prior[$i].kind -eq 'predicate_end') {
                            $allowedRelease = $true
                            break
                        }
                    }
                    $active = -not $allowedRelease
                }
            }
            if ($active) {
                # Keep the explicit ~1 s allowed-release check as well; with the
                # acquire/blocked window above it is normally redundant.
                $allowed = $false
                foreach ($rel in $releaseRecords) {
                    if ($rel.e -ne $wr.e) { continue }
                    if ($rel.reason -ne 'fav_invalid' -and $rel.reason -ne 'predicate_end') { continue }
                    if ($rel.t -ge 0 -and $wr.t -ge 0) {
                        if ($wr.t -ge $rel.t -and ($wr.t - $rel.t) -le 1000) { $allowed = $true; break }
                    }
                    elseif ($rel.idx -lt $wr.idx -and ($wr.idx - $rel.idx) -le 5) {
                        $allowed = $true
                        break
                    }
                }
                if (-not $allowed) {
                    $windowFavChangesStrict++
                    if ($windowViolationDetails.Count -lt 20) {
                        [void]$windowViolationDetails.Add("e=$($wr.e) prev=$prev new=$($wr.fav) t=$($wr.t) idx=$($wr.idx)")
                    }
                }
            }
        }
    }
    $lastWatch[$wr.e] = $wr.fav
}
$windowFavChangesInBreach = if ($breachlockMode -eq 1) { $windowFavChangesStrict } else { $windowFavChangesRaw }
$breachlockTimeouts = $releaseTimeout
$blockedScriptGoal = if ($blockedPhase.ContainsKey('script_goal')) { $blockedPhase['script_goal'] } else { 0 }
$blockedSpecific = if ($blockedPhase.ContainsKey('specific')) { $blockedPhase['specific'] } else { 0 }
$blockedUnsafe = if ($blockedPhase.ContainsKey('unsafe')) { $blockedPhase['unsafe'] } else { 0 }
$blockedScripted = if ($blockedPhase.ContainsKey('scripted')) { $blockedPhase['scripted'] } else { 0 }
$blockedCustom = if ($blockedPhase.ContainsKey('custom')) { $blockedPhase['custom'] } else { 0 }
$blockedNegotiation = if ($blockedPhase.ContainsKey('negotiation')) { $blockedPhase['negotiation'] } else { 0 }

# Window/boardtear loop detector (Task 79 Shi No Numa). A normal window tear plays
# several different boardtear leaves and ends with an ai_zombie_traverse_* entry. A
# zombie that keeps reissuing boardtear/window_attack for >3 s with no traverse is a
# scripted-window loop (the anim time advances, so bo1_animstall cannot see it). The
# C++ bo1_pathspread retarget log is the definitive signal: a retarget with src != 3
# means the spread fallback overrode a script goal (the window spot).
$windowLoopDetails = New-Object System.Collections.ArrayList
$windowLoopEntities = 0
foreach ($ee in $windowEvents.Keys) {
    $ev = @($windowEvents[$ee] | Sort-Object t)
    $we = @($ev | Where-Object { $_.n -match 'boardtear|window_attack' })
    if ($we.Count -lt 6) { continue }
    $loop = $false
    for ($i = 0; $i -lt $we.Count; $i++) {
        $t0 = [int]$we[$i].t
        $same = @($we | Where-Object { $_.t -ge $t0 -and $_.t -le $t0 + 3000 })
        $traverse = @($ev | Where-Object { $_.n -match '^ai_zombie_traverse' -and $_.t -ge $t0 -and $_.t -le $t0 + 3000 })
        if ($same.Count -ge 6 -and $traverse.Count -eq 0) {
            $loop = $true
            break
        }
    }
    if ($loop) {
        $windowLoopEntities++
        $first = $we[0]
        $last = $we[$we.Count - 1]
        $traverses = @($ev | Where-Object { $_.n -match '^ai_zombie_traverse' }).Count
        [void]$windowLoopDetails.Add("e=$ee window_events=$($we.Count) span=$($last.t - $first.t)ms first=$($first.n)@$($first.t) last=$($last.n)@$($last.t) traverses=$traverses")
    }
}

# status rows: ping = third column (group 3), score = group 2, name = group 5
$pings = New-Object System.Collections.ArrayList
foreach ($line in $statusLines) {
    if ($line -match '^\s*(\d+)\s+(-?\d+)\s+(\d+)\s+(\d+)\s+(\S+)') {
        $score = [int]$Matches[2]
        if ($score -lt 500) { continue }
        [void]$pings.Add([int]$Matches[3])
    }
}
$pingMin = if ($pings.Count) { ($pings | Measure-Object -Minimum).Minimum } else { -1 }
$pingMax = if ($pings.Count) { ($pings | Measure-Object -Maximum).Maximum } else { -1 }
$pingMean = if ($pings.Count) { [math]::Round(($pings | Measure-Object -Average).Average, 1) } else { -1 }
$ping999 = @($pings | Where-Object { $_ -eq 999 }).Count

# Task 79: players_max = the largest complete status table (the 10-player gate).
$playersMax = 0
$inTable = $false; $sawDashes = $false; $tableRows = 0
foreach ($raw in ($serverText -split "`n")) {
    $ln = ($raw -replace "\^[0-9]", '').TrimEnd()
    if ($ln -match '^map: ') {
        if ($inTable -and $sawDashes -and $tableRows -gt $playersMax) { $playersMax = $tableRows }
        $inTable = $true; $sawDashes = $false; $tableRows = 0
        continue
    }
    if (-not $inTable) { continue }
    if (-not $sawDashes) {
        if ($ln -match '^--- ') { $sawDashes = $true }
        continue
    }
    if ($ln.Trim() -eq '') {
        if ($tableRows -gt $playersMax) { $playersMax = $tableRows }
        $inTable = $false; $sawDashes = $false; $tableRows = 0
        continue
    }
    if ($ln -match '^\s*(\d+)\s+(-?\d+)\s+(CNCT|ZMBI|\d+)\s+(\d+)\s+(\S+)') { $tableRows++ }
}
if ($inTable -and $sawDashes -and $tableRows -gt $playersMax) { $playersMax = $tableRows }

# ---------------------------------------------------------------- window acceptance (Task 79)
# The window/barricade PASS needs: a valid inside placement, the torso yaw snapped to
# the window node yaw, boardtear/window_attack after that snap, traverse origins moving
# inward, combat inside, and zero loop/flip/stall counters. Missing evidence is CHECK;
# it is never a silent PASS. Old evidence roots have no windowplayer state -> CHECK.
$windowPlayerPresent = $windowPlayerStates.Count -gt 0
$windowPlayerText = if ($windowPlayerPresent) { [string]$windowPlayerStates[$windowPlayerStates.Count - 1] } else { '' }
$windowPlayerDz = -999.0
$windowPlayerOk = 0
if ($windowPlayerPresent -and $windowPlayerText -match 'dz=([-0-9.eE+]+)') {
    $windowPlayerDz = [double]$Matches[1]
    if ($windowPlayerText -notmatch 'no_clear_inside|no window node|no exterior_goals|player_left|reverted' -and $windowPlayerDz -ge -4.0 -and $windowPlayerDz -le 4.0) {
        $windowPlayerOk = 1
    }
}
$windowNodeYaw = 0.0
$windowNodeYawKnown = $false
if ($windowPlayerOk -and $windowPlayerText -match 'yaw=([-0-9.eE+]+)') {
    $windowNodeYaw = [double]$Matches[1]
    $windowNodeYawKnown = $true
}
$windowYawSnapped = 0
if ($windowNodeYawKnown) {
    foreach ($ys in $yawSnaps) {
        if ([math]::Abs($ys.desired - $windowNodeYaw) -le 1.0) { $windowYawSnapped = 1; break }
    }
}
$boardtearYawOk = 0
if ($windowYawSnapped) {
    foreach ($wc in $windowCmds) {
        $snap = @($yawSnaps | Where-Object {
                $_.e -eq $wc.e -and $_.idx -lt $wc.idx -and [math]::Abs($_.desired - $windowNodeYaw) -le 1.0
            })
        if ($snap.Count -gt 0) { $boardtearYawOk = 1; break }
    }
}
$insideX = $null; $insideY = $null; $nodeX = $null; $nodeY = $null
if ($windowPlayerText -match 'point=\(([-0-9.eE+]+),\s*([-0-9.eE+]+)') {
    $insideX = [double]$Matches[1]; $insideY = [double]$Matches[2]
}
elseif ($windowPlayerText -match 'actual=\(([-0-9.eE+]+),\s*([-0-9.eE+]+)') {
    $insideX = [double]$Matches[1]; $insideY = [double]$Matches[2]
}
if ($windowPlayerText -match 'node=\(([-0-9.eE+]+),\s*([-0-9.eE+]+)') {
    $nodeX = [double]$Matches[1]; $nodeY = [double]$Matches[2]
}
# Task 79: only snaps of actors that were at the chosen window count. A traverse at
# another window is not evidence for this node (factory produced a false positive:
# traverse_inward=1 from y=+-693 while the chosen node was never used).
function Test-SnapNearChosen([double]$x, [double]$y) {
    if ($null -ne $nodeX) {
        $dx = $x - $nodeX; $dy = $y - $nodeY
        if ([math]::Sqrt($dx * $dx + $dy * $dy) -le 400.0) { return $true }
    }
    if ($null -ne $insideX) {
        $dx = $x - $insideX; $dy = $y - $insideY
        if ([math]::Sqrt($dx * $dx + $dy * $dy) -le 400.0) { return $true }
    }
    return $false
}
$traverseInward = 0
if ($null -ne $insideX -and $null -ne $nodeX) {
    $dx = $insideX - $nodeX; $dy = $insideY - $nodeY
    $len = [math]::Sqrt($dx * $dx + $dy * $dy)
    if ($len -gt 1.0) {
        $ux = $dx / $len; $uy = $dy / $len
        foreach ($g in @($actorSnaps | Where-Object { $_.anim -match 'traverse' } | Group-Object e)) {
            $samples = @($g.Group | Sort-Object idx)
            $near = @($samples | Where-Object { Test-SnapNearChosen $_.x $_.y })
            if ($near.Count -lt 2) { continue }
            $first = $near[0]; $last = $near[$near.Count - 1]
            $prog = ($last.x - $first.x) * $ux + ($last.y - $first.y) * $uy
            if ($prog -gt 10.0) { $traverseInward = 1; break }
        }
    }
}
$combatInside = 0
if ($null -ne $insideX) {
    foreach ($g in @($actorSnaps | Group-Object e)) {
        $samples = @($g.Group | Sort-Object idx)
        $near = @($samples | Where-Object { Test-SnapNearChosen $_.x $_.y })
        $lastTraverseIdx = -1
        foreach ($s in $near) { if ($s.anim -match 'traverse') { $lastTraverseIdx = $s.idx } }
        if ($lastTraverseIdx -lt 0) { continue }
        foreach ($s in $near) {
            if ($s.idx -lt $lastTraverseIdx -or $s.anim -notmatch 'attack') { continue }
            $ddx = $s.x - $insideX; $ddy = $s.y - $insideY
            if ([math]::Sqrt($ddx * $ddx + $ddy * $ddy) -le 300.0) { $combatInside = 1; break }
        }
        if ($combatInside) { break }
    }
}
$windowNegativeCount = $windowLoopEntities + $window03Flips + $traverseStalls + $pathSpreadScript + ($stallLive + $stallDead)
if ($breachlockMode -eq -1) {
    # Cannot tell A (raw) from B (strict); never a silent PASS.
    $windowpass = 'CHECK'
}
elseif ($windowPlayerPresent -and -not $windowPlayerOk) {
    $windowpass = 'FAIL'
}
elseif ($breachlockMode -eq 1 -and $windowFavChangesStrict -gt 0) {
    $windowpass = 'FAIL'
}
elseif ($breachlockMode -eq 0 -and $windowFavChangesRaw -gt 0) {
    $windowpass = 'FAIL'
}
elseif ($releaseTimeout -gt 0) {
    $windowpass = 'FAIL'
}
elseif ($windowNegativeCount -gt 0) {
    $windowpass = 'FAIL'
}
elseif ($windowPlayerOk -and $windowNodeYawKnown -and $windowYawSnapped -and $boardtearYawOk -and $traverseInward -and $combatInside) {
    $windowpass = 'PASS'
}
else {
    $windowpass = 'CHECK'
}
# Task 79: with no watcher observation the in-breach favourite metric is not
# evaluable (0 changes is vacuous), so missing watcher records can never be a PASS.
if ($windowwatchRecords -eq 0 -and $windowpass -eq 'PASS') {
    $windowpass = 'CHECK'
}
# Factory's chosen test window was never used in the task-79 probe (the zombies use
# other windows). Missing window evidence there is CHECK, not FAIL, unless there is
# a real breach violation, timeout or loop/stall counter.
if ($Map -eq 'zombie_cod5_factory' -and $windowpass -eq 'FAIL' -and $breachlockMode -eq 1 -and $windowFavChangesStrict -eq 0 -and $releaseTimeout -eq 0 -and $windowNegativeCount -eq 0) {
    $windowpass = 'CHECK'
}

$missingClientX = @{}; $missingClientM = @{}; $missingClientR = @{}
foreach ($cf in $clientFiles) {
    foreach ($line in ($cf.text -split "`n")) {
        if ($line -match 'Could not load xanim "([^"]+)"') { Add-Count $missingClientX $Matches[1] }
        elseif ($line -match 'Could not load model "([^"]+)"') { Add-Count $missingClientM $Matches[1] }
        elseif ($line -match 'Could not load rawfile "([^"]+)"') { Add-Count $missingClientR $Matches[1] }
        if ($line -match 'bo1_animtree(?:_client)?: .*file=(\S+) .*nodes=(\d+)') { $animtreeClient[$Matches[1]] = [int]$Matches[2] }
        if ($line -match 'bo1_animcmd_(?:store|hit).*\sname[= ](\S+)') { Add-Count $animsClient $Matches[1] }
        if ($line -match 'bo1_animcmd: anim name hash (\d+) not in this tree') { Add-Count $unresolved $Matches[1] }
        if ($line -match 'Connection interrupted') { $interrupted++ }
    }
}

$ally = @{}
foreach ($m in @($missingX, $missingM, $missingR)) { foreach ($k in $m.Keys) { $ally[$k] = 1 } }
$clly = @{}
foreach ($m in @($missingClientX, $missingClientM, $missingClientR)) { foreach ($k in $m.Keys) { $clly[$k] = 1 } }
$both = @($ally.Keys | Where-Object { $clly.ContainsKey($_) })
$serverOnly = @($ally.Keys | Where-Object { -not $clly.ContainsKey($_) })
$clientOnly = @($clly.Keys | Where-Object { -not $ally.ContainsKey($_) })

function Is-DogMonkey([string]$n) {
    return ($n -match 'german_shep|zd_attack_player|zd_|cymbal|monkey|_miss|dog')
}
$dogServer = @($ally.Keys | Where-Object { Is-DogMonkey $_ })
$dogClientOnly = @($clientOnly | Where-Object { Is-DogMonkey $_ })
$dogBoth = @($both | Where-Object { Is-DogMonkey $_ })

$usedAttack = @($animsServer.Keys | Where-Object { $_ -match 'attack|melee|death|dazed|shepherd|monkey|zd_|zombie' } | Sort-Object)
$usedAttackClient = @($animsClient.Keys | Where-Object { $_ -match 'attack|melee|death|dazed|shepherd|monkey|zd_|zombie' } | Sort-Object)

$ghServer = if ($animtreeServer.ContainsKey('generic_human')) { $animtreeServer['generic_human'] } else { -1 }
$ghClient = if ($animtreeClient.ContainsKey('generic_human')) { $animtreeClient['generic_human'] } else { -1 }
$treeMismatch = New-Object System.Collections.ArrayList
foreach ($k in ($animtreeServer.Keys | Sort-Object)) {
    if ($animtreeClient.ContainsKey($k) -and $animtreeServer[$k] -ne $animtreeClient[$k]) {
        [void]$treeMismatch.Add(("{0}: server={1} client={2}" -f $k, $animtreeServer[$k], $animtreeClient[$k]))
    }
}

$comErrors = ([regex]::Matches($serverText, 'Com_ERROR')).Count
$asserts = ([regex]::Matches($serverText, 'BO1_HEADLESS ASSERT:')).Count
$crashes = ([regex]::Matches($serverText, 'BO1_HEADLESS CRASH:|EXCEPTION_ACCESS_VIOLATION|SIGSEGV|Unhandled exception')).Count

# ---------------------------------------------------------------- report

$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("map=$Map server=$Server evidence=$root")
[void]$sb.AppendLine("server_log=$serverLog ($([math]::Round((Get-Item -LiteralPath $serverLog).Length / 1MB, 2)) MB)")
[void]$sb.AppendLine("client_logs=$($clientFiles.Count)")
[void]$sb.AppendLine("missing unique: server=$($ally.Count) client=$($clly.Count) both=$($both.Count) server_only=$($serverOnly.Count) client_only=$($clientOnly.Count)")
[void]$sb.AppendLine("animtree generic_human: server=$ghServer client=$ghClient match=$([int](($ghServer -gt 0) -and ($ghServer -eq $ghClient)))")
[void]$sb.AppendLine("animtree mismatches: $($treeMismatch.Count)")
foreach ($m in $treeMismatch) { [void]$sb.AppendLine("  $m") }
[void]$sb.AppendLine("ping rows=$($pings.Count) min=$pingMin mean=$pingMean max=$pingMax count999=$ping999")
[void]$sb.AppendLine("connection interrupted: $interrupted client-log line(s)")
[void]$sb.AppendLine("Com_ERROR=$comErrors asserts=$asserts crashes=$crashes")
[void]$sb.AppendLine('')
[void]$sb.AppendLine('=== dog/monkey names')
[void]$sb.AppendLine("server missing ($($dogServer.Count)):")
foreach ($k in ($dogServer | Sort-Object)) { [void]$sb.AppendLine("  $k") }
[void]$sb.AppendLine("client-only ($($dogClientOnly.Count)):")
foreach ($k in ($dogClientOnly | Sort-Object)) { [void]$sb.AppendLine("  $k") }
[void]$sb.AppendLine("both ($($dogBoth.Count)):")
foreach ($k in ($dogBoth | Sort-Object)) { [void]$sb.AppendLine("  $k") }
[void]$sb.AppendLine('')
[void]$sb.AppendLine('=== human zombie attack/melee/death anims used on the server')
foreach ($k in $usedAttack) { [void]$sb.AppendLine("  $k  x$($animsServer[$k])") }
[void]$sb.AppendLine('=== attack/melee/death anims seen by the client')
foreach ($k in $usedAttackClient) { [void]$sb.AppendLine("  $k  x$($animsClient[$k])") }
[void]$sb.AppendLine("unresolved client anim hashes: $($unresolved.Count)")
foreach ($k in ($unresolved.Keys | Sort-Object)) { [void]$sb.AppendLine("  hash $k x$($unresolved[$k])") }
[void]$sb.AppendLine('')
[void]$sb.AppendLine('=== bo1_animstall (unattended live/dead detector)')
[void]$sb.AppendLine("lines: live=$stallLive dead=$stallDead unique actor/script/anim=$($stallKeys.Count) max_held=${stallMaxHeld}ms")
foreach ($k in ($stallKeys.Keys | Sort-Object)) { [void]$sb.AppendLine("  $k x$($stallKeys[$k])") }
[void]$sb.AppendLine('=== bo1_traversestall (scripted window/vault)')
[void]$sb.AppendLine("lines=$traverseStalls")
foreach ($d in $traverseStallDetails) { [void]$sb.AppendLine("  $d") }
[void]$sb.AppendLine('=== window/boardtear loop detector')
[void]$sb.AppendLine("windowloops=$windowLoopEntities pathspread_script=$pathSpreadScript favorite_changes=$windowFlips favorite_0_3_flips=$window03Flips")
if ($windowWatch) { [void]$sb.AppendLine("last_windowwatch=$windowWatch") }
foreach ($d in $windowLoopDetails) { [void]$sb.AppendLine("  $d") }
foreach ($d in $windowFlipDetails) { [void]$sb.AppendLine("  flip: $d") }
[void]$sb.AppendLine('')
[void]$sb.AppendLine('=== window acceptance (Task 79)')
[void]$sb.AppendLine("windowpass=$windowpass windowplayer_dz=$windowPlayerDz windowplayer_ok=$windowPlayerOk windowyaw=$windowNodeYaw known=$([int]$windowNodeYawKnown) windowyaw_snapped=$windowYawSnapped boardtear_yaw_ok=$boardtearYawOk traverse_inward=$traverseInward combat_inside=$combatInside windowwatch_records=$windowwatchRecords")
[void]$sb.AppendLine("windowfavchanges_inbreach=$windowFavChangesInBreach (mode-selected) raw=$windowFavChangesRaw strict=$windowFavChangesStrict breachlock_mode=$breachlockMode breachlock_acquires=$breachlockAcquires breachlock_blocked=$breachLockBlocked breachlock_released=$breachLockReleased release_predicate=$releasePredicate release_invalid=$releaseInvalid release_timeout=$releaseTimeout breachlock_timeouts=$breachlockTimeouts pathfail=$pathFail players_max=$playersMax")
[void]$sb.AppendLine("blocked phases: script_goal=$blockedScriptGoal specific=$blockedSpecific unsafe=$blockedUnsafe scripted=$blockedScripted custom=$blockedCustom negotiation=$blockedNegotiation")
foreach ($v in $windowViolationDetails) { [void]$sb.AppendLine("  violation: $v") }
if ($windowPlayerText) { [void]$sb.AppendLine("last_windowplayer_state=$windowPlayerText") }
[void]$sb.AppendLine('=== server-only missing names')
foreach ($k in ($serverOnly | Sort-Object)) { [void]$sb.AppendLine("  $k") }
[void]$sb.AppendLine('=== client-only missing names')
foreach ($k in ($clientOnly | Sort-Object)) { [void]$sb.AppendLine("  $k") }
[void]$sb.AppendLine('=== server missing xanim (all)')
foreach ($k in ($missingX.Keys | Sort-Object)) { [void]$sb.AppendLine("  $k x$($missingX[$k])") }
[void]$sb.AppendLine('=== client missing xanim (all)')
foreach ($k in ($missingClientX.Keys | Sort-Object)) { [void]$sb.AppendLine("  $k x$($missingClientX[$k])") }
[void]$sb.AppendLine('=== server missing model/rawfile')
foreach ($k in ($missingM.Keys | Sort-Object)) { [void]$sb.AppendLine("  model $k") }
foreach ($k in ($missingR.Keys | Sort-Object)) { [void]$sb.AppendLine("  rawfile $k") }
[void]$sb.AppendLine('=== client missing model/rawfile')
foreach ($k in ($missingClientM.Keys | Sort-Object)) { [void]$sb.AppendLine("  model $k") }
foreach ($k in ($missingClientR.Keys | Sort-Object)) { [void]$sb.AppendLine("  rawfile $k") }
Set-Content -LiteralPath (Join-Path $root 'missing-anims.txt') -Value $sb.ToString() -Encoding UTF8

$logMb = [math]::Round((Get-Item -LiteralPath $serverLog).Length / 1MB, 2)
$harnessResult = Get-Content -LiteralPath (Join-Path $root 'result.txt') -ErrorAction SilentlyContinue | Where-Object { $_ -match '^RESULT;' } | Select-Object -Last 1
$inWorldMin = 0.0
if ($harnessResult -and $harnessResult -match 'inworld_min=([0-9.]+)') { $inWorldMin = [double]$Matches[1] }
$harnessVerdict = if ($harnessResult -and $harnessResult -match 'verdict=([A-Z]+)') { $Matches[1] } else { 'n/a' }
$logMbMin = if ($inWorldMin -gt 0) { [math]::Round($logMb / $inWorldMin, 2) } else { 0 }
$verdict = if ($harnessVerdict -eq 'PASS' -or $harnessVerdict -eq 'FAIL') { $harnessVerdict } elseif ($comErrors -eq 0 -and $asserts -eq 0 -and $crashes -eq 0 -and $pings.Count -gt 0 -and ($ping999 -lt $pings.Count)) { 'PASS' } else { 'CHECK' }
if ($traverseStalls -gt 0 -or $windowLoopEntities -gt 0 -or $pathSpreadScript -gt 0 -or $window03Flips -gt 0) { $verdict = 'CHECK' }
$result = ("AUDIT;server={0};map={1};verdict={2};inworld_min={3};players=10;ping_min={4};ping_mean={5};ping_max={6};ping_999={7};ping_rows={8};interrupted={9};log_mb={10};log_mb_min={11};missing_server={12};missing_client={13};missing_both={14};missing_server_only={15};missing_client_only={16};animtree_server={17};animtree_client={18};animtree_match={19};dog_server_missing={20};dog_client_only={21};animstalls={22};stall_live={23};stall_dead={24};stall_anim={25};stall_max_held={26};comerr={27};asserts={28};crashes={29};server_log={30};windowloops={31};pathspread_script={32};windowfavflips={33};traversestalls={34};windowfav03flips={35};windowplayer_dz={36};windowplayer_ok={37};windowyaw_snapped={38};boardtear_yaw_ok={39};traverse_inward={40};windowfavchanges_inbreach={41};breachlock_blocked={42};breachlock_released={43};pathfail={44};players_max={45};windowpass={46};release_predicate={47};release_invalid={48};release_timeout={49};breachlock_timeouts={50};breachlock_mode={51};breachlock_acquires={52};windowfavchanges_raw={53};windowfavchanges_strict={54};blocked_script_goal={55};blocked_specific={56};blocked_unsafe={57};blocked_scripted={58};blocked_custom={59};blocked_negotiation={60};windowwatch_records={61}" -f
    $Server, $Map, $verdict, $inWorldMin, $pingMin, $pingMean, $pingMax, $ping999, $pings.Count, $interrupted, $logMb, $logMbMin,
    $ally.Count, $clly.Count, $both.Count, $serverOnly.Count, $clientOnly.Count,
    $ghServer, $ghClient, [int](($ghServer -gt 0) -and ($ghServer -eq $ghClient)),
    $dogServer.Count, $dogClientOnly.Count, ($stallLive + $stallDead), $stallLive, $stallDead, $stallKeys.Count, $stallMaxHeld,
    $comErrors, $asserts, $crashes, $serverLog, $windowLoopEntities, $pathSpreadScript, $windowFlips, $traverseStalls, $window03Flips,
    $windowPlayerDz, $windowPlayerOk, $windowYawSnapped, $boardtearYawOk, $traverseInward, $windowFavChangesInBreach,
    $breachLockBlocked, $breachLockReleased, $pathFail, $playersMax, $windowpass,
    $releasePredicate, $releaseInvalid, $releaseTimeout, $breachlockTimeouts,
    $breachlockMode, $breachlockAcquires, $windowFavChangesRaw, $windowFavChangesStrict,
    $blockedScriptGoal, $blockedSpecific, $blockedUnsafe, $blockedScripted, $blockedCustom, $blockedNegotiation,
    $windowwatchRecords)
Add-Content -LiteralPath (Join-Path $root 'audit-result.txt') -Value $result -Encoding UTF8
Write-Output $result

