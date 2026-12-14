#!/usr/bin/env bash
# Сборка Linux-порта (ANSI-терминал). Запускать внутри WSL.
set -e

cd "$(dirname "$0")"

if [ ! -f core/assets.c ]; then
    echo "Генерация ассетов..."
    python3 tools/gen_assets.py
fi

cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/linux

echo
echo "Собрано: build/linux/boulder_term"
