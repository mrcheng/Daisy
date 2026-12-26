@echo off
setlocal
cd /d "%~dp0.."
for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do set "VS=%%i"
if not defined VS exit /b 1
call "%VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo || exit /b 1
if not exist windows\out mkdir windows\out
cd windows\out
set "DSP=..\..\DaisySP\Source"
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /I..\..\src /I%DSP% /I%DSP%\Utility /c ..\..\src\kicki_voice.cpp %DSP%\Filters\svf.cpp || exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /I..\..\src /I%DSP% ..\..\windows\check.cpp kicki_voice.obj svf.obj || exit /b 1
if "%1"=="check" exit /b 0
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /I..\..\src /I%DSP% /I..\..\libDaisy\src /Tp..\..\libDaisy\src\util\oled_fonts.c ..\..\windows\panel.cpp kicki_voice.obj svf.obj /Fe:Kicki.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib gdiplus.lib winmm.lib avrt.lib
