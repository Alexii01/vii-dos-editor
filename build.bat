@echo off
if not exist build\nul mkdir build
if exist build\editor.exe del build\editor.exe

cd src
del *.obj
if exist main.exe del main.exe
if exist turboc.cfg del turboc.cfg

tasm /ml mem.asm
if errorlevel 1 goto failed

tcc -ml main.cpp gfx.cpp image.cpp keys.cpp menus.cpp topbar.cpp popup.cpp selector.cpp inputfld.cpp ui.cpp mem.obj
if errorlevel 1 goto failed

copy main.exe ..\build\editor.exe > nul
del main.exe
del *.obj
cd ..
echo.
echo Build OK: build\EDITOR.EXE
goto end

:failed
cd ..
echo.
echo Build FAILED

:end
pause