@echo off
setlocal
pushd "%~dp0"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCROOT=%%i"
if not defined VCROOT goto fail
call "%VCROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto fail
python catalog.py || goto fail
set "FLAGS=/nologo /std:c++17 /utf-8 /EHsc /W4 /WX /MT /O2 /Isrc /Ibuild /Isdk"
cl %FLAGS% /LD src\keyside.cpp /Fobuild\keyside.obj /link /OUT:build\Keyside.asi /IMPLIB:build\keyside.lib gdiplus.lib || goto fail
for %%t in (smoke phone_test game preview) do (
    cl %FLAGS% tests\%%t.cpp /Fobuild\%%t.obj /Febuild\%%t.exe /link gdiplus.lib || goto fail
    build\%%t.exe "%LOCALAPPDATA%\VODKA" || goto fail
)
python package.py || goto fail
popd
exit /b 0
:fail
echo Build or tests failed.
popd
exit /b 1
