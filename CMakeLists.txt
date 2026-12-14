cmake_minimum_required(VERSION 3.20)
project(boulderlike C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

# ---------------------------------------------------------------- Lua
set(LUA_DIR ${CMAKE_SOURCE_DIR}/third_party/lua)
file(GLOB LUA_SRC ${LUA_DIR}/src/*.c)
list(FILTER LUA_SRC EXCLUDE REGEX "/(lua|luac|onelua)\\.c$")

add_library(lua STATIC ${LUA_SRC})
target_include_directories(lua PUBLIC ${LUA_DIR}/src)

# ---------------------------------------------------------------- ассеты
set(ASSETS_C ${CMAKE_SOURCE_DIR}/core/assets.c)
if(NOT EXISTS ${ASSETS_C})
    message(FATAL_ERROR
        "core/assets.c отсутствует. Запустите: python tools/gen_assets.py")
endif()

# ---------------------------------------------------------------- ядро
set(CORE_SRC
    core/core.c
    core/gfx.c
    core/util.c
    core/level.c
    core/game.c
    core/vm.c
    ${ASSETS_C}
)

add_library(core STATIC ${CORE_SRC})
target_include_directories(core PUBLIC
    ${CMAKE_SOURCE_DIR}/core
    ${LUA_DIR}/src)
target_link_libraries(core PUBLIC lua)
if(NOT WIN32)
    target_link_libraries(core PUBLIC m)
endif()

# ---------------------------------------------------------------- платформы
if(WIN32)
    add_executable(boulder platform/win32/main.c)
    target_link_libraries(boulder PRIVATE core)
    # GUI-приложение без консольного окна. CMake сам подставит нужный флаг:
    # -mwindows для MinGW/GCC, /SUBSYSTEM:WINDOWS для MSVC.
    set_target_properties(boulder PROPERTIES
        OUTPUT_NAME "boulder"
        WIN32_EXECUTABLE TRUE)
endif()

if(UNIX)
    add_executable(boulder_term platform/linux_term/main.c)
    target_link_libraries(boulder_term PRIVATE core)
endif()

if(EMSCRIPTEN)
    add_executable(boulder platform/wasm/main.c)
    target_link_libraries(boulder PRIVATE core)
    set_target_properties(boulder PROPERTIES
        OUTPUT_NAME "boulder"
        SUFFIX ".html")
    target_link_options(boulder PRIVATE
        -sWASM=1
        -sSINGLE_FILE=1
        -sALLOW_MEMORY_GROWTH=0
        -sINITIAL_MEMORY=33554432
        -sMODULARIZE=0
        -sEXPORTED_RUNTIME_METHODS=['ccall','cwrap']
        -sENVIRONMENT=web
        --shell-file=${CMAKE_SOURCE_DIR}/platform/wasm/index.html
    )
endif()

add_executable(boulder_null platform/null/main.c)
target_link_libraries(boulder_null PRIVATE core)
