# Builds dist\hid.dll and the test programs. Usage: powershell -ExecutionPolicy Bypass -File build.ps1
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual C++ build tools not found' }
New-Item -ItemType Directory -Force build, dist, build\live | Out-Null
$cl = 'cl /nologo /std:c++17 /O2 /MT /W4 /EHsc /GS /Fobuild\ /Fdbuild\'
$steps = @(
    "ml64 /nologo /c /Fobuild\forward.obj src\forward.asm",
    "ml64 /nologo /c /Fobuild\fakegame_asm.obj test\fakegame_asm.asm",
    "$cl /LD src\main.cpp build\forward.obj /Fe:build\hid.dll /link /DEF:src\exports.def /IMPLIB:build\proxy.lib user32.lib version.lib",
    "$cl test\fps_test.cpp /Fe:build\fps_test.exe /link user32.lib version.lib",
    "$cl test\sprintjump_test.cpp /Fe:build\sprintjump_test.exe /link user32.lib version.lib",
    "$cl test\containermarker_test.cpp /Fe:build\containermarker_test.exe /link user32.lib version.lib",
    "$cl test\storeall_test.cpp /Fe:build\storeall_test.exe /link user32.lib version.lib",
    "$cl test\storeallhint_test.cpp /Fe:build\storeallhint_test.exe /link user32.lib version.lib",
    "$cl test\horsewhistle_test.cpp /Fe:build\horsewhistle_test.exe /link user32.lib version.lib",
    "$cl test\underwatercombat_test.cpp /Fe:build\underwatercombat_test.exe /link user32.lib version.lib",
    "$cl test\bookmarker_test.cpp /Fe:build\bookmarker_test.exe /link user32.lib version.lib",
    "$cl test\mousefix_test.cpp /Fe:build\mousefix_test.exe /link user32.lib version.lib",
    "$cl test\forgeupgrade_test.cpp /Fe:build\forgeupgrade_test.exe /link user32.lib version.lib",
    "$cl test\volumekeys_test.cpp /Fe:build\volumekeys_test.exe /link user32.lib version.lib",
    "$cl test\calmhorse_test.cpp /Fe:build\calmhorse_test.exe /link user32.lib version.lib",
    "$cl test\horsecantdie_test.cpp /Fe:build\horsecantdie_test.exe /link user32.lib version.lib",
    "$cl test\fasterintro_test.cpp /Fe:build\fasterintro_test.exe /link user32.lib version.lib",
    "$cl test\chopwood_test.cpp /Fe:build\chopwood_test.exe /link user32.lib version.lib",
    "$cl test\tworings_test.cpp /Fe:build\tworings_test.exe /link user32.lib version.lib",
    "$cl test\fastwait_test.cpp /Fe:build\fastwait_test.exe /link user32.lib version.lib",
    "$cl test\memoryfix_test.cpp /Fe:build\memoryfix_test.exe /link user32.lib version.lib",
    "$cl test\mouselook_test.cpp /Fe:build\mouselook_test.exe /link user32.lib version.lib",
    "$cl test\stuckbuttons_test.cpp /Fe:build\stuckbuttons_test.exe /link user32.lib version.lib",
    "$cl test\stuckkeys_test.cpp /Fe:build\stuckkeys_test.exe /link user32.lib version.lib dinput8.lib dxguid.lib",
    "$cl test\unlearned_test.cpp /Fe:build\unlearned_test.exe /link user32.lib version.lib",
    "$cl test\skiplogos_test.cpp /Fe:build\skiplogos_test.exe /link user32.lib version.lib",
    "$cl test\lefthand_test.cpp /Fe:build\lefthand_test.exe /link user32.lib version.lib",
    "$cl test\preview_test.cpp /Fe:build\preview_test.exe /link user32.lib version.lib",
    "$cl test\werewolfrest_test.cpp /Fe:build\werewolfrest_test.exe /link user32.lib version.lib",
    "$cl test\lootall_test.cpp /Fe:build\lootall_test.exe /link user32.lib version.lib",
    "$cl test\horsestorage_test.cpp /Fe:build\horsestorage_test.exe /link user32.lib version.lib",
    "$cl test\rednamefix_test.cpp /Fe:build\rednamefix_test.exe /link user32.lib version.lib",
    "$cl test\cheapertraining_test.cpp /Fe:build\cheapertraining_test.exe /link user32.lib version.lib",
    "$cl test\drainfix_test.cpp /Fe:build\drainfix_test.exe /link user32.lib version.lib",
    "$cl test\effecttimer_test.cpp /Fe:build\effecttimer_test.exe /link user32.lib version.lib",
    "$cl test\speechstacks_test.cpp /Fe:build\speechstacks_test.exe /link user32.lib version.lib",
    "$cl test\plantregrowth_test.cpp /Fe:build\plantregrowth_test.exe /link user32.lib version.lib",
    "$cl test\powercooldowns_test.cpp /Fe:build\powercooldowns_test.exe /link user32.lib version.lib",
    "$cl test\settings_test.cpp /Fe:build\settings_test.exe /link user32.lib version.lib",
    "$cl test\together_test.cpp /Fe:build\together_test.exe /link user32.lib version.lib",
    "$cl test\fakegame.cpp build\fakegame_asm.obj /Fe:build\live\game.exe /link hid.lib setupapi.lib dinput8.lib d3d11.lib dxguid.lib user32.lib",
    "$cl test\fakeweb.cpp /Fe:build\live\web.exe /link winhttp.lib"
)
$bat = "@echo off`r`ncall `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul || exit /b 1`r`n" + (($steps | ForEach-Object { "$_ || exit /b 1" }) -join "`r`n")
Set-Content build\build.bat $bat -Encoding ascii
& cmd /c build\build.bat
if ($LASTEXITCODE) { throw 'Build failed' }
Copy-Item build\hid.dll dist\ -Force
Write-Output 'Built dist\hid.dll'
