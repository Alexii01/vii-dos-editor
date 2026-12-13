@echo off
if not exist obj\nul mkdir obj
if not exist build\nul mkdir build
make
if errorlevel 1 goto failed
echo.
echo Build OK: build\EDITOR.EXE
goto end

:failed
echo.
echo Build FAILED

:end
pause