# Runs a stand-in game with the DLL under each of its names. Parts use separate folders, so they can run at the same time.
param([ValidateSet('names', 'web', 'settings')][string]$Part = 'names')
$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot '..\build'
function Test-Case($title, $game, $dll, $ini, $exe = 'SkyrimSE.exe') {
    $dir = Join-Path $build ('test_' + ($title -replace '\W', '_'))
    New-Item -ItemType Directory -Force $dir | Out-Null
    Get-ChildItem $dir -File | Remove-Item
    Copy-Item "$build\live\$game.exe" "$dir\$exe"
    if ($dll) { foreach ($d in $dll) { Copy-Item "$build\hid.dll" "$dir\$d" } }
    if ($ini) { Set-Content "$dir\SkyrimQoL.ini" $ini }
    "== $($title): " + (& "$dir\$exe" 2)
    if (Test-Path "$dir\SkyrimQoL.log") { Get-Content "$dir\SkyrimQoL.log" | ForEach-Object { "    $_" } }
}
switch ($Part) {
    'names' {
        Test-Case 'no DLL' game
        Test-Case 'as hid' game hid.dll
        Test-Case 'as dinput8' game dinput8.dll
        Test-Case 'two copies' game hid.dll, dinput8.dll
    }
    'web' {
        Test-Case 'web no DLL' web
        Test-Case 'web as winhttp' web winhttp.dll
        Test-Case 'other program' web winhttp.dll $null Launcher.exe
    }
    'settings' {
        Test-Case 'all off' game hid.dll "[Features]`r`nFPS=0`r`nSprintJump=0`r`nContainerMarker=0`r`nStoreAll=0`r`nHorseWhistle=0`r`nUnderwaterCombat=0`r`nBookMarker=0`r`nMouseFix=0`r`nForgeUpgrade=0`r`nVolumeKeys=0`r`nCalmHorse=0`r`nHorseCantDie=0`r`nFasterIntro=0`r`nChopWood=0`r`nTwoRings=0`r`nFastWait=0`r`nMemoryFix=0`r`nMouseLookFix=0`r`nStuckMouseFix=0`r`nUnlearnedMarker=0`r`nSkipLogos=0`r`nLeftHandKey=0`r`nContainerPreview=0`r`nWerewolfRest=0`r`nLootAll=0`r`nHorseStorage=0`r`nRedNameFix=0`r`nCheaperTraining=0`r`nVampireDrainFix=0`r`nEffectTimerFix=0`r`nSpeechStacks=0`r`nPlantRegrowth=0`r`nPowerCooldowns=0"
        Test-Case 'limit 90' game hid.dll "[Features]`r`nStoreAll=0`r`nFPSLimit=90"
        Test-Case 'old sections' game hid.dll "[Features]`r`nStoreAll=0`r`n[FPS]`r`nFPSLimit=90"
        Test-Case 'shipped ini' game hid.dll (Get-Content "$build\..\dist\SkyrimQoL.ini")
    }
}
