param(
  [ValidateSet("x64", "x86")]
  [string]$Arch = "x64",
  [ValidateSet("Release", "Debug")]
  [string]$Config = "Release",
  [string]$BuildDir = ""
)

$ErrorActionPreference = "Stop"
$SourceDir = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $BuildDir) {
  $BuildDir = Join-Path $env:TEMP "bo1-updater-build\vs2022-$Arch"
}
$Platform = if ($Arch -eq "x86") { "Win32" } else { "x64" }

& cmake -S $SourceDir -B $BuildDir -G "Visual Studio 17 2022" -A $Platform
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& cmake --build $BuildDir --config $Config
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$Exe = Join-Path $BuildDir "$Config\updater.exe"
if (Test-Path -LiteralPath $Exe) {
  $File = Get-Item -LiteralPath $Exe
  Write-Host ("built {0} ({1} bytes)" -f $File.FullName, $File.Length)
} else {
  Write-Error "built executable not found: $Exe"
  exit 1
}
