# SPDX-License-Identifier: GPL-3.0-only

add_library(map_downloader STATIC
    src/map_downloader/map_downloader.cpp
    src/map_downloader/map_manager.cpp
    src/map_downloader/collections_catalog.cpp
    src/map_downloader/signed_collections.cpp
    src/chimera/settings_panels/custom_content.cpp
    src/map_downloader/catalog_http.cpp
    src/map_downloader/installed_maps.cpp
    src/map_downloader/fallback/engine.cpp
    src/map_downloader/fallback/html.cpp
    src/map_downloader/fallback/payload.cpp
    src/map_downloader/p2p/catalog.cpp
    src/map_downloader/p2p/provider.cpp
    src/map_downloader/p2p/seeding.cpp
    src/map_downloader/p2p/crypto/monocypher.c
    src/map_downloader/p2p/crypto/monocypher-ed25519.c
    src/map_downloader/p2p/transport/torrent.c
    src/map_downloader/p2p/transport/torrent_bencode.c
    src/map_downloader/p2p/transport/torrent_dht.c
    src/map_downloader/p2p/transport/torrent_peer.c
    src/map_downloader/p2p/transport/torrent_sha1.c
    src/map_downloader/p2p/transport/torrent_tracker.c
    src/map_downloader/p2p/transport/win32_transport.c
)

add_dependencies(map_downloader local_curl local_zlib local_zstd)

# Build a pinned archive reader against static dependencies. The MSYS2 packaged
# libarchive.a still imports zlib DLL symbols and cannot be used for this DLL.
get_filename_component(MAP_COMPILER_BIN "${CMAKE_C_COMPILER}" DIRECTORY)
find_library(MAP_LZMA_STATIC NAMES liblzma.a REQUIRED HINTS "${MAP_COMPILER_BIN}/../lib")
find_library(MAP_BZIP2_STATIC NAMES libbz2.a REQUIRED HINTS "${MAP_COMPILER_BIN}/../lib")
find_path(MAP_COMPRESSION_INCLUDE lzma.h REQUIRED HINTS "${MAP_COMPILER_BIN}/../include")
set(MAP_ARCHIVE_URL "https://github.com/libarchive/libarchive/releases/download/v3.8.11/libarchive-3.8.11.tar.gz")
if(EXISTS "${CHIMERA_THIRD_PARTY_DIR}/libarchive-3.8.11.tar.gz")
    set(MAP_ARCHIVE_URL "${CHIMERA_THIRD_PARTY_DIR}/libarchive-3.8.11.tar.gz")
endif()
set(MAP_ARCHIVE_PREFIX "${CMAKE_CURRENT_BINARY_DIR}/ext/libarchive")
set(MAP_ARCHIVE_STATIC "${MAP_ARCHIVE_PREFIX}/src/local_archive_build-build/libarchive/libarchive.a")
ExternalProject_Add(local_archive_build
    PREFIX "${MAP_ARCHIVE_PREFIX}"
    URL "${MAP_ARCHIVE_URL}"
    URL_HASH SHA256=900fe9fc7237c2b04f090f3c3648de8fe597525771f5035016537ce2d667d12b
    DOWNLOAD_EXTRACT_TIMESTAMP FALSE
    PATCH_COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/../../scripts/patch-libarchive.py" <SOURCE_DIR>
    DEPENDS zlib
    BUILD_BYPRODUCTS "${MAP_ARCHIVE_STATIC}"
    CMAKE_ARGS
        -DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}
        -DCMAKE_CXX_COMPILER:FILEPATH=${CMAKE_CXX_COMPILER}
        -DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_TOOLCHAIN_FILE}
        -DCMAKE_BUILD_TYPE=Release
        -DBUILD_SHARED_LIBS=OFF -DENABLE_INSTALL=OFF -DENABLE_TEST=OFF
        -DENABLE_TAR=OFF -DENABLE_CPIO=OFF -DENABLE_CAT=OFF -DENABLE_UNZIP=OFF
        -DENABLE_OPENSSL=OFF -DENABLE_MBEDTLS=OFF -DENABLE_NETTLE=OFF -DENABLE_CNG=OFF
        -DENABLE_LIBB2=OFF -DENABLE_LZ4=OFF -DENABLE_ZSTD=OFF -DENABLE_ICONV=OFF
        -DENABLE_LIBXML2=OFF -DENABLE_EXPAT=OFF -DENABLE_BSDXML=OFF -DENABLE_WIN32_XMLLITE=OFF
        -DENABLE_PCREPOSIX=OFF -DENABLE_PCRE2POSIX=OFF
        -DZLIB_LIBRARY:FILEPATH=${LOCAL_ZLIB_LIB_DIR}/libzs.a
        -DZLIB_INCLUDE_DIR:PATH=${LOCAL_ZLIB_INCLUDE_DIR}
        -DLIBLZMA_LIBRARY:FILEPATH=${MAP_LZMA_STATIC}
        -DLIBLZMA_INCLUDE_DIR:PATH=${MAP_COMPRESSION_INCLUDE}
        -DBZIP2_LIBRARY_RELEASE:FILEPATH=${MAP_BZIP2_STATIC}
        -DBZIP2_INCLUDE_DIR:PATH=${MAP_COMPRESSION_INCLUDE}
    BUILD_COMMAND ${CMAKE_COMMAND} --build <BINARY_DIR> --target archive_static --parallel 8
    INSTALL_COMMAND ""
)
add_library(local_map_archive STATIC IMPORTED)
set_target_properties(local_map_archive PROPERTIES IMPORTED_LOCATION "${MAP_ARCHIVE_STATIC}")
add_dependencies(local_map_archive local_archive_build)
add_dependencies(map_downloader local_archive_build)
target_compile_definitions(map_downloader PRIVATE LIBARCHIVE_STATIC)
target_include_directories(map_downloader PRIVATE "${MAP_ARCHIVE_PREFIX}/src/local_archive_build/libarchive")
target_link_libraries(map_downloader PUBLIC local_map_archive ${MAP_LZMA_STATIC} ${MAP_BZIP2_STATIC})

# Target this
target_include_directories(map_downloader PRIVATE ${LOCAL_CURL_INCLUDE_DIR} ${LOCAL_ZLIB_INCLUDE_DIR} ${LOCAL_ZSTD_INCLUDE_DIR})
target_link_libraries(map_downloader PUBLIC ${LOCAL_CURL_LIBRARIES} ${LOCAL_ZLIB_LIBRARIES} local_zstd ws2_32 bcrypt)

add_executable(hac_map_downloader_test
    src/map_downloader/test/test.cpp
)

add_dependencies(hac_map_downloader_test map_downloader)
target_link_libraries(hac_map_downloader_test map_downloader ${LOCAL_CURL_LIBRARIES})
set_target_properties(hac_map_downloader_test PROPERTIES LINK_FLAGS "-m32 -static-libgcc -static-libstdc++ -static -lwinpthread -Wl,--no-insert-timestamp")

# Development-only executable; never loaded or run by Halo.
option(CHIMERA_BUILD_FALLBACK_TESTS "Build standalone native fallback payload tests" OFF)
if(CHIMERA_BUILD_FALLBACK_TESTS)
    foreach(test engine_runner downloader_lifecycle_test html_tests archive_tests p2p_catalog_test map_manager_ui_tests map_manager_text_fit_tests installed_maps_test map_manager_queue_test map_collections_catalog_test signed_collections_test map_collections_live)
        add_executable(cmf_${test} "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/${test}.cpp")
        target_include_directories(cmf_${test} PRIVATE src src/map_downloader)
        target_compile_options(cmf_${test} PRIVATE -UNDEBUG)
        target_link_libraries(cmf_${test} PRIVATE map_downloader)
        set_target_properties(cmf_${test} PROPERTIES LINK_FLAGS "-m32 -static-libgcc -static-libstdc++ -static -lwinpthread -Wl,--no-insert-timestamp")
    endforeach()
    target_include_directories(cmf_map_manager_queue_test PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/collections")
    target_sources(cmf_map_manager_ui_tests PRIVATE src/chimera/settings_panels/config.cpp)
    target_link_libraries(cmf_map_manager_text_fit_tests PRIVATE gdi32)
    add_executable(cmf_p2p_provider_probe "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/p2p_transport/provider_probe.cpp")
    target_include_directories(cmf_p2p_provider_probe PRIVATE src)
    target_link_libraries(cmf_p2p_provider_probe PRIVATE map_downloader)
    set_target_properties(cmf_p2p_provider_probe PROPERTIES LINK_FLAGS "-m32 -static-libgcc -static-libstdc++ -static -lwinpthread -Wl,--no-insert-timestamp")
    target_compile_definitions(cmf_archive_tests PRIVATE LIBARCHIVE_STATIC)
    target_include_directories(cmf_archive_tests PRIVATE "${MAP_ARCHIVE_PREFIX}/src/local_archive_build/libarchive" ${LOCAL_ZLIB_INCLUDE_DIR})
    add_executable(cmf_payload_tests src/map_downloader/fallback/tests/payload_test.cpp)
    target_include_directories(cmf_payload_tests PRIVATE ${LOCAL_ZLIB_INCLUDE_DIR} ${LOCAL_ZSTD_INCLUDE_DIR})
    target_link_libraries(cmf_payload_tests PRIVATE map_downloader)
    set_target_properties(cmf_payload_tests PROPERTIES LINK_FLAGS "-m32 -static-libgcc -static-libstdc++ -static -lwinpthread -Wl,--no-insert-timestamp")
endif()
