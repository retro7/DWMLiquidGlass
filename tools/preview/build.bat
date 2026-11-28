@echo off
setlocal
rem Builds tools\preview\preview.exe: the LiquidGlass brush in an ordinary window (nothing is loaded into DWM).
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSROOT=%%i"
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
set ROOT=..\..
set WIL=%ROOT%\packages\Microsoft.Windows.ImplementationLibrary.1.0.240122.1\include
if not exist "%WIL%\wil\common.h" (echo WIL not found in %WIL% - restore the NuGet packages first & exit /b 1)
if not exist obj mkdir obj
cl /nologo /std:c++20 /O2 /EHsc /utf-8 /MT /DUNICODE /D_UNICODE /DNOMINMAX ^
   /I"%ROOT%\Common" /I"%ROOT%\DWMBlurGlassExt" /I"%ROOT%\DWMBlurGlassExt\Common" /I"%WIL%" ^
   preview.cpp "%ROOT%\Common\Common.cpp" "%ROOT%\Common\VersionHelper.cpp" /Fo:obj\ /Fe:preview.exe /link /SUBSYSTEM:WINDOWS || exit /b 1
echo OK: tools\preview\preview.exe
