$ErrorActionPreference = 'Stop'
$projectFile = Join-Path (Split-Path $PSScriptRoot -Parent) 'QuietLake.uproject'
& 'C:\Games\UE_5.9\Engine\Build\BatchFiles\Build.bat' QuietLakeEditor Win64 Development "-Project=$projectFile" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw "Build failed: $LASTEXITCODE" }
