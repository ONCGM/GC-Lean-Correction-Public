cmake_minimum_required(VERSION 3.27)
project(GCLeanCorrection VERSION 0.1.0 LANGUAGES CXX)

# Require standard C++20, without compiler-specific language extensions.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(GC_LEAN_BUILD_DESKTOP "Build the wxWidgets starter window" OFF)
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

include(CTest)
if(BUILD_TESTING)
    # A startup smoke check, not a test of G-code correction (not implemented).
    add_test(NAME setup_starts COMMAND gc_lean_setup)
    set_tests_properties(setup_starts PROPERTIES
        PASS_REGULAR_EXPRESSION "C[+][+]20 starter is running"
        TIMEOUT 10
    )
endif()

if(GC_LEAN_BUILD_DESKTOP)
    # MODULE uses CMake's FindwxWidgets, including for the prebuilt MSVC package.
    find_package(wxWidgets 3.3.3 MODULE REQUIRED COMPONENTS core base)
    add_executable(gc_lean_desktop WIN32 src/desktop/main.cpp)
    target_link_libraries(gc_lean_desktop PRIVATE wxWidgets::wxWidgets)
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT gc_lean_desktop)

    # Import libraries are used at link time; DLLs are needed when Windows runs
    # the program. Local presets select the matching Debug or Release DLLs.
    if(WIN32 AND GC_LEAN_RUNTIME_DLLS)
        add_custom_command(TARGET gc_lean_desktop POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${GC_LEAN_RUNTIME_DLLS} $<TARGET_FILE_DIR:gc_lean_desktop>
            COMMAND_EXPAND_LISTS
            VERBATIM
        )
    endif()
endif()
