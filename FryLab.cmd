@echo off
setlocal
set "mode="
if /i "%~1"=="demo" set "mode=-PerchDemo"
start "Quiet Lake - Fry" "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0QuietLake.uproject" "/Engine/Maps/Entry?game=/Script/QuietLake.LakeSwimLabMode" -game -LabFry %mode% -windowed -ResX=1600 -ResY=900
