@echo off
rem Shimai Engine desktop build (MSVC, Visual Studio 2022 Build Tools):
rem   build\shimai.exe (the player, needs SDL2: tools\get_sdl2.bat), shtool, shcon, shrender
setlocal
cd /d "%~dp0"
if not exist build mkdir build
if not exist build\obj mkdir build\obj
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set CFLAGS=/nologo /O2 /W4 /wd4996 /Isrc\core
set CORE=src\core\sh_gra.c src\core\sh_script.c src\core\sh_vm.c src\core\sh_petals.c src\core\sh_compose.c
set HOST=src\host\sh_files.c
cl %CFLAGS% /Fobuild\obj\ /Febuild\shtool.exe src\tools\shtool.c %CORE% || exit /b 1
cl %CFLAGS% /Fobuild\obj\ /Febuild\shcon.exe src\tools\shcon.c %CORE% || exit /b 1
cl %CFLAGS% /Fobuild\obj\ /Febuild\shrender.exe src\tools\shrender.c %CORE% %HOST% || exit /b 1
if not exist third_party\SDL2\include\SDL.h (echo SDL2 missing: run tools\get_sdl2.bat & exit /b 1)
cl %CFLAGS% /Ithird_party\SDL2\include /Fobuild\obj\ /Febuild\shimai.exe src\host\sdl\shimai.c %CORE% %HOST% ^
   /link /LIBPATH:third_party\SDL2\lib\x64 SDL2.lib SDL2main.lib shell32.lib /SUBSYSTEM:WINDOWS || exit /b 1
copy /y third_party\SDL2\lib\x64\SDL2.dll build\ >nul
echo Built: build\shimai.exe build\shtool.exe build\shcon.exe build\shrender.exe
