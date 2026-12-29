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
set "SDK=%LOCALAPPDATA%\Kicki\Link-4.1.1"
if not exist "%SDK%\include\ableton\Link.hpp" (
  git clone --depth 1 --branch Link-4.1.1 --recurse-submodules --shallow-submodules https://github.com/Ableton/link.git "%SDK%" || exit /b 1
)
set "CL=/bigobj /D_WIN32_WINNT=0x0A00 /DLINK_PLATFORM_WINDOWS=1 /DINCL_EXTRA_HTON_FUNCTIONS=1 /DASIO_STANDALONE=1 /DASIO_NO_TYPEID=1 /I"%SDK%\include" /I"%SDK%\modules\asio-standalone\include""
set "APP=Kicki.exe"
set "RESOURCE=..\..\windows\link.rc"
if /i "%1"=="share" (
  set "APP=Kicki-Windows-x64.exe"
  set "RESOURCE=share.rc"
  copy /y "%LOCALAPPDATA%\Kicki\presets-v1.txt" share-presets.txt >nul || exit /b 1
  >share.rc echo #pragma code_page^(65001^)
  >>share.rc echo #include "../link.rc"
  >>share.rc echo 301 RCDATA "share-presets.txt"
)
rc /nologo /fo link.res %RESOURCE% || exit /b 1
set "LINK=link.res ws2_32.lib iphlpapi.lib"
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /I..\..\src /I%DSP% /I..\..\libDaisy\src /Tp..\..\libDaisy\src\util\oled_fonts.c ..\..\windows\panel.cpp kicki_voice.obj svf.obj /Fe:%APP% /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib gdiplus.lib winmm.lib avrt.lib windowsapp.lib comdlg32.lib shell32.lib
