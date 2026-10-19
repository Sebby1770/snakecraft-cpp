cmake_minimum_required(VERSION 3.16)

project(SnakecraftCpp
    VERSION 1.1.0
    DESCRIPTION "A small snake in a 3D jungle"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(snakecraft_core
    src/sim/Jungle.cpp
    src/sim/Snake.cpp
    src/sim/Run.cpp
    src/sim/Ledger.cpp
)

target_include_directories(snakecraft_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(MSVC)
    target_compile_options(snakecraft_core PRIVATE /W4)
else()
    target_compile_options(snakecraft_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

find_package(SQLite3)
if(SQLite3_FOUND)
    target_compile_definitions(snakecraft_core PUBLIC SNAKECRAFT_HAS_SQLITE=1)
    target_link_libraries(snakecraft_core PUBLIC SQLite::SQLite3)
else()
    message(WARNING "SQLite3 not found; the run ledger is disabled and the game still builds")
endif()

add_executable(snakecraft
    src/term/TermApp.cpp
)
target_link_libraries(snakecraft PRIVATE snakecraft_core)
if(MSVC)
    target_compile_options(snakecraft PRIVATE /W4)
else()
    target_compile_options(snakecraft PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
add_executable(snakecraft_tests
    tests/test_game.cpp
)
target_link_libraries(snakecraft_tests PRIVATE snakecraft_core)
if(MSVC)
    target_compile_options(snakecraft_tests PRIVATE /W4)
else()
    target_compile_options(snakecraft_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME core COMMAND snakecraft_tests)

option(SNAKECRAFT_BUILD_DESKTOP "Build the raylib jungle app" ON)

if(SNAKECRAFT_BUILD_DESKTOP)
    include(FetchContent)
    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.5
        GIT_SHALLOW TRUE
    )
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(raylib)

    add_executable(snakecraft_app MACOSX_BUNDLE
        src/app/main.cpp
        src/app/Scene.cpp
    )
    target_link_libraries(snakecraft_app PRIVATE snakecraft_core raylib)
    target_compile_definitions(snakecraft_app PRIVATE
        SNAKECRAFT_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"
    )
    set_target_properties(snakecraft_app PROPERTIES
        OUTPUT_NAME "Snakecraft"
        MACOSX_BUNDLE_BUNDLE_NAME "Snakecraft"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.sebby1770.snakecraft"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    )
    if(MSVC)
        target_compile_options(snakecraft_app PRIVATE /W4)
    else()
        target_compile_options(snakecraft_app PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()
