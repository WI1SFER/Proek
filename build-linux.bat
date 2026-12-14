@echo off
REM Сборка Linux-порта внутри WSL.
setlocal
cd /d "%~dp0"
wsl -d Ubuntu -- bash -lc "cd /mnt/d/UNIK/GAME && ./build-linux.sh"
