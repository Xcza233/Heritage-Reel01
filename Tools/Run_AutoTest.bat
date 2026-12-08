@echo off
rem Play through the whole Reel 01 test sequence in a window (about 2 minutes).
rem Success: the output ends with "[Reel01] AutoTest PASSED: 148 checks".
rem Add -ReelShots to also save screenshots to Saved\ReelShots.
call "%~dp0_FindEngine.bat" || (pause & exit /b 1)
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJECT%" /Game/Reel01/Maps/L_Reel01_Foyer -game -windowed -ResX=1280 -ResY=720 -nosound -unattended -ReelAutoTest %* -log -stdout | findstr /C:"[Reel01]"
rem Second half: restart and check that notes + language were saved.
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJECT%" /Game/Reel01/Maps/L_Reel01_Foyer -game -windowed -ResX=1280 -ResY=720 -nosound -unattended -ReelAutoTestNotes -log -stdout | findstr /C:"PASSED" /C:"FAILED"
pause
