@echo off
setlocal
rem DWMLiquidGlass: builds everything into Build\x64\Release
rem   DWMLiquidGlass.exe       settings window and the background host started at sign-in
rem   DWMLiquidGlassExt.dll    the part that runs inside DWM
rem   dbghelp.dll, symsrv.dll  copied from the Windows SDK, used to download DWM's symbols
rem and tools\preview\preview.exe, which shows the material in an ordinary window.
rem Needs Visual Studio 2022 or later with the C++ workload, the Windows SDK, and the WIL package in
rem packages\ (restore it with NuGet, or see README.md).
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (echo vswhere.exe not found - install Visual Studio & exit /b 1)
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath`) do set "VSROOT=%%i"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property catalog_productLineVersion`) do set "VSYEAR=%%i"
set "MSB=%VSROOT%\MSBuild\Current\Bin\amd64\MSBuild.exe"
rem the projects ask for v143 (VS 2022); use the newest toolset when building with a later Visual Studio
set TOOLSET=
if exist "%VSROOT%\MSBuild\Microsoft\VC\v180\Platforms\x64\PlatformToolsets\v145" set TOOLSET=/p:PlatformToolset=v145
cd /d "%~dp0"
if not exist "packages\Microsoft.Windows.ImplementationLibrary.1.0.240122.1\include\wil\common.h" (
  echo WIL is missing: restore NuGet packages ^(nuget restore DWMBlurGlass.sln^) or see README.md
  exit /b 1
)
"%MSB%" DWMBlurGlassExt\DWMBlurGlassExt.vcxproj /nologo /v:m /m:1 /p:CL_MPCount=4 /p:Configuration=Release /p:Platform=x64 %TOOLSET% "/p:SolutionDir=%~dp0\" || exit /b 1
"%MSB%" DWMBlurGlass\DWMBlurGlass.vcxproj /nologo /v:m /m:1 /p:CL_MPCount=4 /p:Configuration=Release /p:Platform=x64 %TOOLSET% "/p:SolutionDir=%~dp0\" || exit /b 1

set "DBG=%ProgramFiles(x86)%\Windows Kits\10\Debuggers\x64"
if exist "%DBG%\symsrv.dll" (
  copy /y "%DBG%\dbghelp.dll" Build\x64\Release\ >nul
  copy /y "%DBG%\symsrv.dll" Build\x64\Release\ >nul
) else (
  echo Note: Debugging Tools for Windows not found; copy dbghelp.dll and symsrv.dll next to DWMLiquidGlass.exe yourself.
)
call tools\preview\build.bat || exit /b 1
echo.
echo OK: Build\x64\Release\DWMLiquidGlass.exe, DWMLiquidGlassExt.dll, tools\preview\preview.exe
