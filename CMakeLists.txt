cmake_minimum_required(VERSION 3.16)
project(CopPlayerAlly LANGUAGES CXX)

if(NOT WIN32 OR CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "CopPlayerAlly must be cross-compiled as a 32-bit Windows DLL")
endif()

option(CPA_BUILD_LOAD_TEST "Build the standalone DLL loading smoke test" OFF)
option(CPA_BUILD_FNG_EDITOR "Build the native Win32 FNG editor" ON)

if(CPA_BUILD_FNG_EDITOR)
    add_executable(CopPlayerFngEditor WIN32
        tools/fng_editor/main.cpp
        tools/fng_editor/fng_document.cpp
        tools/fng_editor/fng_document.hpp
        tools/fng_editor/texture_cache.cpp
        tools/fng_editor/texture_cache.hpp
    )
    target_include_directories(CopPlayerFngEditor PRIVATE tools/fng_editor)
    set_target_properties(CopPlayerFngEditor PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED YES
    )
    target_link_libraries(CopPlayerFngEditor PRIVATE
        comctl32 comdlg32 shell32 gdi32 msimg32
    )
    if(MINGW)
        target_compile_options(CopPlayerFngEditor PRIVATE
            -Wall -Wextra -Wpedantic
        )
        target_link_options(CopPlayerFngEditor PRIVATE
            -municode
            -static
            -static-libgcc
            -static-libstdc++
        )
    endif()
endif()

add_library(CopPlayerAlly SHARED
    src/nfs/freeroam_racers.cpp
    src/nfs/freeroam_racers.hpp
    src/campaign/police_campaign.cpp
    src/campaign/police_campaign.hpp
    src/campaign/police_career.cpp
    src/campaign/police_career.hpp
    src/campaign/police_fleet.cpp
    src/campaign/police_fleet.hpp
    src/audio/police_pursuit_music.cpp
    src/audio/police_pursuit_music.hpp
    src/audio/police_siren.cpp
    src/audio/police_siren.hpp
    src/audio/siren_math.cpp
    src/audio/siren_math.hpp
    src/core/code_patch.cpp
    src/core/code_patch.hpp
    src/core/game_memory.cpp
    src/core/game_memory.hpp
    src/core/logger.cpp
    src/core/logger.hpp
    src/core/settings.cpp
    src/core/settings.hpp
    src/dllmain.cpp
    src/features/police_abilities.hpp
    src/hooks/game_hooks.hpp
    src/hooks/police_hook_state.hpp
    src/hud/police_hud.cpp
    src/hud/police_hud.hpp
    src/player/police_player.cpp
    src/player/police_player.hpp
    src/pursuit/police_pursuit.cpp
    src/pursuit/police_pursuit.hpp
    src/pursuit/player_pursuit_ai.cpp
    src/pursuit/player_pursuit_ai.hpp
    src/pursuit/player_attachable.cpp
    src/pursuit/player_attachable.hpp
    src/pursuit/police_pursuit_request_target.cpp
    src/pursuit/police_pursuit_request_target.hpp
    src/pursuit/police_player_session.cpp
    src/pursuit/police_player_session.hpp
    src/pursuit/police_pursuit_continuation.cpp
    src/pursuit/police_pursuit_continuation.hpp
    src/pursuit/police_bullhorn_controller.cpp
    src/pursuit/police_bullhorn_controller.hpp
    src/pursuit/police_suspect_observation_controller.cpp
    src/pursuit/police_suspect_observation_controller.hpp
    src/pursuit/police_radio_controller.cpp
    src/pursuit/police_radio_controller.hpp
    src/pursuit/police_target_selector.cpp
    src/pursuit/police_target_selector.hpp
    src/pursuit/pursuit_target.hpp
    src/pursuit/racer_heat_controller.cpp
    src/pursuit/racer_heat_controller.hpp
    src/plugin.cpp
    src/plugin.hpp
    src/nfs/executable_profile.hpp
    src/nfs/cop_manager.cpp
    src/nfs/cop_manager.hpp
    src/nfs/feng_package.cpp
    src/nfs/feng_package.hpp
    src/nfs/feng_screen_factory_registry.cpp
    src/nfs/feng_screen_factory_registry.hpp
    src/nfs/police_garage.cpp
    src/nfs/police_garage.hpp
    src/nfs/frontend_career.cpp
    src/nfs/frontend_career.hpp
    src/nfs/frontend_dialog.cpp
    src/nfs/frontend_dialog.hpp
    src/nfs/game_memory.hpp
    src/nfs/hud_minimap.cpp
    src/nfs/hud_minimap.hpp
    src/nfs/hud_widgets.cpp
    src/nfs/hud_widgets.hpp
    src/nfs/icon_scroller_menu_framework.cpp
    src/nfs/icon_scroller_menu_framework.hpp
    src/nfs/interactive_music.cpp
    src/nfs/interactive_music.hpp
    src/nfs/main_menu_framework.cpp
    src/nfs/main_menu_framework.hpp
    src/nfs/perpetrator.cpp
    src/nfs/perpetrator.hpp
    src/nfs/police_career_menu.cpp
    src/nfs/police_career_menu.hpp
    src/nfs/police_career_profile.cpp
    src/nfs/police_career_profile.hpp
    src/nfs/pursuit.cpp
    src/nfs/pursuit.hpp
    src/nfs/race_status.cpp
    src/nfs/race_status.hpp
    src/nfs/sound_ai.cpp
    src/nfs/sound_ai.hpp
    src/nfs/vehicle.cpp
    src/nfs/vehicle.hpp
    src/pursuit/police_unit_sound_registration.cpp
    src/pursuit/police_unit_sound_registration.hpp
    src/race/police_race_controller.cpp
    src/race/police_race_controller.hpp
    src/race/police_race.cpp
    src/race/police_race.hpp
    src/resources/lzc_resource_loader.cpp
    src/resources/lzc_resource_loader.hpp
    src/runtime/police_configuration.hpp
    src/runtime/police_player_lifecycle.cpp
    src/runtime/police_player_lifecycle.hpp
    src/runtime/police_world.hpp
)
target_include_directories(CopPlayerAlly PRIVATE src)
set_target_properties(CopPlayerAlly PROPERTIES
    PREFIX ""
    SUFFIX ".asi"
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
)

target_compile_definitions(CopPlayerAlly PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

if(MINGW)
    target_compile_options(CopPlayerAlly PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        # MinGW emits this warning for valid x86 thiscall function pointers.
        -Wno-attributes
        -fno-exceptions
        -fno-rtti
    )
    target_link_options(CopPlayerAlly PRIVATE
        -static
        -static-libgcc
        -static-libstdc++
        -Wl,--enable-stdcall-fixup
        -Wl,--exclude-all-symbols
    )
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        add_custom_command(TARGET CopPlayerAlly POST_BUILD
            COMMAND "${CMAKE_STRIP}" --strip-unneeded
                "$<TARGET_FILE:CopPlayerAlly>"
            VERBATIM
        )
    endif()
endif()

if(CPA_BUILD_LOAD_TEST)
    add_executable(CopPlayerAllyLoadTest tests/load_test.cpp)
    add_executable(CopPlayerAllyCoreTest
        tests/core_test.cpp
        src/campaign/police_campaign.cpp
        src/campaign/police_career.cpp
        src/campaign/police_fleet.cpp
        src/audio/police_pursuit_music.cpp
        src/audio/police_siren.cpp
        src/audio/siren_math.cpp
        src/core/game_memory.cpp
        src/core/settings.cpp
        src/nfs/cop_manager.cpp
        src/nfs/feng_package.cpp
        src/nfs/frontend_dialog.cpp
        src/nfs/hud_minimap.cpp
        src/nfs/hud_widgets.cpp
        src/nfs/main_menu_framework.cpp
        src/nfs/police_career_profile.cpp
        src/nfs/perpetrator.cpp
        src/nfs/pursuit.cpp
        src/nfs/race_status.cpp
        src/nfs/vehicle.cpp
        src/pursuit/player_attachable.cpp
        src/pursuit/player_pursuit_ai.cpp
        src/pursuit/police_player_session.cpp
        src/pursuit/police_pursuit_continuation.cpp
        src/pursuit/police_target_selector.cpp
        src/pursuit/racer_heat_controller.cpp
        src/race/police_race.cpp
        src/race/police_race_controller.cpp
        src/runtime/police_player_lifecycle.cpp
    )
    add_executable(CopPlayerFngDocumentTest
        tools/fng_editor/fng_document_test.cpp
        tools/fng_editor/fng_document.cpp
        tools/fng_editor/fng_document.hpp
    )
    target_include_directories(
        CopPlayerFngDocumentTest PRIVATE tools/fng_editor)
    set_target_properties(CopPlayerFngDocumentTest PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED YES
    )
    target_include_directories(CopPlayerAllyCoreTest PRIVATE src)
    if(MINGW)
        target_link_options(CopPlayerAllyLoadTest PRIVATE
            -static
            -static-libgcc
            -static-libstdc++
        )
        target_compile_options(CopPlayerAllyCoreTest PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Wno-attributes
        )
        target_link_options(CopPlayerAllyCoreTest PRIVATE
            -static
            -static-libgcc
            -static-libstdc++
        )
        target_compile_options(CopPlayerFngDocumentTest PRIVATE
            -Wall -Wextra -Wpedantic
        )
        target_link_options(CopPlayerFngDocumentTest PRIVATE
            -static
            -static-libgcc
            -static-libstdc++
        )
    endif()
endif()
