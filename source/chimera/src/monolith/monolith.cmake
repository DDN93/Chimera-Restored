# SPDX-License-Identifier: GPL-3.0-only

# Define the source files
add_library(monolith MODULE
    src/monolith/monolith.c
    src/monolith/strings/strings.rc
)

target_include_directories(monolith
    PRIVATE ${CMAKE_CURRENT_BINARY_DIR}
)

set_property(SOURCE src/monolith/strings/strings.rc
             APPEND PROPERTY OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/version.hpp")

set(CHIMERA_FOCUS_AUDIO_DIR "" CACHE PATH "Directory with Focus enter.pcm and exit.pcm (48 kHz stereo PCM16)")
if(CHIMERA_FOCUS_AUDIO_DIR)
    foreach(cue IN ITEMS enter exit)
        get_filename_component(cue_path "${CHIMERA_FOCUS_AUDIO_DIR}/${cue}.pcm" ABSOLUTE
                               BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        if(NOT EXISTS "${cue_path}" OR IS_DIRECTORY "${cue_path}")
            message(FATAL_ERROR "Missing Focus cue: ${cue_path}")
        endif()
        file(SIZE "${cue_path}" cue_bytes)
        math(EXPR cue_remainder "${cue_bytes} % 4")
        if(cue_bytes LESS 4 OR cue_bytes GREATER 4294967292 OR cue_remainder)
            message(FATAL_ERROR "Focus cue must contain complete 48 kHz stereo PCM16 frames: ${cue_path}")
        endif()
        set(FOCUS_AUDIO_${cue}_PCM "${cue_path}")
    endforeach()
    set(focus_audio_rc "${CMAKE_CURRENT_BINARY_DIR}/focus_audio_clips.rc")
    configure_file(src/monolith/focus_audio_clips.rc.in "${focus_audio_rc}" @ONLY)
    target_sources(monolith PRIVATE "${focus_audio_rc}")
    set_property(SOURCE "${focus_audio_rc}" APPEND PROPERTY
                 OBJECT_DEPENDS "${FOCUS_AUDIO_enter_PCM}" "${FOCUS_AUDIO_exit_PCM}")
    set_property(SOURCE src/chimera/settings_panels/focus_audio.cpp APPEND PROPERTY
                 COMPILE_DEFINITIONS CHIMERA_FOCUS_AUDIO_RESOURCES)
endif()

# Enable warnings
target_compile_options(monolith PRIVATE -Wall -Wextra)

# Set the name
set_target_properties(monolith PROPERTIES PREFIX "")
set_target_properties(monolith PROPERTIES OUTPUT_NAME "strings")

# lol
add_dependencies(monolith chimera)
set_target_properties(monolith PROPERTIES LINK_FLAGS "-m32 -static-libgcc -static-libstdc++ -static -lwinpthread -Wl,--no-insert-timestamp")
target_link_libraries(monolith chimera ${WINXP_COMPATIBILITY_LIBRARIES} shlwapi version map_downloader ${LOCAL_CURL_LIBRARIES} local_zstd)
