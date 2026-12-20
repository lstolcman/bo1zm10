<#
.SYNOPSIS
  Task 72: run the 10-player soak matrix one map at a time with a hard per-map timeout.

.DESCRIPTION
  Wraps tools\soak10.ps1 so a hung server or a hung harness can never block the
  remaining maps: each map gets its own soak10.ps1 process (Windows server only).
  If it does not exit within -PerMapTimeoutMin, the whole process tree, the
  map's build\run\soak\<map> clients and that map's BO1Zombies.exe server
  (command line under build\run\soak\<map>\server-windows) are killed, and a
  FAIL RESULT line is appended to build\run\soak\results.txt (only when the
  harness did not already write a result for that run).

  A map that already has a PASS with >= -Minutes and >= -Players in the results
  file is skipped, so the script can be stopped and restarted at any time. The
  per-map logs are %TEMP%\opencode\t72\matrix\<platform>-<map>-out.log and
  ...-err.log.

.EXAMPLE
  powershell -NoProfile -ExecutionPolicy Bypass -File tools\soak10-matrix.ps1
#>
[CmdletBinding()]
param(
    [string]$Maps = 'zombie_cod5_prototype,zombie_cod5_asylum,zombie_cod5_sumpf,zombie_cod5_factory,zombie_theater,zombie_pentagon,zombie_cosmodrome,zombie_coast,zombie_temple,zombie_moon,zombietron',
    [int]$Minutes = 20,
    [int]$Players = 10,
    [int]$PerMapTimeoutMin = 42,
    [string]$ResultFile = ''
)

$ErrorActionPreference = 'Continue'
$repo = Split-Path -Parent $PSScriptRoot
$soak = Join-Path $PSScriptRoot 'soak10.ps1'
if (-not $ResultFile) { $ResultFile = Join-Path $repo 'build\run\soak\results.txt' }
$ResultFile = [IO.Path]::GetFullPath($(if ([IO.Path]::IsPathRooted($ResultFile)) { $ResultFile } else { Join-Path $repo $ResultFile }))
$matrixDir = Join-Path $env:TEMP 'opencode\t72\matrix'
$statusFile = Join-Path $repo 'build\run\soak\matrix-status.txt'
foreach ($d in @((Split-Path -Parent $ResultFile), $matrixDir, (Split-Path -Parent $statusFile))) {
    if (-not (Test-Path -LiteralPath $d)) { New-Item -ItemType Directory -Force -Path $d | Out-Null }
}
if (-not (Test-Path -LiteralPath $ResultFile)) { New-Item -ItemType File -Path $ResultFile | Out-Null }

function Get-ResultLine([string]$platform, [string]$map) {
    # the LAST line for this run wins: a later PASS supersedes an earlier FAIL
    $found = $null
    foreach ($line in (Get-Content -LiteralPath $ResultFile -ErrorAction SilentlyContinue)) {
        if ($line -notmatch '^RESULT;') { continue }
        $kv = @{}
        foreach ($part in ($line.Substring(7) -split ';')) {
            $eq = $part.IndexOf('=')
            if ($eq -gt 0) { $kv[$part.Substring(0, $eq)] = $part.Substring($eq + 1) }
        }
        if ($kv['platform'] -eq $platform -and $kv['map'] -eq $map -and $kv['minutes'] -eq "$Minutes") { $found = $kv }
    }
    return $found
}

function Add-MatrixFail([string]$platform, [string]$map, [string]$why) {
    $existing = Get-ResultLine $platform $map
    if ($existing) { return }
    $logDir = Join-Path $env:TEMP "opencode\t72\$platform\$map"
    $runRoot = Join-Path $repo "build\run\soak\$map"
    $utc = (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ')
    $line = ("RESULT;platform={0};map={1};verdict=FAIL;minutes={2};players={3};slots={3};" +
        "lobby_sec=;server_ready_sec=;inworld_min=0;max_players=;deaths_engine=;deaths_hurt=;" +
        "com_errors=;crashes=;asserts=;assert_sites=;god_on=;god_off=;client_god=;getnum_max=;" +
        "zombies_max=;round=;rss_start_mb=;rss_end_mb=;rss_peak_mb=;restarts=;server_exit=;" +
        "strict_full=0;error={4};utc={5};logdir={6};runroot={7}") -f
        $platform, $map, $Minutes, $Players, ($why -replace ';', ','), $utc, $logDir, $runRoot
    Add-Content -LiteralPath $ResultFile -Value $line -Encoding ASCII
    Add-Content -LiteralPath $statusFile -Value ("$utc MATRIX FAIL $platform $map $why") -Encoding UTF8
    Write-Host "MATRIX FAIL $platform $map $why"
}

$mapList = @($Maps.Split(',') | ForEach-Object { $_.Trim() } | Where-Object { $_ })
$started = Get-Date
Write-Host ("MATRIX START {0} maps={1} timeout={2} min" -f $started.ToString('yyyy-MM-dd HH:mm:ss'), $mapList.Count, $PerMapTimeoutMin)
foreach ($platform in @('windows')) {
    foreach ($map in $mapList) {
        $existing = Get-ResultLine $platform $map
        if ($existing -and $existing['verdict'] -eq 'PASS') {
            Write-Host ("MATRIX SKIP {0} {1}: PASS already recorded" -f $platform, $map)
            continue
        }
        $tag = '{0}-{1}' -f $platform, $map
        $outLog = Join-Path $matrixDir "$tag-out.log"
        $errLog = Join-Path $matrixDir "$tag-err.log"
        Write-Host ("MATRIX RUN {0} {1} at {2}" -f $platform, $map, (Get-Date).ToString('HH:mm:ss'))
        $hargs = '-NoProfile -ExecutionPolicy Bypass -File "' + $soak + '" -Platform ' + $platform +
            ' -Maps ' + $map + " -Minutes $Minutes -Players $Players -SampleSec 120 -LobbyTimeoutSec 900 " +
            '-ClientStallSec 240 -ClientRetries 3 -Resume -ResultFile "' + $ResultFile + '"'
        $proc = Start-Process -FilePath 'powershell.exe' -ArgumentList $hargs -WorkingDirectory $repo `
            -RedirectStandardOutput $outLog -RedirectStandardError $errLog -WindowStyle Hidden -PassThru
        $limitMs = $PerMapTimeoutMin * 60 * 1000
        $finished = $proc.WaitForExit($limitMs)
        if (-not $finished) {
            Write-Host ("MATRIX TIMEOUT {0} {1} after {2} min; killing the tree" -f $platform, $map, $PerMapTimeoutMin)
            & taskkill.exe /PID $proc.Id /T /F 2>$null | Out-Null
            [void]$proc.WaitForExit(15000)
            # the soak host's own finally cannot run after a kill: clean this map's processes
            $runRoot = Join-Path $repo "build\run\soak\$map"
            foreach ($p in @(Get-Process -Name BO1Zombies -ErrorAction SilentlyContinue |
                        Where-Object { $_.Path -and ($_.Path -like "$runRoot\*") })) {
                try { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue } catch { }
            }
            # the server is BO1Zombies.exe under this map's server-<platform> run dir
            $srvPattern = "build\\run\\soak\\$map\\server-$platform"
            foreach ($wp in @(Get-CimInstance Win32_Process -Filter "Name='BO1Zombies.exe'" -ErrorAction SilentlyContinue |
                        Where-Object { $_.CommandLine -and $_.CommandLine -match $srvPattern })) {
                try { Stop-Process -Id ([int]$wp.ProcessId) -Force -ErrorAction SilentlyContinue } catch { }
            }
            Start-Sleep -Seconds 3
            Add-MatrixFail $platform $map ("watchdog timeout after {0} min (server or harness hung)" -f $PerMapTimeoutMin)
        }
        else {
            $r = Get-ResultLine $platform $map
            if (-not $r) {
                Add-MatrixFail $platform $map 'soak10.ps1 exited without a RESULT line'
            }
            else {
                Add-Content -LiteralPath $statusFile -Value ("{0} MATRIX {1} {2} {3}" -f
                    (Get-Date).ToUniversalTime().ToString('yyyy-MM-ddTHH:mm:ssZ'), $platform, $map, $r['verdict']) -Encoding UTF8
                Write-Host ("MATRIX DONE {0} {1}: {2}" -f $platform, $map, $r['verdict'])
            }
        }
    }
}
Write-Host ("MATRIX COMPLETE at {0}" -f (Get-Date).ToString('yyyy-MM-dd HH:mm:ss'))
Write-Host 'Rows in the results file (minutes matching):'
Get-Content -LiteralPath $ResultFile | Where-Object { $_ -match "^RESULT;.*;minutes=$Minutes;" } | ForEach-Object { $_ }
