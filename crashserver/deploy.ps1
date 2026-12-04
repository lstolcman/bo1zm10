# Task 23: create the bucket, apply the 30-day lifecycle, deploy the Worker.
#
# Prerequisites: Node 20+, a Cloudflare account with R2 enabled, and either
#   npx wrangler login
# or CLOUDFLARE_API_TOKEN plus CLOUDFLARE_ACCOUNT_ID in the environment.
#
# Usage:
#   powershell -NoProfile -ExecutionPolicy Bypass -File crashserver\deploy.ps1
#   powershell -NoProfile -ExecutionPolicy Bypass -File crashserver\deploy.ps1 -Bucket my-bucket

param(
    [string]$Bucket = "bo1zm-crashes",
    [string]$Lifecycle = "lifecycle.json"
)

$ErrorActionPreference = "Stop"
Set-Location -LiteralPath $PSScriptRoot

$WRANGLER = @("--yes", "wrangler@4.170.0")

Write-Host "wrangler whoami"
& npx @WRANGLER whoami
if ($LASTEXITCODE -ne 0) {
    throw "wrangler is not logged in. Run: npx --yes wrangler@4.170.0 login (or set CLOUDFLARE_API_TOKEN)."
}

Write-Host "R2 bucket: $Bucket"
$createOut = & npx @WRANGLER r2 bucket create $Bucket 2>&1
if ($LASTEXITCODE -ne 0) {
    if ("$createOut" -match "already exists|already owns") {
        Write-Host "bucket already exists, keeping it"
    } else {
        throw "r2 bucket create failed: $createOut"
    }
}

Write-Host "30-day lifecycle rule"
& npx @WRANGLER r2 bucket lifecycle set $Bucket --file $Lifecycle
if ($LASTEXITCODE -ne 0) {
    throw "r2 bucket lifecycle set failed"
}

Write-Host "deploy"
& npx @WRANGLER deploy
if ($LASTEXITCODE -ne 0) {
    throw "wrangler deploy failed. For the first deploy, check that the zone for the routes block in wrangler.toml is active on this account."
}

$toml = Get-Content -LiteralPath (Join-Path $PSScriptRoot "wrangler.toml") -Raw
$secret = [regex]::Match($toml, 'CRASH_PATH_SECRET\s*=\s*"([^"]+)"').Groups[1].Value
$domain = [regex]::Match($toml, 'pattern\s*=\s*"([^"]+)"').Groups[1].Value
if ($secret -and $domain) {
    Write-Host ""
    Write-Host "Upload endpoint: https://$domain/upload/$secret"
    Write-Host "Health check:  https://$domain/health"
} else {
    Write-Host ""
    Write-Host "Custom domain not found in wrangler.toml; wrangler printed the workers.dev URL above."
}

Write-Host ""
Write-Host "Next: edit the 32-hex value in crashserver/wrangler.toml to match the"
Write-Host "CRASH_UPLOAD_DEFAULT_URL in src/win32/win_crashdump.cpp, then rebuild the game."
