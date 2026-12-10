# scripts/package-windows.ps1
#
# Builds the optimised (Release) server and puts everything needed to run it
# into one folder + .zip under dist\. The bundle runs on any 64-bit Windows 10/11
# PC without a compiler: the .exe is statically linked.
#
#   .\scripts\package-windows.ps1
#
# Result:
#   dist\CampusResourceManager-<version>-windows-x64\
#       bin\crm_server.exe      the C++ server (API + serves the website)
#       frontend\               HTML, CSS, JavaScript
#       database\               schema.sql (+ seed.sql for demo mode)
#       start-server.ps1/.cmd   start scripts
#       server.env.example      settings template (copy to server.env)
#   dist\CampusResourceManager-<version>-windows-x64.zip
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent

function Invoke-Step([string]$Description, [scriptblock]$Command) {
    Write-Host "==> $Description" -ForegroundColor Cyan
    # Windows PowerShell 5.1 turns anything a program writes to stderr (such as
    # a CMake warning) into an error, so judge success by the exit code instead.
    $previous = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { & $Command 2>&1 | ForEach-Object { "$_" } } finally { $ErrorActionPreference = $previous }
    if ($LASTEXITCODE -ne 0) { throw "$Description failed (exit code $LASTEXITCODE)" }
}

Push-Location $repo
try {
    Invoke-Step 'Configure (Release)' { cmake --preset release }
    Invoke-Step 'Build (Release)' { cmake --build --preset release --target crm_server }

    $version = (Select-String -Path CMakeLists.txt -Pattern '^\s*VERSION (\d+\.\d+\.\d+)').Matches[0].Groups[1].Value
    $name = "CampusResourceManager-$version-windows-x64"
    $target = Join-Path $repo "dist\$name"
    if (Test-Path $target) { Remove-Item -Recurse -Force $target }
    New-Item -ItemType Directory -Force (Join-Path $target 'bin'), (Join-Path $target 'database') | Out-Null

    Write-Host "==> Copying files into dist\$name" -ForegroundColor Cyan
    Copy-Item 'build\release\bin\crm_server.exe' (Join-Path $target 'bin')
    Copy-Item 'frontend' $target -Recurse
    Copy-Item 'database\schema.sql', 'database\seed.sql' (Join-Path $target 'database')
    Copy-Item 'deploy\windows\start-server.ps1', 'deploy\windows\start-server.cmd' $target
    Copy-Item '.env.example' (Join-Path $target 'server.env.example')
    Copy-Item 'docs\deployment.md' (Join-Path $target 'DEPLOYMENT.md')

    $zip = "$target.zip"
    if (Test-Path $zip) { Remove-Item -Force $zip }
    Compress-Archive -Path $target -DestinationPath $zip
    $size = [math]::Round((Get-Item $zip).Length / 1MB, 1)
    Write-Host "Done: dist\$name.zip ($size MB)" -ForegroundColor Green
} finally {
    Pop-Location
}
