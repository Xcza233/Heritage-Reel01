@echo off
rem Locate Unreal Engine 5.6. Set UE_ROOT yourself if your engine lives elsewhere, e.g.
rem   set UE_ROOT=C:\Program Files\Epic Games\UE_5.6
if defined UE_ROOT goto :check
if exist "C:\Program Files\Epic Games\UE_5.6\Engine\Build\BatchFiles\Build.bat" set "UE_ROOT=C:\Program Files\Epic Games\UE_5.6"
if not defined UE_ROOT if exist "D:\Program Files\Epic Games\UE_5.6\Engine\Build\BatchFiles\Build.bat" set "UE_ROOT=D:\Program Files\Epic Games\UE_5.6"
if not defined UE_ROOT if exist "D:\UE_5.6\Engine\Build\BatchFiles\Build.bat" set "UE_ROOT=D:\UE_5.6"
:check
if not exist "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" (
  echo Could not find Unreal Engine 5.6. Run:  set UE_ROOT=^<your UE_5.6 folder^>  and try again.
  exit /b 1
)
set "PROJECT=%~dp0..\HeritageBlockout_01.uproject"
exit /b 0
