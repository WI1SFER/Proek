# Boulderlike

Клон **Boulder Dash** (First Star Software, 1984) для семестрового проекта.

Ядро — C11 без единой сторонней зависимости, кроме встроенного Lua 5.4.7.
Вся игровая логика — в Lua-скрипте. Один и тот же код собирается под
Windows, Linux и Web (WASM).

## Что сделано

| Порт | Процессор | Графика | Ввод | Сборка |
|---|---|---|---|---|
| `win32` | x86-64 | GDI, `StretchDIBits`, 8bpp DIB | клавиатура, мышь | `build.bat` |
| `linux_term` | x86-64 | ANSI-терминал, xterm-256 | клавиатура | `build-linux.bat` |
| `wasm` | wasm32 | Canvas 2D, `putImageData` | клавиатура, мышь, touch | `build-wasm.bat` |

Требования методички закрыты тремя портами: 3 категории ОС (Windows, Unix,
Web), 2 разрядности (64 и 32 бита), 3 вида графики (терминал, индексированный
8bpp ретро-формат, современный GDI/Canvas), 3 вида ввода (клавиатура, мышь,
touch). Подробный разбор — в `docs/COMPLIANCE.md`.

## Быстрый старт

### Windows

```bat
build.bat
build\win32\boulder.exe
```

### Linux (через WSL2)

```bat
build-linux.bat
```

или внутри WSL:

```bash
./build-linux.sh
./build/linux/boulder_term
```

### Web

```bat
build-wasm.bat
cd build\wasm
python -m http.server 8000
```

Затем открыть <http://localhost:8000/boulder.html>.

Сборка — один самодостаточный файл `boulder.html` (~380 КБ): WASM внутри,
никаких внешних запросов, можно открыть с диска.

## Управление

| Действие | Клавиши | Мышь / тач |
|---|---|---|
| Движение | стрелки, WASD | свайп (только touch) |
| Пауза | Space | клик, тап |
| Рестарт уровня | R | — |
| Выход | Esc | — |

Раскладка понимается и русская: ЦФЫВ работают как WASD.

## Как это устроено

```
core/          ядро на C11 — не знает ни одной платформы
  pal.h        контракт: video, input, time, fs, log
  core.c       главный цикл, фиксированный шаг 50 мс
  gfx.c        кадровый буфер 320×200×8bpp, блит, шрифт 5×7
  level.c      побайтовый разбор .lvl (не зависит от порядка байт)
  vm.c         мост C ↔ Lua: 17 привязок, ничего больше
  game.c       состояние и отрисовка (правил здесь нет)
  util.c       xorshift32 + CRC32
  assets.c     сгенерирован из game/ и tools/gen_assets.py
game/
  main.lua     вся игровая логика
  levels/      три уровня в текстовом формате
platform/
  win32/       GDI
  linux_term/  ANSI
  wasm/        Emscripten + Canvas 2D
  null/        без окна, для проверки логики (--sim N)
tools/
  gen_assets.py  генерирует core/assets.c из game/ и палитры
  shot.ps1       скриншот окна Windows
  keys.ps1       отправка клавиш в окно Windows
  term_shot.py   снимок терминального порта в PNG (через pty)
  dump_frame.py  дамп кадра в PNG
```

### Контракт платформы

Ядро не содержит ни одного `#ifdef` по платформе. Всё, что зависит от ОС,
приходит через `struct pal` из `core/pal.h`: пять подсистем — видео, ввод,
время, файловая система, лог. Кадр всегда `uint8_t[320*200]` с индексами
палитры, ровно формат VGA mode 13h.

Поэтому добавление порта — это один файл `platform/<имя>/main.c`, который
заполняет пять указателей на функции и вызывает `core_run()`.

### Границы Lua

Lua получает только таблицу `core` из 17 функций: чтение/запись клетки,
позиция игрока, счётчики, выход, ГПСЧ, лог. Видео, ввода, времени и файлов
в Lua нет вообще — `io`, `os`, `dofile`, `loadfile` удалены из глобальной
таблицы при инициализации. Правила игры не могут ничего сломать в платформе.

### Детерминизм

Логика воспроизводима побитово на всех платформах: xorshift32 вместо
`rand()`, побайтовый разбор уровней, побайтовый CRC32. Проверка:

```
boulder_null --sim 5
```

на x86-64 Windows и x86-64 Linux даёт одно и то же:

```
sim ticks=5 status=0 player=(4,3) collected=0 exit_open=0 crc=52a53efa
```

### Проверка логики без окна

`boulder_null` умеет прогонять игру без графики:

| Ключ | Что делает |
|---|---|
| `--sim N` | N тиков по фиксированному сценарию, печатает CRC кадра |
| `--check` | обход в ширину: проверяет, что алмазы и выход достижимы на всех уровнях |
| `--run "RRDD"` | выполняет сценарий: `R/D/L/U` — ходы, `.` — пропуск тика, печатает сетку |

```
> boulder_null --check
level 0 (level01.lvl): reachable: diamonds=5/4 exit=yes
level 1 (level02.lvl): reachable: diamonds=5/5 exit=yes
level 2 (level03.lvl): reachable: diamonds=6/6 exit=yes
```

Прохождение первого уровня целиком:

```
> boulder_null --run "DDDDDDDRRRRRRRRRRRRUUUUUUUULLLLLLLLRDDDDDDDR" --level 0
script=... status=1 player=(9,8) collected=5/4 exit_open=1 score=150
```

`status=1` — победа.

## Уровни

Текстовый формат, читается побайтово:

```
name=Level 1 - First Dig
diamonds=4
time=150
map=
####################
#..................#
#..P...............#
#..................#
#....O.......O.....#
...
```

Символы: `.` пусто, `:` земля, `#` стена, `O` камень, `*` алмаз,
`A` амёба, `F` светляк, `B` бабочка, `E` выход, `P` старт игрока.

После правки `game/main.lua`, уровней или палитры нужно перегенерировать
ассеты:

```bash
python tools/gen_assets.py
```

## Сборка вручную

```bash
cmake -S . -B build/win32 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/win32
```

Для WASM используется `emcmake cmake` — см. `build-wasm.bat`.

## Документация

- `docs/COMPLIANCE.md` — таблица соответствия требованиям методички;
- `docs/DEMO.md` — сценарий показа;
- `docs/SETUP.md` — установка инструментов с нуля;
- `docs/PLAN.md` — исходный план;
- `docs/porting-win32-linux_term.md`, `docs/porting-dos-wasm.md` — заметки
  по портам.

## Ограничения

- Звука, анимаций, меню и редактора уровней нет — исключены из объёма работ.
- Автоматизированных тестов нет — исключены решением заказчика.
- Порт DOS (i386, VGA mode 13h) не реализован: требования закрыты тремя
  готовыми портами, DOS добавил бы только четвёртую ОС.
