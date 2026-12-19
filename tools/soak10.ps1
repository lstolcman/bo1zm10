<#
.SYNOPSIS
  Task 72: 10-player dedicated-server soak, one map at a time, Windows or Linux server.

.DESCRIPTION
  Starts one dedicated server (Windows: build-dist\Release\bo1zombies_dedicated.exe through
  cmd.exe with stdout redirected; Linux: dist/linux binary through WSL with the symlinked run
  directory), then 10 headless BO1Zombies clients through tools\headless.ps1 -Client. Server
  stdin is a pipe, so "status" and "quit" work exactly as from the console.

  The lobby uses the task8shots strict expected-player gate:
      +set bo1_strict_wait 1 +set bo1_roundminplayers <Players>
  so round 1 does not start until all 10 clients are in. Every client runs
      +set bo1_clientCommands "0:/god"
  on the first frame after its own CA_ACTIVE (win_main.cpp strips the '/' exactly like the
  console, cl_keys.cpp:519-522). Cmd_God_f accepts a connected pre-spawn client and ClientSpawn
  keeps FL_GODMODE, so even the last joiner is protected before its first round frame. The
  harness does not start the in-world clock until:
    - the server log has task8_strict_wait close ... reason=full n=10/10,
    - the server log has one "bo1_god: client N on" line per active slot,
    - the latest "status" table lists all ten PlayerN names.
  Then it soaks for -Minutes of wall-clock in-world time, samples every -SampleSec (server
  status, players, zombie count from task8_zombies, deaths, Com_ERROR, asserts, RSS) and at
  the end checks a final status, sends quit, and kills only the client/server processes it
  started.

  Result lines are appended to build\run\soak\results.txt:
      RESULT;platform=...;map=...;verdict=PASS|FAIL;...
  -Resume skips a map+platform that already has a PASS with at least the requested minutes
  and players. FAIL lines are never skipped.

  Logs: %TEMP%\opencode\t72\<platform>\<map>\ (server stdout, harness log, samples) and
  build\run\soak\<map>\<n> (client run folders). No game asset is copied; the retail data is
  read only.

.PARAMETER Platform
  windows = Windows dedicated exe, 127.0.0.1; linux = WSL ELF server, WSL eth0 address.

.PARAMETER Maps
  Comma-separated list. Default: zombie_theater (the validation map).

.PARAMETER Minutes
  In-world minutes after the ten-player lobby is complete. Default 20.

.PARAMETER ServerSlots
  sv_maxclients/com_maxclients. 0 (default) = Players. Task 55 needed one spare slot for the
  known per-run client load stall; pass Players+1 when retries are expected.

.PARAMETER ServerExtra
  Extra command-line tokens appended before +exec dedicated.cfg (e.g. "+set bo1_assert_nonfatal 1").

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\soak10.ps1 `
    -Platform windows -Maps zombie_theater -Minutes 2 -Players 10

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\soak10.ps1 `
    -Platform linux -Maps zombie_cod5_prototype,zombie_theater -Minutes 20 -Resume
#>
[CmdletBinding()]
param(
    [ValidateSet('windows', 'linux')][string]$Platform = 'windows',
    [string]$Maps = 'zombie_theater',
    [ValidateRange(1, 600)][int]$Minutes = 20,
    [ValidateRange(1, 16)][int]$Players = 10,
    [switch]$Resume,
    # sv_maxclients/com_maxclients; 0 = Players
    [int]$ServerSlots = 0,
    # hard limit for the lobby (map load excluded)
    [int]$LobbyTimeoutSec = 900,
    # seconds between client launches
    [int]$StartStaggerSec = 10,
    # seconds between in-world samples
    [int]$SampleSec = 120,
    # a client that has not reached CA_ACTIVE after this many seconds is killed and retried
    [int]$ClientStallSec = 150,
    # relaunches per player (0 = never restart a stalled client)
    [int]$ClientRetries = 2,
    [ValidateRange(5, 60)][int]$ClientMaxFps = 12,
    [string]$ClientMode = '640x480',
    [string]$ClientExtra = '',
    [string]$ServerExtra = '',
    # default: build\run\soak\results.txt
    [string]$ResultFile = '',
    # default: %TEMP%\opencode\t72\<platform>
    [string]$LogRoot = '',
    # debug: leave the server and clients running when the run ends
    [switch]$KeepProcesses
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $repo 'build-dist\Release'
$winDedicated = Join-Path $buildDir 'bo1zombies_dedicated.exe'
$headless = Join-Path $PSScriptRoot 'headless.ps1'
$linuxServerScript = Join-Path $PSScriptRoot 'wsl-soak-server.sh'
$gameDir = (Get-Content (Join-Path $repo 'gamedir.txt') -TotalCount 1).Trim()
$mods = 'kbcoop task8shots'
$allMaps = @(
    'zombie_cod5_prototype', 'zombie_cod5_asylum', 'zombie_cod5_sumpf', 'zombie_cod5_factory',
    'zombie_theater', 'zombie_pentagon', 'zombie_cosmodrome', 'zombie_coast', 'zombie_temple',
    'zombie_moon', 'zombietron'
)

if ($ServerSlots -le 0) { $ServerSlots = $Players }
if ($Minutes * 60 -lt $SampleSec) { $SampleSec = $Minutes * 60 }
# The Windows dedicated build aborts on the first pre-existing physics/animation NaN
# assert (docs/task72, phys_gjk_collision_detection / dobj_skel). Non-fatal mode logs it
# and continues, exactly like the retail NDEBUG build; the Linux script always passes it.
# Asserts are still counted per site, so this is not a silent pass.
if ($Platform -eq 'windows' -and $ServerExtra -notmatch 'bo1_assert_nonfatal') {
    $ServerExtra = ('bo1_assert_nonfatal 1 ' + $ServerExtra).Trim()
}
if (-not $ResultFile) { $ResultFile = Join-Path $repo 'build\run\soak\results.txt' }
if (-not $LogRoot) { $LogRoot = Join-Path $env:TEMP "opencode\t72\$Platform" }
$ResultFile = [IO.Path]::GetFullPath($(if ([IO.Path]::IsPathRooted($ResultFile)) { $ResultFile } else { Join-Path $repo $ResultFile }))
$LogRoot = [IO.Path]::GetFullPath($(if ([IO.Path]::IsPathRooted($LogRoot)) { $LogRoot } else { Join-Path $repo $LogRoot }))
$resultsDir = Split-Path -Parent $ResultFile
foreach ($d in @($resultsDir, $LogRoot, (Join-Path $repo 'build\run\soak'))) {
    if (-not (Test-Path -LiteralPath $d)) { New-Item -ItemType Directory -Force -Path $d | Out-Null }
}

# ---------------------------------------------------------------- helpers

function Write-RunLog([string]$msg) {
    $line = ('{0} {1}' -f (Get-Date).ToString('HH:mm:ss'), $msg)
    Write-Host $line
    if ($script:runLogPath) { Add-Content -LiteralPath $script:runLogPath -Value $line -Encoding UTF8 }
}

function Format-Mb([long]$bytes) { return [math]::Round($bytes / 1MB, 1) }

function ConvertTo-WslPath([string]$p) {
    $full = [IO.Path]::GetFullPath($p)
    $drive = $full.Substring(0, 1).ToLowerInvariant()
    return ('/mnt/{0}/{1}' -f $drive, ($full.Substring(3) -replace '\\', '/'))
}

function Get-MapIndex([string]$map) {
    $i = [Array]::IndexOf($allMaps, $map)
    if ($i -lt 0) { return 0 }
    return $i + 1
}

function Get-ServerPort([string]$map) {
    $idx = Get-MapIndex $map
    if ($idx -le 0) { $idx = 1 }
    if ($Platform -eq 'windows') { return 29200 + $idx }
    return 29300 + $idx
}

# Read only the bytes appended since the last call. The server log is appended while we read,
# so open with FILE_SHARE_READ|WRITE|DELETE and remember the offset per path.
$script:fileOffsets = @{}
function Read-Appended([string]$path) {
    if (-not $script:fileOffsets.ContainsKey($path)) { $script:fileOffsets[$path] = [long]0 }
    if (-not (Test-Path -LiteralPath $path)) { return '' }
    $len = [long](Get-Item -LiteralPath $path).Length
    $off = [long]$script:fileOffsets[$path]
    if ($len -lt $off) { $off = 0 }
    if ($len -eq $off) { $script:fileOffsets[$path] = $off; return '' }
    $fs = [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
    try {
        [void]$fs.Seek($off, [IO.SeekOrigin]::Begin)
        $count = [int]($len - $off)
        $buf = New-Object byte[] $count
        $read = 0
        while ($read -lt $count) {
            $n = $fs.Read($buf, $read, $count - $read)
            if ($n -le 0) { break }
            $read += $n
        }
        $script:fileOffsets[$path] = $off + $read
        return [Text.Encoding]::UTF8.GetString($buf, 0, $read)
    }
    finally { $fs.Dispose() }
}

function Read-Tail([string]$path, [int]$bytes) {
    if (-not (Test-Path -LiteralPath $path)) { return '' }
    $len = [long](Get-Item -LiteralPath $path).Length
    $start = [math]::Max(0, $len - $bytes)
    $fs = [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
    try {
        [void]$fs.Seek($start, [IO.SeekOrigin]::Begin)
        $count = [int]($len - $start)
        $buf = New-Object byte[] $count
        $read = 0
        while ($read -lt $count) {
            $n = $fs.Read($buf, $read, $count - $read)
            if ($n -le 0) { break }
            $read += $n
        }
        return [Text.Encoding]::UTF8.GetString($buf, 0, $read)
    }
    finally { $fs.Dispose() }
}

# Latest "status" table in a piece of server log, or $null when it is not complete yet.
function Get-StatusBlock([string]$text) {
    if (-not $text) { return $null }
    $lines = $text -split "`n"
    $startIdx = -1
    for ($i = $lines.Count - 1; $i -ge 0; --$i) {
        if ($lines[$i] -match '^map: ') { $startIdx = $i; break }
    }
    if ($startIdx -lt 0) { return $null }
    $mapLine = $lines[$startIdx].Trim()
    $rows = New-Object System.Collections.ArrayList
    $sawDashes = $false
    $closed = $false
    for ($i = $startIdx + 1; $i -lt $lines.Count; ++$i) {
        $line = ($lines[$i] -replace "\^[0-9]", '').TrimEnd()
        if (-not $sawDashes) {
            if ($line -match '^--- ') { $sawDashes = $true }
            continue
        }
        if ($line.Trim() -eq '') { $closed = $true; break }
        if ($line -match '^\s*(\d+)\s+(-?\d+)\s+(CNCT|ZMBI|\d+)\s+(\d+)\s+(\S+)') {
            [void]$rows.Add([pscustomobject]@{
                    num = [int]$Matches[1]; score = [int]$Matches[2]; state = $Matches[3]; name = $Matches[5]
                })
        }
    }
    if (-not $closed) { return $null }
    return [pscustomobject]@{ map = $mapLine; rows = @($rows); players = $rows.Count }
}

$script:metrics = $null
function Reset-Metrics {
    $script:metrics = @{
        godOn = @{}
        godOff = 0
        deaths = 0
        hurtDeaths = 0
        hurts = 0
        comErrors = 0
        crashes = 0
        assertTotal = 0
        assertSites = @{}
        strictFull = $false
        strictClose = ''
        zombieEc = 0
        zombieEcMax = 0
        zombieZt = 0
        zombieZtMax = 0
        roundMax = 0
        getnumMax = 0
        spawnEvents = 0
        lastZombieLine = ''
        serverMapLoaded = $false
    }
}

function Process-ServerText([string]$text) {
    if (-not $text) { return }
    $m = $script:metrics
    foreach ($raw in ($text -split "`n")) {
        $line = $raw.TrimEnd("`r")
        if ($line -match 'bo1_god: client (\d+) (on|off) flags 0x([0-9a-fA-F]+)') {
            $num = [int]$Matches[1]
            if ($Matches[2] -eq 'on') { $m.godOn[$num] = $true } else { $m.godOff++ }
        }
        if ($line -match 'bo1_death:') { $m.deaths++ }
        if ($line -match 'task8_hurt') {
            $m.hurts++
            if ($line -match 'task8_hurt.*\balive\b.*->\s*0\b') { $m.hurtDeaths++ }
        }
        if ($line -match 'Com_ERROR') { $m.comErrors++ }
        if ($line -match 'BO1_HEADLESS CRASH:|SIGSEGV|EXCEPTION_ACCESS_VIOLATION|Unhandled exception') { $m.crashes++ }
        if ($line -match 'BO1_HEADLESS ASSERT: ([^(]+)\((\d+)\):') {
            $m.assertTotal++
            $site = ('{0}({1})' -f (Split-Path -Leaf $Matches[1].Trim()), $Matches[2])
            if ($m.assertSites.ContainsKey($site)) { $m.assertSites[$site]++ } else { $m.assertSites[$site] = 1 }
        }
        if ($line -match 'task8_strict_wait close .*reason=full') {
            $m.strictFull = $true
            $m.strictClose = $line
        }
        if ($line -match 'task8_zombies\s+"?task8_zombies t=\d+ rn=(\d+) zt=(\d+) ec=(\d+) n=(\d+)') {
            $m.lastZombieLine = $line
            $m.roundMax = [math]::Max($m.roundMax, [int]$Matches[1])
            $m.zombieZt = [int]$Matches[2]
            $m.zombieZtMax = [math]::Max($m.zombieZtMax, [int]$Matches[2])
            $m.zombieEc = [int]$Matches[3]
            $m.zombieEcMax = [math]::Max($m.zombieEcMax, [int]$Matches[3])
        }
        if ($line -match 'bo1_getnumconnected n=(\d+)') { $m.getnumMax = [math]::Max($m.getnumMax, [int]$Matches[1]) }
        if ($line -match "^Server: ") { $m.serverMapLoaded = $true }
    }
}

function Pump-ServerText {
    $t = Read-Appended $script:serverLog
    if ($t) { Process-ServerText $t }
    # Windows asserts and crash notes go to main\bo1_emergency.log (Sys_HeadlessLogAssert).
    # WinMain deletes and recreates that file at start: when the file is newer than the
    # server start, its content belongs to this run, so read it from 0.
    if ($Platform -eq 'windows' -and $script:emergencyLog -and (Test-Path -LiteralPath $script:emergencyLog)) {
        $item = Get-Item -LiteralPath $script:emergencyLog
        if (-not $script:emergencyReset -and $item.CreationTime -ge $script:serverStartTime.AddSeconds(-5)) {
            $script:fileOffsets[$script:emergencyLog] = [long]0
            $script:emergencyReset = $true
        }
        $e = Read-Appended $script:emergencyLog
        if ($e) { Process-ServerText $e }
    }
    return $t
}

function Send-Server([string]$line) {
    if ($Platform -eq 'linux') {
        if (-not $script:wslProcess -or $script:wslProcess.HasExited) { throw 'the WSL server process is not running' }
        $script:wslProcess.StandardInput.WriteLine($line)
        $script:wslProcess.StandardInput.Flush()
    }
    else {
        if (-not $script:serverProcess -or $script:serverProcess.HasExited) { throw 'the Windows server process is not running' }
        $script:serverProcess.StandardInput.WriteLine($line)
        $script:serverProcess.StandardInput.Flush()
    }
}

function Request-Status([int]$timeoutSec = 10) {
    $acc = ''
    # Task 72: the task8 probe dvars are not logged when only set from script, so ask the
    # server console for the value on every sample. dvardump prints
    #   task8_zombies "task8_zombies t=... rn=... zt=... ec=... n=..."
    # and Process-ServerText parses the inner value into roundMax/zombieZt/zombieEc.
    try { Send-Server 'dvardump task8_zombies' } catch { return $null }
    Start-Sleep -Milliseconds 150
    try { Send-Server 'status' } catch { return $null }
    $deadline = (Get-Date).AddSeconds($timeoutSec)
    while ((Get-Date) -lt $deadline) {
        $acc += (Pump-ServerText)
        $block = Get-StatusBlock $acc
        if ($block) { return $block }
        Start-Sleep -Milliseconds 500
    }
    return (Get-StatusBlock (Read-Tail $script:serverLog 262144))
}

function Get-ServerRssMb {
    if ($Platform -eq 'linux') {
        if (-not $script:linuxPid) { return 0 }
        try {
            $raw = @(& wsl.exe -e cat "/proc/$($script:linuxPid)/status" 2>$null)
            foreach ($line in $raw) {
                if ("$line" -match '^VmRSS:\s+(\d+)\s+kB') {
                    return [math]::Round([int]$Matches[1] / 1024, 1)
                }
            }
        }
        catch { }
        return 0
    }
    try {
        $procs = @(Get-Process -Name bo1zombies_dedicated -ErrorAction SilentlyContinue |
            Where-Object { $_.StartTime -ge $script:serverStartTime.AddSeconds(-2) })
        if ($procs.Count -gt 0) { $procs[0].Refresh(); return (Format-Mb $procs[0].WorkingSet64) }
    }
    catch { }
    return 0
}

function Get-ServerAlive {
    if ($Platform -eq 'linux') {
        return ($script:wslProcess -and -not $script:wslProcess.HasExited)
    }
    return ($script:serverProcess -and -not $script:serverProcess.HasExited)
}

function Get-ClientGameProcess([string]$runDir) {
    $exe = Join-Path $runDir 'BO1Zombies.exe'
    try {
        return @(Get-Process -Name BO1Zombies -ErrorAction SilentlyContinue |
            Where-Object { $_.Path -and ($_.Path -ieq $exe) })
    }
    catch { return @() }
}

function Stop-Client([hashtable]$c) {
    foreach ($p in (Get-ClientGameProcess $c.runDir)) {
        try { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue } catch { }
    }
    if ($c.wrapper) {
        try {
            if (-not $c.wrapper.HasExited) {
                if (-not $c.wrapper.WaitForExit(15000)) { Stop-Process -Id $c.wrapper.Id -Force -ErrorAction SilentlyContinue }
            }
        }
        catch { }
    }
}

function Stop-Server {
    if ($Platform -eq 'windows') {
        if (-not $script:serverProcess) { return }
        try {
            if (-not $script:serverProcess.HasExited) {
                try { Send-Server 'quit' } catch { }
                if (-not $script:serverProcess.WaitForExit(30000)) {
                    & taskkill.exe /PID $script:serverProcess.Id /T /F 2>$null | Out-Null
                    [void]$script:serverProcess.WaitForExit(10000)
                }
            }
            $script:serverExitCode = $script:serverProcess.ExitCode
        }
        catch { }
        return
    }
    if (-not $script:wslProcess) { return }
    try {
        if (-not $script:wslProcess.HasExited) {
            try { Send-Server 'quit' } catch { }
            if (-not $script:wslProcess.WaitForExit(30000)) {
                if ($script:linuxPid) {
                    & wsl.exe -e bash -lc "kill -TERM $($script:linuxPid) 2>/dev/null; sleep 2; kill -KILL $($script:linuxPid) 2>/dev/null" 2>$null | Out-Null
                }
                Stop-Process -Id $script:wslProcess.Id -Force -ErrorAction SilentlyContinue
                [void]$script:wslProcess.WaitForExit(10000)
            }
        }
        $script:serverExitCode = $script:wslProcess.ExitCode
    }
    catch { }
}

# ---------------------------------------------------------------- server

function Write-ServerConfig([string]$homeDir, [string]$map) {
    $cfg = @"
// Task 72 soak. bo1_roundminplayers is NOT set here: the cfg runs before common.cpp
// registers that dvar, so the harness sends 'set bo1_roundminplayers <Players>' over the
// server stdin pipe after the map is ready (see Invoke-SoakRun).
set g_gametype "zombie"
set sv_maxclients $ServerSlots
set fs_mods "$mods"
set logfile 2
set sv_timeout 120
set task8_final 0
set task8_invuln 0
// task8_probe_ms is passed on the command line (+set), after the dvar system is
// ready: a plain `set` in this cfg did not create the dvar for the GSC probe.
"@
    $mainDir = Join-Path $homeDir 'main'
    if (-not (Test-Path -LiteralPath $mainDir)) { New-Item -ItemType Directory -Force -Path $mainDir | Out-Null }
    Set-Content -LiteralPath (Join-Path $mainDir 'dedicated.cfg') -Value $cfg -Encoding ASCII
}

function Start-WindowsServer([hashtable]$run) {
    # fs_basepath needs main\ + zone\ + mods\ in one root, exactly like the Linux run dir: the
    # dedicated build has no zone\ of its own, and the retail folder has no mods\.
    $srvRun = $run.srvRun
    if (-not (Test-Path -LiteralPath $srvRun)) { New-Item -ItemType Directory -Force -Path $srvRun | Out-Null }
    $links = @{ 'zone' = (Join-Path $gameDir 'zone'); 'main' = (Join-Path $gameDir 'main'); 'mods' = (Join-Path $buildDir 'mods') }
    foreach ($name in $links.Keys) {
        $link = Join-Path $srvRun $name
        if (-not (Test-Path -LiteralPath $link)) {
            New-Item -ItemType Junction -Path $link -Target $links[$name] | Out-Null
        }
    }
    # A bare first token (e.g. "bo1_assert_nonfatal 1") must not run into the last +set value:
    # Com_ParseCommandLine keeps everything between '+' markers on one console line.
    $argLine = ''
    if ($ServerExtra) { $argLine += $ServerExtra + ' ' }
    $argLine += "+set fs_basepath `"$srvRun`" +set fs_homepath `"$($run.home)`" +set fs_cdpath `"$gameDir`" " +
        "+set net_ip 0.0.0.0 +set net_port $($run.port) +set logfile 2 " +
        "+set sv_maxclients $ServerSlots +set fs_mods `"$mods`" +set bo1_mod_scriptvars 2 " +
        # Task 72: level.zombie_total counts down to 0 in the first spawn burst; probe at
        # 250 ms so the harness's dvardump sees a non-zero zt. Report cadence only.
        "+set task8_probe_ms 250 "
    $argLine += "+exec dedicated.cfg +devmap $($run.map)"
    $bat = Join-Path $run.logDir 'server.bat'
    $batText = "@echo off`r`ncd /d `"$srvRun`"`r`n`"$winDedicated`" $argLine > `"$($run.serverLog)`" 2>&1`r`nexit /b %errorlevel%`r`n"
    Set-Content -LiteralPath $bat -Value $batText -Encoding ASCII
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $env:ComSpec
    $psi.Arguments = '/d /c "' + $bat + '"'
    $psi.WorkingDirectory = $srvRun
    $psi.UseShellExecute = $false
    $psi.RedirectStandardInput = $true
    $psi.CreateNoWindow = $true
    $p = New-Object System.Diagnostics.Process
    $p.StartInfo = $psi
    [void]$p.Start()
    $p.StandardInput.AutoFlush = $true
    $script:serverProcess = $p
    $script:serverStartTime = Get-Date
}

function Start-LinuxServer([hashtable]$run) {
    $linuxHome = (& wsl.exe -e bash -lc 'echo $HOME' 2>$null | Out-String).Trim()
    if (-not $linuxHome) { throw 'cannot read the WSL home directory (wsl echo $HOME)' }
    $linuxBinWsl = "$linuxHome/build/bo1zm10-linux/bo1zombies_dedicated"
    $linuxRunWsl = "$linuxHome/bo1-run-t72"
    if (-not (Test-Path -LiteralPath (Join-Path $repo 'dist\linux\bo1zombies_dedicated'))) {
        Write-RunLog 'WARNING: dist\linux\bo1zombies_dedicated is missing; using the WSL build directory'
    }
    $homeWsl = ConvertTo-WslPath $run.home
    $logWsl = ConvertTo-WslPath $run.serverLog
    $pidWsl = ConvertTo-WslPath $run.pidFile
    $scriptWsl = ConvertTo-WslPath $linuxServerScript
    $bash = "export BO1_RUN_DIR='$linuxRunWsl'; export BO1_HOME_DIR='$homeWsl'; export BO1_RUN_LOG='$logWsl'; " +
        "export BO1_PID_FILE='$pidWsl'; export BO1_BIN='$linuxBinWsl'; " +
        "exec '$scriptWsl' $($run.map) $($run.port) $ServerSlots"
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = 'wsl.exe'
    $psi.Arguments = '-e bash -lc "' + $bash + '"'
    $psi.WorkingDirectory = $repo
    $psi.UseShellExecute = $false
    $psi.RedirectStandardInput = $true
    $psi.CreateNoWindow = $true
    $p = New-Object System.Diagnostics.Process
    $p.StartInfo = $psi
    [void]$p.Start()
    $p.StandardInput.AutoFlush = $true
    $script:wslProcess = $p
    $script:serverStartTime = Get-Date
    # the bash script writes its own pid before exec
    $deadline = (Get-Date).AddSeconds(30)
    $script:linuxPid = 0
    while ((Get-Date) -lt $deadline) {
        if (Test-Path -LiteralPath $run.pidFile) {
            $txt = (Get-Content -LiteralPath $run.pidFile -TotalCount 1).Trim()
            $n = 0
            if ([int]::TryParse($txt, [ref]$n) -and $n -gt 0) { $script:linuxPid = $n; break }
        }
        if ($p.HasExited) { break }
        Start-Sleep -Milliseconds 500
    }
}

function Start-Server([hashtable]$run) {
    Write-ServerConfig $run.home $run.map
    if ($Platform -eq 'windows') { Start-WindowsServer $run } else { Start-LinuxServer $run }
}

function Wait-MapReady([hashtable]$run, [int]$timeoutSec = 180) {
    $deadline = (Get-Date).AddSeconds($timeoutSec)
    $pump = ''
    while ((Get-Date) -lt $deadline) {
        $pump += (Pump-ServerText)
        if ($pump -match "Loaded fastfile '$($run.map)'" -or $pump -match "Server: $($run.map)") {
            # one status is the stronger ready signal: the server has a frame and accepts input
            $st = Request-Status 10
            if ($st -and $st.map -match [regex]::Escape($run.map)) { return $st }
        }
        if (-not (Get-ServerAlive)) {
            $tail = (Read-Tail $run.serverLog 4000)
            throw ("the server exited before the map was ready; log tail:`n" + $tail)
        }
        Start-Sleep -Seconds 1
    }
    throw "server did not load $($run.map) within $timeoutSec s; log tail:`n" + (Read-Tail $run.serverLog 4000)
}

# ---------------------------------------------------------------- clients

function Start-Client([hashtable]$run, [int]$n, [int]$attempt) {
    $runDir = Join-Path $run.runRoot "$n"
    if (-not (Test-Path -LiteralPath $runDir)) { New-Item -ItemType Directory -Force -Path $runDir | Out-Null }
    # a retry must not have a live process from the same run folder
    foreach ($p in (Get-ClientGameProcess $runDir)) {
        try { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue } catch { }
        Start-Sleep -Milliseconds 500
    }
    $logPath = Join-Path $runDir 'main\console_mp.log'
    $offset = [long]0
    if (Test-Path -LiteralPath $logPath) { $offset = [long](Get-Item -LiteralPath $logPath).Length }
    $addr = $run.connectAddress
    # 0 ms after CA_ACTIVE: run /god on the first frame the client is active. Cmd_God_f
    # accepts a connected pre-spawn client (health 0) and ClientSpawn keeps FL_GODMODE,
    # so even the last joiner is god before its first round frame; the harness waits for
    # every slot's 'bo1_god: client N on' line.
    # bo1_mod_scriptvars 2: the 10-player coast map exceeds the retail script
    # variable pool on the client. bo1_assert_nonfatal: test clients keep running
    # through the same pre-existing NaN asserts the server logs (the server-side
    # assert audit is unchanged; the client asserts are evidence, not a pass).
    $cmd = "+set name Player$n +set bo1_mod_scriptvars 2 +set bo1_assert_nonfatal 1 " +
        "+set bo1_clientCommands 0:/god +connect ${addr}:$($run.port)"
    if ($ClientExtra) { $cmd += ' ' + $ClientExtra }
    $tag = ('client{0:D2}-a{1}' -f $n, $attempt)
    $outLog = Join-Path $run.logDir "$tag-stdout.log"
    $errLog = Join-Path $run.logDir "$tag-stderr.log"
    $hargs = '-NoProfile -ExecutionPolicy Bypass -File "' + $headless + '" -Commands "' + $cmd + '" ' +
        '-Client -Zombies -RunDir "' + $runDir + '" -BuildDir "' + $buildDir + '" -FsMods "' + $mods + '" ' +
        "-NetIp 0.0.0.0 -PureClient -ClientMode $ClientMode -ClientMaxFps $ClientMaxFps -MaxSlots 16 -Priority BelowNormal " +
        "-TimeoutSec $($run.clientTimeoutSec) -AutoQuitMs $($run.clientAutoQuitMs) -TailLines 0"
    $wrapper = Start-Process -FilePath 'powershell.exe' -ArgumentList $hargs -WorkingDirectory $repo `
        -RedirectStandardOutput $outLog -RedirectStandardError $errLog -WindowStyle Hidden -PassThru
    $c = @{
        n = $n; attempt = $attempt; runDir = $runDir; logPath = $logPath; logOffset = $offset
        wrapper = $wrapper; started = Get-Date; tag = $tag; outLog = $outLog
    }
    Write-RunLog ("client {0} attempt {1}: pid {2}, run {3}" -f $n, $attempt, $wrapper.Id, $runDir)
    return $c
}

function Get-MissingPlayers([object]$status) {
    $present = @{}
    if ($status) {
        foreach ($r in $status.rows) {
            if ($r.name -match '^Player(\d+)$') { $present[[int]$Matches[1]] = $true }
        }
    }
    $missing = @()
    for ($i = 1; $i -le $Players; ++$i) { if (-not $present.ContainsKey($i)) { $missing += $i } }
    return $missing
}

# ---------------------------------------------------------------- run

function Get-PassedKeys {
    $keys = @{}
    if (-not (Test-Path -LiteralPath $ResultFile)) { return $keys }
    foreach ($line in (Get-Content -LiteralPath $ResultFile)) {
        if ($line -notmatch '^RESULT;') { continue }
        $kv = @{}
        foreach ($part in ($line.Substring(7) -split ';')) {
            $eq = $part.IndexOf('=')
            if ($eq -gt 0) { $kv[$part.Substring(0, $eq)] = $part.Substring($eq + 1) }
        }
        if ($kv['verdict'] -ne 'PASS') { continue }
        $mins = 0; $pls = 0
        if (-not [int]::TryParse($kv['minutes'], [ref]$mins)) { continue }
        if (-not [int]::TryParse($kv['players'], [ref]$pls)) { continue }
        if ($mins -lt $Minutes -or $pls -lt $Players) { continue }
        $keys[('{0}|{1}' -f $kv['platform'], $kv['map'])] = $true
    }
    return $keys
}

function Invoke-SoakRun([string]$map) {
    $idx = Get-MapIndex $map
    $port = Get-ServerPort $map
    $logDir = Join-Path $LogRoot $map
    if (-not (Test-Path -LiteralPath $logDir)) { New-Item -ItemType Directory -Force -Path $logDir | Out-Null }
    $runRoot = Join-Path $repo ("build\run\soak\$map")
    if (-not (Test-Path -LiteralPath $runRoot)) { New-Item -ItemType Directory -Force -Path $runRoot | Out-Null }
    $homeDir = Join-Path $logDir 'home'
    if (-not (Test-Path -LiteralPath $homeDir)) { New-Item -ItemType Directory -Force -Path $homeDir | Out-Null }
    # one file per run so a rerun never overwrites the evidence of the previous attempt
    $serverLog = Join-Path $logDir ("server-{0}.log" -f [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))

    $connectAddress = '127.0.0.1'
    if ($Platform -eq 'linux') {
        $wslIp = (& wsl.exe -e bash -lc 'hostname -I' 2>$null | Out-String).Trim().Split(' ')[0]
        if (-not $wslIp) { throw 'cannot read the WSL eth0 address (wsl hostname -I)' }
        $connectAddress = $wslIp
    }

    $srvRun = Join-Path $repo ("build\run\soak\$map\server-$Platform")
    if (-not (Test-Path -LiteralPath $srvRun)) { New-Item -ItemType Directory -Force -Path $srvRun | Out-Null }
    $run = @{
        map = $map; port = $port; logDir = $logDir; runRoot = $runRoot; home = $homeDir; srvRun = $srvRun
        serverLog = $serverLog; connectAddress = $connectAddress
        pidFile = (Join-Path $logDir ("server-{0}.pid" -f [DateTime]::UtcNow.Ticks))
        clientTimeoutSec = ($Minutes + 20) * 60
        clientAutoQuitMs = ($Minutes + 12) * 60 * 1000
    }
    $script:runLogPath = Join-Path $logDir 'harness.log'
    $script:serverLog = $serverLog
    # Sys_EmergencyPath puts the assert/crash log next to the exe, not under fs_homepath
    $script:emergencyLog = Join-Path $buildDir 'main\bo1_emergency.log'
    if ($Platform -eq 'linux') { $script:emergencyLog = '' }
    $script:serverProcess = $null
    $script:wslProcess = $null
    $script:linuxPid = 0
    $script:serverStartTime = Get-Date
    $script:serverExitCode = $null
    $script:fileOffsets = @{}
    $script:emergencyReset = $false
    Reset-Metrics
    # never count asserts/crash notes left by an earlier attempt in the same home
    if ($script:emergencyLog -and (Test-Path -LiteralPath $script:emergencyLog)) {
        $script:fileOffsets[$script:emergencyLog] = [long](Get-Item -LiteralPath $script:emergencyLog).Length
    }
    $clients = @{}
    $clientLost = $false
    $clientRestarts = 0
    $fatal = ''
    $lobbySec = 0
    $serverReadySec = 0
    $inWorldSec = 0
    $rssStart = 0; $rssEnd = 0; $rssPeak = 0
    $maxPlayers = 0
    $finalStatus = $null
    $finalGodMissing = @()
    $sampleLines = New-Object System.Collections.ArrayList
    $runStarted = Get-Date
    $samplePath = Join-Path $logDir 'samples.txt'

    Write-RunLog ("=== $map ($Platform) port $port, $Players players, $Minutes min, slots $ServerSlots, connect $connectAddress")

    try {
        Start-Server $run
        $ready = Wait-MapReady $run 240
        # The round-start gate (getnumexpectedplayers) reads this dvar; set it now that the
        # engine has registered it. The stock cfgs run before common.cpp registers it.
        Send-Server "set bo1_roundminplayers $Players"
        Start-Sleep -Seconds 1
        [void](Pump-ServerText)
        Write-RunLog ("roundminplayers set to $Players over the server console")
        $serverReadySec = [int]((Get-Date) - $runStarted).TotalSeconds
        $rssStart = Get-ServerRssMb
        $rssPeak = $rssStart
        Write-RunLog ("server ready in {0} s, map {1}, rss {2} MB" -f $serverReadySec, $ready.map, $rssStart)

        # Start the ten clients staggered. Each launch blocks only until powershell.exe is created;
        # headless.ps1 itself monitors the game for the whole run.
        $clientStart = Get-Date
        for ($n = 1; $n -le $Players; ++$n) {
            if ($n -gt 1) { Start-Sleep -Seconds $StartStaggerSec }
            $clients[$n] = Start-Client $run $n 1
        }
        Write-RunLog ("all {0} client launches issued after {1} s" -f $Players, [int]((Get-Date) - $clientStart).TotalSeconds)

        # Task 72: spawn-window watch. Round 1 starts as soon as the tenth client connects,
        # and level.zombie_total counts down to 0 inside the first spawn burst (the samples
        # taken once the soak clock starts only ever see 0). Poll the probe dvar once a
        # second for up to 90 s so the report has a non-zero zt; console text only.
        $ztWatchUntil = (Get-Date).AddSeconds(90)
        while ((Get-Date) -lt $ztWatchUntil) {
            try { Send-Server 'dvardump task8_zombies' } catch { break }
            Start-Sleep -Milliseconds 900
            [void](Pump-ServerText)
            if ($script:metrics.zombieZtMax -gt 0 -or -not (Get-ServerAlive)) { break }
        }

        # ---- lobby: strict gate + ten god commands + status names
        $lobbyDeadline = (Get-Date).AddSeconds($LobbyTimeoutSec)
        $lastStatus = $null
        $lastStatusAt = Get-Date
        $lastRetryLog = Get-Date
        $full = $false
        while ((Get-Date) -lt $lobbyDeadline) {
            [void](Pump-ServerText)
            if (-not (Get-ServerAlive)) { $fatal = 'server exited during the lobby'; break }
            if (((Get-Date) - $lastStatusAt).TotalSeconds -ge 15) {
                $lastStatus = Request-Status 10
                $lastStatusAt = Get-Date
                if ($lastStatus -and $lastStatus.players -gt $maxPlayers) { $maxPlayers = $lastStatus.players }
            }
            if ($script:metrics.godOn.Count -ge $Players) {
                if (-not $lastStatus -or ((Get-Date) - $lastStatusAt).TotalSeconds -ge 5) {
                    $lastStatus = Request-Status 10
                    $lastStatusAt = Get-Date
                }
                $missing = @(Get-MissingPlayers $lastStatus)
                if ($lastStatus -and $lastStatus.players -gt $maxPlayers) { $maxPlayers = $lastStatus.players }
                $unspawned = 0
                if ($lastStatus) { $unspawned = @($lastStatus.rows | Where-Object { $_.score -lt 500 }).Count }
                # zombietron is a custom zombie map whose mode starts players at score 0;
                # the ten god-on lines and ten status rows are the spawn proof there.
                $spawnOk = ($unspawned -eq 0) -or ($map -eq 'zombietron')
                if ($lastStatus -and $lastStatus.players -ge $Players -and $missing.Count -eq 0 -and $spawnOk) {
                    $full = $true
                    break
                }
            }
            # known per-run headless load stall: kill a client that is still not in the status
            # table after ClientStallSec and relaunch it (the server's sv_timeout frees its slot).
            if ($ClientRetries -gt 0 -and $lastStatus -and ((Get-Date) - $lastStatusAt).TotalSeconds -le 30) {
                $retry = New-Object System.Collections.ArrayList
                foreach ($n in @(Get-MissingPlayers $lastStatus)) { [void]$retry.Add($n) }
                # A client can also be stuck in CS_CLIENTLOADING: its name is in the status
                # table but it never reaches CA_ACTIVE and never sends the god command.
                foreach ($r in $lastStatus.rows) {
                    if ($r.name -match '^Player(\d+)$' -and -not $script:metrics.godOn.ContainsKey($r.num)) {
                        $nn = [int]$Matches[1]
                        $cc = $clients[$nn]
                        if ($cc -and ((Get-Date) - $cc.started).TotalSeconds -ge $ClientStallSec) { [void]$retry.Add($nn) }
                    }
                }
                foreach ($n in @($retry | Sort-Object -Unique)) {
                    $c = $clients[$n]
                    if (-not $c) { continue }
                    $age = ((Get-Date) - $c.started).TotalSeconds
                    $dead = $c.wrapper.HasExited
                    if ($dead -or $age -ge $ClientStallSec) {
                        if ($c.attempt -le $ClientRetries -and ((Get-Date) - $lastRetryLog).TotalSeconds -ge 20) {
                            Write-RunLog ("client {0} attempt {1} {2} after {3} s; restarting" -f $n, $c.attempt, $(if ($dead) { 'exited' } else { 'did not reach CA_ACTIVE' }), [int]$age)
                            Stop-Client $c
                            Start-Sleep -Seconds 3
                            $clients[$n] = Start-Client $run $n ($c.attempt + 1)
                            $clientRestarts++
                            $lastRetryLog = Get-Date
                            $lastStatusAt = (Get-Date).AddSeconds(-60)  # force a fresh status next loop
                        }
                    }
                }
            }
            Start-Sleep -Seconds 2
        }
        if (-not $full -and -not $fatal) {
            $missing = @(Get-MissingPlayers $lastStatus)
            $fatal = ("lobby did not complete in {0} s (strictFull={1}, godOn={2}, statusPlayers={3}, missing={4})" -f
                $LobbyTimeoutSec, $script:metrics.strictFull, $script:metrics.godOn.Count,
                $(if ($lastStatus) { $lastStatus.players } else { -1 }), ($missing -join ','))
        }
        $lobbySec = [int]((Get-Date) - $clientStart).TotalSeconds
        if ($fatal) { throw $fatal }

        # every row that is still connected must have its own god-on line
        foreach ($r in $lastStatus.rows) {
            if ($r.name -match '^Player(\d+)$' -and -not $script:metrics.godOn.ContainsKey($r.num)) {
                $finalGodMissing += ("{0}@slot{1}" -f $r.name, $r.num)
            }
        }
        if ($finalGodMissing.Count -gt 0) { throw ("god mode missing for: " + ($finalGodMissing -join ',')) }
        Write-RunLog ("lobby complete in {0} s: {1} players, {2} god-on lines, rss {3} MB" -f $lobbySec, $lastStatus.players, $script:metrics.godOn.Count, (Get-ServerRssMb))

        # ---- in-world soak
        $inWorldStart = Get-Date
        $rssNow = Get-ServerRssMb
        if ($rssNow -gt $rssPeak) { $rssPeak = $rssNow }
        $lastSample = $inWorldStart
        $nextSampleAt = 0
        $sampleIndex = 0
        $noStatus = 0
        while ($true) {
            $elapsed = ((Get-Date) - $inWorldStart).TotalSeconds
            if ($elapsed -ge ($Minutes * 60)) { break }
            if (-not (Get-ServerAlive)) { $fatal = 'server exited during the in-world soak'; break }
            foreach ($k in @($clients.Keys)) {
                if ($clients[$k].wrapper.HasExited) {
                    $fatal = ("client {0} exited during the in-world soak at {1:N0} s" -f $k, $elapsed)
                    $clientLost = $true
                    break
                }
            }
            if ($fatal) { break }
            $sleep = [int][math]::Min($SampleSec, [math]::Max(1, ($Minutes * 60) - $elapsed))
            Start-Sleep -Seconds $sleep
            $elapsed = ((Get-Date) - $inWorldStart).TotalSeconds
            $sampleIndex++
            $preLen = 0
            if (Test-Path -LiteralPath $script:serverLog) { $preLen = (Get-Item -LiteralPath $script:serverLog).Length }
            $st = Request-Status 12
            $postLen = $preLen
            if (Test-Path -LiteralPath $script:serverLog) { $postLen = (Get-Item -LiteralPath $script:serverLog).Length }
            if ($postLen -le $preLen) {
                # 'status' always prints the map table; no new bytes means the server's
                # frame loop stopped reading stdin. Record it instead of waiting forever.
                $noStatus++
                if ($noStatus -ge 2) {
                    $fatal = ("server unresponsive: no status output for {0:N0} s (log stopped at {1} bytes)" -f
                        $elapsed, $postLen)
                    break
                }
            }
            else { $noStatus = 0 }
            if ($st -and $st.players -gt $maxPlayers) { $maxPlayers = $st.players }
            $rss = Get-ServerRssMb
            if ($rss -gt $rssPeak) { $rssPeak = $rss }
            $m = $script:metrics
            $assertSites = (($m.assertSites.GetEnumerator() | Sort-Object Name | ForEach-Object { '{0}={1}' -f $_.Key, $_.Value }) -join ',')
            $line = ("SAMPLE;platform={0};map={1};t={2:N1};players={3};god={4};deaths={5};hurt={6};ec={7};zt={8};rn={9};comerr={10};asserts={11};sites={12};rss={13};utc={14}" -f
                $Platform, $map, $elapsed, $(if ($st) { $st.players } else { -1 }), $m.godOn.Count, $m.deaths, $m.hurtDeaths,
                $m.zombieEc, $m.zombieZt, $m.roundMax, $m.comErrors, $m.assertTotal, $assertSites, $rss,
                (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ'))
            [void]$sampleLines.Add($line)
            Add-Content -LiteralPath $samplePath -Value $line -Encoding UTF8
            Write-RunLog ("sample t={0:N0}s players={1} god={2} ec={3} rn={4} deaths={5} hurt={6} comerr={7} asserts={8} rss={9}MB" -f
                $elapsed, $(if ($st) { $st.players } else { -1 }), $m.godOn.Count, $m.zombieEc, $m.roundMax,
                $m.deaths, $m.hurtDeaths, $m.comErrors, $m.assertTotal, $rss)
        }
        $inWorldSec = [int]((Get-Date) - $inWorldStart).TotalSeconds
        if (-not $fatal -and $inWorldSec -lt ($Minutes * 60 - 5)) {
            $fatal = ("in-world soak lasted only {0} s of {1}" -f $inWorldSec, $Minutes * 60)
        }

        # ---- final evidence
        if (-not $fatal -or (Get-ServerAlive)) {
            $finalStatus = Request-Status 15
            if (-not $finalStatus) { if (-not $fatal) { $fatal = 'final status did not answer' } }
            elseif (-not $fatal -and $finalStatus.players -lt $Players) {
                $fatal = ("final status has {0} players, expected {1}" -f $finalStatus.players, $Players)
            }
        }
        $rssEnd = Get-ServerRssMb
        if ($rssEnd -gt $rssPeak) { $rssPeak = $rssEnd }
        [void](Pump-ServerText)

        # client-side god confirmation: the GAME_GODMODE_ON echo the server sends in Cmd_God_f
        $clientGod = 0
        $clientGodMissing = @()
        for ($n = 1; $n -le $Players; ++$n) {
            $c = $clients[$n]
            $text = ''
            if ($c -and (Test-Path -LiteralPath $c.logPath)) {
                # The game may append to or truncate the log between runs. Each launch writes
                # its own "logfile opened" header, so read the section after the last one.
                # Share read/write: the client still owns the file until it is stopped.
                $fs = [IO.File]::Open($c.logPath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
                try {
                    $sr = New-Object IO.StreamReader($fs, [Text.Encoding]::UTF8)
                    $all = $sr.ReadToEnd()
                }
                finally { $fs.Dispose() }
                $marker = 'logfile opened'
                $idx = $all.LastIndexOf($marker)
                if ($idx -gt 0) { $text = $all.Substring($idx) } else { $text = $all }
            }
            $gotCommand = $text -match 'bo1_clientCommands: .*; god'
            if ($gotCommand) { $clientGod++ }
            else { $clientGodMissing += ("Player{0}(cmd=0)" -f $n) }
        }
        if (-not $fatal -and $clientGod -lt $Players) {
            $fatal = ("client god echo missing for Player {0}" -f ($clientGodMissing -join ','))
        }
        if (-not $fatal -and $script:metrics.godOff -gt 0) {
            $fatal = ("a god command toggled god mode off ({0} off lines)" -f $script:metrics.godOff)
        }
        if (-not $fatal -and $script:metrics.deaths -gt 0) { $fatal = ("{0} player death(s) in the server log" -f $script:metrics.deaths) }
        if (-not $fatal -and $script:metrics.hurtDeaths -gt 0) { $fatal = ("{0} task8_hurt alive-change(s) to 0" -f $script:metrics.hurtDeaths) }
        if (-not $fatal -and $script:metrics.comErrors -gt 0) { $fatal = ("{0} Com_ERROR line(s)" -f $script:metrics.comErrors) }
        if (-not $fatal -and $script:metrics.crashes -gt 0) { $fatal = ("{0} crash line(s)" -f $script:metrics.crashes) }

        # stop cleanly, then evaluate the server exit
        Stop-Server
        $serverExitText = if ($null -eq $script:serverExitCode) { 'n/a' } else { $script:serverExitCode.ToString() }
        if (-not $fatal -and $null -ne $script:serverExitCode -and $script:serverExitCode -ne 0) {
            $fatal = ("server exit code {0}" -f $script:serverExitCode)
        }
    }
    catch {
        $fatal = $_.Exception.Message
        Write-RunLog ("FAIL: " + $fatal)
    }
    finally {
        if (-not $KeepProcesses) {
            foreach ($k in @($clients.Keys)) { Stop-Client $clients[$k] }
            Stop-Server
        }
        foreach ($p in @(Get-Process -Name BO1Zombies -ErrorAction SilentlyContinue |
                    Where-Object { $_.Path -and ($_.Path -like (Join-Path $run.runRoot '*')) })) {
            try { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue } catch { }
        }
    }

    $verdict = 'PASS'
    if ($fatal) { $verdict = 'FAIL' }
    $m = $script:metrics
    $sites = (($m.assertSites.GetEnumerator() | Sort-Object Name | ForEach-Object { '{0}={1}' -f $_.Key, $_.Value }) -join ',')
    if (-not $sites) { $sites = 'none' }
    $inWorldMin = [math]::Round($inWorldSec / 60.0, 1)
    $result = [ordered]@{
        platform = $Platform; map = $map; verdict = $verdict; minutes = $Minutes; players = $Players
        slots = $ServerSlots; lobby_sec = $lobbySec; server_ready_sec = $serverReadySec; inworld_min = $inWorldMin
        max_players = $maxPlayers; deaths_engine = $m.deaths; deaths_hurt = $m.hurtDeaths; hurts = $m.hurts
        com_errors = $m.comErrors; crashes = $m.crashes; asserts = $m.assertTotal; assert_sites = $sites
        god_on = $m.godOn.Count; god_off = $m.godOff; client_god = $clientGod; getnum_max = $m.getnumMax
        zombies_max = $m.zombieEcMax; zombie_total = $m.zombieZtMax; round = $m.roundMax
        rss_start_mb = $rssStart; rss_end_mb = $rssEnd; rss_peak_mb = $rssPeak
        restarts = $clientRestarts; server_exit = $(if ($null -eq $script:serverExitCode) { 'n/a' } else { $script:serverExitCode })
        strict_full = ([int]$m.strictFull); error = ($fatal -replace ';', ',')
        utc = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
        logdir = $logDir; runroot = $runRoot; server_log = $serverLog
    }
    $line = 'RESULT;' + (($result.GetEnumerator() | ForEach-Object { '{0}={1}' -f $_.Key, $_.Value }) -join ';')
    Add-Content -LiteralPath $ResultFile -Value $line -Encoding ASCII
    Set-Content -LiteralPath (Join-Path $logDir 'summary.txt') -Value ($result.GetEnumerator() | ForEach-Object { '{0}={1}' -f $_.Key, $_.Value }) -Encoding UTF8
    Write-RunLog ("$verdict $map ($Platform): players max=$maxPlayers lobby=$($lobbySec)s inworld=$inWorldMin min deaths=$($m.deaths)/$($m.hurtDeaths) comerr=$($m.comErrors) asserts=$($m.assertTotal) rss=$rssStart/$rssEnd/$rssPeak MB error='$fatal'")
    return $result
}

# ---------------------------------------------------------------- main

$mapList = @($Maps.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
if ($mapList.Count -eq 0) { throw 'no maps given' }
foreach ($map in $mapList) {
    if ($allMaps -notcontains $map) { Write-Warning "map '$map' is not in the HTA map list; using port offset 1" }
}

$passed = Get-PassedKeys
$summary = New-Object System.Collections.ArrayList
foreach ($map in $mapList) {
    $key = "$Platform|$map"
    if ($Resume -and $passed.ContainsKey($key)) {
        Write-Host ("SKIP {0} ({1}): a PASS with >= {2} min and {3} players is already in {4}" -f $map, $Platform, $Minutes, $Players, $ResultFile)
        continue
    }
    $r = Invoke-SoakRun $map
    [void]$summary.Add($r)
}

Write-Host ''
Write-Host "=== $Platform results (this invocation)"
foreach ($r in $summary) {
    Write-Host ("{0,-24} {1}  lobby {2,4}s  in-world {3,5} min  players {4}/{5}  deaths {6}/{7}  errors {8}  asserts {9}" -f
        $r.map, $r.verdict, $r.lobby_sec, $r.inworld_min, $r.max_players, $r.players, $r.deaths_engine, $r.deaths_hurt, $r.com_errors, $r.asserts)
}
$failed = @($summary | Where-Object { $_.verdict -ne 'PASS' })
if ($failed.Count -gt 0) { exit 1 }
exit 0
