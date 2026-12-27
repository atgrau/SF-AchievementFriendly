@echo off
rem Builds build\SFAF.dll. "build.bat test" also builds and runs the tests.
setlocal
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual Studio with C++ not found & exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1

msbuild SFAF.vcxproj /nologo /v:minimal /p:Configuration=Release /p:Platform=x64 || exit /b 1
if /i not "%~1"=="test" exit /b 0

if not exist build\tests mkdir build\tests
cl /nologo /std:c++20 /utf-8 /EHsc /O1 /MT /W4 /MP /DNOMINMAX /DWIN32_LEAN_AND_MEAN /Fobuild\tests\ /Febuild\tests\tests.exe ^
  tests\tests.cpp src\address_library.cpp src\catalog.cpp src\config.cpp src\filter.cpp src\game.cpp src\hash.cpp src\log.cpp src\policy.cpp || exit /b 1
build\tests\tests.exe "%~2"
