# deploy/windows/start-server.ps1
#
# Starts Campus Resource Manager from a release bundle (no compiler needed).
# The package script copies this file into the bundle next to bin\, frontend\
# and database\.
#
#   .\start-server.ps1            normal start (settings from server.env)
#   .\start-server.ps1 -Port 9000 another port
#
# Everything the server stores (database, logs, exported reports) goes into
# the data\ folder next to this script. Back up that folder to back up the app.
param(
    [int]$Port = 0
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot

# 1. Settings and secrets from server.env (KEY=VALUE lines, # starts a comment).
#    Values are set for THIS process only, never saved in Windows.
$envFile = Join-Path $root 'server.env'
if (Test-Path $envFile) {
    foreach ($line in Get-Content $envFile) {
        $text = $line.Trim()
        if (-not $text -or $text.StartsWith('#') -or -not $text.Contains('=')) { continue }
        $name, $value = $text -split '=', 2
        if ($value.Trim()) { [Environment]::SetEnvironmentVariable($name.Trim(), $value.Trim(), 'Process') }
    }
} else {
    Write-Host "No server.env found - using defaults. Copy server.env.example to server.env to configure." -ForegroundColor Yellow
}

# 2. Folders inside this bundle (unless server.env already chose others).
function Set-DefaultVariable([string]$Name, [string]$Value) {
    if (-not [Environment]::GetEnvironmentVariable($Name, 'Process')) {
        [Environment]::SetEnvironmentVariable($Name, $Value, 'Process')
    }
}
Set-DefaultVariable 'CRM_FRONTEND_DIR' (Join-Path $root 'frontend')
Set-DefaultVariable 'CRM_SCRIPTS_DIR'  (Join-Path $root 'database')
Set-DefaultVariable 'CRM_DB_PATH'      (Join-Path $root 'data\campus.db')
Set-DefaultVariable 'CRM_LOG_DIR'      (Join-Path $root 'data\logs')
if ($Port -gt 0) { $env:CRM_PORT = "$Port" }

# 3. Run the server. Ctrl+C stops it cleanly.
& (Join-Path $root 'bin\crm_server.exe')
exit $LASTEXITCODE
