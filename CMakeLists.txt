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
    src/audio/audio_component.cpp
    src/audio/audio_component.hpp
    src/audio/audio_component_siren.cpp
    src/audio/audio_component_speech.cpp
    src/audio/constants/audio_constants.hpp
    src/audio/police_pursuit_music.cpp
    src/audio/police_pursuit_music.hpp
    src/audio/police_siren.cpp
    src/audio/police_siren.hpp
    src/audio/siren_math.cpp
    src/audio/siren_math.hpp
    src/audio/types/audio_state.hpp

    src/backup/backup_component.cpp
    src/backup/backup_component.hpp
    src/backup/constants/backup_constants.hpp
    src/backup/types/backup_state.hpp

    src/campaign/enums/police_campaign_enums.hpp
    src/campaign/enums/police_career_enums.hpp
    src/campaign/police_campaign.cpp
    src/campaign/police_campaign.hpp
    src/campaign/police_career.cpp
    src/campaign/police_career.hpp
    src/campaign/police_fleet.cpp
    src/campaign/police_fleet.hpp

    src/career/career_component.cpp
    src/career/career_component.hpp
    src/career/constants/career_constants.hpp
    src/career/frontend_career.cpp
    src/career/frontend_career.hpp
    src/career/police_career_menu.cpp
    src/career/police_career_menu.hpp
    src/career/police_career_profile.cpp
    src/career/police_career_profile.hpp
    src/career/police_garage.cpp
    src/career/police_garage.hpp

    src/contracts/ability_key_binding.hpp
    src/contracts/pursuit_music_request.hpp

    src/core/calling_conventions.hpp
    src/core/code_patch.cpp
    src/core/code_patch.hpp
    src/core/constants/core_constants.hpp
    src/core/constants/numeric_constants.hpp
    src/core/constants/platform_constants.hpp
    src/core/constants/settings_constants.hpp
    src/core/constants/text_constants.hpp
    src/core/game_memory.cpp
    src/core/game_memory.hpp
    src/core/logger.cpp
    src/core/logger.hpp
    src/core/settings.cpp
    src/core/settings.hpp
    src/core/vector3.hpp

    src/dllmain.cpp
    src/plugin.cpp
    src/plugin.hpp

    src/hooks/ability_key_patcher.cpp
    src/hooks/ability_key_patcher.hpp
    src/hooks/game_hook_callbacks.hpp
    src/hooks/game_hook_installer.hpp
    src/hooks/game_hooks.hpp
    src/hooks/install_audio.cpp
    src/hooks/install_frontend.cpp
    src/hooks/install_pursuit.cpp
    src/hooks/install_race.cpp
    src/hooks/player_pursuit_ai_bridge.cpp
    src/hooks/police_hook_state.hpp

    src/hud/constants/hud_constants.hpp
    src/hud/hud_component.cpp
    src/hud/hud_component.hpp
    src/hud/hud_component_abilities.cpp
    src/hud/police_hud.cpp
    src/hud/police_hud.hpp
    src/hud/types/hud_state.hpp

    src/nfs/activity.cpp
    src/nfs/activity.hpp
    src/nfs/ai_target.cpp
    src/nfs/ai_target.hpp
    src/nfs/mw05/activity.hpp
    src/nfs/collision_filters.cpp
    src/nfs/collision_filters.hpp
    src/nfs/game.cpp
    src/nfs/game.hpp
    src/nfs/ai_system.cpp
    src/nfs/ai_system.hpp
    src/nfs/cop_manager.cpp
    src/nfs/cop_manager.hpp
    src/nfs/cop_spawn_service.cpp
    src/nfs/cop_spawn_service.hpp
    src/nfs/enums/hud_minimap_enums.hpp
    src/nfs/enums/pursuit_enums.hpp
    src/nfs/enums/race_status_enums.hpp
    src/nfs/enums/sound_ai_enums.hpp
    src/nfs/feng_package.cpp
    src/nfs/feng_package.hpp
    src/nfs/feng_screen_factory_registry.cpp
    src/nfs/feng_screen_factory_registry.hpp
    src/nfs/freeroam_racers.cpp
    src/nfs/freeroam_racers.hpp
    src/nfs/frontend_dialog.cpp
    src/nfs/frontend_dialog.hpp
    src/nfs/hud_minimap.cpp
    src/nfs/hud_minimap.hpp
    src/nfs/hud_widgets.cpp
    src/nfs/hud_widgets.hpp
    src/nfs/icon_scroller_menu_framework.cpp
    src/nfs/icon_scroller_menu_framework.hpp
    src/nfs/interactive_music.cpp
    src/nfs/interactive_music.hpp
    src/nfs/language.hpp
    src/nfs/main_menu_framework.cpp
    src/nfs/main_menu_framework.hpp
    src/nfs/mw05/addresses.hpp
    src/nfs/mw05/audio_objects.hpp
    src/nfs/mw05/constants.hpp
    src/nfs/mw05/executable_profile.hpp
    src/nfs/mw05/interface_slots.hpp
    src/nfs/mw05/layouts.hpp
    src/nfs/mw05/native.hpp
    src/nfs/mw05/types.hpp
    src/nfs/mw05/virtual_slots.hpp
    src/nfs/perpetrator.cpp
    src/nfs/perpetrator.hpp
    src/nfs/pursuit.cpp
    src/nfs/pursuit.hpp
    src/nfs/race_status.cpp
    src/nfs/race_parameters.cpp
    src/nfs/race_status.hpp
    src/nfs/sound_ai.cpp
    src/nfs/vehicle_audio.cpp
    src/nfs/sound_ai.hpp
    src/nfs/vehicle.cpp
    src/nfs/pursuit_ai.cpp
    src/nfs/vehicle.hpp

    src/player/police_player.cpp
    src/player/police_player.hpp
    src/player/types/police_player_types.hpp

    src/pursuit/constants/pursuit_constants.hpp
    src/pursuit/enums/police_player_session_enums.hpp
    src/pursuit/enums/police_pursuit_continuation_enums.hpp
    src/pursuit/enums/pursuit_target_enums.hpp
    src/pursuit/player_attachable.cpp
    src/pursuit/player_attachable.hpp
    src/pursuit/player_pursuit_ai.cpp
    src/pursuit/player_pursuit_ai.hpp
    src/pursuit/police_bullhorn_controller.cpp
    src/pursuit/police_bullhorn_controller.hpp
    src/pursuit/police_player_session.cpp
    src/pursuit/police_player_session.hpp
    src/pursuit/police_pursuit.cpp
    src/pursuit/police_pursuit.hpp
    src/pursuit/police_pursuit_continuation.cpp
    src/pursuit/police_pursuit_continuation.hpp
    src/pursuit/police_radio_controller.cpp
    src/pursuit/police_radio_controller.hpp
    src/pursuit/police_suspect_observation_controller.cpp
    src/pursuit/police_suspect_observation_controller.hpp
    src/pursuit/police_target_selector.cpp
    src/pursuit/police_target_selector.hpp
    src/pursuit/police_unit_sound_registration.cpp
    src/pursuit/police_unit_sound_registration.hpp
    src/pursuit/pursuit_component.cpp
    src/pursuit/pursuit_component.hpp
    src/pursuit/pursuit_component_arrests.cpp
    src/pursuit/pursuit_component_membership.cpp
    src/pursuit/racer_heat_controller.cpp
    src/pursuit/racer_heat_controller.hpp
    src/pursuit/targeting_component.cpp
    src/pursuit/targeting_component.hpp
    src/pursuit/targeting_component_detection.cpp
    src/pursuit/targeting_component_targets.cpp
    src/pursuit/types/police_suspect_snapshot.hpp
    src/pursuit/types/pursuit_state.hpp
    src/pursuit/types/pursuit_target.hpp

    src/race/constants/race_constants.hpp
    src/race/enums/police_race_controller_enums.hpp
    src/race/police_race.cpp
    src/race/police_race.hpp
    src/race/police_race_controller.cpp
    src/race/police_race_controller.hpp
    src/race/race_component.cpp
    src/race/race_component.hpp
    src/race/types/police_race_types.hpp
    src/race/types/race_state.hpp

    src/resources/lzc_resource_loader.cpp
    src/resources/lzc_resource_loader.hpp

    src/runtime/constants/runtime_constants.hpp
    src/runtime/enums/police_player_lifecycle_enums.hpp
    src/runtime/police_player_lifecycle.cpp
    src/runtime/police_player_lifecycle.hpp
    src/runtime/police_runtime.hpp
    src/runtime/police_runtime_callbacks.cpp
    src/runtime/police_runtime_initialization.cpp
    src/runtime/types/police_configuration.hpp
    src/runtime/types/police_player_context.hpp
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
        src/nfs/game.cpp
        src/nfs/ai_system.cpp
        src/nfs/vehicle_audio.cpp
        src/nfs/cop_manager.cpp
        src/nfs/feng_package.cpp
        src/nfs/frontend_dialog.cpp
        src/nfs/hud_minimap.cpp
        src/nfs/hud_widgets.cpp
        src/nfs/main_menu_framework.cpp
        src/career/police_career_profile.cpp
        src/nfs/perpetrator.cpp
        src/nfs/ai_target.cpp
        src/nfs/pursuit.cpp
        src/nfs/race_status.cpp
        src/nfs/race_parameters.cpp
        src/nfs/activity.cpp
    src/nfs/activity.hpp
    src/nfs/mw05/activity.hpp
    src/nfs/collision_filters.cpp
        src/nfs/vehicle.cpp
        src/nfs/pursuit_ai.cpp
        src/pursuit/player_attachable.cpp
        src/hooks/player_pursuit_ai_bridge.cpp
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
