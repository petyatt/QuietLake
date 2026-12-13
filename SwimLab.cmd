@echo off
if /i "%~1"=="grid" (
    start "Quiet Lake - Fish Swimming Lab" "C:\Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0QuietLake.uproject" "/Engine/Maps/Entry?game=/Script/QuietLake.LakeSwimLabMode" -game -windowed -ResX=1280 -ResY=720
) else (
    call "%~dp0PerchLab.cmd" %1
)
