@echo off
rem Usage: build.bat <ScriptHookV SDK folder>
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
set F=/nologo /std:c++17 /O2 /EHsc /MT /DUNICODE /D_UNICODE /DNOMINMAX /Fobuild\
cl %F% /W4 src\test.cpp /Febuild\test.exe /link dxguid.lib dinput8.lib user32.lib || exit /b 1
cl %F% /W3 /LD /I"%~1\inc" src\plugin.cpp /Febuild\G29Wheel.asi /link /LIBPATH:"%~1\lib" ScriptHookV.lib dxguid.lib dinput8.lib user32.lib || exit /b 1
