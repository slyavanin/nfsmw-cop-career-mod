cmake_minimum_required(VERSION 3.16)
project(CopPlayerAlly LANGUAGES CXX)

if (NOT WIN32 OR CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "CopPlayerAlly must be cross-compiled as a 32-bit Windows DLL")
endif ()

option(CPA_BUILD_LOAD_TEST "Build the standalone DLL loading smoke test" OFF)
option(CPA_BUILD_FNG_EDITOR "Build the native Win32 FNG editor" ON)

if (CPA_BUILD_FNG_EDITOR)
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
    if (MINGW)
        target_compile_options(CopPlayerFngEditor PRIVATE
                -Wall -Wextra -Wpedantic
        )
        target_link_options(CopPlayerFngEditor PRIVATE
                -municode
                -static
                -static-libgcc
                -static-libstdc++
        )
    endif ()
endif ()

set(CPA_GAME_SOURCES
        src/audio/sound_system.cpp
        src/audio/sound_system.hpp
        src/audio/sound_system_siren.cpp
        src/audio/sound_system_speech.cpp
        src/audio/constants/audio_constants.hpp
        src/audio/police_pursuit_music.cpp
        src/audio/police_pursuit_music.hpp
        src/audio/police_siren.cpp
        src/audio/police_siren.hpp
        src/audio/siren_math.cpp
        src/audio/siren_math.hpp
        src/audio/types/audio_state.hpp

        src/pursuit/backup/backup_component.cpp
        src/pursuit/backup/backup_component.hpp
        src/pursuit/backup/types/backup_state.hpp

        src/campaign/enums/police_campaign_enums.hpp
        src/campaign/enums/police_career_enums.hpp
        src/campaign/police_campaign.cpp
        src/campaign/police_campaign.hpp
        src/campaign/police_career.cpp
        src/campaign/police_career.hpp
        src/campaign/police_fleet.cpp
        src/campaign/police_fleet.hpp

        src/career/career_system.cpp
        src/career/career_system.hpp
        src/career/constants/career_constants.hpp
        src/career/frontend_career.cpp
        src/career/frontend_career.hpp
        src/career/police_career_menu.cpp
        src/career/police_career_menu.hpp
        src/career/promotion_messages.cpp
        src/career/police_profile_codec.cpp
        src/career/police_milestones.cpp
        src/nfs/milestone_menu.cpp
        src/nfs/milestone.cpp
        src/nfs/milestone.hpp
        src/career/police_career_profile.cpp
        src/career/police_career_profile.hpp
        src/career/police_garage.cpp
        src/career/police_garage.hpp
        src/career/police_performance.cpp
        src/career/police_performance.hpp
        src/nfs/performance_parts.hpp

        src/contracts/ability_key_binding.hpp
        src/contracts/pursuit_music_request.hpp

        src/core/save_game_file.cpp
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


        src/hooks/install_resources.cpp
        src/hooks/install_garage.cpp
        src/hooks/ability_key_patcher.cpp
        src/hooks/ability_key_patcher.hpp
        src/hooks/game_hook_callbacks.hpp
        src/hooks/game_hook_installer.hpp
        src/hooks/game_hooks.hpp
        src/hooks/install_audio.cpp
        src/hooks/install_police_notifications.cpp
        src/hooks/install_frontend.cpp
        src/hooks/install_pursuit.cpp
        src/hooks/install_race.cpp
        src/hooks/player_pursuit_ai_bridge.cpp
        src/hooks/police_hook_state.hpp

        src/hud/constants/hud_constants.hpp
        src/hud/hud_system.cpp
        src/hud/hud_system.hpp
        src/hud/hud_system_abilities.cpp
        src/hud/police_hud.cpp
        src/hud/police_hud.hpp
        src/hud/types/hud_state.hpp

        src/nfs/activity.cpp
        src/nfs/activity.hpp
        src/nfs/quick_race_options.cpp
        src/nfs/quick_race_options.hpp
        src/nfs/mw05/quick_race_options.hpp
        src/nfs/ai_target.cpp
        src/nfs/ai_target.hpp
        src/nfs/mw05/activity.hpp
        src/nfs/collision_filters.cpp
        src/nfs/collision_filters.hpp
        src/game/game.cpp
        src/game/game.hpp
        src/game/game_initialization.cpp
        src/frontend/frontend_system.cpp
        src/frontend/frontend_system.hpp
        src/player/player_system.cpp
        src/player/player_system.hpp
        src/player/enums/player_role.hpp
        src/physics/physics_system.hpp
        src/nfs/racer_drive_task.cpp
        src/nfs/rigid_body.cpp
        src/resources/resource_system.hpp
        src/vehicles/vehicle_system.hpp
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
        src/world/vehicle_population.cpp
        src/world/vehicle_population.hpp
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
        src/nfs/mw05/car_record.hpp
        src/nfs/mw05/career_menu.hpp
        src/nfs/mw05/career_race.hpp
        src/nfs/mw05/frontend_dialog.hpp
        src/nfs/mw05/game_random.hpp
        src/nfs/mw05/milestone_menu.hpp
        src/nfs/mw05/music_flow.hpp
        src/nfs/mw05/opponent_generator.hpp
        src/nfs/mw05/police_radio_observers.hpp
        src/nfs/mw05/police_speech.hpp
        src/nfs/mw05/pursuit_intro.hpp
        src/nfs/mw05/race_presentation.hpp
        src/nfs/mw05/racer_catchup.hpp
        src/nfs/mw05/racer_factory.hpp
        src/nfs/mw05/racer_recovery.hpp
        src/nfs/mw05/racer_tire_damage.hpp
        src/nfs/mw05/racer_vehicle.hpp
        src/nfs/mw05/road_navigation.hpp
        src/nfs/mw05/sound_ai.hpp
        src/nfs/mw05/vehicle_customization.hpp
        src/nfs/mw05/ability_key.hpp
        src/nfs/mw05/car_model_attributes.hpp
        src/nfs/mw05/frontend_hooks.hpp
        src/nfs/mw05/garage_hooks.hpp
        src/nfs/mw05/language.hpp
        src/nfs/mw05/police_notifications.hpp
        src/nfs/mw05/pursuit.hpp
        src/nfs/mw05/pursuit_hooks.hpp
        src/nfs/mw05/race_hooks.hpp
        src/nfs/mw05/race_vehicle_cache.hpp
        src/nfs/mw05/vehicle.hpp
        src/nfs/mw05/vehicle_performance.hpp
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
        src/nfs/career_race_database.cpp
        src/nfs/career_race_database.hpp
        src/nfs/race_parameters.cpp
        src/nfs/race_parameters.hpp
        src/nfs/race_status.hpp
        src/nfs/police_speech_events.cpp
        src/nfs/police_speech_events.hpp
        src/audio/police_report_queue.hpp
        src/audio/police_radio_events.cpp
        src/audio/police_radio_rollover.cpp
        src/audio/police_radio_native_events.cpp
        src/nfs/sound_ai.cpp
        src/nfs/audio_manager.cpp
        src/nfs/simulation_clock.cpp
        src/nfs/phone.cpp
        src/nfs/language.cpp
        src/nfs/frontend_database.cpp
        src/nfs/car_select.cpp
        src/nfs/car_model_attributes.cpp
        src/nfs/player_car_database.cpp
        src/nfs/car_sfx.cpp
        src/nfs/vehicle_perception.cpp
        src/nfs/vehicle_customization.cpp
        src/nfs/road_navigation.cpp
        src/nfs/road_navigation.hpp
        src/nfs/racer_vehicle.cpp
        src/nfs/racer_vehicle.hpp
        src/nfs/race_vehicle_cache.cpp
        src/nfs/race_vehicle_cache.hpp
        src/nfs/game_random.cpp
        src/nfs/game_random.hpp
        src/nfs/racer_factory.cpp
        src/nfs/opponent_generator.cpp
        src/nfs/racer_catchup.cpp
        src/nfs/racer_tire_damage.cpp
        src/nfs/attributes.cpp
        src/nfs/attributes.hpp
        src/nfs/fe_object.cpp
        src/nfs/fe_object.hpp
        src/nfs/game_manager.cpp
        src/nfs/game_manager.hpp
        src/nfs/grid_menu.cpp
        src/nfs/grid_menu.hpp
        src/nfs/music_flow.cpp
        src/nfs/music_flow.hpp
        src/nfs/race_bin.cpp
        src/nfs/race_bin.hpp
        src/nfs/racer_bust_state.cpp
        src/nfs/racer_bust_state.hpp
        src/nfs/speech_objects.cpp
        src/nfs/speech_objects.hpp
        src/nfs/resource_file.hpp
        src/core/listeners.hpp
        src/world/world_listener.hpp
        src/nfs/camera.cpp
        src/nfs/camera.hpp
        src/pursuit/police_pursuit_intro.cpp
        src/pursuit/police_pursuit_intro.hpp
        src/nfs/racer_recovery.cpp
        src/nfs/race_hud.cpp
        src/nfs/race_hud.hpp
        src/nfs/string_hash.hpp
        src/nfs/race_results.cpp
        src/nfs/vehicle_interface_handles.cpp
        src/nfs/vehicle_audio.cpp
        src/nfs/sound_ai.hpp
        src/nfs/vehicle_list.cpp
        src/nfs/vehicle.cpp
        src/nfs/pursuit_ai.cpp
        src/nfs/vehicle.hpp

        src/player/police_player.cpp
        src/player/police_player.hpp
        src/player/types/police_player_types.hpp

        src/pursuit/constants/pursuit_constants.hpp
        src/player/enums/police_player_session_enums.hpp
        src/pursuit/enums/police_pursuit_continuation_enums.hpp
        src/pursuit/enums/pursuit_target_enums.hpp
        src/player/player_attachable.cpp
        src/player/player_attachable.hpp
        src/player/player_pursuit_ai.cpp
        src/player/player_pursuit_ai.hpp
        src/audio/police_bullhorn_controller.cpp
        src/audio/police_bullhorn_controller.hpp
        src/player/police_player_session.cpp
        src/player/police_player_session.hpp
        src/pursuit/police_pursuit.cpp
        src/pursuit/police_pursuit.hpp
        src/pursuit/police_pursuit_continuation.cpp
        src/pursuit/police_pursuit_continuation.hpp
        src/audio/police_radio_controller.cpp
        src/audio/police_radio_controller.hpp
        src/pursuit/police_suspect_observation_controller.cpp
        src/pursuit/police_suspect_observation_controller.hpp
        src/pursuit/police_target_selector.cpp
        src/pursuit/police_target_selector.hpp
        src/audio/police_unit_sound_registration.cpp
        src/audio/police_unit_sound_registration.hpp
        src/pursuit/pursuit_system.cpp
        src/pursuit/pursuit_system.hpp
        src/pursuit/pursuit_system_arrests.cpp
        src/pursuit/pursuit_system_membership.cpp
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
        src/race/police_race_results.cpp
        src/race/police_race_results.hpp
        src/race/race_mode_dispatch.cpp
        src/race/modes/cash_grab_race.cpp
        src/race/modes/challenge_race.cpp
        src/race/modes/checkpoint_race.cpp
        src/race/modes/circuit_race.cpp
        src/race/modes/drag_race.cpp
        src/race/modes/jump_to_milestone_race.cpp
        src/race/modes/jump_to_speedtrap_race.cpp
        src/race/modes/knockout_race.cpp
        src/race/modes/native_other_race.cpp
        src/race/modes/speedtrap_race.cpp
        src/race/modes/sprint_race.cpp
        src/race/modes/tollbooth_race.cpp
        src/race/race_system.cpp
        src/race/race_system.hpp
        src/race/types/police_race_types.hpp
        src/race/types/race_state.hpp

        src/resources/resource_system.cpp
        src/resources/lzc_resource_loader.cpp
        src/resources/lzc_resource_loader.hpp

        src/runtime/constants/runtime_constants.hpp
        src/player/enums/police_player_lifecycle_enums.hpp
        src/world/world_system.cpp
        src/world/world_lifecycle.cpp
        src/world/world_vehicle_registry.cpp
        src/player/police_player_lifecycle.cpp
        src/player/police_player_lifecycle.hpp
        src/runtime/platform_system.hpp
        src/runtime/platform_system_callbacks.cpp
        src/runtime/platform_system_initialization.cpp
        src/runtime/types/police_configuration.hpp
        src/runtime/types/police_player_context.hpp
)
add_library(CopPlayerAlly SHARED src/dllmain.cpp src/plugin.cpp src/plugin.hpp ${CPA_GAME_SOURCES})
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

if (MINGW)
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
    if (CMAKE_BUILD_TYPE STREQUAL "Release")
        add_custom_command(TARGET CopPlayerAlly POST_BUILD
                COMMAND "${CMAKE_STRIP}" --strip-unneeded
                "$<TARGET_FILE:CopPlayerAlly>"
                VERBATIM
        )
    endif ()
endif ()

if (CPA_BUILD_LOAD_TEST)
    add_executable(CopPlayerPoliceReportTest
            tests/police_report_queue_test.cpp
            src/nfs/police_speech_events.cpp
    )
    target_include_directories(CopPlayerPoliceReportTest PRIVATE src)
    set_target_properties(CopPlayerPoliceReportTest PROPERTIES
            CXX_STANDARD 17
            CXX_STANDARD_REQUIRED YES
    )
    if (MINGW)
        target_compile_options(CopPlayerPoliceReportTest PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)
        target_link_options(CopPlayerPoliceReportTest PRIVATE -static -static-libgcc -static-libstdc++)
    endif ()
    add_executable(CopPlayerAllyLoadTest tests/load_test.cpp)
    add_executable(CopPlayerAllyCoreTest tests/core_test.cpp ${CPA_GAME_SOURCES})
    target_compile_definitions(CopPlayerAllyCoreTest PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    set_target_properties(CopPlayerAllyCoreTest PROPERTIES
            CXX_STANDARD 17
            CXX_STANDARD_REQUIRED YES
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
    if (MINGW)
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
    endif ()
endif ()
