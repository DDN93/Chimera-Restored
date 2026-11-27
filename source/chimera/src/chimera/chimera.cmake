# SPDX-License-Identifier: GPL-3.0-only

include(src/chimera/command/command.cmake)
include("${CMAKE_CURRENT_SOURCE_DIR}/cmf-source-version.cmake")

# Include version script
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/version.hpp"
    COMMAND "${CMAKE_COMMAND}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}" "-DGIT_DIR=${CMAKE_CURRENT_SOURCE_DIR}/.git" "-DOUT_FILE=${CMAKE_CURRENT_BINARY_DIR}/version.hpp" -DPROJECT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR} -DPROJECT_VERSION_MINOR=${PROJECT_VERSION_MINOR} -DPROJECT_VERSION_PATCH=${PROJECT_VERSION_PATCH} -DIN_GIT_REPO=${IN_GIT_REPO} "-DCHIMERA_ARCHIVE_COMMIT=${CHIMERA_ARCHIVE_COMMIT}" "-DCHIMERA_ARCHIVE_COMMIT_COUNT=${CHIMERA_ARCHIVE_COMMIT_COUNT}" "-DCHIMERA_MAP_FALLBACK_VERSION=${CHIMERA_MAP_FALLBACK_VERSION}" "-DCHIMERA_TEXT_CALIBRATION_VERSION=${CHIMERA_TEXT_CALIBRATION_VERSION}" -P "${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/version.cmake"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/version.cmake" "${CMAKE_CURRENT_SOURCE_DIR}/cmf-source-version.cmake" "$<$<BOOL:${IN_GIT_REPO}>:${CMAKE_CURRENT_SOURCE_DIR}/.git>"
)

# Make chimera-version
add_custom_target(chimera-version
    DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/version.hpp"
)

if(${CHIMERA_WINXP})
    set(WINXP_COMPATIBILITY_FILES
        src/chimera/map_loading/get_file_name_from_handle.c
    )

    set(WINXP_COMPATIBILITY_LIBRARIES
        psapi
    )

    set(D3DCOMPILER_LIBRARY
        d3dcompiler_43
    )
else()
    set(WINXP_COMPATIBILITY_FILES

    )
    set(WINXP_COMPATIBILITY_LIBRARIES

    )

    set(D3DCOMPILER_LIBRARY
        d3dcompiler
    )
endif()

# Define the source files
add_library(chimera STATIC
    ${WINXP_COMPATIBILITY_FILES}
    src/chimera/annoyance/auto_get_list.cpp
    src/chimera/annoyance/auto_get_list.S
    src/chimera/annoyance/drm.cpp
    src/chimera/annoyance/drm.S
    src/chimera/annoyance/exception_dialog.cpp
    src/chimera/annoyance/keystone.cpp
    src/chimera/annoyance/multi_instance.cpp
    src/chimera/annoyance/novideo.cpp
    src/chimera/annoyance/registry.cpp
    src/chimera/annoyance/tab_out_video.cpp
    src/chimera/annoyance/tab_out_video.S
    src/chimera/annoyance/update.cpp
    src/chimera/annoyance/update.S
    src/chimera/annoyance/watson.cpp
    src/chimera/bookmark/bookmark.cpp
    src/chimera/chimera.cpp
    src/chimera/command/command.cpp
    src/chimera/command/hotkey.cpp
    src/chimera/config/config.cpp
    src/chimera/config/ini.cpp
    src/chimera/font_categories/config.cpp
    src/chimera/font_categories/presets.cpp
    src/chimera/font_categories/font_categories.cpp
    src/chimera/font_categories/editor.cpp
    src/chimera/settings_panels/config.cpp
    src/chimera/settings_panels/runtime.cpp
    src/chimera/settings_panels/focus_audio.cpp
    src/chimera/text_calibration/geometry.cpp
    src/chimera/text_calibration/native_metrics.cpp
    src/chimera/text_calibration/reference_layout.cpp
    src/chimera/text_calibration/reference_multiline_layout.cpp
    src/chimera/text_calibration/widget_bridge.cpp
    src/chimera/text_calibration/core.cpp
    src/chimera/text_calibration/runtime.cpp
    src/chimera/main_menu_labels/image.cpp
    src/chimera/main_menu_labels/runtime.cpp
    src/chimera/main_menu_labels/vector.cpp
    src/chimera/main_menu_labels/compiled.cpp
    src/chimera/main_menu_labels/mixed.cpp
    src/chimera/main_menu_labels/atlas.cpp
    src/chimera/main_menu_labels/digital.cpp
    src/chimera/main_menu_labels/placeholders.cpp
    src/chimera/main_menu_labels/compiled_data.inc
    src/chimera/main_menu_labels/bind.S
    src/chimera/console/console.cpp
    src/chimera/console/console.S
    src/chimera/custom_chat/custom_chat.cpp
    src/chimera/custom_chat/custom_chat.S
    src/chimera/event/camera.cpp
    src/chimera/event/command.cpp
    src/chimera/event/connect.cpp
    src/chimera/event/connect.S
    src/chimera/event/d3d9_end_scene.cpp
    src/chimera/event/d3d9_end_scene.S
    src/chimera/event/d3d9_reset.cpp
    src/chimera/event/d3d9_reset.S
    src/chimera/event/damage.cpp
    src/chimera/event/damage.S
    src/chimera/event/frame.cpp
    src/chimera/event/game_loop.cpp
    src/chimera/event/map_load.cpp
    src/chimera/event/revert.cpp
    src/chimera/event/rcon_message.cpp
    src/chimera/event/tick.cpp
    src/chimera/map_loading/crc32.c
    src/chimera/map_loading/fast_load.cpp
    src/chimera/map_loading/fast_load.S
    src/chimera/map_loading/laa.cpp
    src/chimera/fix/abolish_safe_mode.cpp
    src/chimera/fix/abolish_safe_mode.S
    src/chimera/fix/aim_assist.cpp
    src/chimera/fix/aim_assist.S
    src/chimera/fix/af.cpp
    src/chimera/fix/af.S
    src/chimera/fix/auto_center.cpp
    src/chimera/fix/bitmap_formats.cpp
    src/chimera/fix/bitmap_formats.S
    src/chimera/fix/blue_32bit_color_fix.cpp
    src/chimera/fix/bullshit_server_data.cpp
    src/chimera/fix/bullshit_server_data.S
    src/chimera/fix/camera_shake_fix.cpp
    src/chimera/fix/camera_shake_fix.S
    src/chimera/fix/checkpoint_fix.cpp
    src/chimera/fix/checkpoint_fix.S
    src/chimera/fix/chicago_fix.cpp
    src/chimera/fix/chicago_fix.S
    src/chimera/fix/contrail_fix.cpp
    src/chimera/fix/contrail_fix.S
    src/chimera/fix/countdown_timer_fix.cpp
    src/chimera/fix/countdown_timer_fix.S
    src/chimera/fix/custom_map_lobby_fix.cpp
    src/chimera/fix/death_reset_time.cpp
    src/chimera/fix/decal_fix.cpp
    src/chimera/fix/decal_fix.S
    src/chimera/fix/z_fighting.cpp
    src/chimera/fix/z_fighting.S
    src/chimera/fix/descope_fix.cpp
    src/chimera/fix/extend_limits.cpp
    src/chimera/fix/extend_limits.S
    src/chimera/fix/extended_description_fix.cpp
    src/chimera/fix/map_hacks/map_hacks.cpp
    src/chimera/fix/force_crash.cpp
    src/chimera/fix/fp_model.cpp
    src/chimera/fix/fp_model.S
    src/chimera/fix/fp_reverb.cpp
    src/chimera/fix/fp_reverb.S
    src/chimera/fix/fov_fix.cpp
    src/chimera/fix/gametype_indicator_memes.cpp
    src/chimera/fix/gametype_indicator_memes.S
    src/chimera/fix/hud_bitmap_scale.cpp
    src/chimera/fix/hud_bitmap_scale.S
    src/chimera/fix/hud_meters.cpp
    src/chimera/fix/hud_meters.S
    src/chimera/fix/index_buffer_fix.cpp
    src/chimera/fix/invalid_command_crash.cpp
    src/chimera/fix/invalid_command_crash.S
    src/chimera/fix/interpolate/antenna.cpp
    src/chimera/fix/interpolate/camera.cpp
    src/chimera/fix/interpolate/flag.cpp
    src/chimera/fix/interpolate/fp.cpp
    src/chimera/fix/interpolate/interpolate.cpp
    src/chimera/fix/interpolate/light.cpp
    src/chimera/fix/interpolate/object.cpp
    src/chimera/fix/interpolate/particle.cpp
    src/chimera/fix/jason_jones_hacks.cpp
    src/chimera/fix/leak_descriptors.cpp
    src/chimera/fix/model_detail.cpp
    src/chimera/fix/model_detail.S
    src/chimera/fix/motion_sensor_fix.cpp
    src/chimera/fix/motion_sensor_fix.S
    src/chimera/fix/multitexture_overlay_fix.cpp
    src/chimera/fix/multitexture_overlay_fix.S
    src/chimera/fix/name_fade.cpp
    src/chimera/fix/name_fade.S
    src/chimera/fix/pas_crash_fix.cpp
    src/chimera/fix/pas_crash_fix.S
    src/chimera/fix/glass_fix.cpp
    src/chimera/fix/glass_fix.S
    src/chimera/fix/internal_shaders.cpp
    src/chimera/fix/internal_shaders.S
    src/chimera/fix/sane_defaults.cpp
    src/chimera/fix/sane_defaults.S
    src/chimera/fix/scoreboard_fade_fix.cpp
    src/chimera/fix/scoreboard_fade_fix.S
    src/chimera/fix/screen_effect_fix.cpp
    src/chimera/fix/screen_effect_fix.S
    src/chimera/fix/shader_environment_fix.cpp
    src/chimera/fix/shader_environment_fix.S
    src/chimera/fix/fixed_function.cpp
    src/chimera/fix/sun_fix.cpp
    src/chimera/fix/timer_offset.cpp
    src/chimera/fix/uncompressed_sound_fix.cpp
    src/chimera/fix/vehicle_team_desync.cpp
    src/chimera/fix/vehicle_team_desync.S
    src/chimera/fix/video_mode.cpp
    src/chimera/fix/video_mode.S
    src/chimera/fix/water_fix.cpp
    src/chimera/fix/water_fix.S
    src/chimera/fix/weapon_swap_ticks.cpp
    src/chimera/fix/weapon_swap_ticks.S
    src/chimera/fix/weather_fix.cpp
    src/chimera/fix/weather_fix.S
    src/chimera/fix/widescreen_element_reposition_hud.S
    src/chimera/fix/widescreen_element_reposition_letterbox.S
    src/chimera/fix/widescreen_element_reposition_menu.S
    src/chimera/fix/widescreen_element_reposition_menu_text.S
    src/chimera/fix/widescreen_fix.cpp
    src/chimera/fix/widescreen_mouse.S
    src/chimera/fix/xbox_channel_order.cpp
    src/chimera/fix/xbox_channel_order.S
    src/chimera/fix/biped_ui_spawn.cpp
    src/chimera/fix/effect_shader_fix.cpp
    src/chimera/fix/effect_shader_fix.S
    src/chimera/halo_data/antenna.cpp
    src/chimera/halo_data/bitmaps.cpp
    src/chimera/halo_data/camera.cpp
    src/chimera/halo_data/chat.cpp
    src/chimera/halo_data/chat.S
    src/chimera/halo_data/contrail.cpp
    src/chimera/halo_data/controls.cpp
    src/chimera/halo_data/cutscene.cpp
    src/chimera/halo_data/damage.cpp
    src/chimera/halo_data/damage.S
    src/chimera/halo_data/decal.cpp
    src/chimera/halo_data/effect.cpp
    src/chimera/halo_data/flag.cpp
    src/chimera/halo_data/game_engine.cpp
    src/chimera/halo_data/game_functions.cpp
    src/chimera/halo_data/game_functions.S
    src/chimera/halo_data/game_variables.cpp
    src/chimera/halo_data/globals.cpp
    src/chimera/halo_data/hud_fonts.cpp
    src/chimera/halo_data/hud_fonts.S
    src/chimera/halo_data/keyboard.cpp
    src/chimera/halo_data/light.cpp
    src/chimera/halo_data/map.cpp
    src/chimera/halo_data/map.S
    src/chimera/halo_data/menu.cpp
    src/chimera/halo_data/menu.S
    src/chimera/halo_data/main_menu_music.cpp
    src/chimera/halo_data/multiplayer.cpp
    src/chimera/halo_data/object.cpp
    src/chimera/halo_data/object.S
    src/chimera/halo_data/particle.cpp
    src/chimera/halo_data/path.cpp
    src/chimera/halo_data/pause.cpp
    src/chimera/halo_data/player.cpp
    src/chimera/halo_data/port.cpp
    src/chimera/halo_data/resolution.cpp
    src/chimera/halo_data/script.cpp
    src/chimera/halo_data/script.S
    src/chimera/halo_data/server.cpp
    src/chimera/halo_data/structure_bsp.cpp
    src/chimera/halo_data/tag.cpp
    src/chimera/halo_data/tag_class.cpp
    src/chimera/localization/localization.cpp
    src/chimera/lua/lua_callback.cpp
    src/chimera/lua/lua_filesystem.cpp
    src/chimera/lua/lua_game.cpp
    src/chimera/lua/lua_io.cpp
    src/chimera/lua/lua_script.cpp
    src/chimera/lua/lua_variables.cpp
    src/chimera/lua/scripting.cpp
    src/chimera/map_loading/compression.cpp
    src/chimera/map_loading/map_loading.cpp
    src/chimera/map_loading/map_loading.S
    src/chimera/master_server/master_server.cpp
    src/chimera/math_trig/math_trig.cpp
    src/chimera/miscellaneous/controller.cpp
    src/chimera/miscellaneous/controller.S
    src/chimera/output/draw_text.cpp
    src/chimera/output/draw_text.S
    src/chimera/output/error_box.cpp
    src/chimera/output/output.cpp
    src/chimera/output/output.S
    src/chimera/rasterizer/shader_transparent_generic.cpp
    src/chimera/rasterizer/shader_transparent_chicago.cpp
    src/chimera/rasterizer/shader_transparent_generic.S
    src/chimera/rasterizer/rasterizer_transparent_geometry.cpp
    src/chimera/rasterizer/rasterizer_environment_fog.cpp
    src/chimera/rasterizer/rasterizer_environment_fog.S
    src/chimera/rasterizer/rasterizer.cpp
    src/chimera/rasterizer/rasterizer_vertex_shaders.cpp
    src/chimera/signature/hook.cpp
    src/chimera/signature/signature.cpp
    src/chimera/signature/hac/codefinder.cpp
    src/chimera/version.rc
    ${COMMAND_FILES}

    ${CMAKE_CURRENT_BINARY_DIR}/localization_strings.hpp
    ${CMAKE_CURRENT_BINARY_DIR}/color_codes.hpp
    ${CMAKE_CURRENT_BINARY_DIR}/vertex_shaders.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/pixel_shaders.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/d3dx_effects.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/effects_collection.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/shader_transparent_generic_blobs.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/map_hacks_config.cpp
)
add_dependencies(chimera chimera-version local_curl local_zstd)

# Set how we'll generate localization_string
file(GLOB CHIMERA_LOCALIZATION_DEPS "${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/localization/language/*")
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/localization_strings.hpp
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/localization/localizer.py ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/localization/language ${CMAKE_CURRENT_BINARY_DIR}/localization_strings.hpp
    DEPENDS ${CHIMERA_LOCALIZATION_DEPS}
)

# Set how we'll generate color_codes
add_custom_command(
    OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/color_codes.hpp
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/output/color_codes_generator.py ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/output/color_codes ${CMAKE_CURRENT_BINARY_DIR}/color_codes.hpp
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/output/color_codes
)

file(GLOB CHIMERA_SHADER_DEPS "${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/halo_data/shaders/*")
add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/vertex_shaders.cpp" "${CMAKE_CURRENT_BINARY_DIR}/pixel_shaders.cpp" "${CMAKE_CURRENT_BINARY_DIR}/d3dx_effects.cpp" "${CMAKE_CURRENT_BINARY_DIR}/effects_collection.cpp"
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/halo_data/shaders/generate_shader_blobs.py ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/halo_data/shaders/ ${CMAKE_CURRENT_BINARY_DIR}/
    DEPENDS ${CHIMERA_SHADER_DEPS}
)

add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/shader_transparent_generic_blobs.cpp"
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/halo_data/shaders/generate_shader_transparent_generic_blobs.py ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/halo_data/shaders/ ${CMAKE_CURRENT_BINARY_DIR}/
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/halo_data/shaders/pixel/generic_hashes.txt
)

add_custom_command(
    OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/map_hacks_config.cpp"
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/fix/map_hacks/map_hacks_config_generate.py ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/fix/map_hacks/ ${CMAKE_CURRENT_BINARY_DIR}/
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/fix/map_hacks/map_hacks_config.json
)

target_include_directories(chimera
    PRIVATE ${CMAKE_CURRENT_BINARY_DIR}
    PRIVATE ${LOCAL_CURL_INCLUDE_DIR}
    PRIVATE ${LOCAL_ZSTD_INCLUDE_DIR}
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/lua"
)

# Set the name
target_link_libraries(chimera ${D3DCOMPILER_LIBRARY} shlwapi winmm blake3 map_downloader lua ${LOCAL_CURL_LIBRARIES} local_zstd)

# This one isn't worth fixing
set_source_files_properties(src/chimera/signature/hac/codefinder.cpp PROPERTIES COMPILE_FLAGS "-Wno-old-style-cast")

# Set character encoding
set_source_files_properties(src/chimera/localization/localization.cpp PROPERTIES COMPILE_FLAGS "-fexec-charset=iso-8859-1")

# Ignore this warning
set_source_files_properties(src/chimera/custom_chat/custom_chat.cpp PROPERTIES COMPILE_FLAGS "-Wno-format")

# Development-only tests. Halo never loads or starts this executable.
option(CHIMERA_BUILD_TEXT_TESTS "Build standalone native text calibration core tests" OFF)
if(CHIMERA_BUILD_TEXT_TESTS)
    add_executable(shield_runtime_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/shield_runtime_tests.cpp")
    target_link_options(shield_runtime_tests PRIVATE -static)
    add_executable(focus_runtime_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/focus_runtime_tests.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/chimera/settings_panels/config.cpp")
    target_link_options(focus_runtime_tests PRIVATE -static)
    add_executable(visual_config_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/visual_config_tests.cpp" src/chimera/settings_panels/config.cpp)
    target_link_options(visual_config_tests PRIVATE -static)
    target_compile_options(visual_config_tests PRIVATE -UNDEBUG)
    add_executable(settings_panels_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/settings_panels_tests.cpp"
        src/chimera/settings_panels/config.cpp)
    set_target_properties(settings_panels_tests PROPERTIES LINK_FLAGS "-m32 -static-libgcc -static-libstdc++ -static -lwinpthread -Wl,--no-insert-timestamp")
    add_executable(safe_zone_command_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/safe_zone_command_tests.cpp")
    set_target_properties(safe_zone_command_tests PROPERTIES LINK_FLAGS "-m32 -static-libgcc -static-libstdc++ -static -lwinpthread -Wl,--no-insert-timestamp")
    add_executable(cfc_config_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/font_categories_config_tests.cpp"
        src/chimera/font_categories/config.cpp src/chimera/font_categories/presets.cpp)
    add_executable(cfc_server_columns_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/server_columns_tests.cpp")
    add_executable(multiplayer_labels_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/multiplayer_labels_tests.cpp")
    target_link_options(multiplayer_labels_tests PRIVATE -static)
    target_compile_options(multiplayer_labels_tests PRIVATE -UNDEBUG)
    add_executable(cfc_legacy_ini_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/font_categories_legacy_ini_tests.cpp" src/chimera/config/ini.cpp)
    add_executable(cmf_download_overlay_layout_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/download_overlay_layout_tests.cpp")
    target_include_directories(cmf_download_overlay_layout_tests PRIVATE src/chimera/map_loading)
    foreach(target cfc_config_tests cfc_server_columns_tests cfc_legacy_ini_tests cmf_download_overlay_layout_tests)
        set_target_properties(${target} PROPERTIES LINK_FLAGS "-m32 -static-libgcc -static-libstdc++ -static -lwinpthread -Wl,--no-insert-timestamp")
    endforeach()
    add_executable(ctc_core_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/core_tests.cpp"
        src/chimera/text_calibration/core.cpp
    )
    add_executable(ctc_geometry_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/geometry_tests.cpp"
        src/chimera/text_calibration/core.cpp
        src/chimera/text_calibration/geometry.cpp
    )
    add_executable(ctc_validation_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/validation_tests.cpp"
    )
    add_executable(ctc_native_metrics_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/native_metrics_tests.cpp" src/chimera/text_calibration/native_metrics.cpp src/chimera/text_calibration/geometry.cpp src/chimera/text_calibration/core.cpp)
    add_executable(ctc_reference_layout_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/reference_layout_tests.cpp" src/chimera/text_calibration/reference_layout.cpp src/chimera/text_calibration/geometry.cpp src/chimera/text_calibration/core.cpp)
    add_executable(ctc_reference_fit_envelope_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/reference_fit_envelope_tests.cpp" src/chimera/text_calibration/geometry.cpp src/chimera/text_calibration/core.cpp)
    add_executable(ctc_server_cell_fit_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/server_cell_fit_tests.cpp")
    add_executable(ctc_scoped_com_reference_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/scoped_com_reference_tests.cpp")
    add_executable(ctc_reference_multiline_layout_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/reference_multiline_layout_tests.cpp" src/chimera/text_calibration/reference_multiline_layout.cpp src/chimera/text_calibration/reference_layout.cpp src/chimera/text_calibration/native_metrics.cpp src/chimera/text_calibration/geometry.cpp src/chimera/text_calibration/core.cpp)
    add_executable(ctc_native_snapshot_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/native_snapshot_tests.cpp" src/chimera/text_calibration/native_metrics.cpp src/chimera/text_calibration/geometry.cpp src/chimera/text_calibration/core.cpp)
    add_executable(ctc_role_profile_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/role_profile_roundtrip_tests.cpp" src/chimera/text_calibration/reference_layout.cpp src/chimera/text_calibration/geometry.cpp src/chimera/text_calibration/core.cpp)
    add_executable(ctc_trace_tests "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/text_calibration/ui_trace_tests.cpp")
    foreach(target ctc_core_tests ctc_geometry_tests ctc_validation_tests ctc_native_metrics_tests ctc_reference_layout_tests ctc_reference_fit_envelope_tests ctc_server_cell_fit_tests ctc_scoped_com_reference_tests ctc_reference_multiline_layout_tests ctc_native_snapshot_tests ctc_role_profile_tests ctc_trace_tests)
        target_include_directories(${target} PRIVATE src/chimera/text_calibration)
        set_target_properties(${target} PROPERTIES LINK_FLAGS "-m32 -static-libgcc -static-libstdc++ -static -lwinpthread -Wl,--no-insert-timestamp")
    endforeach()
endif()
