cmake_minimum_required(VERSION 3.25)
project(EstacadoLinux LANGUAGES CXX)
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang"
    OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64)$")
    message(FATAL_ERROR "Use clang++ on x86-64 Linux")
endif()
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(PPC_DIR "${ROOT}/generated/ppc" CACHE PATH "Local generated PPC sources")
set(SIMDE_DIR "${ROOT}/external/XenonRecomp/thirdparty/simde" CACHE PATH "SIMDe headers")
set(RT "${ROOT}/runtime")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS OFF)
set(REX_DIR "${ROOT}/external/ReXGlue" CACHE PATH "ReXGlue checkout")
set(REX_BIN "${CMAKE_BINARY_DIR}/bin" CACHE PATH "ReXGlue shared library directory")
add_library(estacado-io STATIC gpu_bridge.cpp "${RT}/runtime_mmio.cpp")
target_include_directories(estacado-io PUBLIC "${RT}")
add_executable(estacado-probe probe.cpp)
target_include_directories(estacado-probe PRIVATE "${RT}" "${REX_DIR}/include"
    "${REX_DIR}/thirdparty/vulkan-headers/include")
target_link_libraries(estacado-probe PRIVATE estacado-io ${CMAKE_DL_LIBS})
target_compile_features(estacado-probe PRIVATE cxx_std_23)
enable_testing()
add_test(NAME linux-runtime COMMAND estacado-probe "${REX_BIN}")
set_tests_properties(linux-runtime PROPERTIES ENVIRONMENT_MODIFICATION
    "LD_LIBRARY_PATH=path_list_prepend:${REX_BIN}")
option(TEST_PRESENTATION "Exercise the embedded Vulkan presenter on an active display" OFF)
if(TEST_PRESENTATION)
    add_executable(vulkan-direct-load "${ROOT}/tests/register_helpers/gpu_vulkan_direct_load_test.cpp")
    target_include_directories(vulkan-direct-load PRIVATE "${REX_DIR}/thirdparty/volk"
        "${REX_DIR}/thirdparty/vulkan-headers/include" "${REX_DIR}/src")
    target_link_libraries(vulkan-direct-load PRIVATE ${CMAKE_DL_LIBS})
    add_test(NAME linux-vulkan-direct-load COMMAND vulkan-direct-load)
    set_tests_properties(linux-vulkan-direct-load PROPERTIES SKIP_RETURN_CODE 77)
    add_test(NAME linux-presentation COMMAND estacado-probe "${REX_BIN}" --presentation)
    foreach(policy IN ITEMS yield sleep)
        add_test(NAME linux-stop-${policy} COMMAND "${CMAKE_COMMAND}"
            "-DPROBE=$<TARGET_FILE:estacado-probe>" "-DREX_BIN=${REX_BIN}" "-DPOLICY_NAME=${policy}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/verify_shutdown.cmake")
    endforeach()
    set_tests_properties(linux-presentation linux-stop-yield linux-stop-sleep
        PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE ENVIRONMENT_MODIFICATION
        "LD_LIBRARY_PATH=path_list_prepend:${REX_BIN}")
endif()

add_library(estacado-files STATIC "${RT}/runtime_filesystem.cpp")
target_include_directories(estacado-files PUBLIC "${RT}")
add_executable(estacado-file-test filesystem_test.cpp)
target_link_libraries(estacado-file-test PRIVATE estacado-files)
add_test(NAME linux-files COMMAND estacado-file-test)

add_executable(estacado-fetch-test texture_fetch_test.cpp)
target_compile_features(estacado-fetch-test PRIVATE cxx_std_23)
target_include_directories(estacado-fetch-test PRIVATE "${REX_DIR}/include"
    "${REX_DIR}/thirdparty/simde" "${REX_DIR}/thirdparty/fmt/include")
add_test(NAME linux-texture-fetch COMMAND estacado-fetch-test)

add_executable(estacado-io-test gpu_bridge_test.cpp)
target_link_libraries(estacado-io-test PRIVATE estacado-io)
add_test(NAME linux-gpu-bridge COMMAND estacado-io-test)

# Run the same portable regression sources as the Windows host.
set(TEST_ROOT "${ROOT}/tests/register_helpers")
find_package(Threads REQUIRED)
function(host_test name)
    add_executable("${name}" "${TEST_ROOT}/${name}_test.cpp" ${ARGN})
    target_include_directories("${name}" PRIVATE "${RT}" "${REX_DIR}/include")
    target_compile_options("${name}" PRIVATE -fms-extensions)
    target_link_libraries("${name}" PRIVATE Threads::Threads)
    add_test(NAME "${name}" COMMAND "${name}")
endfunction()
host_test(runtime_mmio "${RT}/runtime_mmio.cpp")
host_test(runtime_memory_access "${RT}/runtime_mmio.cpp")
host_test(runtime_source_memory_coordinator "${TEST_ROOT}/runtime_source_memory_coordinator_peer.cpp")
host_test(gpu_guest_frame_limiter)
host_test(gpu_frame_rate_policy)
host_test(gpu_guest_aspect_policy)
host_test(gpu_resolve_rectangle)
host_test(packed_vertex)
host_test(world_skin_upload)
target_include_directories(world_skin_upload PRIVATE "${REX_DIR}/src/graphics/d3d12")

option(BUILD_GUEST "Compile locally generated title" ON)
if(NOT BUILD_GUEST)
    return()
endif()
enable_language(C)
set(XENON_DIR "${ROOT}/external/XenonRecomp" CACHE PATH "Matching XenonRecomp checkout")
set(THIRDPARTY_ROOT "${XENON_DIR}/thirdparty")
set(XU "${XENON_DIR}/XenonUtils")
set(LZX "${THIRDPARTY_ROOT}/libmspack/libmspack/mspack")
add_library(estacado-lzx SHARED "${XU}/lzx_decompress.cpp" "${LZX}/lzxd.c")
target_include_directories(estacado-lzx PRIVATE "${XU}" "${LZX}")
add_library(estacado-image STATIC "${XU}/xdbf_wrapper.cpp" "${XU}/image.cpp" "${XU}/xex.cpp"
    "${XU}/xex_patcher.cpp" "${XU}/memory_mapped_file.cpp"
    "${THIRDPARTY_ROOT}/tiny-AES-c/aes.c")
target_include_directories(estacado-image PUBLIC "${XU}" PRIVATE
    "${THIRDPARTY_ROOT}/tiny-AES-c" "${THIRDPARTY_ROOT}/TinySHA1")
target_link_libraries(estacado-image PRIVATE estacado-lzx)
file(GLOB units CONFIGURE_DEPENDS "${PPC_DIR}/ppc_recomp.*.cpp")
if(NOT units OR NOT EXISTS "${PPC_DIR}/ppc_func_mapping.cpp")
    message(FATAL_ERROR "Generate the title locally before building its Linux objects.")
endif()
list(APPEND units "${PPC_DIR}/ppc_func_mapping.cpp")
add_library(estacado-host STATIC physical_imports.cpp file_imports.cpp
    portable_imports.cpp xma_imports.cpp guest_dispatch.cpp sync_imports.cpp input.cpp audio.cpp video.cpp title.cpp profile.cpp spin.cpp
    "${RT}/runtime_objects.cpp" "${RT}/runtime_threads.cpp"
    "${RT}/runtime_video_mode.cpp" "${RT}/runtime_sync.cpp" "${RT}/runtime_tls.cpp" "${RT}/runtime_memory.cpp")
target_include_directories(estacado-host PRIVATE "${RT}" "${PPC_DIR}" "${SIMDE_DIR}")
set_property(SOURCE portable_imports.cpp APPEND PROPERTY INCLUDE_DIRECTORIES
    "${THIRDPARTY_ROOT}/TinySHA1")
target_compile_options(estacado-host PRIVATE -march=x86-64-v3 -fms-extensions)
target_link_libraries(estacado-host PUBLIC estacado-io estacado-files Threads::Threads)
# Use the SDL instance already linked into ReXGlue so the presenter and
# the guest observe the same set of devices.
set(SDL_HEADERS "${REX_DIR}/thirdparty/sdl3/include")
target_include_directories(estacado-host PRIVATE "${SDL_HEADERS}")
target_link_libraries(estacado-host PUBLIC "${REX_BIN}/librexruntime.so")
function(guest_device_test name source)
    add_executable(estacado-${name}-test "${source}")
    target_compile_options(estacado-${name}-test PRIVATE -march=x86-64-v3 -fms-extensions)
    target_include_directories(estacado-${name}-test PRIVATE
        "${RT}" "${PPC_DIR}" "${SIMDE_DIR}" "${SDL_HEADERS}")
    target_link_libraries(estacado-${name}-test PRIVATE estacado-host)
    add_test(NAME linux-${name} COMMAND estacado-${name}-test)
    set_tests_properties(linux-${name} PROPERTIES TIMEOUT 15)
endfunction()
guest_device_test(display-config display_config_test.cpp)
guest_device_test(guest-mode guest_mode_test.cpp)
target_sources(estacado-guest-mode-test PRIVATE "${RT}/runtime_widescreen.cpp")
guest_device_test(virtual-memory virtual_memory_test.cpp)
target_include_directories(estacado-display-config-test PRIVATE "${REX_DIR}/include")
guest_device_test(gamepad input_test.cpp)
guest_device_test(mouse-aim mouse_aim_test.cpp)
add_test(NAME linux-mouse-window COMMAND estacado-mouse-aim-test --window)
set_tests_properties(linux-mouse-window PROPERTIES TIMEOUT 15 SKIP_RETURN_CODE 77)
guest_device_test(audio audio_test.cpp)
guest_device_test(title title_test.cpp)
guest_device_test(offline offline_test.cpp)
target_sources(estacado-host PRIVATE "${RT}/runtime_modules.cpp" title_image.cpp messages.cpp offline.cpp guest_diagnostics.cpp engines.cpp content.cpp
    "${RT}/runtime_title_notifications.cpp" "${RT}/runtime_xam.cpp" "${RT}/runtime_achievement_store.cpp")
set_source_files_properties(title_image.cpp PROPERTIES INCLUDE_DIRECTORIES "${REX_DIR}/include;${XU}")
set_source_files_properties(engines.cpp PROPERTIES INCLUDE_DIRECTORIES "${REX_DIR}/include"
    COMPILE_OPTIONS "-std=c++23")
target_link_libraries(estacado-host PRIVATE estacado-image ${CMAKE_DL_LIBS})
guest_device_test(image title_image_test.cpp)
guest_device_test(content content_test.cpp)
guest_device_test(save-root save_root_test.cpp)
target_sources(estacado-probe PRIVATE xma_import_test.cpp video_import_test.cpp)
option(TEST_X11_PIXELS "Read the probe's own X11 window to verify Vulkan scanout" OFF)
if(TEST_X11_PIXELS)
    target_sources(estacado-probe PRIVATE x11_readback.cpp)
    target_include_directories(estacado-probe PRIVATE "${SDL_HEADERS}")
    target_link_libraries(estacado-probe PRIVATE X11)
    target_compile_definitions(estacado-probe PRIVATE ESTACADO_TEST_X11_PIXELS)
endif()
target_compile_definitions(estacado-probe PRIVATE ESTACADO_TEST_GUEST_XMA)
set_source_files_properties(xma_import_test.cpp video_import_test.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${PPC_DIR};${SIMDE_DIR}" COMPILE_OPTIONS "-march=x86-64-v3;-fms-extensions")
target_link_libraries(estacado-probe PRIVATE estacado-host)
add_library(estacado-guest STATIC ${units})
target_include_directories(estacado-guest PRIVATE "${RT}" "${PPC_DIR}" "${SIMDE_DIR}")
target_compile_options(estacado-guest PRIVATE -march=x86-64-v3 -fms-extensions
    "SHELL:-include \"${RT}/runtime_function_trace.h\"" "SHELL:-include \"${RT}/runtime_memory_access.h\"")
# Retain the same physical memory tracking and atomic interception as Windows.
foreach(unit IN LISTS units)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${unit}")
    if(NOT restore_unit)
        file(STRINGS "${unit}" restore REGEX "PPC_FUNC_IMPL.*__restfpr_31" LIMIT_COUNT 1)
        if(restore)
            set(restore_unit "${unit}")
        endif()
    endif()
    file(STRINGS "${unit}" bulk REGEX "memset\\(" LIMIT_COUNT 1)
    file(STRINGS "${unit}" atomic REGEX "__sync_bool_compare_and_swap\\(" LIMIT_COUNT 1)
    if(bulk)
        set_property(SOURCE "${unit}" APPEND PROPERTY COMPILE_OPTIONS -include "${RT}/runtime_generated_bulk_write.h")
    endif()
    if(atomic)
        set_property(SOURCE "${unit}" APPEND PROPERTY COMPILE_OPTIONS -include "${RT}/runtime_generated_atomic_write.h")
    endif()
endforeach()

# Link only the isolated register helper. The game library retains its complete
# instrumentation and still requires the host imports to run the full title.
if(restore_unit)
    add_executable(estacado-guest-test guest_test.cpp "${restore_unit}")
    target_include_directories(estacado-guest-test PRIVATE "${RT}" "${PPC_DIR}" "${SIMDE_DIR}")
    target_compile_options(estacado-guest-test PRIVATE -march=x86-64-v3 -fms-extensions -ffunction-sections)
    target_link_libraries(estacado-guest-test PRIVATE estacado-host)
    target_link_options(estacado-guest-test PRIVATE -Wl,--gc-sections)
    add_test(NAME linux-guest COMMAND estacado-guest-test)
    set_tests_properties(linux-guest PROPERTIES TIMEOUT 15)
endif()

# Only link locally generated objects into an intermediate file. The audit
# rejects unexpected omissions from the Linux implementation.
add_custom_command(OUTPUT unresolved-imports.txt missing_imports.cpp
    COMMAND "${CMAKE_LINKER}" -r --whole-archive
            "$<TARGET_FILE:estacado-guest>" "$<TARGET_FILE:estacado-host>"
            "$<TARGET_FILE:estacado-io>" "$<TARGET_FILE:estacado-files>"
            --no-whole-archive -o "${CMAKE_CURRENT_BINARY_DIR}/combined-host.o"
    COMMAND "${CMAKE_COMMAND}" "-DNM=${CMAKE_NM}"
            "-DOBJECT=${CMAKE_CURRENT_BINARY_DIR}/combined-host.o"
            "-DREPORT=${CMAKE_CURRENT_BINARY_DIR}/unresolved-imports.txt"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/audit_imports.cmake"
    DEPENDS estacado-guest estacado-host estacado-io estacado-files
    COMMAND "${CMAKE_COMMAND}" "-DREPORT=${CMAKE_CURRENT_BINARY_DIR}/unresolved-imports.txt"
            "-DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/missing_imports.cpp"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/diagnostic_imports.cmake"
    DEPENDS audit_imports.cmake diagnostic_imports.cmake
    BYPRODUCTS combined-host.o
    VERBATIM)

add_custom_target(estacado-import-audit DEPENDS unresolved-imports.txt missing_imports.cpp)

# This binary is interactive only. No replay scripts or generated input.
add_executable(estacado player.cpp missing_imports.cpp native_menu.cpp
    "${RT}/runtime_widescreen.cpp" "${RT}/runtime_photo_camera.cpp")
target_compile_options(estacado PRIVATE -march=x86-64-v3 -fms-extensions)
target_include_directories(estacado PRIVATE "${SDL_HEADERS}" "${RT}" "${PPC_DIR}" "${SIMDE_DIR}")
target_link_libraries(estacado PRIVATE estacado-guest estacado-host)
set_target_properties(estacado PROPERTIES INSTALL_RPATH "$ORIGIN/lib")
install(TARGETS estacado RUNTIME DESTINATION .)
install(TARGETS estacado-lzx LIBRARY DESTINATION lib)
# The Vulkan plugin is opened relative to /proc/self/exe. Include only the
# binaries needed by the player, never the replay harness or any title data.
install(FILES "${REX_BIN}/librexgpu-xenos.so" "${REX_BIN}/librexruntime.so" DESTINATION lib)
guest_device_test(player-paths player_paths_test.cpp)
guest_device_test(native-settings native_settings_test.cpp)
