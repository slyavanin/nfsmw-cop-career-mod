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

        # ai
        src/ai/ai_goal.hpp
        src/ai/ai_action.hpp
        src/ai/ai_state.hpp
        src/ai/ai_target_kind.hpp
        src/ai/ai_command_result.hpp
        src/platform/mw05/ai.hpp
        src/platform/mw05/ai.cpp
        src/ai/ai_system.cpp
        src/ai/ai_system.hpp
        src/ai/ai_target.cpp
        src/ai/ai_target.hpp

        # audio
        src/audio/speech/police_suspect_observation_controller.cpp
        src/audio/speech/police_suspect_observation_controller.hpp
        src/audio/music/music_context.cpp
        src/audio/music/music_context.hpp
        src/audio/speech/roadblock_flow.cpp
        src/audio/speech/roadblock_flow.hpp
        src/audio/speech/voice_registry.cpp
        src/audio/speech/voice_registry.hpp
        src/audio/music/interactive_music.cpp
        src/audio/music/interactive_music.hpp
        src/audio/music/music_flow.cpp
        src/audio/music/music_flow.hpp
        src/audio/music/police_pursuit_music.cpp
        src/audio/music/police_pursuit_music.hpp
        src/audio/music/pursuit_music_request.hpp
        src/audio/speech/police_bullhorn_controller.cpp
        src/audio/speech/police_bullhorn_controller.hpp
        src/audio/speech/police_radio_controller.cpp
        src/audio/speech/police_radio_controller.hpp
        src/audio/speech/police_radio_events.cpp
        src/audio/speech/police_radio_native_events.cpp
        src/audio/speech/police_radio_rollover.cpp
        src/audio/speech/police_report_queue.hpp
        src/audio/speech/police_speech_events.cpp
        src/audio/speech/police_speech_events.hpp
        src/audio/speech/police_unit_sound_registration.cpp
        src/audio/speech/police_unit_sound_registration.hpp
        src/audio/speech/setup_flow.cpp
        src/audio/speech/setup_flow.hpp
        src/audio/speech/sound_ai.cpp
        src/audio/speech/sound_ai.hpp
        src/audio/speech/sound_ai_enums.hpp
        src/audio/speech/speech_objects.cpp
        src/audio/speech/speech_objects.hpp
        src/audio/speech/speech_queue.cpp
        src/audio/speech/speech_queue.hpp
        src/audio/audio_constants.hpp
        src/audio/audio_manager.cpp
        src/audio/audio_manager.hpp
        src/audio/audio_state.hpp
        src/audio/car_sfx.cpp
        src/audio/install_audio.cpp
        src/audio/native_callbacks.cpp
        src/audio/police_siren.cpp
        src/audio/police_siren.hpp
        src/audio/siren_math.cpp
        src/audio/siren_math.hpp
        src/audio/sound_system.cpp
        src/audio/sound_system.hpp
        src/audio/sound_system_siren.cpp
        src/audio/sound_system_speech.cpp
        src/audio/vehicle_audio.cpp
        src/audio/vehicle_audio.hpp

        # camera
        src/camera/camera_collision.cpp
        src/camera/camera_collision.hpp
        src/camera/camera.cpp
        src/camera/camera.hpp

        # career
        src/career/career_listener.hpp
        src/career/fe_career_record.cpp
        src/career/fe_career_record.hpp
        src/career/sms_context.cpp
        src/career/sms_context.hpp
        src/career/career_race_record.hpp
        src/career/career_race_record.cpp
        src/career/frontend/car_select.cpp
        src/career/frontend/car_select.hpp
        src/career/frontend/career_screens.cpp
        src/career/frontend/career_screens.hpp
        src/career/frontend/frontend_career.cpp
        src/career/frontend/frontend_career.hpp
        src/career/frontend/garage_hooks.hpp
        src/career/frontend/install_car_select.cpp
        src/career/frontend/install_garage.cpp
        src/career/frontend/milestone_menu.cpp
        src/career/frontend/milestone_menu.hpp
        src/career/frontend/native_callbacks.cpp
        src/career/frontend/police_career_menu.cpp
        src/career/frontend/police_career_menu.hpp
        src/career/frontend/police_garage.cpp
        src/career/frontend/police_garage.hpp
        src/career/frontend/police_milestones.cpp
        src/career/frontend/police_milestones.hpp
        src/career/frontend/ui_milestones.cpp
        src/career/frontend/ui_milestones.hpp
        src/career/career_constants.hpp
        src/career/career_race_database.cpp
        src/career/career_race_database.hpp
        src/career/career_system.cpp
        src/career/career_system.hpp
        src/career/game_manager.cpp
        src/career/game_manager.hpp
        src/career/milestone.cpp
        src/career/milestone.hpp
        src/career/phone.cpp
        src/career/phone.hpp
        src/career/player_car_database.cpp
        src/career/player_car_database.hpp
        src/career/police_campaign.cpp
        src/career/police_campaign.hpp
        src/career/police_campaign_enums.hpp
        src/career/police_career.cpp
        src/career/police_career.hpp
        src/career/police_career_enums.hpp
        src/career/police_career_profile.cpp
        src/career/native_profile_files.cpp
        src/career/native_profile_files.hpp
        src/career/police_career_profile.hpp
        src/career/police_fleet.cpp
        src/career/police_fleet.hpp
        src/career/police_performance.cpp
        src/career/police_performance.hpp
        src/career/police_profile_archive.hpp
        src/career/police_profile_codec.cpp
        src/career/police_profile_storage.cpp
        src/career/police_profile_storage.hpp
        src/career/police_profile_codec.hpp
        src/career/promotion_messages.cpp
        src/career/promotion_messages.hpp
        src/career/race_bin.cpp
        src/career/race_bin.hpp

        # core
        src/core/core_constants.hpp
        src/core/listeners.hpp
        src/core/numeric_constants.hpp
        src/core/serializer.hpp
        src/core/string_hash.hpp
        src/core/text_constants.hpp
        src/core/vector3.hpp

        # ui
        src/ui/controls/action_settings_menu.cpp
        src/ui/controls/action_settings_menu.hpp
        src/ui/controls/grid_menu.cpp
        src/ui/controls/grid_menu.hpp
        src/ui/controls/icon_option.cpp
        src/ui/controls/icon_option.hpp
        src/ui/controls/icon_scroller.cpp
        src/ui/controls/icon_scroller.hpp
        src/ui/controls/icon_scroller_controller.cpp
        src/ui/controls/icon_scroller_controller.hpp
        src/ui/controls/menu_controls.cpp
        src/ui/controls/menu_controls.hpp
        src/ui/controls/menu_controls_toggle.cpp
        src/ui/controls/menu_toggle.hpp
        src/ui/controls/quick_race_toggle.cpp
        src/ui/controls/quick_race_toggle.hpp
        src/ui/dialogs/frontend_dialog.cpp
        src/ui/dialogs/frontend_dialog.hpp
        src/ui/feng/fe_object.cpp
        src/ui/feng/fe_object.hpp
        src/ui/feng/fe_package.cpp
        src/ui/feng/fe_package.hpp
        src/ui/feng/fe_text.cpp
        src/ui/feng/fe_text.hpp
        src/ui/feng/feng_manager.cpp
        src/ui/feng/feng_manager.hpp
        src/ui/feng/feng_package.cpp
        src/ui/feng/feng_package.hpp
        src/ui/feng/feng_screen_factory_registry.cpp
        src/ui/feng/feng_screen_factory_registry.hpp
        src/ui/feng/feng_screen_factory_table.cpp
        src/ui/feng/feng_screen_factory_table.hpp
        src/ui/feng/feng_screen_metadata.cpp
        src/ui/feng/feng_screen_metadata.hpp
        src/ui/feng/frontend_screen.cpp
        src/ui/feng/frontend_screen.hpp
        src/ui/frontend/frontend_database.cpp
        src/ui/frontend/frontend_database.hpp
        src/ui/frontend/frontend_listener.hpp
        src/ui/frontend/frontend_system.cpp
        src/ui/frontend/frontend_system.hpp
        src/ui/frontend/icon_scroller_menu_framework.cpp
        src/ui/frontend/icon_scroller_menu_framework.hpp
        src/ui/frontend/install_frontend.cpp
        src/ui/frontend/main_menu_framework.cpp
        src/ui/frontend/main_menu_framework.hpp
        src/ui/frontend/map/frontend_map.cpp
        src/ui/frontend/map/frontend_map.hpp
        src/ui/frontend/native_callbacks.cpp
        src/ui/frontend/pause_menu.cpp
        src/ui/frontend/pause_menu.hpp
        src/ui/hud/ability_key_patcher.cpp
        src/ui/hud/ability_key_patcher.hpp
        src/ui/hud/hud_constants.hpp
        src/ui/hud/hud_minimap.cpp
        src/ui/hud/hud_minimap.hpp
        src/ui/hud/hud_minimap_enums.hpp
        src/ui/hud/hud_state.hpp
        src/ui/hud/hud_system.cpp
        src/ui/hud/hud_system.hpp
        src/ui/hud/hud_system_abilities.cpp
        src/ui/hud/hud_system_race_messages.cpp
        src/ui/hud/hud_widgets.cpp
        src/ui/hud/hud_widgets.hpp
        src/ui/hud/install_hud.cpp
        src/ui/hud/native_callbacks.cpp
        src/ui/hud/police_hud.cpp
        src/ui/hud/weapon_hud.cpp
        src/ui/hud/weapon_hud.hpp
        src/ui/hud/police_hud.hpp
        src/ui/hud/race_hud.cpp
        src/ui/hud/race_hud.hpp
        src/ui/language/language.cpp
        src/ui/language/language.hpp
        src/ui/shop/shop.cpp
        src/ui/shop/shop.hpp
        src/platform/mw05/shop.hpp
        src/ui/ui_system.hpp

        # game
        src/game/game_update.cpp
        src/game/game.cpp
        src/game/game.hpp
        src/game/game_hook_callbacks.hpp
        src/game/game_hook_installer.hpp
        src/game/game_hooks.hpp
        src/game/game_initialization.cpp
        src/game/game_random.cpp
        src/game/game_random.hpp
        src/game/platform_system.hpp
        src/game/platform_system_callbacks.cpp
        src/game/platform_system_initialization.cpp
        src/game/police_configuration.hpp
        src/game/police_hook_state.hpp
        src/game/settings.cpp
        src/game/settings.hpp
        src/game/settings_constants.hpp

        # input
        src/input/input_listener.hpp
        src/input/input_system.hpp
        src/input/input_system.cpp
        src/input/native_callbacks.cpp
        src/platform/mw05/input.hpp

        # mapped actions
        src/action/action.hpp
        src/action/action_listener.hpp
        src/action/action_system.hpp
        src/action/action_system.cpp
        src/action/native_callbacks.cpp
        src/action/native_registry.cpp
        src/action/native_settings.cpp
        src/action/native_settings.hpp
        src/platform/mw05/action_settings.hpp
        src/platform/mw05/action_registry.hpp
        src/platform/mw05/action.hpp

        # physics
        src/physics/vehicle_events.hpp
        src/physics/vehicle_events.cpp
        src/physics/rigid_vehicle.cpp
        src/physics/rigid_vehicle.hpp
        src/physics/world_collision_query.cpp
        src/physics/world_collision_query.hpp
        src/physics/collision_filters.cpp
        src/physics/collision_filters.hpp
        src/physics/native_callbacks.cpp
        src/physics/physics_system.hpp
        src/physics/rigid_body.cpp
        src/physics/rigid_body.hpp

        # platform
        src/platform/mw05/ability_key.hpp
        src/platform/mw05/activity.hpp
        src/platform/mw05/addresses.hpp
        src/platform/mw05/audio_objects.hpp
        src/platform/mw05/car_model_attributes.hpp
        src/platform/mw05/car_record.hpp
        src/platform/mw05/career_menu.hpp
        src/platform/mw05/career_race.hpp
        src/platform/mw05/constants.hpp
        src/platform/mw05/executable_profile.hpp
        src/platform/mw05/frontend_dialog.hpp
        src/platform/mw05/frontend_hooks.hpp
        src/platform/mw05/game_random.hpp
        src/platform/mw05/garage_hooks.hpp
        src/platform/mw05/interface_slots.hpp
        src/platform/mw05/language.hpp
        src/platform/mw05/layouts.hpp
        src/platform/mw05/milestone_menu.hpp
        src/platform/mw05/music_flow.hpp
        src/platform/mw05/native.hpp
        src/platform/mw05/opponent_generator.hpp
        src/platform/mw05/police_notifications.hpp
        src/platform/mw05/police_radio_observers.hpp
        src/platform/mw05/police_speech.hpp
        src/platform/mw05/pursuit.hpp
        src/platform/mw05/pursuit_hooks.hpp
        src/platform/mw05/pursuit_intro.hpp
        src/platform/mw05/quick_race_options.hpp
        src/platform/mw05/race_hooks.hpp
        src/platform/mw05/race_presentation.hpp
        src/platform/mw05/race_vehicle_cache.hpp
        src/platform/mw05/racer_catchup.hpp
        src/platform/mw05/racer_factory.hpp
        src/platform/mw05/racer_recovery.hpp
        src/platform/mw05/racer_tire_damage.hpp
        src/platform/mw05/vehicle_suspension.hpp
        src/platform/mw05/racer_vehicle.hpp
        src/platform/mw05/road_navigation.hpp
        src/platform/mw05/sound_ai.hpp
        src/platform/mw05/types.hpp
        src/platform/mw05/vehicle.hpp
        src/platform/mw05/vehicle_customization.hpp
        src/platform/mw05/vehicle_performance.hpp
        src/platform/mw05/virtual_slots.hpp
        src/platform/atomic_pointer.hpp
        src/platform/borrowed_sources.hpp
        src/platform/calling_conventions.hpp
        src/platform/code_patch.cpp
        src/platform/code_patch.hpp
        src/platform/critical_section.hpp
        src/platform/function_detour.hpp
        src/platform/game_memory.cpp
        src/platform/game_memory.hpp
        src/platform/native_function.hpp
        src/platform/mw05/menu_functions.hpp
        src/platform/logger.cpp
        src/platform/logger.hpp
        src/platform/platform_constants.hpp
        src/platform/runtime_constants.hpp
        src/platform/save_game_file.cpp
        src/platform/save_game_file.hpp
        src/platform/x86.hpp

        # player
        src/player/ability_key_binding.hpp
        src/player/native_callbacks.cpp
        src/player/player_attachable.cpp
        src/player/player_attachable.hpp
        src/player/player_pursuit_ai.cpp
        src/player/player_pursuit_ai.hpp
        src/player/player_pursuit_ai_bridge.cpp
        src/player/player_role.hpp
        src/player/player_system.cpp
        src/player/player_system.hpp
        src/player/player_listener.hpp
        src/player/police_player.cpp
        src/player/police_player.hpp
        src/player/police_player_context.hpp
        src/player/police_player_lifecycle.cpp
        src/player/police_player_lifecycle.hpp
        src/player/police_player_lifecycle_enums.hpp
        src/player/police_player_types.hpp

        # pursuit
        src/pursuit/pursuit_session.cpp
        src/pursuit/pursuit_session.hpp
        src/pursuit/pursuit_session_enums.hpp
        src/pursuit/backup/backup_component.cpp
        src/pursuit/backup/backup_component.hpp
        src/pursuit/backup/backup_state.hpp
        src/pursuit/cop_manager.cpp
        src/pursuit/cop_manager.hpp
        src/pursuit/cop_spawn_service.cpp
        src/pursuit/cop_spawn_service.hpp
        src/pursuit/install_police_notifications.cpp
        src/pursuit/install_pursuit.cpp
        src/pursuit/native_callbacks.cpp
        src/pursuit/perpetrator.cpp
        src/pursuit/perpetrator.hpp
        src/pursuit/pursuit_targets.cpp
        src/pursuit/pursuit_targets.hpp
        src/pursuit/police_pursuit.cpp
        src/pursuit/police_pursuit.hpp
        src/pursuit/police_pursuit_continuation.cpp
        src/pursuit/police_pursuit_continuation.hpp
        src/pursuit/police_pursuit_continuation_enums.hpp
        src/pursuit/police_pursuit_intro.cpp
        src/pursuit/police_pursuit_intro.hpp
        src/pursuit/police_suspect_snapshot.hpp
        src/pursuit/police_target_selector.cpp
        src/pursuit/police_target_selector.hpp
        src/pursuit/pursuit.cpp
        src/pursuit/pursuit.hpp
        src/pursuit/pursuit_ai.cpp
        src/pursuit/pursuit_ai.hpp
        src/pursuit/pursuit_constants.hpp
        src/pursuit/pursuit_enums.hpp
        src/pursuit/pursuit_state.hpp
        src/pursuit/pursuit_system_race.cpp
        src/pursuit/pursuit_actions.cpp
        src/pursuit/pursuit_system_join.cpp
        src/pursuit/pursuit_system.cpp
        src/pursuit/pursuit_system.hpp
        src/pursuit/arrest_listener.hpp
        src/pursuit/pursuit_system_arrests.cpp
        src/pursuit/pursuit_system_membership.cpp
        src/pursuit/pursuit_target.hpp
        src/pursuit/pursuit_target_enums.hpp
        src/pursuit/racer_bust_state.cpp
        src/pursuit/racer_bust_state.hpp
        src/pursuit/racer_heat_controller.cpp
        src/pursuit/racer_heat_controller.hpp
        src/pursuit/targeting_component.cpp
        src/pursuit/targeting_component.hpp
        src/pursuit/targeting_component_detection.cpp
        src/pursuit/police_assignment_controller.cpp
        src/pursuit/police_assignment_controller.hpp
        src/pursuit/targeting_component_continuation.cpp
        src/pursuit/targeting_component_observation.cpp
        src/pursuit/targeting_component_targets.cpp

        # race
        src/race/frontend/race_results.cpp
        src/race/frontend/race_results.hpp
        src/race/frontend/quick_race_role.cpp
        src/race/frontend/quick_race_options.cpp
        src/race/frontend/quick_race_options.hpp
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
        src/race/install_race.cpp
        src/race/native_callbacks.cpp
        src/race/opponent_generator.cpp
        src/race/opponent_generator.hpp
        src/race/police_objective_settings.hpp
        src/race/police_race.cpp
        src/race/police_race.hpp
        src/race/police_race_controller.cpp
        src/race/police_race_controller.hpp
        src/race/police_race_controller_enums.hpp
        src/race/police_race_results.cpp
        src/race/police_race_results.hpp
        src/race/police_race_types.hpp
        src/race/race_constants.hpp
        src/race/race_mode_dispatch.cpp
        src/race/race_parameters.cpp
        src/race/race_parameters.hpp
        src/race/race_state.hpp
        src/race/race_status.cpp
        src/race/race_status.hpp
        src/race/race_status_enums.hpp
        src/race/race_results_presentation.cpp
        src/race/race_results_presentation.hpp
        src/race/finished_race_vehicles.cpp
        src/race/finished_race_vehicles.hpp
        src/race/race_system_results.cpp
        src/race/race_system.cpp
        src/race/race_system.hpp
        src/race/race_listener.hpp
        src/race/race_vehicle_cache.cpp
        src/race/race_vehicle_cache.hpp
        src/race/racer_catchup.cpp
        src/race/racer_catchup.hpp
        src/race/racer_drive_task.cpp
        src/race/racer_drive_task.hpp
        src/race/racer_factory.cpp
        src/race/racer_factory.hpp
        src/race/racer_recovery.cpp
        src/race/racer_recovery.hpp
        src/race/racer_tire_damage.cpp
        src/race/racer_spike_avoidance.cpp
        src/race/racer_spike_avoidance.hpp
        src/platform/mw05/racer_spike_avoidance.hpp
        src/race/racer_tire_damage.hpp
        src/race/racer_vehicle.cpp
        src/race/racer_vehicle.hpp

        # resource
        src/resource/texture_info.cpp
        src/resource/texture_info.hpp
        src/resource/attributes/attributes.cpp
        src/resource/attributes/attributes.hpp
        src/resource/install_resources.cpp
        src/resource/lzc_resource_loader.cpp
        src/resource/lzc_resource_loader.hpp
        src/resource/native_callbacks.cpp
        src/resource/resource_file.hpp
        src/resource/resource_system.cpp
        src/resource/resource_system.hpp

        # vehicle
        src/vehicle/vehicle_prices.cpp
        src/vehicle/vehicle_prices.hpp
        src/vehicle/spikeable.cpp
        src/vehicle/spikeable.hpp
        src/vehicle/vehicle_suspension.cpp
        src/vehicle/vehicle_suspension.hpp
        src/platform/mw05/spike_strip.hpp
        src/weapon/spike_strip.hpp
        src/weapon/spike_strip.cpp
        src/weapon/weapon_system.hpp
        src/weapon/weapon_system.cpp
        src/weapon/weapon_catalog.hpp
        src/weapon/weapon_catalog.cpp
        src/weapon/spike_strip_equipment.hpp
        src/weapon/spike_strip_equipment.cpp
        src/weapon/roadblock_equipment.hpp
        src/weapon/roadblock_equipment.cpp
        src/pursuit/roadblock_request.hpp
        src/pursuit/roadblock_request.cpp
        src/weapon/equipment_profile.hpp
        src/weapon/equipment_profile.cpp
        src/weapon/equipment_shop.hpp
        src/weapon/equipment_shop.cpp
        src/platform/mw05/equipment.hpp
        src/vehicle/vehicle_navigation.cpp
        src/vehicle/vehicle_navigation.hpp
        src/vehicle/car/car_model_attributes.cpp
        src/vehicle/car/car_model_attributes.hpp
        src/vehicle/car/customization/performance_parts.cpp
        src/vehicle/car/customization/performance_parts.hpp
        src/vehicle/car/pvehicle_attributes.cpp
        src/vehicle/car/pvehicle_attributes.hpp
        src/vehicle/car/customization/car_appearance.cpp
        src/vehicle/car/customization/car_appearance.hpp
        src/vehicle/car/customization/customization_record.cpp
        src/vehicle/car/customization/customization_record.hpp
        src/vehicle/car/customization/car_customization.cpp
        src/vehicle/car/customization/car_customization.hpp
        src/vehicle/car/car_type_database.cpp
        src/vehicle/car/car_type_database.hpp
        src/vehicle/vehicle_instance.cpp
        src/vehicle/vehicle_instance.hpp
        src/vehicle/helicopter/helicopter.cpp
        src/vehicle/helicopter/helicopter.hpp
        src/vehicle/helicopter/install_helicopter.cpp
        src/platform/mw05/helicopter.hpp
        src/platform/mw05/helicopter_hooks.hpp
        src/vehicle/vehicle.cpp
        src/vehicle/vehicle.hpp
        src/vehicle/vehicle_interface_handles.cpp
        src/vehicle/vehicle_interface_handles.hpp
        src/vehicle/vehicle_perception.cpp
        src/vehicle/vehicle_perception.hpp
        src/vehicle/vehicle_system.hpp

        # world
        src/world/sim_object.cpp
        src/world/sim_object.hpp
        src/world/road_navigation_view.cpp
        src/world/road_navigation_view.hpp
        src/world/sim_activity.cpp
        src/world/sim_activity.hpp
        src/world/activity.cpp
        src/world/activity.hpp
        src/world/road_navigation.cpp
        src/world/road_navigation.hpp
        src/world/simulation_clock.cpp
        src/world/vehicle_list.cpp
        src/world/vehicle_list.hpp
        src/world/vehicle_population.cpp
        src/world/vehicle_population.hpp
        src/world/world_lifecycle.cpp
        src/world/world_lifecycle.hpp
        src/world/world_listener.hpp
        src/world/world_system.cpp
        src/world/world_system.hpp
        src/world/world_vehicle_ref.hpp
        src/world/world_vehicle_registry.cpp
        src/world/world_vehicle_registry.hpp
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
            src/audio/speech/police_speech_events.cpp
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
    add_executable(CopPlayerFleetTest tests/fleet_presets_test.cpp ${CPA_GAME_SOURCES})
    target_include_directories(CopPlayerFleetTest PRIVATE src)
    target_compile_definitions(CopPlayerFleetTest PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    set_target_properties(CopPlayerFleetTest PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED YES)
    if (MINGW)
        target_compile_options(CopPlayerFleetTest PRIVATE -Wall -Wextra -Wpedantic -Wno-attributes)
        target_link_options(CopPlayerFleetTest PRIVATE -static -static-libgcc -static-libstdc++)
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
