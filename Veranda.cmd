@echo off
setlocal
set "mode=-LogHouseWalk"
if /i "%~1"=="shots" set "mode=-LogHousePreview -NoScreenMessages"
start "Quiet Lake - Veranda" "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0QuietLake.uproject" /Game/Maps/Lake -game -VillagePreview -VerandaHouse %mode% -windowed -ResX=1600 -ResY=900
