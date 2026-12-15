@echo off
setlocal
set "mode=-WillowWalk"
if /i "%~1"=="shots" set "mode=-WillowPreview -NoScreenMessages"
start "Quiet Lake - Willow" "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0QuietLake.uproject" /Game/Maps/Lake -game -VillagePreview %mode% -windowed -ResX=1920 -ResY=1080
