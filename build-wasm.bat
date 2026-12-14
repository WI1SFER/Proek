@echo off
REM Сборка Web-порта (Emscripten + Canvas 2D).
setlocal

set EMSDK=D:\emsdk

if not exist "%EMSDK%\emsdk_env.bat" (
    echo emsdk не найден в %EMSDK%
    exit /b 1
)

REM emsdk_env сбрасывает PATH — сохраняем нужное и возвращаем после
set OLDPATH=%PATH%
call "%EMSDK%\emsdk_env.bat" >nul 2>&1
set PATH=%OLDPATH%;%PATH%

REM MinGW-w64 из WinGet: в имени каталога есть случайный суффикс, поэтому ищем.
for /d %%D in ("%LOCALAPPDATA%\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_*") do (
    if exist "%%D\mingw64\bin\gcc.exe" set "PATH=%%D\mingw64\bin;%PATH%"
)

cd /d "%~dp0"

emcmake cmake -S . -B build\wasm -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1

cmake --build build\wasm
if errorlevel 1 exit /b 1

echo.
echo Собрано: build\wasm\boulder.html
echo Запуск:  cd build\wasm ^&^& python -m http.server 8000
echo          затем открыть http://localhost:8000
