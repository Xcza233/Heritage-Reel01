@echo off
rem Compile the C++ module for the editor. Close the Unreal Editor first.
call "%~dp0_FindEngine.bat" || (pause & exit /b 1)
"%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" HeritageBlockout_01Editor Win64 Development "-Project=%PROJECT%" -WaitMutex
pause
