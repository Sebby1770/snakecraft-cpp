cmake_minimum_required(VERSION 3.16)

project(SnakecraftCpp
    VERSION 14.0.0
    DESCRIPTION "Wildheart, an open-world 3D snake survival game"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(snakecraft_core
    src/Game.cpp
    src/Survival.cpp
    src/Kingdom.cpp
    src/Whalesong.cpp
    src/Tidebound.cpp
    src/Riptide.cpp
    src/Starcoil.cpp
    src/FrontierLand.cpp
    src/Frontier.cpp
    src/Hunt.cpp
    src/Wildheart.cpp
    src/Wildcraft.cpp
    src/WildJournal.cpp
    src/Evercoil.cpp
    src/Wildsong.cpp
    src/Dragonwake.cpp
    src/RangeLand.cpp
    src/PlanetCode.cpp
    src/Skyhold.cpp
    src/SkyPost.cpp
    src/SkyRush.cpp
    src/FlightRecord.cpp
    src/Progress.cpp
    src/ScoreStore.cpp
    src/SaveManager.cpp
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

add_executable(snakecraft
    src/main.cpp
)

target_link_libraries(snakecraft
    PRIVATE
        snakecraft_core
)

option(SNAKECRAFT_BUILD_DESKTOP "Build the SDL2 desktop app" ON)

if(SNAKECRAFT_BUILD_DESKTOP)
    find_package(PkgConfig QUIET)

    if(PkgConfig_FOUND)
        pkg_check_modules(SDL2 QUIET IMPORTED_TARGET sdl2)
        pkg_check_modules(SDL2_IMAGE QUIET IMPORTED_TARGET SDL2_image)
        pkg_check_modules(SDL2_TTF QUIET IMPORTED_TARGET SDL2_ttf)
    endif()

    if(SDL2_FOUND AND SDL2_TTF_FOUND AND SDL2_IMAGE_FOUND)
        add_library(snakecraft_desktop STATIC
            src/Audio.cpp
            src/Expedition.cpp
            src/Launchpad.cpp
            src/Postcards.cpp
            src/StarWorld.cpp
            src/StarUI.cpp
            src/RangeScape.cpp
            src/WildSpirits.cpp
            src/WildSkies.cpp
            src/Sanctuary.cpp
            src/WildMenu.cpp
            src/Concert.cpp
            src/RangeTowns.cpp
            src/FrontierScape.cpp
            src/Bestiary.cpp
            src/WildCamp.cpp
            src/HeartView.cpp
            src/HeartUI.cpp
            src/HeartBook.cpp
            src/RangeView.cpp
            src/Lumina.cpp
            src/LuminaUI.cpp
            src/Wyrms.cpp
            src/DragonSkies.cpp
            src/DragonView.cpp
            src/DragonUI.cpp
            src/RangeUI.cpp
            src/RangeChart.cpp
            src/PlanetMaker.cpp
            src/StarBeasts.cpp
            src/Planets.cpp
            src/SkyUI.cpp
            src/PostArt.cpp
            src/PostUI.cpp
            src/SkyWorld.cpp
            src/SkyBeasts.cpp
            src/Archipelago.cpp
            src/SkyTown.cpp
            src/StoryUI.cpp
            src/TideUI.cpp
            src/DiveWorld.cpp
            src/SeaLife.cpp
            src/Reef.cpp
            src/Skywhale.cpp
            src/StoryWorld.cpp
            src/KingdomUI.cpp
            src/Island.cpp
            src/Weather.cpp
            src/FlightFX.cpp
            src/RushUI.cpp
            src/Evolution.cpp
            src/Creatures.cpp
            src/Settlements.cpp
            src/Starfall.cpp
            src/Studio.cpp
            src/Nova.cpp
            src/Raster.cpp
            src/SurvivalUI.cpp
            src/Graphics.cpp
            src/World.cpp
            src/Adventure.cpp
            src/Menus.cpp
        )

        target_link_libraries(snakecraft_desktop
            PUBLIC
                snakecraft_core
                PkgConfig::SDL2
                PkgConfig::SDL2_TTF
                PkgConfig::SDL2_IMAGE
        )

        add_executable(snakecraft_app MACOSX_BUNDLE src/SdlApp.cpp)
        target_link_libraries(snakecraft_app PRIVATE snakecraft_desktop)
        set_target_properties(snakecraft_app PROPERTIES
            OUTPUT_NAME "Snakecraft"
            MACOSX_BUNDLE_BUNDLE_NAME "Snakecraft"
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.sebby1770.snakecraft"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        )

        set(game_assets assets/valley.png assets/Jersey10-Regular.ttf assets/OFL.txt)
        if(APPLE)
            list(APPEND game_assets assets/Snakecraft.icns)
            set_target_properties(snakecraft_app PROPERTIES MACOSX_BUNDLE_ICON_FILE Snakecraft.icns)
            target_sources(snakecraft_app PRIVATE ${game_assets})
            set_source_files_properties(${game_assets} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        else()
            foreach(asset IN LISTS game_assets)
                configure_file("${asset}" "${asset}" COPYONLY)
            endforeach()
        endif()

        if(MSVC)
            target_compile_options(snakecraft_desktop PUBLIC /W4)
        else()
            target_compile_options(snakecraft_desktop PUBLIC -Wall -Wextra -Wpedantic)
        endif()
    else()
        message(WARNING "Missing SDL2, SDL2_ttf or SDL2_image. The terminal game will still build; install SDL2/SDL2_ttf/SDL2_image to build snakecraft_app.")
    endif()
endif()

include(CTest)

if(BUILD_TESTING)
    add_executable(snakecraft_tests
        tests/test_game.cpp
    )

    target_link_libraries(snakecraft_tests
        PRIVATE
            snakecraft_core
    )

    add_test(NAME core_mechanics COMMAND snakecraft_tests)

    add_executable(survival_tests tests/test_survival.cpp)
    target_link_libraries(survival_tests PRIVATE snakecraft_core)
    add_test(NAME survival_mechanics COMMAND survival_tests)

    add_executable(starfall_tests tests/test_starfall.cpp)
    target_link_libraries(starfall_tests PRIVATE snakecraft_core)
    add_test(NAME starfall_quest COMMAND starfall_tests)

    add_executable(riptide_tests tests/test_riptide.cpp)
    target_link_libraries(riptide_tests PRIVATE snakecraft_core)
    add_test(NAME riptide COMMAND riptide_tests)

    add_executable(planet_code_tests tests/test_planet_code.cpp)
    target_link_libraries(planet_code_tests PRIVATE snakecraft_core)
    add_test(NAME planet_code COMMAND planet_code_tests)

    add_executable(wildheart_tests tests/test_wildheart.cpp)
    target_link_libraries(wildheart_tests PRIVATE snakecraft_core)
    add_test(NAME wildheart COMMAND wildheart_tests)

    add_executable(dragonwake_tests tests/test_dragonwake.cpp)
    target_link_libraries(dragonwake_tests PRIVATE snakecraft_core)
    add_test(NAME dragonwake COMMAND dragonwake_tests)

    add_executable(wildsong_tests tests/test_wildsong.cpp)
    target_link_libraries(wildsong_tests PRIVATE snakecraft_core)
    add_test(NAME wildsong COMMAND wildsong_tests)

    add_executable(evercoil_tests tests/test_evercoil.cpp)
    target_link_libraries(evercoil_tests PRIVATE snakecraft_core)
    add_test(NAME evercoil COMMAND evercoil_tests)

    add_executable(starcoil_tests tests/test_starcoil.cpp)
    target_link_libraries(starcoil_tests PRIVATE snakecraft_core)
    add_test(NAME starcoil COMMAND starcoil_tests)

    add_executable(skypost_tests tests/test_skypost.cpp)
    target_link_libraries(skypost_tests PRIVATE snakecraft_core)
    add_test(NAME skypost COMMAND skypost_tests)

    add_executable(skyhold_tests tests/test_skyhold.cpp)
    target_link_libraries(skyhold_tests PRIVATE snakecraft_core)
    add_test(NAME skyhold COMMAND skyhold_tests)

    add_executable(tidebound_tests tests/test_tidebound.cpp)
    target_link_libraries(tidebound_tests PRIVATE snakecraft_core)
    add_test(NAME tidebound COMMAND tidebound_tests)

    add_executable(whalesong_tests tests/test_whalesong.cpp)
    target_link_libraries(whalesong_tests PRIVATE snakecraft_core)
    add_test(NAME whalesong COMMAND whalesong_tests)

    add_executable(skyrush_tests tests/test_skyrush.cpp)
    target_link_libraries(skyrush_tests PRIVATE snakecraft_core)
    add_test(NAME sky_rush COMMAND skyrush_tests)

    add_executable(aurora_tests tests/test_aurora.cpp)
    target_link_libraries(aurora_tests PRIVATE snakecraft_core)
    add_test(NAME aurora COMMAND aurora_tests)

    add_executable(kingdom_tests tests/test_kingdom.cpp)
    target_link_libraries(kingdom_tests PRIVATE snakecraft_core)
    add_test(NAME kingdom_progress COMMAND kingdom_tests)

    if(TARGET snakecraft_app)
        add_executable(wildheart_ui_tests tests/test_wildheart_ui.cpp)
        target_link_libraries(wildheart_ui_tests PRIVATE snakecraft_desktop)
        add_test(NAME wildheart_ui COMMAND wildheart_ui_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_executable(evercoil_ui_tests tests/test_evercoil_ui.cpp)
        target_link_libraries(evercoil_ui_tests PRIVATE snakecraft_desktop)
        add_test(NAME evercoil_ui COMMAND evercoil_ui_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")

        add_executable(star_ui_tests tests/test_star_ui.cpp)
        target_link_libraries(star_ui_tests PRIVATE snakecraft_desktop)
        add_test(NAME star_ui COMMAND star_ui_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_executable(sky_ui_tests tests/test_sky_ui.cpp)
        target_link_libraries(sky_ui_tests PRIVATE snakecraft_desktop)
        add_test(NAME sky_ui COMMAND sky_ui_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_executable(tide_ui_tests tests/test_tide_ui.cpp)
        target_link_libraries(tide_ui_tests PRIVATE snakecraft_desktop)
        add_test(NAME tide_ui COMMAND tide_ui_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_executable(story_ui_tests tests/test_story_ui.cpp)
        target_link_libraries(story_ui_tests PRIVATE snakecraft_desktop)
        add_test(NAME story_ui COMMAND story_ui_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_executable(rush_ui_tests tests/test_rush_ui.cpp)
        target_link_libraries(rush_ui_tests PRIVATE snakecraft_desktop)
        add_test(NAME rush_ui COMMAND rush_ui_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_executable(realm_ui_tests tests/test_realm_ui.cpp)
        target_link_libraries(realm_ui_tests PRIVATE snakecraft_desktop)
        add_test(NAME realm_ui COMMAND realm_ui_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_executable(expedition_tests tests/test_expedition.cpp)
        target_link_libraries(expedition_tests PRIVATE snakecraft_desktop)
        add_test(NAME survival_3d COMMAND expedition_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_executable(adventure_tests tests/test_adventure.cpp)
        target_link_libraries(adventure_tests PRIVATE snakecraft_desktop)
        add_test(NAME desktop_adventure COMMAND adventure_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_test(NAME desktop_capture COMMAND snakecraft_app --screenshot "${CMAKE_CURRENT_BINARY_DIR}/frame.png")
        set_tests_properties(wildheart_ui evercoil_ui star_ui sky_ui tide_ui story_ui rush_ui realm_ui survival_3d desktop_adventure desktop_capture PROPERTIES
            ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
    endif()
endif()
