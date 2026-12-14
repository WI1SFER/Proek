@echo off
REM Сборка Windows-порта (Win32 + GDI).
setlocal

REM MinGW-w64 из WinGet: в имени каталога есть случайный суффикс, поэтому ищем.
set "MINGW="
for /d %%D in ("%LOCALAPPDATA%\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_*") do (
    if exist "%%D\mingw64\bin\gcc.exe" set "MINGW=%%D\mingw64\bin"
)
if defined MINGW (
    set "PATH=%MINGW%;%PATH%"
) else (
    where gcc >nul 2>&1 || (
        echo MinGW-w64 не найден. Установите:
        echo   winget install --id BrechtSanders.WinLibs.POSIX.UCRT -e
        exit /b 1
    )
)

cd /d "%~dp0"

if not exist core\assets.c (
    echo Генерация ассетов...
    python tools\gen_assets.py
    if errorlevel 1 exit /b 1
)

cmake -S . -B build\win32 -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1

cmake --build build\win32
if errorlevel 1 exit /b 1

echo.
echo Собрано: build\win32\boulder.exe
