#Requires -Version 5.1
# Deploy the static Linux master server binary to a Debian or Alpine host.
#
# Usage:
#   deploy.bat
#   deploy.bat <debian|alpine> <host[:port]> [user]
#
# Assumes SSH key authentication for [user]@host (default user: root, default
# port: 22). Build the binary first for linux/amd64; see README.md. Set
# MASTER_BIN to override the binary path and SSH_USER to override the default
# user.

[CmdletBinding()]
param(
    [Parameter(Position = 0)][string]$Distro,
    [Parameter(Position = 1)][string]$Target,
    [Parameter(Position = 2)][string]$User
)

$ErrorActionPreference = 'Stop'

if ([string]::IsNullOrWhiteSpace($Distro)) {
    Write-Host 'Select target distro:'
    Write-Host '  1) Alpine (OpenRC)'
    Write-Host '  0) Debian (systemd)'
    $choice = (Read-Host 'Choice [1/0]').Trim()
    switch ($choice) {
        '1' { $Distro = 'alpine' }
        '0' { $Distro = 'debian' }
        default {
            Write-Host "error: invalid choice '$choice' (expected 1 or 0)" -ForegroundColor Red
            exit 2
        }
    }
}

$Distro = $Distro.Trim().ToLowerInvariant()
if ($Distro -ne 'alpine' -and $Distro -ne 'debian') {
    Write-Host "error: distro must be 'debian' or 'alpine', got '$Distro'" -ForegroundColor Red
    exit 2
}

if ([string]::IsNullOrWhiteSpace($Target)) {
    $Target = (Read-Host 'Host or host:port (default port 22)').Trim()
    if ([string]::IsNullOrWhiteSpace($Target)) {
        Write-Host 'error: host is required' -ForegroundColor Red
        exit 2
    }
}

if ([string]::IsNullOrWhiteSpace($User)) {
    if ($env:SSH_USER) { $User = $env:SSH_USER } else { $User = 'root' }
}

$targetHost = $Target
$port = 22
if ($Target.Contains(':')) {
    if ($Target -notmatch '^([^:]+):([0-9]+)$') {
        Write-Host "error: invalid target '$Target' (expected host or host:port)" -ForegroundColor Red
        exit 2
    }
    $targetHost = $Matches[1]
    $port = [int]$Matches[2]
}
if ($port -lt 1 -or $port -gt 65535) {
    Write-Host "error: invalid port '$port' in '$Target'" -ForegroundColor Red
    exit 2
}

$scriptDir = $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($scriptDir)) {
    $scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
}
$repoRoot = Split-Path -Parent $scriptDir
if ($env:MASTER_BIN) {
    $binPath = $env:MASTER_BIN
} else {
    $binPath = Join-Path $repoRoot 'dist\linux\bo1zm-master'
}
$configPath = Join-Path $scriptDir 'bo1zm-master.conf.example'

if ($Distro -eq 'debian') {
    $servicePath = Join-Path $scriptDir 'debian\bo1zm-master.service'
    $serviceName = 'bo1zm-master.service'
} else {
    $servicePath = Join-Path $scriptDir 'alpine\bo1zm-master.initd'
    $serviceName = 'bo1zm-master.initd'
}

foreach ($f in @($binPath, $configPath, $servicePath)) {
    if (-not (Test-Path -LiteralPath $f -PathType Leaf)) {
        Write-Host "error: missing file: $f" -ForegroundColor Red
        if ($f -eq $binPath) {
            Write-Host 'Build it first (see README.md cross-compile section):' -ForegroundColor Red
            Write-Host '  GOOS=linux GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" -o ../dist/linux/bo1zm-master .' -ForegroundColor Red
        }
        exit 1
    }
}

$sshCmd = Get-Command ssh -ErrorAction SilentlyContinue
$scpCmd = Get-Command scp -ErrorAction SilentlyContinue
if (-not $sshCmd -or -not $scpCmd) {
    Write-Host 'error: OpenSSH client (ssh/scp) was not found on PATH' -ForegroundColor Red
    exit 1
}
$sshExe = $sshCmd.Path
$scpExe = $scpCmd.Path

$dest = "$User@$targetHost"
$remoteTmp = '/tmp/bo1zm-master-deploy-' + [guid]::NewGuid().ToString('N').Substring(0, 12)
$localInstall = Join-Path ([IO.Path]::GetTempPath()) ('bo1zm-install-' + [guid]::NewGuid().ToString('N') + '.sh')
$localService = Join-Path ([IO.Path]::GetTempPath()) ('bo1zm-init-' + [guid]::NewGuid().ToString('N'))

$installTemplate = @'
#!/bin/sh
set -eu
distro="$1"
tmp="$2"

SUDO=""
if [ "$(id -u)" -ne 0 ]; then
    SUDO="sudo"
fi

$SUDO mkdir -p /opt/bo1zm-master /etc/bo1zm-master

# Replace the binary atomically so a running instance is not corrupted.
$SUDO cp "$tmp/bo1zm-master" /opt/bo1zm-master/bo1zm-master.new
$SUDO chmod 0755 /opt/bo1zm-master/bo1zm-master.new
$SUDO mv /opt/bo1zm-master/bo1zm-master.new /opt/bo1zm-master/bo1zm-master

if [ ! -f /etc/bo1zm-master/bo1zm-master.conf ]; then
    $SUDO cp "$tmp/bo1zm-master.conf.example" /etc/bo1zm-master/bo1zm-master.conf
    $SUDO chmod 0644 /etc/bo1zm-master/bo1zm-master.conf
    echo "Installed default config: /etc/bo1zm-master/bo1zm-master.conf"
else
    echo "Keeping existing config: /etc/bo1zm-master/bo1zm-master.conf"
fi

if [ "$distro" = "debian" ]; then
    $SUDO mkdir -p /etc/systemd/system
    $SUDO cp "$tmp/bo1zm-master.service" /etc/systemd/system/bo1zm-master.service
    $SUDO chmod 0644 /etc/systemd/system/bo1zm-master.service
    $SUDO systemctl daemon-reload
    $SUDO systemctl enable bo1zm-master.service >/dev/null
    $SUDO systemctl restart bo1zm-master.service
    $SUDO systemctl --no-pager --lines=5 status bo1zm-master.service || true
else
    $SUDO mkdir -p /etc/init.d
    $SUDO cp "$tmp/bo1zm-master.initd" /etc/init.d/bo1zm-master
    $SUDO chmod 0755 /etc/init.d/bo1zm-master
    $SUDO rc-update add bo1zm-master default >/dev/null
    if $SUDO rc-service bo1zm-master status >/dev/null 2>&1; then
        $SUDO rc-service bo1zm-master restart
    else
        $SUDO rc-service bo1zm-master start
    fi
    $SUDO rc-service bo1zm-master status || true
fi

rm -rf "$tmp"
'@
$installScript = ($installTemplate -replace "`r`n", "`n")
$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
[IO.File]::WriteAllText($localInstall, $installScript, $utf8NoBom)
# The Alpine init script is executed by OpenRC via its #!/sbin/openrc-run shebang; a
# CRLF in the shebang makes rc-service fail with "No such file or directory". A
# Windows checkout has core.autocrlf=true, so upload a LF-normalized copy.
$serviceText = [IO.File]::ReadAllText($servicePath) -replace "`r`n", "`n"
[IO.File]::WriteAllText($localService, $serviceText, $utf8NoBom)

$sshCommon = @('-o', 'BatchMode=yes', '-o', 'StrictHostKeyChecking=accept-new', '-o', 'ConnectTimeout=10')
$scpCommon = @('-q', '-o', 'BatchMode=yes', '-o', 'StrictHostKeyChecking=accept-new', '-o', 'ConnectTimeout=10')

function Invoke-RemoteSsh {
    param([string]$Command)
    $sshArgs = @() + $sshCommon + @('-p', "$port", $dest, $Command)
    & $sshExe @sshArgs
    if ($LASTEXITCODE -ne 0) { throw "ssh failed with exit code $LASTEXITCODE" }
}

function Copy-Remote {
    param([string]$LocalPath, [string]$RemotePath)
    $scpArgs = @() + $scpCommon + @('-P', "$port", $LocalPath, "$($dest):$RemotePath")
    & $scpExe @scpArgs
    if ($LASTEXITCODE -ne 0) { throw "scp failed with exit code $LASTEXITCODE" }
}

$createdRemoteTmp = $false
try {
    Write-Host "Deploying bo1zm-master ($Distro) to $($dest):$port"
    Invoke-RemoteSsh "mkdir -p '$remoteTmp'"
    $createdRemoteTmp = $true
    Copy-Remote $binPath "$remoteTmp/bo1zm-master"
    Copy-Remote $configPath "$remoteTmp/bo1zm-master.conf.example"
    Copy-Remote $localService "$remoteTmp/$serviceName"
    Copy-Remote $localInstall "$remoteTmp/install.sh"
    Invoke-RemoteSsh "sh '$remoteTmp/install.sh' '$Distro' '$remoteTmp'"
    Write-Host "Deployed. Health check (if HTTP port is reachable): http://$($targetHost):8000/health"
} catch {
    Write-Host "error: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
} finally {
    if ($createdRemoteTmp) {
        try {
            $cleanupArgs = @() + $sshCommon + @('-p', "$port", $dest, "rm -rf '$remoteTmp'")
            & $sshExe @cleanupArgs *> $null
        } catch {
        }
    }
    if (Test-Path -LiteralPath $localInstall) {
        Remove-Item -LiteralPath $localInstall -Force -ErrorAction SilentlyContinue
    }
    if (Test-Path -LiteralPath $localService) {
        Remove-Item -LiteralPath $localService -Force -ErrorAction SilentlyContinue
    }
}
