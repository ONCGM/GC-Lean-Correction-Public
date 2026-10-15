cmake_minimum_required(VERSION 3.27)
project(GCLeanCorrection VERSION 0.2.0 LANGUAGES CXX)

# Require standard C++20, without compiler-specific language extensions.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GC_LEAN_BUILD_DESKTOP "Build the wxWidgets correction application" OFF)
option(GC_LEAN_ENABLE_ASAN "Check memory accesses with MSVC AddressSanitizer" OFF)
set(GC_LEAN_RUNTIME_DLLS "" CACHE STRING
    "Optional runtime DLLs to copy beside the desktop executable; set in local presets")

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

if(GC_LEAN_ENABLE_ASAN)
    if(NOT MSVC OR NOT CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
        message(FATAL_ERROR "Use the windows-asan preset: MSVC with RelWithDebInfo.")
    endif()
    # This configuration avoids Debug's /RTC1 and incremental-link conflicts.
    add_compile_options(/fsanitize=address /Zi)
    add_link_options(/INCREMENTAL:NO)
endif()

# Our first executable checks the compiler/linker/runtime without a GUI toolkit.
add_executable(gc_lean_setup src/setup/main.cpp)

add_library(gc_lean_core
    src/core/calibration_sample.cpp
    src/core/arcs.cpp
    src/core/inspection.cpp
    src/core/feeds.cpp
    src/core/compatibility.cpp
    src/core/surface.cpp
    src/core/planner.cpp
    src/core/grid.cpp
    src/core/subdivision.cpp
    src/core/text.cpp
    src/core/parser.cpp
    src/core/correction.cpp
    src/core/report.cpp
    src/core/optimization.cpp
)
target_include_directories(gc_lean_core PUBLIC src)
add_library(gc_lean_files src/io/files.cpp src/io/profiles.cpp src/io/input_edit.cpp)
target_sources(gc_lean_files PRIVATE src/io/sessions.cpp)
target_link_libraries(gc_lean_files PUBLIC gc_lean_core)
add_library(gc_lean_preview src/desktop/preview.cpp src/desktop/diagnostics.cpp src/desktop/drawing.cpp)
target_link_libraries(gc_lean_preview PUBLIC gc_lean_core)
add_library(gc_lean_jobs src/desktop/job.cpp)
target_link_libraries(gc_lean_jobs PUBLIC gc_lean_preview gc_lean_files)
target_include_directories(gc_lean_preview PUBLIC src)

include(CTest)
if(BUILD_TESTING)
    add_executable(gc_lean_completion_tests tests/completion_tests.cpp)
    target_link_libraries(gc_lean_completion_tests PRIVATE gc_lean_jobs)
    add_test(NAME completion_contract COMMAND gc_lean_completion_tests "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts")
    set_tests_properties(completion_contract PROPERTIES TIMEOUT 60)
    add_executable(gc_lean_workflow_tests tests/workflow_tests.cpp)
    target_link_libraries(gc_lean_workflow_tests PRIVATE gc_lean_jobs)
    add_test(NAME workflow_contract COMMAND gc_lean_workflow_tests "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts")
    set_tests_properties(workflow_contract PROPERTIES TIMEOUT 60)
    # Retain the small toolchain check alongside the behavior tests.
    add_test(NAME setup_starts COMMAND gc_lean_setup)
    set_tests_properties(setup_starts PROPERTIES
        PASS_REGULAR_EXPRESSION "C[+][+]20 starter is running"
        TIMEOUT 10
    )
    add_executable(gc_lean_tests tests/core_tests.cpp)
    target_link_libraries(gc_lean_tests PRIVATE gc_lean_files)
    add_test(NAME correction_contract COMMAND gc_lean_tests
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures"
        "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts")
    set_tests_properties(correction_contract PROPERTIES TIMEOUT 60)
    add_executable(gc_lean_preview_tests tests/preview_tests.cpp)
    target_link_libraries(gc_lean_preview_tests PRIVATE gc_lean_preview gc_lean_files)
    add_test(NAME preview_contract COMMAND gc_lean_preview_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    set_tests_properties(preview_contract PROPERTIES TIMEOUT 20)
    add_executable(gc_lean_surface_tests tests/surface_tests.cpp)
    target_link_libraries(gc_lean_surface_tests PRIVATE gc_lean_files)
    add_test(NAME surface_contract COMMAND gc_lean_surface_tests "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts")
    set_tests_properties(surface_contract PROPERTIES TIMEOUT 60)
    add_executable(gc_lean_grid_tests tests/grid_tests.cpp)
    target_link_libraries(gc_lean_grid_tests PRIVATE gc_lean_files gc_lean_preview)
    add_test(NAME grid_contract COMMAND gc_lean_grid_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts")
    set_tests_properties(grid_contract PROPERTIES TIMEOUT 30)
    add_executable(gc_lean_profile_tests tests/profile_tests.cpp)
    target_link_libraries(gc_lean_profile_tests PRIVATE gc_lean_files)
    add_test(NAME profile_contract COMMAND gc_lean_profile_tests "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts")
    set_tests_properties(profile_contract PROPERTIES TIMEOUT 20)
    add_executable(gc_lean_compatibility_tests tests/compatibility_tests.cpp)
    target_link_libraries(gc_lean_compatibility_tests PRIVATE gc_lean_files)
    add_test(NAME compatibility_contract COMMAND gc_lean_compatibility_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts")
    set_tests_properties(compatibility_contract PROPERTIES TIMEOUT 60)
    add_executable(gc_lean_native_arc_tests tests/native_arc_tests.cpp)
    target_link_libraries(gc_lean_native_arc_tests PRIVATE gc_lean_files)
    add_test(NAME native_arc_contract COMMAND gc_lean_native_arc_tests "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts")
    set_tests_properties(native_arc_contract PROPERTIES TIMEOUT 60)
    add_executable(gc_lean_inspection_tests tests/inspection_tests.cpp)
    target_link_libraries(gc_lean_inspection_tests PRIVATE gc_lean_jobs)
    add_test(NAME inspection_contract COMMAND gc_lean_inspection_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures" "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts")
    set_tests_properties(inspection_contract PROPERTIES TIMEOUT 60)
    add_executable(gc_lean_feed_tests tests/feed_tests.cpp)
    target_link_libraries(gc_lean_feed_tests PRIVATE gc_lean_files)
    add_test(NAME feed_contract COMMAND gc_lean_feed_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    set_tests_properties(feed_contract PROPERTIES TIMEOUT 60)
endif()

if(GC_LEAN_BUILD_DESKTOP)
    # MODULE uses CMake's FindwxWidgets, including for the prebuilt MSVC package.
    find_package(wxWidgets 3.3.3 MODULE REQUIRED COMPONENTS core base stc)
    add_executable(gc_lean_desktop WIN32 src/desktop/main.cpp src/desktop/main_frame.cpp src/desktop/message_view.cpp src/desktop/code_view.cpp src/desktop/settings_dialog.cpp src/desktop/grid_dialog.cpp src/desktop/surface_dialog.cpp src/desktop/compatibility_dialog.cpp src/desktop/feed_dialog.cpp)
    target_sources(gc_lean_desktop PRIVATE src/desktop/drawing_view.cpp)
    target_sources(gc_lean_desktop PRIVATE src/desktop/input_editor.cpp)
    target_sources(gc_lean_desktop PRIVATE src/desktop/calibration_dialog.cpp)
    target_link_libraries(gc_lean_desktop PRIVATE wxWidgets::wxWidgets gc_lean_jobs)
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT gc_lean_desktop)
    if(WIN32 AND MSVC AND NOT GC_LEAN_ENABLE_ASAN)
        add_executable(gc_lean_launcher WIN32 src/desktop/launcher.cpp)
        set_target_properties(gc_lean_launcher PROPERTIES
            OUTPUT_NAME GCLean
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_link_libraries(gc_lean_launcher PRIVATE user32)
    endif()

    # Import libraries are used at link time; DLLs are needed when Windows runs
    # the program. Local presets select the matching Debug or Release DLLs.
    if(WIN32 AND GC_LEAN_RUNTIME_DLLS)
        # The code panes use wxStyledTextCtrl. Derive its companion DLL from
        # the configured core DLL to preserve existing local preset settings.
        set(_desktop_runtime_dlls ${GC_LEAN_RUNTIME_DLLS})
        foreach(_runtime IN LISTS GC_LEAN_RUNTIME_DLLS)
            if(_runtime MATCHES "_core_")
                string(REPLACE "_core_" "_stc_" _stc_runtime "${_runtime}")
                list(APPEND _desktop_runtime_dlls "${_stc_runtime}")
            endif()
        endforeach()
        add_custom_command(TARGET gc_lean_desktop POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${_desktop_runtime_dlls} $<TARGET_FILE_DIR:gc_lean_desktop>
            COMMAND_EXPAND_LISTS
            VERBATIM
        )
    endif()
endif()

if(GC_LEAN_ENABLE_ASAN)
    # Keep the compiler's sanitizer runtime beside each executable so tests
    # and developer GUI runs do not depend on the launching terminal's PATH.
    if(CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
        set(_asan_arch x86_64)
    elseif(CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "X86")
        set(_asan_arch i386)
    else()
        message(FATAL_ERROR "ASan runtime copying supports MSVC x64/x86 builds.")
    endif()
    get_filename_component(_compiler_path "${CMAKE_CXX_COMPILER}" PROGRAM)
    get_filename_component(_compiler_dir "${_compiler_path}" DIRECTORY)
    find_file(GC_LEAN_ASAN_RUNTIME
        NAMES "clang_rt.asan_dynamic-${_asan_arch}.dll"
        PATHS "${_compiler_dir}" NO_DEFAULT_PATH REQUIRED)
    foreach(_target gc_lean_completion_tests gc_lean_workflow_tests gc_lean_compatibility_tests gc_lean_feed_tests gc_lean_native_arc_tests gc_lean_inspection_tests gc_lean_surface_tests gc_lean_grid_tests gc_lean_setup gc_lean_tests gc_lean_preview_tests gc_lean_profile_tests gc_lean_desktop)
        if(TARGET ${_target})
            add_custom_command(TARGET ${_target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${GC_LEAN_ASAN_RUNTIME}" $<TARGET_FILE_DIR:${_target}>
                VERBATIM)
        endif()
    endforeach()
endif()
