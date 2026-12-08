@echo off
rem Build a Windows Shipping package into .\Packaged (takes a few minutes).
call "%~dp0_FindEngine.bat" || (pause & exit /b 1)
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=%PROJECT%" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook "-map=/Game/Reel01/Maps/L_Reel01_Foyer+/Game/L_Heritage_Livingroom_Blockout_v01" -stage -pak -iostore -compressed -prereqs -archive "-archivedirectory=%~dp0..\Packaged" -utf8output
pause
