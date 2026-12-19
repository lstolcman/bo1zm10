<#
.SYNOPSIS
  Task 73: 10-player HEADED soak (visible game windows on the user's desktop), Linux WSL or
  Windows dedicated server. The headed counterpart of tools\soak10.ps1.

.DESCRIPTION
  One dedicated server, then -Players separate BO1Zombies.exe instances. Every client is a
  real windowed process on the owner's desktop (class CoDBlackOps, visible), 640x480,
  com_maxfps 10-12, unique name PlayerN, +connect to the server. There is no private
  desktop and no bo1_headless_client: this is the tools\headed.ps1 path with per-PID
  tracking instead of the single-instance check.

  /god is typed into each client's real console with SendInput: focus the window,
  press the console key, type /god, press Enter. The server's
  "bo1_god: client N on flags 0x..." line is the proof. bo1_clientCommands is NOT used.

  The round gate starts closed: bo1_roundminplayers is Players+1 until every client is
  loaded and has its god-on line, then lowered to Players. That means no zombie can hit a
  player before god mode is on.

  The server side reuses the task-72 method: Linux = tools\wsl-soak-server.sh through
  wsl.exe (stdin pipe for status/quit); Windows = the dedicated exe (or -ServerExe, e.g.
  the stock BO1Zombies.exe +set dedicated 1) with fs_basepath/fs_homepath/fs_cdpath and a per-run home.

  Evidence per run (LogRoot):
    server-<utc>.log, harness.log, samples.txt, summary.txt
    clients\clientNN-harness.log   pid, command line, window line, god attempts, exit code,
                                   Application Error events, decisive log lines
    clients\clientNN-console_mp.log, clients\clientNN-bo1_emergency.log
    desktop-lobby.jpg             the ten visible windows (when the desktop is not locked)

.PARAMETER Platform
  linux (default) = WSL ELF dedicated server, clients connect to the WSL eth0 address.
  windows = Windows server exe, clients connect to 127.0.0.1.

.PARAMETER ServerExe
  Windows: path to the server exe (default build-dist\Release\bo1zombies_dedicated.exe).
  Linux: WSL path or a Windows path (converted), default ~/build/bo1zm10-linux/bo1zombies_dedicated.
  Task 75 uses the Windows stock exe with -ServerExtra '+set dedicated 1'.

.PARAMETER ServerExtra
  Extra command-line tokens before +exec (Windows only; e.g. "+set dedicated 1").

.PARAMETER StockServer
  Task 75: run the full BO1Zombies.exe as the server with '+set dedicated 1' instead of
  bo1zombies_dedicated.exe. The stock exe has no BO1_DEDICATED stdin path: it reads console
  commands only through its Task 68 console window. The harness drives that window with
  WM_CHAR (no focus needed), hides it, reads the engine log from
  <home>\main\console_mp.log, and uses the same ready/status/soak/quit checks.

.PARAMETER Maps
  Comma-separated map list. Default zombie_coast.

.PARAMETER Minutes
  In-world minutes after all ten players are spawned with god on. Default 20.

.PARAMETER Players
  Number of headed clients. Default 10.

.PARAMETER RunTag
  Run folder name under RunRoot\<map>\. Default: UTC timestamp.

.PARAMETER KillAtSec
  Task 74/76 death-path option: at this in-world second, enable the server-side
  test client (bo1_testclient 1, fight + bowie knife + firerange 80 + god) so
  zombies die while the real players stay in-world. Adds one server slot
  (ServerSlots = Players + 1) and requires at least one bo1_deadactor line for a
  PASS. 0 = never (normal soak).

.PARAMETER DropClientAtSec / DropClientN / AllowClientDrop
  Task 79 client-drop option. A pure client's "disconnect" console command is a
  no-op (it reaches the server as chat) and clientkick is rejected for NA_LOOPBACK,
  so the drop is done the way the successful Nacht E2 did it: after the map is
  ready the harness sets sv_timeout 3 and sv_zombietime 0 over the server console,
  then at this in-world second kills client DropClientN's process with
  Stop-Process -Force (default 2). The server times the silent client out,
  frees its slot and the harness waits up to 10 s for Players-1. 0 = off.
  With -AllowClientDrop the intentional (Players-1)-player final status is
  accepted and dropped_client=N / allow_client_drop=1 / expected_players are
  written to the RESULT line; without the switch the verdict logic is unchanged
  and a drop is a failure.

.PARAMETER ShotClient
  Task 74 screenshot option: 0 = capture every headed client window, N = only
  client N. Used only when KillAtSec > 0.

.PARAMETER ShotEverySec / ShotCount / ShotDelaySec
  After the kill switch, wait ShotDelaySec, then take ShotCount batches of
  PrintWindow PNGs every ShotEverySec seconds into LogRoot\shots\. Each batch
  captures ShotClient (or all ten).

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\soak10-headed.ps1 `
    -Platform linux -Maps zombie_coast -Minutes 20 -Players 10 `
    -ResultFile build\run\soak\results-coast-linux-headed.txt `
    -LogRoot "$env:TEMP\opencode\t73\headed\run1"

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\soak10-headed.ps1 `
    -Platform windows -ServerExe build-dist\Release\BO1Zombies.exe `
    -ServerExtra '+set dedicated 1' -Maps zombie_coast -Minutes 20 -Players 10
#>
[CmdletBinding()]
param(
    [ValidateSet('windows', 'linux')][string]$Platform = 'linux',
    [string]$ServerExe = '',
    [string]$ServerExtra = '',
    [switch]$StockServer,
    # Task 79 non-god bite cell: do not type /god, do not require god-on lines, and accept
    # player deaths/round end. The verdict is still FAIL on server Com_ERROR/crash/assert;
    # the bite evidence is read from the server log, not from the harness PASS.
    [switch]$NoGod,
    # Task 79 window smoke: force the spawn-first path for a 10-player non-dog cell (gate
    # Players, no +1, post-spawn /god). Used only by the 2-minute SNN window regression run;
    # the 10-player dog cells stay held for the owner's manual spread.
    [switch]$SpawnFirst,
    [string]$Maps = 'zombie_coast',
    [ValidateRange(1, 600)][int]$Minutes = 20,
    [ValidateRange(1, 16)][int]$Players = 10,
    [int]$ServerSlots = 0,
    [ValidateRange(0, 36000)][int]$KillAtSec = 0,
    # Task 79: intentional client drop. Set sv_timeout 3 / sv_zombietime 0 on the
    # server, then stop DropClientN's process; the server times the silent client
    # out and frees the slot. A client-console "disconnect" is a no-op on a pure
    # client and clientkick rejects NA_LOOPBACK. 0 = off. AllowClientDrop accepts
    # the intentional 9-player final state and records dropped_client in RESULT;
    # without it the run fails as before.
    [ValidateRange(0, 36000)][int]$DropClientAtSec = 0,
    [ValidateRange(1, 16)][int]$DropClientN = 2,
    [switch]$AllowClientDrop,
    [ValidateRange(0, 16)][int]$ShotClient = 1,
    [ValidateRange(2, 60)][int]$ShotEverySec = 5,
    [ValidateRange(0, 120)][int]$ShotCount = 18,
    [ValidateRange(0, 300)][int]$ShotDelaySec = 10,
    [int]$SampleSec = 120,
    # Task 79: unattended actor anim-stall sampler (server dvar, 0 = off). The sampler
    # is registered by the game module at init; the harness sets it over the server
    # console after the map is ready so every cell (stock/dedicated/Linux) uses it.
    [ValidateRange(0, 60000)][int]$AnimStallMs = 500,
    # Task 79: extra server dvars set over the server console after the map is ready,
    # as "name value,name value". The audit uses bo1_animcmd_debug 1 to log the stored
    # anim names; the Verruckt dog check uses bo1_testclient_dogs 1. Nothing else.
    [string]$ServerSets = '',
    [int]$LobbyTimeoutSec = 900,
    [int]$StartStaggerSec = 10,
    [int]$LoadTimeoutSec = 300,
    [int]$GodRetries = 5,
    [ValidateRange(5, 60)][int]$ClientMaxFps = 12,
    [string]$ClientMode = '640x480',
    [string]$ClientExtra = '',
    [string]$ResultFile = '',
    [string]$LogRoot = '',
    [string]$RunRoot = '',
    [string]$RunTag = '',
    [switch]$KeepProcesses
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $repo 'build-dist\Release'
$winServerDefault = Join-Path $buildDir 'bo1zombies_dedicated.exe'
$gameDir = (Get-Content (Join-Path $repo 'gamedir.txt') -TotalCount 1).Trim()
$mods = 'kbcoop task8shots'
$allMaps = @(
    'zombie_cod5_prototype', 'zombie_cod5_asylum', 'zombie_cod5_sumpf', 'zombie_cod5_factory',
    'zombie_theater', 'zombie_pentagon', 'zombie_cosmodrome', 'zombie_coast', 'zombie_temple',
    'zombie_moon', 'zombietron'
)

if ($ServerSlots -le 0) { $ServerSlots = $Players + $(if ($KillAtSec -gt 0) { 1 } else { 0 }) }
elseif ($KillAtSec -gt 0 -and $ServerSlots -le $Players) {
    Write-Warning "KillAtSec needs one free slot for the server test client; raising ServerSlots from $ServerSlots to $($Players + 1)"
    $ServerSlots = $Players + 1
}
if ($Minutes * 60 -lt $SampleSec) { $SampleSec = $Minutes * 60 }
# Task 75: stock exe server mode. Explicit -StockServer, or the documented -ServerExe
# build-dist\Release\BO1Zombies.exe -ServerExtra '+set dedicated 1' pair.
if ($StockServer -or ($ServerExe -and (Split-Path -Leaf $ServerExe) -eq 'BO1Zombies.exe' -and $ServerExtra -match 'dedicated\s+1')) {
    $StockServer = $true
    $Platform = 'windows'
    if (-not $ServerExe) { $ServerExe = 'build-dist\Release\BO1Zombies.exe' }
    if ($ServerExtra -notmatch 'dedicated\s+1') { $ServerExtra = ('+set dedicated 1 ' + $ServerExtra).Trim() }
    if ($ServerExtra -notmatch 'bo1_assert_nonfatal') { $ServerExtra = ('+set bo1_assert_nonfatal 1 ' + $ServerExtra).Trim() }
}
if (-not $ResultFile) { $ResultFile = Join-Path $repo 'build\run\soak\results-headed.txt' }
if (-not $LogRoot) { $LogRoot = Join-Path $env:TEMP 'opencode\t73\headed' }
if (-not $RunRoot) { $RunRoot = Join-Path $repo 'build\run\soak-headed' }
if (-not $RunTag) { $RunTag = [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss') }
$ResultFile = [IO.Path]::GetFullPath($(if ([IO.Path]::IsPathRooted($ResultFile)) { $ResultFile } else { Join-Path $repo $ResultFile }))
$LogRoot = [IO.Path]::GetFullPath($(if ([IO.Path]::IsPathRooted($LogRoot)) { $LogRoot } else { Join-Path $repo $LogRoot }))
$RunRoot = [IO.Path]::GetFullPath($(if ([IO.Path]::IsPathRooted($RunRoot)) { $RunRoot } else { Join-Path $repo $RunRoot }))
foreach ($d in @((Split-Path -Parent $ResultFile), $LogRoot, $RunRoot, (Join-Path $LogRoot 'clients'))) {
    if (-not (Test-Path -LiteralPath $d)) { New-Item -ItemType Directory -Force -Path $d | Out-Null }
}

# ---------------------------------------------------------------- helpers

function Write-RunLog([string]$msg) {
    $line = ('{0} {1}' -f (Get-Date).ToString('HH:mm:ss'), $msg)
    Write-Host $line
    if ($script:runLogPath) { Add-Content -LiteralPath $script:runLogPath -Value $line -Encoding UTF8 }
}

function Write-ClientLog([int]$n, [string]$msg) {
    $line = ('{0} {1}' -f (Get-Date).ToString('HH:mm:ss.fff'), $msg)
    if ($script:clients[$n] -and $script:clients[$n].harnessLog) {
        Add-Content -LiteralPath $script:clients[$n].harnessLog -Value $line -Encoding UTF8
    }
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

function Read-SharedText([string]$path) {
    if (-not (Test-Path -LiteralPath $path)) { return '' }
    try {
        $fs = [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
        try {
            $sr = New-Object IO.StreamReader($fs, [Text.Encoding]::UTF8)
            return $sr.ReadToEnd()
        }
        finally { $fs.Dispose() }
    }
    catch { return '' }
}

function Get-LogTail([string]$path, [int]$bytes) {
    if (-not (Test-Path -LiteralPath $path)) { return '' }
    try {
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
    catch { return '' }
}

# The final-status fallback below calls Read-Tail; soak10.ps1 defines it, this
# headed harness only had Get-LogTail. Keep one implementation and alias the name.
function Read-Tail([string]$path, [int]$bytes) {
    return Get-LogTail $path $bytes
}

# ---------------------------------------------------------------- server log parsing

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
        comErrors = 0
        crashes = 0
        assertTotal = 0
        assertSites = @{}
        zombieEc = 0
        zombieEcMax = 0
        zombieZt = 0
        zombieZtMax = 0
        roundMax = 0
        getnumMax = 0
        deadactors = 0
        deadactorLines = (New-Object System.Collections.ArrayList)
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
        if ($line -match 'bo1_deadactor:') {
            $m.deadactors++
            if ($m.deadactorLines.Count -lt 250) { [void]$m.deadactorLines.Add($line) }
        }
        if ($line -match 'Com_ERROR') { $m.comErrors++ }
        if ($line -match 'BO1_HEADLESS CRASH:|SIGSEGV|EXCEPTION_ACCESS_VIOLATION|Unhandled exception') { $m.crashes++ }
        if ($line -match 'BO1_HEADLESS ASSERT: ([^(]+)\((\d+)\):') {
            $m.assertTotal++
            $site = ('{0}({1})' -f (Split-Path -Leaf $Matches[1].Trim()), $Matches[2])
            if ($m.assertSites.ContainsKey($site)) { $m.assertSites[$site]++ } else { $m.assertSites[$site] = 1 }
        }
        if ($line -match 'task8_zombies\s+"?task8_zombies t=\d+ rn=(\d+) zt=(\d+) ec=(\d+) n=(\d+)') {
            $m.roundMax = [math]::Max($m.roundMax, [int]$Matches[1])
            $m.zombieZt = [int]$Matches[2]
            $m.zombieZtMax = [math]::Max($m.zombieZtMax, [int]$Matches[2])
            $m.zombieEc = [int]$Matches[3]
            $m.zombieEcMax = [math]::Max($m.zombieEcMax, [int]$Matches[3])
        }
        if ($line -match 'bo1_getnumconnected n=(\d+)') { $m.getnumMax = [math]::Max($m.getnumMax, [int]$Matches[1]) }
        if ($line -match '^Server: ') { $m.serverMapLoaded = $true }
    }
}

function Pump-ServerText {
    $t = Read-Appended $script:serverLog
    if ($t) { Process-ServerText $t }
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

function Find-StockConsole([int]$waitSec = 0) {
    # Task 75: the stock server's Task 68 console window (class from win_syscon.cpp). It
    # may already be hidden by this harness, so visibility is not required.
    if ($script:serverConsoleWindow) { return [IntPtr]$script:serverConsoleWindow }
    if (-not $script:serverExePid) { return [IntPtr]::Zero }
    $deadline = (Get-Date).AddSeconds($waitSec)
    while ($true) {
        $h = [HeadedWin]::FindWindowByClass([uint32]$script:serverExePid, 'CoD Black Ops WinConsole', $false)
        if ($h -ne [IntPtr]::Zero) {
            $script:serverConsoleWindow = $h.ToInt64()
            return $h
        }
        if ((Get-Date) -ge $deadline) { return [IntPtr]::Zero }
        Start-Sleep -Milliseconds 250
    }
}

function Send-Server([string]$line) {
    if ($Platform -eq 'linux') {
        if (-not $script:wslProcess -or $script:wslProcess.HasExited) { throw 'the WSL server process is not running' }
        $script:wslProcess.StandardInput.WriteLine($line)
        $script:wslProcess.StandardInput.Flush()
    }
    else {
        if (-not $script:serverProcess -or $script:serverProcess.HasExited) { throw 'the Windows server process is not running' }
        if ($StockServer) {
            # The stock exe's stdin reader is compiled only into the dedicated target
            # (BO1_DEDICATED); the full exe reads its Task 68 console window instead.
            if (-not (Find-StockConsole 0)) { throw 'the stock server console window is not available' }
            if (-not [HeadedWin]::SendConsoleLine([uint32]$script:serverExePid, $line)) {
                throw 'cannot post a console line to the stock server window'
            }
            Start-Sleep -Milliseconds 200
            return
        }
        $script:serverProcess.StandardInput.WriteLine($line)
        $script:serverProcess.StandardInput.Flush()
    }
}

function Request-Status([int]$timeoutSec = 10) {
    $acc = ''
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
    return (Get-StatusBlock (Get-LogTail $script:serverLog 262144))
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
        if ($StockServer) {
            # Task 75: the cmd wrapper's RSS is not the engine's; use the engine child pid.
            if ($script:serverExePid) {
                $proc = Get-Process -Id $script:serverExePid -ErrorAction SilentlyContinue
                if ($proc) { $proc.Refresh(); return (Format-Mb $proc.WorkingSet64) }
            }
            return 0
        }
        $procs = @(Get-Process -Name bo1zombies_dedicated -ErrorAction SilentlyContinue |
            Where-Object { $_.StartTime -ge $script:serverStartTime.AddSeconds(-2) })
        if ($procs.Count -gt 0) { $procs[0].Refresh(); return (Format-Mb $procs[0].WorkingSet64) }
    }
    catch { }
    return 0
}

function Get-ServerAlive {
    if ($Platform -eq 'linux') { return ($script:wslProcess -and -not $script:wslProcess.HasExited) }
    if ($StockServer) {
        if (-not $script:serverProcess -or $script:serverProcess.HasExited) { return $false }
        if ($script:serverExePid) {
            $ep = Get-Process -Id $script:serverExePid -ErrorAction SilentlyContinue
            if (-not $ep) { return $false }
        }
        return $true
    }
    return ($script:serverProcess -and -not $script:serverProcess.HasExited)
}

# ---------------------------------------------------------------- server start

function Write-ServerConfig([hashtable]$run) {
    $cfg = @"
set g_gametype "zombie"
set sv_maxclients $ServerSlots
set fs_mods "$mods"
set logfile 2
set sv_timeout 120
// Task 73: the task8shots strict gate (bo1_strict_wait) is passed with +set on
// the server command line (a cfg set is too early for the mod, like task8_probe_ms).
"@
    $mainDir = Join-Path $run.home 'main'
    if (-not (Test-Path -LiteralPath $mainDir)) { New-Item -ItemType Directory -Force -Path $mainDir | Out-Null }
    Set-Content -LiteralPath (Join-Path $mainDir 'dedicated.cfg') -Value $cfg -Encoding ASCII
}

function Start-WindowsServer([hashtable]$run) {
    $srvRun = $run.srvRun
    if (-not (Test-Path -LiteralPath $srvRun)) { New-Item -ItemType Directory -Force -Path $srvRun | Out-Null }
    $links = @{ 'zone' = (Join-Path $gameDir 'zone'); 'main' = (Join-Path $gameDir 'main'); 'mods' = (Join-Path $buildDir 'mods') }
    foreach ($name in $links.Keys) {
        $link = Join-Path $srvRun $name
        if (-not (Test-Path -LiteralPath $link)) {
            New-Item -ItemType Junction -Path $link -Target $links[$name] | Out-Null
        }
    }
    $exe = if ($ServerExe) {
        if ([IO.Path]::IsPathRooted($ServerExe)) { $ServerExe } else { Join-Path $repo $ServerExe }
    }
    else { $winServerDefault }
    if (-not (Test-Path -LiteralPath $exe)) { throw "server exe not found: $exe" }
    $extra = $ServerExtra
    if (-not $extra -and (Split-Path -Leaf $exe) -match 'dedicated') { $extra = 'bo1_assert_nonfatal 1' }
    $argLine = ''
    if ($extra) { $argLine += $extra + ' ' }
    $argLine += "+set fs_basepath `"$srvRun`" +set fs_homepath `"$($run.home)`" +set fs_cdpath `"$gameDir`" " +
        "+set net_ip 0.0.0.0 +set net_port $($run.port) +set logfile 2 " +
        "+set sv_maxclients $ServerSlots +set fs_mods `"$mods`" +set bo1_mod_scriptvars 2 " +
        "+set task8_probe_ms 250 +set bo1_strict_wait 1 "
    # Task 74/76: Sys_IsHeadless() is the bo1_headless dvar, not the dedicated target.
    # It registers the server test-client switches; the bot itself stays off until
    # the harness sets bo1_testclient 1 at KillAtSec.
    if ($KillAtSec -gt 0) { $argLine += "+set bo1_headless 1 " }
    if ($StockServer) {
        # Task 75: the full exe's default config has g_inactivity 120; ten idle /god
        # players were dropped at server time ~168 s in the 2-player smoke run. The
        # dedicated target's default config does not. Harness-only setting.
        $argLine += "+set g_inactivity 0 "
    }
    $argLine += "+exec dedicated.cfg +devmap $($run.map)"
    $bat = Join-Path $run.logDir 'server.bat'
    $batText = "@echo off`r`ncd /d `"$srvRun`"`r`n`"$exe`" $argLine > `"$($run.serverLog)`" 2>&1`r`nexit /b %errorlevel%`r`n"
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
    $script:serverExePid = 0
    $script:serverConsoleWindow = 0
    if ($StockServer) {
        # Task 75: the full exe writes logfile 2 to <home>\main\console_mp.log (nothing on
        # stdout without BO1_DEDICATED), and reads console commands from its Task 68 window.
        $script:serverLog = Join-Path $run.home 'main\console_mp.log'
        $deadline = (Get-Date).AddSeconds(15)
        while ((Get-Date) -lt $deadline) {
            $child = Get-CimInstance Win32_Process -Filter "ParentProcessId=$($p.Id)" -ErrorAction SilentlyContinue |
                Where-Object { $_.Name -like 'BO1Zombies*' } | Select-Object -First 1
            if ($child) { $script:serverExePid = [int]$child.ProcessId; break }
            Start-Sleep -Milliseconds 200
        }
        if (-not $script:serverExePid) { throw 'the stock server engine process did not start under the cmd wrapper' }
        $h = Find-StockConsole 60
        if ($h -eq [IntPtr]::Zero) {
            throw ('the stock server console window (CoD Black Ops WinConsole) did not appear; log tail:' + "`n" + (Get-LogTail $script:serverLog 4000))
        }
        [void][HeadedWin]::Hide($h)
        Write-RunLog ("stock console hidden: " + [HeadedWin]::Describe($h))
    }
    Write-RunLog ("server exe: $exe (windows, port $($run.port), engine pid $($script:serverExePid))")
    if ($StockServer) { Write-RunLog ("engine log: $($script:serverLog)") }
}

function Start-LinuxServer([hashtable]$run) {
    $linuxHome = (& wsl.exe -e bash -lc 'echo $HOME' 2>$null | Out-String).Trim()
    if (-not $linuxHome) { throw 'cannot read the WSL home directory (wsl echo $HOME)' }
    $binWsl = $ServerExe
    if (-not $binWsl) { $binWsl = "$linuxHome/build/bo1zm10-linux/bo1zombies_dedicated" }
    elseif ($binWsl -notmatch '^[/~]') { $binWsl = ConvertTo-WslPath $binWsl }
    $linuxRunWsl = "$linuxHome/bo1-run-t72"
    $homeWsl = ConvertTo-WslPath $run.home
    $logWsl = ConvertTo-WslPath $run.serverLog
    $pidWsl = ConvertTo-WslPath $run.pidFile
    $scriptWsl = ConvertTo-WslPath (Join-Path $PSScriptRoot 'wsl-soak-server.sh')
    $bash = "export BO1_RUN_DIR='$linuxRunWsl'; export BO1_HOME_DIR='$homeWsl'; export BO1_RUN_LOG='$logWsl'; " +
        "export BO1_PID_FILE='$pidWsl'; export BO1_BIN='$binWsl'; " +
        "export BO1_HEADLESS=$(if ($KillAtSec -gt 0) { 1 } else { 0 }); " +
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
    Write-RunLog ("server exe: $binWsl (linux wsl, port $($run.port), pid $($script:linuxPid))")
}

function Start-Server([hashtable]$run) {
    Write-ServerConfig $run
    if ($Platform -eq 'windows') { Start-WindowsServer $run } else { Start-LinuxServer $run }
}

function Wait-MapReady([hashtable]$run, [int]$timeoutSec = 240) {
    $deadline = (Get-Date).AddSeconds($timeoutSec)
    $pump = ''
    while ((Get-Date) -lt $deadline) {
        $pump += (Pump-ServerText)
        if ($StockServer) {
            # Task 75: the full exe's log has no "Loaded fastfile" line and "Server: <map>"
            # is printed before the level is in. sv_running 1 is the end of server init;
            # the status block's map line then proves the console works.
            if ($pump -match 'sv_running 1' -or $pump -match "Server: $($run.map)") {
                $st = Request-Status 10
                if ($st -and $st.map -match [regex]::Escape($run.map) -and $pump -match 'sv_running 1') { return $st }
            }
        }
        elseif ($pump -match "Loaded fastfile '$($run.map)'" -or $pump -match "Server: $($run.map)") {
            $st = Request-Status 10
            if ($st -and $st.map -match [regex]::Escape($run.map)) { return $st }
        }
        if (-not (Get-ServerAlive)) {
            $tail = (Get-LogTail $run.serverLog 4000)
            throw ("the server exited before the map was ready; log tail:`n" + $tail)
        }
        Start-Sleep -Seconds 1
    }
    throw "server did not load $($run.map) within $timeoutSec s; log tail:`n" + (Get-LogTail $script:serverLog 4000)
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

# ---------------------------------------------------------------- headed window / input

if (-not ('HeadedWin' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;

public static class HeadedWin
{
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct MOUSEINPUT { public int dx, dy; public uint mouseData, dwFlags, time; public IntPtr dwExtraInfo; }
    [StructLayout(LayoutKind.Sequential)] public struct KEYBDINPUT { public ushort wVk, wScan; public uint dwFlags, time; public IntPtr dwExtraInfo; }
    [StructLayout(LayoutKind.Sequential)] public struct HARDWAREINPUT { public uint uMsg; public ushort wParamL, wParamH; }
    [StructLayout(LayoutKind.Explicit)] public struct IU
    {
        [FieldOffset(0)] public MOUSEINPUT mi;
        [FieldOffset(0)] public KEYBDINPUT ki;
        [FieldOffset(0)] public HARDWAREINPUT hi;
    }
    [StructLayout(LayoutKind.Sequential)] public struct INPUT { public uint type; public IU u; }

    public delegate bool EnumProc(IntPtr h, IntPtr lp);

    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, IntPtr lp);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(IntPtr parent, EnumProc cb, IntPtr lp);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessageW(IntPtr h, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumDesktopWindows(IntPtr desk, EnumProc cb, IntPtr lp);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] static extern bool ShowWindow(IntPtr h, int cmd);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern IntPtr SetActiveWindow(IntPtr h);
    [DllImport("user32.dll")] static extern bool BringWindowToTop(IntPtr h);
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
    [DllImport("user32.dll")] static extern void SwitchToThisWindow(IntPtr h, bool altTab);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint a, uint b, bool f);
    [DllImport("user32.dll")] static extern uint SendInput(uint n, INPUT[] p, int cb);
    [DllImport("user32.dll")] static extern IntPtr OpenInputDesktop(uint flags, bool inherit, uint access);
    [DllImport("user32.dll")] static extern bool CloseDesktop(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool GetUserObjectInformationW(IntPtr h, int index, StringBuilder buf, int len, out int needed);

    public static string ClassName(IntPtr h) { var b = new StringBuilder(128); GetClassNameW(h, b, 128); return b.ToString(); }
    public static string Title(IntPtr h) { var b = new StringBuilder(256); GetWindowTextW(h, b, 256); return b.ToString(); }

    public static string InputDesktopName()
    {
        IntPtr d = OpenInputDesktop(0, false, 0x1);
        if (d == IntPtr.Zero) return "";
        try {
            var b = new StringBuilder(256); int n;
            GetUserObjectInformationW(d, 2, b, 512, out n);
            return b.ToString();
        } finally { CloseDesktop(d); }
    }

    public static IntPtr FindGameWindow(uint pid)
    {
        IntPtr found = IntPtr.Zero;
        EnumProc cb = (h, lp) => {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p == pid && IsWindowVisible(h) && ClassName(h) == "CoDBlackOps") { found = h; return false; }
            return true;
        };
        EnumWindows(cb, IntPtr.Zero);
        return found;
    }

    // Task 75: the full BO1Zombies.exe in dedicated mode reads console commands from its
    // Task 68 console window (WM_CHAR), because the piped-stdin path is BO1_DEDICATED only.
    // visibleOnly=false so a window hidden by the harness is still found.
    public static IntPtr FindWindowByClass(uint pid, string cls, bool visibleOnly)
    {
        IntPtr found = IntPtr.Zero;
        EnumProc cb = (h, lp) => {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p == pid && (!visibleOnly || IsWindowVisible(h)) && ClassName(h) == cls) { found = h; return false; }
            return true;
        };
        EnumWindows(cb, IntPtr.Zero);
        return found;
    }

    // The Task 68 console's input line is the short single-line Edit at the bottom.
    public static IntPtr FindConsoleInputLine(IntPtr console)
    {
        IntPtr found = IntPtr.Zero;
        int bestTop = -1;
        EnumProc cb = (h, lp) => {
            if (ClassName(h) != "Edit") return true;
            RECT r; if (!GetWindowRect(h, out r)) return true;
            if (r.Bottom - r.Top > 60) return true;
            if (r.Top > bestTop) { bestTop = r.Top; found = h; }
            return true;
        };
        EnumChildWindows(console, cb, IntPtr.Zero);
        return found;
    }

    // Post WM_CHAR straight to the input line: SendInput needs that child focused, and a
    // background harness cannot rely on it. The subclass submits on WM_CHAR 13.
    public static bool SendConsoleLine(uint pid, string line)
    {
        IntPtr console = FindWindowByClass(pid, "CoD Black Ops WinConsole", false);
        if (console == IntPtr.Zero) return false;
        IntPtr input = FindConsoleInputLine(console);
        if (input == IntPtr.Zero) return false;
        foreach (char c in line)
        {
            SendMessageW(input, 0x0102, (IntPtr)c, IntPtr.Zero);
            System.Threading.Thread.Sleep(8);
        }
        SendMessageW(input, 0x0102, (IntPtr)13, IntPtr.Zero);
        return true;
    }

    public static string Describe(IntPtr h)
    {
        RECT r; GetWindowRect(h, out r);
        return "hwnd=0x" + h.ToString("X") + " class='" + ClassName(h) + "' title='" + Title(h) +
            "' rect=" + r.Left + "," + r.Top + "," + (r.Right - r.Left) + "x" + (r.Bottom - r.Top);
    }

    // Task 74: PrintWindow(PW_RENDERFULLCONTENT) capture of a headed client window.
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
    public static int[] Rect(IntPtr h)
    {
        RECT r; GetWindowRect(h, out r);
        return new int[] { r.Left, r.Top, r.Right - r.Left, r.Bottom - r.Top };
    }
    public static bool PrintTo(IntPtr h, IntPtr hdc) { return PrintWindow(h, hdc, 2); }

    public static void Move(IntPtr h, int x, int y)
    {
        // keep the game's own window size; only move it into a 5x2 grid
        SetWindowPos(h, IntPtr.Zero, x, y, 0, 0, 0x0001 | 0x0004 | 0x0010 | 0x0040);
    }

    public static IntPtr Foreground() { return GetForegroundWindow(); }
    public static bool IsForeground(IntPtr h) { return GetForegroundWindow() == h; }

    // Task 75: keep the stock server's Task 68 console off the user's desktop. The console
    // still receives WM_CHAR and logs, as the probe with a hidden window showed.
    public static bool Hide(IntPtr h) { return ShowWindow(h, 0); }

    public static bool Focus(IntPtr h)
    {
        ShowWindow(h, 9); // SW_RESTORE
        if (SetForegroundWindow(h) && GetForegroundWindow() == h) return true;
        IntPtr fg = GetForegroundWindow();
        uint p; uint tidFg = GetWindowThreadProcessId(fg, out p);
        uint tid = GetCurrentThreadId();
        AttachThreadInput(tid, tidFg, true);
        BringWindowToTop(h);
        SetActiveWindow(h);
        SetForegroundWindow(h);
        AttachThreadInput(tid, tidFg, false);
        if (GetForegroundWindow() == h) return true;
        SwitchToThisWindow(h, true);
        return GetForegroundWindow() == h;
    }

    static void Key(ushort vk, ushort scan, uint extraFlags)
    {
        var down = new INPUT { type = 1 };
        down.u.ki.wVk = vk; down.u.ki.wScan = scan; down.u.ki.dwFlags = extraFlags;
        var up = new INPUT { type = 1 };
        up.u.ki.wVk = vk; up.u.ki.wScan = scan; up.u.ki.dwFlags = extraFlags | 2;
        SendInput(2, new INPUT[] { down, up }, Marshal.SizeOf(typeof(INPUT)));
    }

    // console key: the key left of 1, scancode 0x29 (VK_OEM_3)
    public static void ConsoleKey() { Key(0xC0, 0x29, 0); }
    public static void Enter() { Key(0x0D, 0x1C, 0); }

    // layout-independent text: KEYEVENTF_UNICODE, so /god is /god on every keyboard layout
    public static void TypeAscii(string s)
    {
        foreach (char c in s)
        {
            var down = new INPUT { type = 1 }; down.u.ki.wVk = 0; down.u.ki.wScan = c; down.u.ki.dwFlags = 0x0004;
            var up = new INPUT { type = 1 }; up.u.ki.wVk = 0; up.u.ki.wScan = c; up.u.ki.dwFlags = 0x0004 | 0x0002;
            SendInput(2, new INPUT[] { down, up }, Marshal.SizeOf(typeof(INPUT)));
            System.Threading.Thread.Sleep(25);
        }
    }
}
'@
}

function Get-ClientWindow($c) {
    if ($c.window -and [HeadedWin]::ClassName([IntPtr]$c.window) -eq 'CoDBlackOps') {
        $c.windowRect = [HeadedWin]::Describe([IntPtr]$c.window)
        return [IntPtr]$c.window
    }
    $h = [HeadedWin]::FindGameWindow([uint32]$c.proc.Id)
    if ($h -ne [IntPtr]::Zero) {
        $c.window = $h.ToInt64()
        $c.windowRect = [HeadedWin]::Describe($h)
        return $h
    }
    return [IntPtr]::Zero
}

# Task 74: PrintWindow capture of a headed client window (PNG). Used only when
# KillAtSec > 0 so a normal soak pays nothing.
Add-Type -AssemblyName System.Drawing
function Save-ClientShot($c, [string]$path) {
    $h = Get-ClientWindow $c
    if ($h -eq [IntPtr]::Zero) { return $false }
    $r = [HeadedWin]::Rect($h)
    if ($r[2] -le 0 -or $r[3] -le 0) { return $false }
    $bmp = New-Object System.Drawing.Bitmap -ArgumentList $r[2], $r[3]
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    $ok = [HeadedWin]::PrintTo($h, $hdc)
    $g.ReleaseHdc($hdc)
    $g.Dispose()
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    return $ok
}

function Invoke-God($c) {
    $c.godAttempts++
    $h = Get-ClientWindow $c
    if ($h -eq [IntPtr]::Zero) {
        Write-ClientLog $c.n "god: no CoDBlackOps window"
        return $false
    }
    if (-not [HeadedWin]::Focus($h)) {
        Write-ClientLog $c.n ("god: focus failed, fg=0x{0:X}" -f [HeadedWin]::Foreground().ToInt64())
        return $false
    }
    Start-Sleep -Milliseconds 250
    if (-not [HeadedWin]::IsForeground($h)) {
        Write-ClientLog $c.n "god: window lost foreground before the console key"
        return $false
    }
    [HeadedWin]::ConsoleKey()
    Start-Sleep -Milliseconds 450
    [HeadedWin]::TypeAscii('/god')
    Start-Sleep -Milliseconds 120
    [HeadedWin]::Enter()
    $deadline = (Get-Date).AddSeconds(3)
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Milliseconds 200
        [void](Pump-ServerText)
        $slot = $c.slot
        if ($slot -ge 0 -and $script:metrics.godOn.ContainsKey($slot)) {
            Write-ClientLog $c.n "god: server bo1_god on for slot $slot"
            return $true
        }
    }
    Write-ClientLog $c.n "god: no bo1_god on for slot $($c.slot) after attempt $($c.godAttempts)"
    return $false
}

# ---------------------------------------------------------------- client start

function New-ClientRunDir([string]$map) {
    $base = Join-Path $RunRoot "$map\$RunTag"
    if (-not (Test-Path -LiteralPath $base)) { New-Item -ItemType Directory -Force -Path $base | Out-Null }
    return $base
}

function Start-HeadedClient([string]$map, [int]$n, $status) {
    $base = $script:clientRunBase
    $dir = Join-Path $base ("{0}" -f $n)
    if (Test-Path -LiteralPath $dir) { throw "client run dir already exists: $dir" }
    foreach ($d in @($dir, (Join-Path $dir 'main'), (Join-Path $dir 'players'))) {
        New-Item -ItemType Directory -Force -Path $d | Out-Null
    }
    Copy-Item -LiteralPath (Join-Path $buildDir 'BO1Zombies.exe') -Destination (Join-Path $dir 'BO1Zombies.exe') -Force
    Get-ChildItem -LiteralPath $buildDir -File | Where-Object { $_.Extension -in '.dll', '.txt', '.bmp' } |
        ForEach-Object { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $dir $_.Name) -Force }
    $modsTarget = Join-Path $buildDir 'mods'
    if (Test-Path -LiteralPath $modsTarget) { New-Item -ItemType Junction -Path (Join-Path $dir 'mods') -Target $modsTarget | Out-Null }
    $zoneTarget = Join-Path $buildDir 'zone'
    if (-not (Test-Path -LiteralPath $zoneTarget)) { $zoneTarget = Join-Path $gameDir 'zone' }
    if (Test-Path -LiteralPath $zoneTarget) { New-Item -ItemType Junction -Path (Join-Path $dir 'zone') -Target $zoneTarget | Out-Null }
    $videoTarget = Join-Path $gameDir 'main\video'
    if (-not (Test-Path -LiteralPath $videoTarget)) { $videoTarget = Join-Path $buildDir 'main\video' }
    if (Test-Path -LiteralPath $videoTarget) { New-Item -ItemType Junction -Path (Join-Path $dir 'main\video') -Target $videoTarget | Out-Null }
    $playersSrc = Join-Path $buildDir 'players'
    if (Test-Path -LiteralPath $playersSrc) {
        Get-ChildItem -LiteralPath $playersSrc -File -Filter '*.cfg' -ErrorAction SilentlyContinue |
            Copy-Item -Destination (Join-Path $dir 'players') -Force
    }

    $col = ($n - 1) % 5
    $row = [math]::Floor(($n - 1) / 5)
    $x = $col * 660
    $y = $row * 520
    $addr = $script:connectAddress
    $port = $script:serverPort
    $clientPort = 29060 + 100 * ($n - 1)
    # nosnd: WinMain sets s_nosnd from the command line (src/win32/win_main.cpp); no sound device/SDK.
    # bo1_pureclient: no local listen server/front-end level; join the dedicated server.
    $argLine = "nosnd +set fs_basepath `"$buildDir`" +set fs_homepath `"$dir`" +set fs_cdpath `"$gameDir`" " +
        "+set logfile 2 +set net_ip 0.0.0.0 +set net_port $clientPort " +
        "+set bo1_zombies 1 +set bo1_pureclient 1 +set bo1_mod_scriptvars 2 +set bo1_assert_nonfatal 1 " +
        "+set fs_mods `"$mods`" +set r_fullscreen 0 +set r_customMode $ClientMode " +
        "+set vid_xpos $x +set vid_ypos $y +set com_maxfps $ClientMaxFps +set r_vsync 0 " +
        "+set name Player$n +connect ${addr}:$port"
    if ($ClientExtra) { $argLine += ' ' + $ClientExtra }
    Write-RunLog ("client $n launch: $argLine")
    $proc = Start-Process -FilePath (Join-Path $dir 'BO1Zombies.exe') -ArgumentList $argLine -WorkingDirectory $dir -PassThru
    $harnessLog = Join-Path $LogRoot ("clients\client{0:D2}-harness.log" -f $n)
    $c = @{
        n = $n; proc = $proc; runDir = $dir; window = $null; windowRect = '';
        windowAt = 0; loaded = $false; loadedAt = 0; godDone = $false; godAttempts = 0;
        slot = -1; started = Get-Date; harnessLog = $harnessLog; argLine = $argLine;
        consoleLog = (Join-Path $dir 'main\console_mp.log')
        emergencyLog = (Join-Path $dir 'main\bo1_emergency.log')
        killed = $false; exitedAt = 0; exitCode = $null; crashed = $false; crashText = ''; assertText = ''
        dropped = $false; droppedAt = 0
    }
    Set-Content -LiteralPath $harnessLog -Value ("{0} client {1} pid {2}" -f (Get-Date).ToString('HH:mm:ss.fff'), $n, $proc.Id) -Encoding UTF8
    Add-Content -LiteralPath $harnessLog -Value ("launch: " + $argLine) -Encoding UTF8
    Write-ClientLog $n "pid $($proc.Id), run $dir"
    return $c
}

function Update-ClientState($c) {
    if (-not $c) { return }
    if ($c.emergencyLog -and (Test-Path -LiteralPath $c.emergencyLog)) {
        $et = Read-SharedText $c.emergencyLog
        if ($et) {
            $crash = @($et -split "`n" | Where-Object { $_ -match 'BO1_HEADLESS CRASH:' })
            if ($crash.Count -and -not $c.crashed) {
                $c.crashed = $true
                $c.crashText = ($crash -join ' | ')
                Write-ClientLog $c.n ("CRASH: " + $c.crashText)
                Write-RunLog ("client {0} CRASH: {1}" -f $c.n, $c.crashText)
            }
            $asserts = @($et -split "`n" | Where-Object { $_ -match 'BO1_HEADLESS ASSERT:' })
            if ($asserts.Count -and -not $c.assertText) {
                $c.assertText = ($asserts | Select-Object -First 8) -join ' | '
                Write-ClientLog $c.n ("client assert: " + $c.assertText)
            }
        }
    }
    if (-not $c.killed -and $c.proc.HasExited) {
        if ($null -eq $c.exitCode) {
            $c.exitCode = $c.proc.ExitCode
            $c.exitedAt = [int]((Get-Date) - $c.started).TotalSeconds
            Write-ClientLog $c.n ("exited on its own at {0}s, exit code 0x{1:X}" -f $c.exitedAt, $c.exitCode)
        }
        return
    }
    $h = Get-ClientWindow $c
    if ($h -ne [IntPtr]::Zero -and -not $c.windowAt) {
        $c.windowAt = [int]((Get-Date) - $c.started).TotalSeconds
        $col = ($c.n - 1) % 5
        $row = [math]::Floor(($c.n - 1) / 5)
        [HeadedWin]::Move($h, ($col * 660), ($row * 520))
        $c.windowRect = [HeadedWin]::Describe($h)
        Write-ClientLog $c.n ("game window (user desktop) at {0}s: {1}" -f $c.windowAt, $c.windowRect)
        Write-RunLog ("client {0} game window (user desktop) at {1}s: {2}" -f $c.n, $c.windowAt, $c.windowRect)
    }
    if (-not $c.loaded) {
        $txt = Read-SharedText $c.consoleLog
        if ($txt -match 'CL_InitCGame:\s+[0-9.]+ seconds') {
            $c.loaded = $true
            $c.loadedAt = [int]((Get-Date) - $c.started).TotalSeconds
            Write-ClientLog $c.n ("map loaded (CL_InitCGame) at {0}s" -f $c.loadedAt)
        }
    }
}

function Watch-WerFault {
    foreach ($p in @(Get-Process -Name WerFault -ErrorAction SilentlyContinue)) {
        if ($script:werBefore -contains $p.Id -or $script:werSeen.ContainsKey($p.Id)) { continue }
        $cl = (Get-CimInstance Win32_Process -Filter "ProcessId=$($p.Id)" -ErrorAction SilentlyContinue).CommandLine
        $script:werSeen[$p.Id] = $cl
        if ($cl -match '\s-p\s+(\d+)') {
            $target = [int]$Matches[1]
            foreach ($c in $script:clients.Values) {
                if ($c.proc.Id -eq $target) {
                    Write-RunLog ("WerFault for client {0} (pid {1}): killing the dialog" -f $c.n, $p.Id)
                    Write-ClientLog $c.n ("WerFault started for this pid: {0}" -f $cl)
                    try { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue } catch { }
                    break
                }
            }
        }
    }
}

function Get-ClientBySlot([int]$slot) {
    foreach ($k in $script:clients.Keys) { if ($script:clients[$k].slot -eq $slot) { return $script:clients[$k] } }
    return $null
}

function Get-PlayerRow($status, [int]$n) {
    if (-not $status) { return $null }
    foreach ($r in $status.rows) { if ($r.name -eq ('Player{0}' -f $n)) { return $r } }
    return $null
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

function Invoke-HeadedRun([string]$map) {
    $idx = Get-MapIndex $map
    $port = Get-ServerPort $map
    $logDir = Join-Path $LogRoot $map
    if (-not (Test-Path -LiteralPath $logDir)) { New-Item -ItemType Directory -Force -Path $logDir | Out-Null }
    $homeDir = Join-Path $logDir 'home'
    if (-not (Test-Path -LiteralPath $homeDir)) { New-Item -ItemType Directory -Force -Path $homeDir | Out-Null }
    $serverLog = Join-Path $logDir ("server-{0}.log" -f [DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss'))
    $srvRun = Join-Path $RunRoot "$map\server-$Platform-$RunTag"
    if (-not (Test-Path -LiteralPath $srvRun)) { New-Item -ItemType Directory -Force -Path $srvRun | Out-Null }
    $script:connectAddress = '127.0.0.1'
    if ($Platform -eq 'linux') {
        $wslIp = (& wsl.exe -e bash -lc 'hostname -I' 2>$null | Out-String).Trim().Split(' ')[0]
        if (-not $wslIp) { throw 'cannot read the WSL eth0 address (wsl hostname -I)' }
        $script:connectAddress = $wslIp
    }
    $run = @{
        map = $map; port = $port; logDir = $logDir; home = $homeDir; srvRun = $srvRun
        serverLog = $serverLog
        pidFile = (Join-Path $logDir ("server-{0}.pid" -f [DateTime]::UtcNow.Ticks))
    }
    $script:serverPort = $port
    $script:runLogPath = Join-Path $logDir 'harness.log'
    $script:serverLog = $serverLog
    $script:emergencyLog = if ($Platform -eq 'windows') { Join-Path $buildDir 'main\bo1_emergency.log' } else { '' }
    $script:serverProcess = $null
    $script:wslProcess = $null
    $script:linuxPid = 0
    $script:serverStartTime = Get-Date
    $script:serverExitCode = $null
    $script:serverExePid = 0
    $script:serverConsoleWindow = 0
    $script:fileOffsets = @{}
    $script:emergencyReset = $false
    Reset-Metrics
    $script:clients = @{}
    $script:werBefore = @(Get-Process -Name WerFault -ErrorAction SilentlyContinue | ForEach-Object { $_.Id })
    $script:werSeen = @{}
    $script:clientRunBase = New-ClientRunDir $map
    $clientGod = 0
    $clientLost = $false
    $fatal = ''
    $lobbySec = 0
    $inWorldSec = 0
    $rssStart = 0; $rssEnd = 0; $rssPeak = 0
    $maxPlayers = 0
    $finalStatus = $null
    $sampleLines = New-Object System.Collections.ArrayList
    $runStarted = Get-Date
    $samplePath = Join-Path $logDir 'samples.txt'
    $desktopLock = [HeadedWin]::InputDesktopName()
    Write-RunLog ("=== $map ($Platform) HEADED, port $port, $Players players, $Minutes min, slots $ServerSlots, connect $($script:connectAddress)")
    Write-RunLog ("input desktop at start: '$desktopLock' (headed windows are on the Default desktop only)")

    try {
        # Task 79: the Windows server and clients load mods from build-dist\Release\mods,
        # which a build copies from the repository. A harness run on an older build-dist
        # would otherwise use an old task8shots (the anim/dog test switches live there), and
        # a Linux server reads the repository mods, so sync the test mod before every run.
        $modSrc = Join-Path $repo 'mods\task8shots'
        $modDst = Join-Path $buildDir 'mods\task8shots'
        if (Test-Path -LiteralPath $modSrc) {
            if (-not (Test-Path -LiteralPath $modDst)) { New-Item -ItemType Directory -Force -Path $modDst | Out-Null }
            Copy-Item -Path (Join-Path $modSrc '*') -Destination $modDst -Recurse -Force
            Write-RunLog ("task8shots mod synced: $modSrc -> $modDst")
        }
        Start-Server $run
        $ready = Wait-MapReady $run 240
        if ($DropClientAtSec -gt 0) {
            # Task 79 drop cell. sv_timeout 3 is not armed during the ten-client load
            # (a loading client can be silent for >3 s); it is set over the server
            # console at the drop second, right before the process kill.
            Write-RunLog ("drop cell: client {0} is killed at in-world {1}s; sv_timeout 3 / sv_zombietime 0 are set over the server console just before the kill" -f $DropClientN, $DropClientAtSec)
        }
        # Keep the round closed until every client is loaded and god is on. A dvar change is
        # read by getnumexpectedplayers each time _load_common polls, so lowering it later starts
        # round 1 with ten protected players and no spawn window.
        #
        # Task 79 4/8-player cells: Players+1 keeps the clients as spectators and blocks the
        # round/getplayers() count (measured on SNN 4p: task8_strict_wait n=0/5, all four
        # ss=spectator). A 4- or 8-player cell starts the gate at Players instead; the clients
        # spawn first and /god (god cells) is typed after the spawn proof.
        $spawnFirst = ($Players -le 8) -or $SpawnFirst
        $skipLobbyGod = ($NoGod -or $spawnFirst)
        $gateMin = if ($spawnFirst) { $Players } else { $Players + 1 }
        Send-Server "set bo1_roundminplayers $gateMin"
        Start-Sleep -Seconds 1
        [void](Pump-ServerText)
        Write-RunLog ("roundminplayers set to $gateMin (" + $(if ($spawnFirst) { "$Players-player spawn-first, no +1 gate" } else { 'strict gate closed' }) + ") over the server console")
        if ($AnimStallMs -gt 0) {
            Send-Server "set bo1_animstall_ms $AnimStallMs"
            Send-Server "set bo1_animstall_hold_ms 2000"
            Start-Sleep -Milliseconds 300
            [void](Pump-ServerText)
            Write-RunLog ("animstall sampler: bo1_animstall_ms=$AnimStallMs hold_ms=2000 (server log bo1_animstall lines)")
        }
        $deferredDogSet = $null
        if ($ServerSets) {
            foreach ($pair in ($ServerSets -split ',')) {
                $setting = $pair.Trim()
                if (-not $setting) { continue }
                if ($spawnFirst -and $setting -match '^task8_force_dogs\s') {
                    # Spawn-first 4p: hold the forced dog wave until all four are in-world
                    # (and god is on for the god cell), otherwise the dogs can spawn while the
                    # clients are still spectators/loading.
                    $deferredDogSet = $setting
                    continue
                }
                Send-Server ("set " + $setting)
            }
            Start-Sleep -Milliseconds 300
            [void](Pump-ServerText)
            Write-RunLog ("server dvars applied (task 79): $ServerSets" +
                $(if ($deferredDogSet) { " (deferred: $deferredDogSet)" } else { '' }))
        }
        Send-Server 'dvardump task8_strict_wait'
        Start-Sleep -Milliseconds 200
        [void](Pump-ServerText)
        Write-RunLog 'strictgate: bo1_strict_wait 1; the task8shots spawn gate waits for all ten'
        $rssStart = Get-ServerRssMb
        $rssPeak = $rssStart
        Write-RunLog ("server ready, map $($ready.map), rss $rssStart MB")

        $clientStart = Get-Date
        for ($n = 1; $n -le $Players; ++$n) {
            if ($n -gt 1) { Start-Sleep -Seconds $StartStaggerSec }
            $script:clients[$n] = Start-HeadedClient $map $n $null
        }
        Write-RunLog ("all $Players headed client launches issued after {0} s" -f [int]((Get-Date) - $clientStart).TotalSeconds)

        $lobbyDeadline = (Get-Date).AddSeconds($LobbyTimeoutSec)
        $lastStatus = $null
        $lastStatusAt = [DateTime]::MinValue
        $lastGodTry = @{}
        $loadedAll = $false
        $godAll = $false
        while ((Get-Date) -lt $lobbyDeadline) {
            [void](Pump-ServerText)
            if (-not (Get-ServerAlive)) { $fatal = 'server exited during the lobby'; break }
            foreach ($k in @($script:clients.Keys)) {
                Update-ClientState $script:clients[$k]
                if ($script:clients[$k].crashed) {
                    $fatal = ("client {0} crashed during the lobby: {1}" -f $k, $script:clients[$k].crashText)
                    $clientLost = $true
                    break
                }
                if ($script:clients[$k].exitCode -ne $null -and -not $script:clients[$k].killed) {
                    $fatal = ("client {0} exited during the lobby at {1}s (exit 0x{2:X})" -f $k, $script:clients[$k].exitedAt, $script:clients[$k].exitCode)
                    $clientLost = $true
                    break
                }
            }
            Watch-WerFault
            if ($fatal) { break }
            if (((Get-Date) - $lastStatusAt).TotalSeconds -ge 5) {
                $lastStatus = Request-Status 10
                $lastStatusAt = Get-Date
                if ($lastStatus -and $lastStatus.players -gt $maxPlayers) { $maxPlayers = $lastStatus.players }
                if ($lastStatus) {
                    foreach ($r in $lastStatus.rows) {
                        if ($r.name -match '^Player(\d+)$') {
                            $nn = [int]$Matches[1]
                            if ($script:clients.ContainsKey($nn)) { $script:clients[$nn].slot = $r.num }
                        }
                    }
                }
            }
            # Task 79 10p normal path: start godAll TRUE, exactly like the pre-59bc722
            # code. A client that already has godDone=true skips the block below, so
            # initializing this to $skipLobbyGod (false on the 10p path) made the gate
            # impossible to satisfy: the clients got their /god lines and the loop still
            # ran to the 900 s lobby timeout (godAll=False, godOn=10, statusPlayers=10).
            # The spawn-first/NoGod paths still skip the god requirement through the
            # `-not $skipLobbyGod` guard below, so $true is correct for every path.
            $loadedAll = $true; $godAll = $true
            foreach ($k in @($script:clients.Keys | Sort-Object)) {
                $c = $script:clients[$k]
                if (-not $c.loaded) {
                    if (((Get-Date) - $c.started).TotalSeconds -gt $LoadTimeoutSec) {
                        $fatal = ("client {0} did not load within {1} s (window {2}, log {3})" -f $k, $LoadTimeoutSec, $c.windowAt, $c.consoleLog)
                        break
                    }
                    $loadedAll = $false
                }
                if (-not $skipLobbyGod -and -not $c.godDone) {
                    $row = Get-PlayerRow $lastStatus $k
                    if (-not $row) { $godAll = $false; continue }
                    if ($row.num -ge 0) { $c.slot = $row.num }
                    if ($c.slot -ge 0 -and $script:metrics.godOn.ContainsKey($c.slot)) {
                        $c.godDone = $true
                        Write-ClientLog $k "god already on for slot $($c.slot)"
                    }
                    elseif ($c.loaded -and $c.window -and $c.slot -ge 0) {
                        $last = if ($lastGodTry.ContainsKey($k)) { $lastGodTry[$k] } else { [DateTime]::MinValue }
                        if (((Get-Date) - $last).TotalSeconds -ge 3) {
                            $lastGodTry[$k] = Get-Date
                            if ($c.godAttempts -ge $GodRetries) {
                                $fatal = ("client {0} (slot {1}) did not get a bo1_god on line after {2} attempts" -f $k, $c.slot, $c.godAttempts)
                                break
                            }
                            [void](Invoke-God $c)
                            [void](Pump-ServerText)
                            if ($script:metrics.godOn.ContainsKey($c.slot)) { $c.godDone = $true }
                        }
                    }
                    if (-not $c.godDone) { $godAll = $false }
                }
            }
            if ($fatal) { break }
            $scores = 0
            if ($lastStatus) { $scores = @($lastStatus.rows | Where-Object { $_.score -ge 500 }).Count }
            if ($loadedAll -and $godAll -and $lastStatus -and $lastStatus.players -ge $Players) {
                Write-RunLog ("lobby ready: {0} clients loaded, {1} god-on lines, status {2} rows, rss {3} MB" -f
                    $Players, $script:metrics.godOn.Count, $lastStatus.players, (Get-ServerRssMb))
                break
            }
            Start-Sleep -Seconds 1
        }
        $lobbySec = [int]((Get-Date) - $clientStart).TotalSeconds
        if (-not $fatal -and (-not $loadedAll -or -not $godAll)) {
            $fatal = ("lobby did not complete in {0} s (loadedAll={1}, godAll={2}, godOn={3}, statusPlayers={4})" -f
                $LobbyTimeoutSec, $loadedAll, $godAll, $script:metrics.godOn.Count, $(if ($lastStatus) { $lastStatus.players } else { -1 }))
        }
        if ($fatal) { throw $fatal }

        # every loaded player must have its own god-on line (not in the non-god bite cell
        # and not in the 4p spawn-first path, where /god is typed after the spawn proof)
        if (-not $NoGod -and -not $spawnFirst) {
            foreach ($k in $script:clients.Keys) {
                $c = $script:clients[$k]
                if ($c.slot -lt 0 -or -not $script:metrics.godOn.ContainsKey($c.slot)) {
                    throw ("god mode missing for Player{0} (slot {1})" -f $k, $c.slot)
                }
            }
        }
        Write-RunLog ("lobby complete in {0} s: {1} players, {2} god-on lines, rss {3} MB" -f
            $lobbySec, $lastStatus.players, $script:metrics.godOn.Count, (Get-ServerRssMb))

        # Every player has its god-on line now. Open the strict expected-player gate by
        # lowering the live minimum to ten; the task8shots spawn function then sees the
        # retail all_players_connected flag and spawns all ten at once.
        Send-Server "set bo1_roundminplayers $Players"
        Start-Sleep -Milliseconds 300
        [void](Pump-ServerText)
        Send-Server 'dvardump task8_strict_wait'
        Start-Sleep -Milliseconds 200
        [void](Pump-ServerText)
        if ($spawnFirst) {
            Write-RunLog ("$Players-player spawn-first: roundminplayers already $Players; waiting for the $Players spawns")
        } else {
            Write-RunLog ("strictgate open: roundminplayers lowered to $Players after ten god-on lines")
        }

        # The gate is open; the task8shots spawn function spawns all ten together.
        Start-Sleep -Seconds 1
        [void](Pump-ServerText)
        Write-RunLog ("waiting for the ten spawns after the strict gate opened")

        $spawnDeadline = (Get-Date).AddSeconds(90)
        $spawnStatus = $null
        while ((Get-Date) -lt $spawnDeadline) {
            [void](Pump-ServerText)
            $spawnStatus = Request-Status 10
            if ($spawnStatus) {
                $allRows = @($spawnStatus.rows | Where-Object { $_.name -match '^Player\d+$' -and $_.score -ge 500 })
                if ($allRows.Count -ge $Players) { break }
            }
            foreach ($k in @($script:clients.Keys)) {
                Update-ClientState $script:clients[$k]
                if ($script:clients[$k].crashed) {
                    throw ("client {0} crashed while spawning: {1}" -f $k, $script:clients[$k].crashText)
                }
                if ($script:clients[$k].exitCode -ne $null -and -not $script:clients[$k].killed) {
                    throw ("client {0} exited while spawning (exit 0x{1:X})" -f $k, $script:clients[$k].exitCode)
                }
            }
            Watch-WerFault
            Start-Sleep -Seconds 2
        }
        if (-not $spawnStatus -or @($spawnStatus.rows | Where-Object { $_.name -match '^Player\d+$' -and $_.score -ge 500 }).Count -lt $Players) {
            throw ("only {0}/{1} players spawned after the round gate opened" -f
                $(if ($spawnStatus) { @($spawnStatus.rows | Where-Object { $_.name -match '^Player\d+$' -and $_.score -ge 500 }).Count } else { 0 }), $Players)
        }
        $maxPlayers = [math]::Max($maxPlayers, $spawnStatus.players)

        if ($spawnFirst -and -not $NoGod) {
            # Spawn-first 4p: the round is running and the four clients are in-world; type /god
            # into each real client now. This avoids the pre-spawn spectator state where the
            # Players+1 gate kept them out of the round.
            $postGodAttempts = @{}
            $postGodDeadline = (Get-Date).AddSeconds(120)
            $allGod = $false
            while ((Get-Date) -lt $postGodDeadline) {
                [void](Pump-ServerText)
                $st = Request-Status 10
                if ($st) {
                    foreach ($r in $st.rows) {
                        if ($r.name -match '^Player(\d+)$') {
                            $nn = [int]$Matches[1]
                            if ($script:clients.ContainsKey($nn)) { $script:clients[$nn].slot = $r.num }
                        }
                    }
                }
                $allGod = $true
                foreach ($k in @($script:clients.Keys | Sort-Object)) {
                    $c = $script:clients[$k]
                    if ($c.slot -ge 0 -and $script:metrics.godOn.ContainsKey($c.slot)) { $c.godDone = $true }
                    if (-not $c.godDone) {
                        $allGod = $false
                        $last = if ($postGodAttempts.ContainsKey($k)) { $postGodAttempts[$k] } else { [DateTime]::MinValue }
                        if (((Get-Date) - $last).TotalSeconds -ge 3 -and $c.window) {
                            $postGodAttempts[$k] = Get-Date
                            [void](Invoke-God $c)
                            [void](Pump-ServerText)
                            if ($c.slot -ge 0 -and $script:metrics.godOn.ContainsKey($c.slot)) { $c.godDone = $true }
                        }
                    }
                }
                if ($allGod) { break }
                Start-Sleep -Seconds 1
            }
            if (-not $allGod) {
                throw ("post-spawn god missing: godOn={0} clients={1}" -f $script:metrics.godOn.Count,
                    (($script:clients.Values | ForEach-Object { "P$($_.n):slot=$($_.slot):done=$($_.godDone)" }) -join ','))
            }
            Write-RunLog ("post-spawn god: {0}/{1} on after the $Players-player spawn" -f $script:metrics.godOn.Count, $Players)
        }
        if ($deferredDogSet) {
            Send-Server ("set " + $deferredDogSet)
            Start-Sleep -Milliseconds 500
            [void](Pump-ServerText)
            Write-RunLog ("deferred dog set applied after the spawn proof: $deferredDogSet")
        }
        Write-RunLog ("all $Players players spawned; starting the in-world clock")

        # ---- in-world soak
        $inWorldStart = Get-Date
        $lastSample = $inWorldStart
        $sampleIndex = 0
        $killDone = $false
        $dropDone = $false
        $droppedClient = 0
        $shotsTaken = 0
        $shotDir = Join-Path $logDir 'shots'
        if ($KillAtSec -gt 0 -and $ShotCount -gt 0) {
            New-Item -ItemType Directory -Force -Path $shotDir | Out-Null
        }
        while ($true) {
            $elapsed = ((Get-Date) - $inWorldStart).TotalSeconds
            if ($elapsed -ge ($Minutes * 60)) { break }
            if ($KillAtSec -gt 0 -and -not $killDone -and $elapsed -ge $KillAtSec) {
                $killDone = $true
                Write-RunLog ("kill switch at t={0:N0}s: server test client joins (fight, bowie_knife_zm, firerange 80, god); slots {1}" -f $elapsed, $ServerSlots)
                Send-Server 'set bo1_testclient 1'
                Send-Server 'set bo1_testclient_fight 1'
                Send-Server 'set bo1_testclient_knife bowie_knife_zm'
                Send-Server 'set bo1_testclient_firerange 80'
                Send-Server 'set bo1_testclient_god 1'
                Send-Server 'set bo1_testclient_watchkill 0'
                Start-Sleep -Milliseconds 500
                [void](Pump-ServerText)
                if ($ShotCount -gt 0) {
                    Write-RunLog ("kill capture: waiting {0}s, then {1} batches every {2}s, client {3}" -f
                        $ShotDelaySec, $ShotCount, $ShotEverySec, $(if ($ShotClient -gt 0) { $ShotClient } else { 'all' }))
                    Start-Sleep -Seconds $ShotDelaySec
                    for ($b = 0; $b -lt $ShotCount; ++$b) {
                        [void](Pump-ServerText)
                        if (-not (Get-ServerAlive)) { $fatal = 'server exited during the kill capture'; break }
                        foreach ($k in @($script:clients.Keys)) {
                            $c = $script:clients[$k]
                            if ($c.proc.HasExited -and -not $c.killed) {
                                $fatal = ("client {0} exited during the kill capture at {1:N0} s (exit 0x{2:X})" -f $k, $elapsed, $c.exitCode)
                                $clientLost = $true
                                break
                            }
                        }
                        if ($fatal) { break }
                        $targets = @()
                        if ($ShotClient -gt 0) {
                            if ($script:clients.ContainsKey($ShotClient)) { $targets = @($script:clients[$ShotClient]) }
                        }
                        else {
                            $targets = @($script:clients.Values)
                        }
                        foreach ($c in $targets) {
                            if ($c -and -not $c.proc.HasExited) {
                                $path = Join-Path $shotDir ("kill-{0:D2}-client{1:D2}.png" -f $b, $c.n)
                                if (Save-ClientShot $c $path) { ++$shotsTaken }
                            }
                        }
                        Start-Sleep -Seconds $ShotEverySec
                    }
                    [void](Pump-ServerText)
                    Write-RunLog ("kill capture done: {0} shots, deadactors={1}" -f $shotsTaken, $script:metrics.deadactors)
                    if ($fatal) { break }
                }
            }
            if ($DropClientAtSec -gt 0 -and -not $dropDone -and $elapsed -ge $DropClientAtSec) {
                $dropDone = $true
                if (-not $script:clients.ContainsKey($DropClientN)) {
                    $fatal = ("DropClientN {0} has no client" -f $DropClientN)
                }
                elseif ($script:clients[$DropClientN].proc.HasExited) {
                    $fatal = ("drop client {0} already exited" -f $DropClientN)
                }
                else {
                    $dc = $script:clients[$DropClientN]
                    $dropStart = Get-Date
                    $ds = $null
                    $timeoutLine = ''
                    Write-RunLog ("drop switch at t={0:N0}s: set sv_timeout 3 + sv_zombietime 0 on the server, then kill client {1}" -f $elapsed, $DropClientN)
                    Send-Server 'set sv_timeout 3'
                    Send-Server 'set sv_zombietime 0'
                    Start-Sleep -Milliseconds 300
                    [void](Pump-ServerText)
                    Write-RunLog ("drop cell armed: kill client {0} (pid {1}, slot {2}) with Stop-Process -Force" -f
                        $DropClientN, $dc.proc.Id, $dc.slot)
                    try {
                        Stop-Process -Id $dc.proc.Id -Force -ErrorAction Stop
                        $dc.killed = $true
                        $dc.dropped = $true
                        $dc.droppedAt = [int]$elapsed
                        Write-ClientLog $dc.n ("intentional drop: Stop-Process -Force at in-world {0}s (slot {1}); server sv_timeout 3" -f
                            [int]$elapsed, $dc.slot)
                    }
                    catch {
                        $fatal = ("Stop-Process for drop client {0} failed: {1}" -f $DropClientN, $_.Exception.Message)
                    }
                    if (-not $fatal) {
                        # The killed client stops answering; sv_timeout 3 frees the slot.
                        # Give the server ~10 s and poll status after the timeout can fire.
                        $deadline = (Get-Date).AddSeconds(10)
                        while ((Get-Date) -lt $deadline) {
                            Start-Sleep -Milliseconds 500
                            $chunk = Pump-ServerText
                            if ($chunk -match 'EXE_TIMEDOUT') {
                                $hit = @($chunk -split "`n" | Where-Object { $_ -match 'EXE_TIMEDOUT' } | Select-Object -Last 1)
                                if ($hit.Count -and $hit[0].Trim()) { $timeoutLine = $hit[0].Trim() }
                            }
                            if (((Get-Date) - $dropStart).TotalSeconds -ge 4) {
                                $ds = Request-Status 8
                                if ($ds -and $ds.players -le ($Players - 1)) {
                                    $droppedClient = $DropClientN
                                    break
                                }
                            }
                        }
                        if ($droppedClient -gt 0) {
                            if (-not $timeoutLine) {
                                $recent = Get-LogTail $script:serverLog 262144
                                $hit = @($recent -split "`n" | Where-Object { $_ -match 'EXE_TIMEDOUT' } | Select-Object -Last 1)
                                if ($hit.Count -and $hit[0].Trim()) { $timeoutLine = $hit[0].Trim() }
                            }
                            Write-RunLog ("drop verified: client {0} timed out, status players={1}; server line: {2}" -f
                                $DropClientN, $(if ($ds) { $ds.players } else { -1 }), $(if ($timeoutLine) { $timeoutLine } else { 'not found in the log tail' }))
                        }
                        else {
                            $fatal = ("client {0} did not time out within 10 s after Stop-Process (status players={1})" -f
                                $DropClientN, $(if ($ds) { $ds.players } else { -1 }))
                        }
                    }
                }
                if ($fatal) { break }
            }
            foreach ($k in @($script:clients.Keys)) {
                Update-ClientState $script:clients[$k]
                if ($script:clients[$k].crashed) {
                    $fatal = ("client {0} crashed during the in-world soak at {1:N0} s: {2}" -f $k, $elapsed, $script:clients[$k].crashText)
                    $clientLost = $true
                    break
                }
                if ($script:clients[$k].exitCode -ne $null -and -not $script:clients[$k].killed) {
                    $fatal = ("client {0} exited during the in-world soak at {1:N0} s (exit 0x{2:X})" -f $k, $elapsed, $script:clients[$k].exitCode)
                    $clientLost = $true
                    break
                }
            }
            Watch-WerFault
            if ($fatal) { break }
            if (-not (Get-ServerAlive)) { $fatal = 'server exited during the in-world soak'; break }
            $sleep = [int][math]::Min($SampleSec, [math]::Max(1, ($Minutes * 60) - $elapsed))
            # A long sample interval must not swallow the drop second (a 2-minute cell
            # with SampleSec 120 would otherwise never reach the drop branch).
            if ($DropClientAtSec -gt 0 -and -not $dropDone) {
                $untilDrop = [int][math]::Ceiling($DropClientAtSec - $elapsed)
                if ($untilDrop -ge 1 -and $untilDrop -lt $sleep) { $sleep = $untilDrop }
            }
            Start-Sleep -Seconds $sleep
            $elapsed = ((Get-Date) - $inWorldStart).TotalSeconds
            $sampleIndex++
            $preLen = 0
            if (Test-Path -LiteralPath $script:serverLog) { $preLen = (Get-Item -LiteralPath $script:serverLog).Length }
            $st = Request-Status 12
            $postLen = $preLen
            if (Test-Path -LiteralPath $script:serverLog) { $postLen = (Get-Item -LiteralPath $script:serverLog).Length }
            if ($postLen -le $preLen) {
                $fatal = ("server unresponsive: no status output for {0:N0} s (log stopped at {1} bytes)" -f $elapsed, $postLen)
                break
            }
            if ($st -and $st.players -gt $maxPlayers) { $maxPlayers = $st.players }
            $rss = Get-ServerRssMb
            if ($rss -gt $rssPeak) { $rssPeak = $rss }
            $m = $script:metrics
            $assertSites = (($m.assertSites.GetEnumerator() | Sort-Object Name | ForEach-Object { '{0}={1}' -f $_.Key, $_.Value }) -join ',')
            $line = ("SAMPLE;platform={0};map={1};headed=1;t={2:N1};players={3};god={4};deaths={5};deadactors={6};ec={7};zt={8};rn={9};comerr={10};asserts={11};sites={12};rss={13};utc={14}" -f
                $Platform, $map, $elapsed, $(if ($st) { $st.players } else { -1 }), $m.godOn.Count, $m.deaths, $m.deadactors, $m.zombieEc, $m.zombieZt,
                $m.roundMax, $m.comErrors, $m.assertTotal, $assertSites, $rss,
                (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ'))
            [void]$sampleLines.Add($line)
            Add-Content -LiteralPath $samplePath -Value $line -Encoding UTF8
            Write-RunLog ("sample t={0:N0}s players={1} god={2} ec={3} rn={4} deaths={5} deadactors={6} comerr={7} asserts={8} rss={9}MB" -f
                $elapsed, $(if ($st) { $st.players } else { -1 }), $m.godOn.Count, $m.zombieEc, $m.roundMax,
                $m.deaths, $m.deadactors, $m.comErrors, $m.assertTotal, $rss)
        }
        $inWorldSec = [int]((Get-Date) - $inWorldStart).TotalSeconds
        if (-not $fatal -and $inWorldSec -lt ($Minutes * 60 - 5)) {
            $fatal = ("in-world soak lasted only {0} s of {1}" -f $inWorldSec, $Minutes * 60)
        }

        # ---- final evidence
        $expectedPlayers = $Players
        if ($droppedClient -gt 0 -and $AllowClientDrop) { $expectedPlayers = $Players - 1 }
        if (-not $fatal -and $DropClientAtSec -gt 0 -and $AllowClientDrop -and $droppedClient -le 0) {
            $fatal = 'AllowClientDrop requested but no client drop was verified'
        }
        if (-not $fatal -or (Get-ServerAlive)) {
            $finalStatus = Request-Status 15
            # The server can be in a multi-second hitch at the end; Request-Status may then
            # see a partial status table (task 73 run 2: 4 rows while the log's last table
            # had all 10). Fall back to the last complete table in the log tail; a real drop
            # still shows fewer players there.
            if (-not $finalStatus -or $finalStatus.players -lt $expectedPlayers) {
                $tailStatus = Get-StatusBlock (Read-Tail $script:serverLog 1048576)
                if ($tailStatus -and $tailStatus.players -ge $expectedPlayers) {
                    Write-RunLog ("final status fallback: Request-Status saw {0} players; log tail has {1}" -f
                        $(if ($finalStatus) { $finalStatus.players } else { -1 }), $tailStatus.players)
                    $finalStatus = $tailStatus
                }
            }
            if (-not $finalStatus) { if (-not $fatal) { $fatal = 'final status did not answer' } }
            elseif (-not $fatal -and $finalStatus.players -lt $expectedPlayers) {
                $fatal = ("final status has {0} players, expected {1}" -f $finalStatus.players, $expectedPlayers)
            }
        }
        $rssEnd = Get-ServerRssMb
        if ($rssEnd -gt $rssPeak) { $rssPeak = $rssEnd }
        [void](Pump-ServerText)
        if ($KillAtSec -gt 0) {
            Set-Content -LiteralPath (Join-Path $logDir 'deadactors.txt') -Value @($script:metrics.deadactorLines) -Encoding UTF8
            Write-RunLog ("kill evidence: {0} bo1_deadactor line(s), {1} shot(s) -> {2}" -f
                $script:metrics.deadactors, $shotsTaken, $logDir)
        }

        for ($n = 1; $n -le $Players; ++$n) {
            $c = $script:clients[$n]
            $txt = Read-SharedText $c.consoleLog
            if ($txt -match 'bo1_pureclient') { } else { }
        }
        if (-not $fatal -and -not $NoGod -and $script:metrics.godOff -gt 0) {
            $fatal = ("a god command toggled god mode off ({0} off lines)" -f $script:metrics.godOff)
        }
        if (-not $fatal -and -not $NoGod -and $script:metrics.deaths -gt 0) { $fatal = ("{0} player death(s) in the server log" -f $script:metrics.deaths) }
        if (-not $fatal -and $script:metrics.comErrors -gt 0) { $fatal = ("{0} Com_ERROR line(s)" -f $script:metrics.comErrors) }
        if (-not $fatal -and $script:metrics.crashes -gt 0) { $fatal = ("{0} crash line(s)" -f $script:metrics.crashes) }
        if (-not $fatal -and $script:metrics.assertTotal -gt 0) { $fatal = ("{0} assert(s) on the server" -f $script:metrics.assertTotal) }
        if (-not $fatal -and $KillAtSec -gt 0 -and $script:metrics.deadactors -lt 1) {
            $fatal = 'kill run produced no bo1_deadactor line (the server test client did not kill a zombie)'
        }

        Stop-Server
        if (-not $fatal -and $null -ne $script:serverExitCode -and $script:serverExitCode -ne 0) {
            $fatal = ("server exit code {0}" -f $script:serverExitCode)
        }
    }
    catch {
        $fatal = $_.Exception.Message
        Write-RunLog ("FAIL: " + $fatal)
    }
    finally {
        # keep the clients' logs before anything can reuse the run folders
        for ($n = 1; $n -le $Players; ++$n) {
            if (-not $script:clients.ContainsKey($n)) { continue }
            $c = $script:clients[$n]
            try { Update-ClientState $c } catch { }
        }
        if (-not $KeepProcesses) {
            foreach ($k in @($script:clients.Keys)) {
                $c = $script:clients[$k]
                if ($c -and -not $c.proc.HasExited) {
                    try { Stop-Process -Id $c.proc.Id -Force -ErrorAction SilentlyContinue } catch { }
                    $c.killed = $true
                }
            }
            Stop-Server
        }
        foreach ($k in @($script:clients.Keys)) {
            try { Save-ClientEvidence $script:clients[$k] } catch { Write-RunLog ("evidence copy failed for client {0}: {1}" -f $k, $_.Exception.Message) }
        }
    }

    $verdict = 'PASS'
    if ($fatal) { $verdict = 'FAIL' }
    $m = $script:metrics
    $sites = (($m.assertSites.GetEnumerator() | Sort-Object Name | ForEach-Object { '{0}={1}' -f $_.Key, $_.Value }) -join ',')
    if (-not $sites) { $sites = 'none' }
    $windows = @($script:clients.Values | Where-Object { $_.windowAt -gt 0 }).Count
    $clientGod = $m.godOn.Count
    $clientAsserts = @($script:clients.Values | Where-Object { $_.assertText }).Count
    $clientCrashes = @($script:clients.Values | Where-Object { $_.crashed }).Count
    $inWorldMin = [math]::Round($inWorldSec / 60.0, 1)
    $result = [ordered]@{
        platform = $Platform; map = $map; verdict = $verdict; headed = 1; minutes = $Minutes; players = $Players
        server_mode = $(if ($StockServer) { 'stock' } else { 'dedicated' })
        slots = $ServerSlots; lobby_sec = $lobbySec; inworld_min = $inWorldMin; windows = $windows
        max_players = $maxPlayers; deaths_engine = $m.deaths; com_errors = $m.comErrors; crashes = $m.crashes
        asserts = $m.assertTotal; assert_sites = $sites; god_on = $m.godOn.Count; god_off = $m.godOff
        client_god = $clientGod; client_asserts = $clientAsserts; client_crashes = $clientCrashes; getnum_max = $m.getnumMax; zombies_max = $m.zombieEcMax; zombie_total = $m.zombieZtMax
        round = $m.roundMax; rss_start_mb = $rssStart; rss_end_mb = $rssEnd; rss_peak_mb = $rssPeak
        zombie_deadactors = $m.deadactors; kill_at_sec = $KillAtSec; shots = $shotsTaken
        server_exit = $(if ($null -eq $script:serverExitCode) { 'n/a' } else { $script:serverExitCode })
        error = ($fatal -replace ';', ','); utc = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
        logdir = $logDir; runroot = $script:clientRunBase; server_log = $script:serverLog
    }
    if ($DropClientAtSec -gt 0) {
        $result['drop_at_sec'] = $DropClientAtSec
        $result['drop_client'] = $DropClientN
    }
    if ($NoGod) { $result['nogod'] = 1 }
    if ($droppedClient -gt 0) {
        $result['dropped_client'] = $droppedClient
        $result['allow_client_drop'] = [int][bool]$AllowClientDrop
        $result['expected_players'] = $expectedPlayers
    }
    $line = 'RESULT;' + (($result.GetEnumerator() | ForEach-Object { '{0}={1}' -f $_.Key, $_.Value }) -join ';')
    Add-Content -LiteralPath $ResultFile -Value $line -Encoding ASCII
    Set-Content -LiteralPath (Join-Path $logDir 'summary.txt') -Value ($result.GetEnumerator() | ForEach-Object { '{0}={1}' -f $_.Key, $_.Value }) -Encoding UTF8
    Write-RunLog ("$verdict $map ($Platform) HEADED: windows=$windows/$Players lobby=$($lobbySec)s inworld=$inWorldMin min deaths=$($m.deaths) deadactors=$($m.deadactors) comerr=$($m.comErrors) asserts=$($m.assertTotal) god=$($m.godOn.Count)/off=$($m.godOff) rss=$rssStart/$rssEnd/$rssPeak MB error='$fatal'")
    return $result
}

function Save-ClientEvidence($c) {
    if (-not $c) { return }
    $dest = Join-Path $LogRoot ('clients\client{0:D2}' -f $c.n)
    if (-not (Test-Path -LiteralPath $dest)) { New-Item -ItemType Directory -Force -Path $dest | Out-Null }
    if (Test-Path -LiteralPath $c.consoleLog) { Copy-Item -LiteralPath $c.consoleLog -Destination (Join-Path $dest 'console_mp.log') -Force }
    if (Test-Path -LiteralPath $c.emergencyLog) { Copy-Item -LiteralPath $c.emergencyLog -Destination (Join-Path $dest 'bo1_emergency.log') -Force }
    $h = $c.harnessLog
    if ($h -and (Test-Path -LiteralPath $h)) { Copy-Item -LiteralPath $h -Destination (Join-Path $dest 'harness.log') -Force }
    $exitText = if ($null -ne $c.exitCode) { ('0x{0:X}' -f $c.exitCode) } else { 'running' }
    $summary = @(
        "client=$($c.n)",
        "pid=$($c.proc.Id)",
        "run_dir=$($c.runDir)",
        "window_at_sec=$($c.windowAt)",
        "window=$($c.windowRect)",
        "loaded=$($c.loaded)",
        "loaded_at_sec=$($c.loadedAt)",
        "god_slot=$($c.slot)",
        "god_done=$($c.godDone)",
        "god_attempts=$($c.godAttempts)",
        "crashed=$($c.crashed)",
        "crash=$($c.crashText)",
        "client_assert=$($c.assertText)",
        "killed_by_harness=$($c.killed)",
        "intentionally_dropped=$($c.dropped)",
        "dropped_at_sec=$($c.droppedAt)",
        "exit_code=$exitText",
        "exited_at_sec=$($c.exitedAt)"
    )
    Set-Content -LiteralPath (Join-Path $dest 'summary.txt') -Value $summary -Encoding UTF8
    # Application Error 1000 for this PID
    $events = @(Get-WinEvent -FilterHashtable @{ LogName = 'Application'; Id = 1000; StartTime = $c.started.AddSeconds(-5) } -ErrorAction SilentlyContinue |
            Where-Object { $_.Message -match 'BO1Zombies' })
    $evLines = New-Object System.Collections.ArrayList
    foreach ($e in $events) {
        if ($e.Message -match 'Faulting process id: 0x([0-9a-fA-F]+)' -and [Convert]::ToInt32($Matches[1], 16) -eq $c.proc.Id) {
            [void]$evLines.Add(('{0} {1}' -f $e.TimeCreated, ($e.Message -split "`r?`n" | Where-Object { $_ -match 'Faulting module name|Exception code|Fault offset' }) -join ' | '))
        }
    }
    if ($evLines.Count) { Set-Content -LiteralPath (Join-Path $dest 'application-error.txt') -Value $evLines -Encoding UTF8 }
    # decisive engine lines
    if (Test-Path -LiteralPath $c.consoleLog) {
        $decisive = @(Select-String -LiteralPath $c.consoleLog -Pattern 'Com_ERROR|BO1_HEADLESS|script runtime error|Exceeded limit|CL_InitCGame|bo1_pureclient|bo1_god|GAME_GODMODE|unknown command|Unknown command' -ErrorAction SilentlyContinue |
                Select-Object -First 200 | ForEach-Object { "$($_.LineNumber): $($_.Line)" })
        Set-Content -LiteralPath (Join-Path $dest 'decisive.txt') -Value $decisive -Encoding UTF8
    }
}

# ---------------------------------------------------------------- main

$mapList = @($Maps.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
if ($mapList.Count -eq 0) { throw 'no maps given' }
foreach ($map in $mapList) {
    if ($allMaps -notcontains $map) { Write-Warning "map '$map' is not in the HTA map list; using port offset 1" }
}

$summary = New-Object System.Collections.ArrayList
foreach ($map in $mapList) {
    $r = Invoke-HeadedRun $map
    [void]$summary.Add($r)
}

Write-Host ''
Write-Host "=== $Platform headed results (this invocation)"
foreach ($r in $summary) {
    Write-Host ("{0,-24} {1}  windows {2}/{3}  lobby {4,4}s  in-world {5,5} min  players {6}/{7}  god {8}  deaths {9}  errors {10}  asserts {11}" -f
        $r.map, $r.verdict, $r.windows, $r.players, $r.lobby_sec, $r.inworld_min, $r.max_players, $r.players,
        $r.god_on, $r.deaths_engine, $r.com_errors, $r.asserts)
}
$failed = @($summary | Where-Object { $_.verdict -ne 'PASS' })
if ($failed.Count -gt 0) { exit 1 }
exit 0
