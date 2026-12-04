# Task 23: endpoint checks against a local or deployed Worker.
#
# Local:
#   copy .dev.vars.example .dev.vars
#   npx --yes wrangler@4.170.0 dev --local --port 8787
#   powershell -NoProfile -ExecutionPolicy Bypass -File crashserver\test-upload.ps1
#
# Deployed:
#   powershell -NoProfile -ExecutionPolicy Bypass -File crashserver\test-upload.ps1 `
#       -BaseUrl https://crash.bo1zm.one.pl -Token <stats-token>
#
# The 1 MB cap test needs CRASH_MAX_BYTES=1048576 in .dev.vars (local only).

param(
    [string]$BaseUrl = "http://127.0.0.1:8790",
    [string]$Secret = "",
    [string]$Token = "local-test-token"
)

$ErrorActionPreference = "Stop"
Set-Location -LiteralPath $PSScriptRoot

if (-not $Secret) {
    $toml = Get-Content -LiteralPath "wrangler.toml" -Raw
    $Secret = [regex]::Match($toml, 'CRASH_PATH_SECRET\s*=\s*"([^"]+)"').Groups[1].Value
}
if (-not $Secret) { throw "no CRASH_PATH_SECRET in wrangler.toml" }

$uploadUrl = "$BaseUrl/upload/$Secret"
$tmp = Join-Path $env:TEMP ("bo1zm-crash-test-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $tmp | Out-Null

"crash report test payload" | Set-Content -LiteralPath (Join-Path $tmp "a.txt") -Encoding ascii
$zipPath = Join-Path $tmp "report.zip"
Compress-Archive -LiteralPath (Join-Path $tmp "a.txt") -DestinationPath $zipPath -Force

function New-Name() {
    $stamp = (Get-Date).ToUniversalTime().ToString("yyyyMMdd-HHmmss")
    return "$stamp-" + (Get-Random -Maximum 65535).ToString("x4") + "-a951fd5-client.zip"
}

function Send-Zip([string]$file, [string]$name, [string]$contentType = "application/zip") {
    $curlArgs = @(
        "-s", "-o", "NUL", "-w", "%{http_code}",
        "-X", "POST", "--data-binary", "@$file",
        "-H", "Content-Type: $contentType",
        "-H", "X-BO1-Name: $name",
        "-H", "X-BO1-Build: test",
        "-H", "X-BO1-Reason: test",
        "-H", "X-BO1-Role: client",
        "-H", "X-BO1-Map: test",
        $script:uploadUrl
    )
    return [int](& curl.exe @curlArgs)
}

function Check([string]$label, [int]$got, [int]$want) {
    if ($got -eq $want) {
        Write-Host "PASS  $label ($got)"
    } else {
        Write-Host "FAIL  $label (want $want, got $got)"
    }
}

$name = New-Name
Check "201 new report" (Send-Zip $zipPath $name) 201
Check "200 duplicate" (Send-Zip $zipPath $name) 200
Check "404 wrong path" ([int](& curl.exe -s -o NUL -w "%{http_code}" "$BaseUrl/upload/not-the-secret" -X POST --data-binary "@$zipPath")) 404
Check "415 not a zip" (Send-Zip (Join-Path $tmp "a.txt") (New-Name) "text/plain") 415

$big = Join-Path $tmp "big.bin"
[IO.File]::WriteAllBytes($big, (New-Object byte[] (21 * 1024 * 1024)))
Check "413 over 20 MiB" (Send-Zip $big (New-Name)) 413

# Cap test: three ~500 KB reports under a 1 MB cap (local .dev.vars only).
try {
    $stats = & curl.exe -s -H "Authorization: Bearer $Token" "$BaseUrl/stats" | ConvertFrom-Json
    if ($null -ne $stats.cap -and $stats.cap -le 1048576) {
        $before = $stats.objects
        $pad = Join-Path $tmp "pad.bin"
        $bytes = New-Object byte[] 500000
        [Security.Cryptography.RandomNumberGenerator]::Create().GetBytes($bytes)
        [IO.File]::WriteAllBytes($pad, $bytes)
        $bigZip = Join-Path $tmp "big-report.zip"
        Compress-Archive -LiteralPath $pad -DestinationPath $bigZip -Force
        foreach ($i in 1..3) { Send-Zip $bigZip (New-Name) | Out-Null }
        $after = & curl.exe -s -H "Authorization: Bearer $Token" "$BaseUrl/stats" | ConvertFrom-Json
        if ($after.bytes -le $after.cap -and $after.objects -lt ($before + 3)) {
            Write-Host "PASS  cap deleted the oldest ($before -> $($after.objects) objects, $($after.bytes) <= $($after.cap))"
        } else {
            Write-Host "FAIL  cap did not delete ($before -> $($after.objects) objects, $($after.bytes) of $($after.cap))"
        }
    } else {
        Write-Host "SKIP  cap test (CRASH_MAX_BYTES is not 1 MB; set it in .dev.vars)"
    }
} catch {
    Write-Host "SKIP  cap test (no /stats token; set STATS_TOKEN in .dev.vars)"
}

Write-Host "logs: npx --yes wrangler@4.170.0 tail"
Write-Host "test files: $tmp"
