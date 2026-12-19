<#
.SYNOPSIS
  Run BO1Zombies HEADED: the game window is visible on the user's desktop (800x600
  by default, all effects off, low fps cap). For the iteration-2 screenshot runs:
  one visible client observes and takes back-buffer screenshots (+screenshotJpeg),
  the other players run headless (tools\headless.ps1).

.DESCRIPTION
  Launches build\Release\BO1Zombies.exe with the working directory build\Release
  (fs_basepath / fs_homepath / fs_cdpath pinned there, net_ip 127.0.0.1), then -Commands (a
  .cfg with +exec is the clean way to pass a long command sequence). The window
  is created by the renderer on the user's desktop - that is the point of this
  script (headless.ps1 pins the window to a private desktop instead).
  While the game runs it polls for the game window (class 'CoDBlackOps') on the
  user's desktop, for new WerFault.exe processes, and for a timeout. Then it
  prints the exit code, the decisive log lines (Com_ERROR, BO1_HEADLESS, errors),
  the Application Error events (1000) since launch, and checks that nothing under
  the game install was written.

  Exit codes: 0 quit normally; 12 crash / assert / fatal error; 20 timeout;
  10 refused to start (exe missing, another BO1Zombies from this folder runs).

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\headed.ps1 -Commands "+set bo1_zombies 1 +exec main/task4" -TimeoutSec 420 -SaveLog C:\Users\Dell\AppData\Local\Temp\opencode\task4-host.log
#>
param(
    # + commands for the exe, e.g. "+set bo1_zombies 1 +exec main/task4"
    [Parameter(Mandatory = $true)][string]$Commands,
    # kill the process after this many seconds (0 = no timeout)
    [int]$TimeoutSec = 420,
    # window size WxH (windowed: r_fullscreen 0, r_customMode WxH; R_SetCustomResolution
    # parses it with sscanf "%ix%i", so the 'x' form is required - "800 600" silently
    # falls back to the default mode, 1024x768)
    [string]$Mode = '800x600',
    # frame cap for the visible client
    [int]$MaxFps = 30,
    # copy main\console_mp.log here after the run
    [string]$SaveLog = ''
)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$R = Join-Path $repo 'build\Release'
$exe = Join-Path $R 'BO1Zombies.exe'
$gameDirFile = Join-Path $repo 'gamedir.txt'
if (-not (Test-Path $gameDirFile)) { throw 'gamedir.txt is missing: run setup.ps1 first' }
$steamGame = (Get-Content $gameDirFile -TotalCount 1).Trim()
if (-not (Test-Path $exe)) { throw "not built: $exe" }
$running = @(Get-Process -Name BO1Zombies -ErrorAction SilentlyContinue | Where-Object { $_.Path -and ($_.Path -ieq $exe) })
if ($running.Count) { Write-Output ("REFUSED: {0} (pid {1}) is already running" -f $exe, $running[0].Id); exit 10 }

$log = Join-Path $R 'main\console_mp.log'
$t0 = Get-Date
$werBefore = @(Get-Process -Name WerFault -ErrorAction SilentlyContinue | ForEach-Object { $_.Id })
$argLine = "+set fs_basepath `"$R`" +set fs_homepath `"$R`" +set fs_cdpath `"$steamGame`" +set logfile 2 +set net_ip 127.0.0.1 +set r_fullscreen 0 +set r_customMode $Mode +set com_maxfps $MaxFps $Commands"
Write-Output "launch: BO1Zombies.exe $argLine"
Write-Output "cwd:    $R (windowed on the user's desktop)"

$proc = Start-Process -FilePath $exe -ArgumentList $argLine -WorkingDirectory $R -PassThru
$procId = $proc.Id
Write-Output "pid:    $procId"

# EnumWindows helper: this pid's visible top-level windows (the game window is created
# by the renderer on the user's desktop; class 'CoDBlackOps')
if (-not ('HWin' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class HWin {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct SI { public int cb; public string lpReserved; public string lpDesktop; public string lpTitle; public int dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags; public short wShowWindow, cbReserved2; public IntPtr lpReserved2, hStdInput, hStdOutput, hStdError; }
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr lp);
    public delegate bool EnumProc(IntPtr h, IntPtr lp);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
    public static string[] Find(uint ofPid) {
        var list = new System.Collections.Generic.List<string>();
        EnumProc cb = (h, lp) => {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p == ofPid && IsWindowVisible(h)) {
                var c = new StringBuilder(64); var t = new StringBuilder(128);
                GetClassNameW(h, c, 64); GetWindowTextW(h, t, 128);
                list.Add("hwnd=0x" + h.ToString("X") + " class='" + c + "' title='" + t + "'");
            }
            return true;
        };
        EnumWindows(cb, IntPtr.Zero);
        return list.ToArray();
    }
}
'@
}
$sw = [Diagnostics.Stopwatch]::StartNew()
$windowSeen = $false
$windowLine = ''
$werSeen = @{}
$timedOut = $false
try {
    while (-not $proc.HasExited) {
        foreach ($w in [HWin]::Find([uint32]$procId)) {
            if (-not $windowSeen) {
                $windowSeen = $true
                $windowLine = $w
                Write-Output ("game window (user's desktop) at {0} ms: {1}" -f [int]$sw.Elapsed.TotalMilliseconds, $w)
            }
        }
        foreach ($p in @(Get-Process -Name WerFault -ErrorAction SilentlyContinue)) {
            if ($werBefore -notcontains $p.Id -and -not $werSeen.ContainsKey($p.Id)) {
                $cl = (Get-CimInstance Win32_Process -Filter "ProcessId=$($p.Id)" -ErrorAction SilentlyContinue).CommandLine
                if ($cl -match '\s-p\s+(\d+)' -and [int]$Matches[1] -ne $procId) { $werBefore += $p.Id; continue }
                $werSeen[$p.Id] = [int]$sw.Elapsed.TotalMilliseconds
                Write-Output ("WerFault.exe started (pid {0}) at {1} ms: {2}" -f $p.Id, $werSeen[$p.Id], $cl)
            }
        }
        if ($TimeoutSec -gt 0 -and $sw.Elapsed.TotalSeconds -ge $TimeoutSec) {
            $timedOut = $true
            Write-Output ("timeout after {0} s: killing" -f $TimeoutSec)
            Stop-Process -Id $procId -Force -ErrorAction SilentlyContinue
            break
        }
        Start-Sleep -Milliseconds 500
    }
    $exitCode = if ($proc.HasExited) { $proc.ExitCode } else { -1 }
}
finally {
    if (-not $proc.HasExited) { Stop-Process -Id $procId -Force -ErrorAction SilentlyContinue }
}
$elapsed = [int]$sw.Elapsed.TotalSeconds

Write-Output ''
Write-Output '=== result'
$meaning = switch ($exitCode) {
    0 { 'quit normally' }
    2 { 'Sys_Error (fatal error)' }
    3 { 'fatal error without message box' }
    default { 'crash / abnormal exit' }
}
Write-Output ("exit code {0} ({1}) after {2} s; timed out: {3}" -f $exitCode, $meaning, $elapsed, $timedOut)
Write-Output ("game window seen on the user's desktop: {0} {1}" -f $windowSeen, $windowLine)

Write-Output ''
Write-Output "=== log $log"
if ((Test-Path $log) -and (Get-Item $log).LastWriteTime -ge $t0) {
    $pattern = 'Com_ERROR|BO1_HEADLESS|^ERROR|ERROR:|Error:|Exceeded limit|Could not find|Couldn''t find|script compile|Unknown function|unknown builtin|Loaded fastfile|Server:|bo1_autoquit|bo1_shots|CS_CONNECTED|CS_FREE|EXE_DISCONNECTED|MapRestart|bo1_death'
    $lineCount = 0
    $decisive = New-Object 'System.Collections.Generic.List[string]'
    $tail = New-Object 'System.Collections.Generic.Queue[string]'
    foreach ($line in [System.IO.File]::ReadLines($log)) {
        ++$lineCount
        if ($decisive.Count -lt 120 -and $line -match $pattern) { $decisive.Add(('  {0,6}: {1}' -f $lineCount, $line)) }
        $tail.Enqueue($line)
        if ($tail.Count -gt 40) { [void]$tail.Dequeue() }
    }
    Write-Output ("{0} lines. Decisive lines:" -f $lineCount)
    $decisive | ForEach-Object { Write-Output $_ }
    Write-Output "--- last 40 lines"
    $tail | ForEach-Object { "  $_" }
    if ($SaveLog) { Copy-Item $log $SaveLog -Force; Write-Output "log saved to $SaveLog" }
} else {
    Write-Output 'no fresh log (the process died before the filesystem opened it)'
}

Write-Output ''
Write-Output '=== screenshots'
$shots = Join-Path $R 'main\screenshots'
if (Test-Path $shots) {
    $fresh = @(Get-ChildItem $shots -File | Where-Object { $_.LastWriteTime -ge $t0 })
    if ($fresh.Count) { $fresh | ForEach-Object { Write-Output ("  {0} ({1} bytes)" -f $_.FullName, $_.Length) } } else { Write-Output '  none since launch' }
} else { Write-Output "  dir missing: $shots" }

Write-Output ''
Write-Output '=== Application Error events since launch'
$events = @(Get-WinEvent -FilterHashtable @{ LogName = 'Application'; Id = 1000; StartTime = $t0 } -ErrorAction SilentlyContinue |
        Where-Object { $_.Message -match 'BO1Zombies' -and -not ($_.Message -match 'Faulting process id: 0x([0-9a-fA-F]+)' -and [Convert]::ToInt32($Matches[1], 16) -ne $procId) })
if (-not $events.Count) { Write-Output '  none' }
foreach ($e in $events) {
    Write-Output ("  {0}" -f $e.TimeCreated)
    $e.Message -split "`r?`n" | Where-Object { $_ -match 'Faulting module name|Exception code|Fault offset' } | ForEach-Object { "    $_" }
}

Write-Output ''
Write-Output '=== game install untouched (files written since launch; must be none)'
$written = @(Get-ChildItem $steamGame -Recurse -Force -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -ge $t0 })
if ($written.Count) { $written | ForEach-Object { "  WRITTEN: $($_.FullName)" } } else { Write-Output '  none' }

if ($timedOut) { exit 20 }
if ($exitCode -ne 0) { exit 12 }
exit 0
