# Works from CMake 3.25 (presets version 6) and uses the newer behaviour up to 4.4
# where available - e.g. Boost's own CMake package instead of FindBoost (CMP0167).
cmake_minimum_required(VERSION 3.25...4.4)

project(TableIO
    VERSION 1.0.0
    DESCRIPTION "Sitzplatz- und Tischvergabe für Hotelveranstaltungen"
    LANGUAGES CXX)

# --- Options -----------------------------------------------------------------------
option(TABLEIO_BUILD_TESTS "Build the test program and register it with CTest" ON)

# --- Project-wide settings -----------------------------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# All programs land in one folder, so they share the libraries and plugins next to them.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(TableIODependencies)     # Qt 6 and Poppler
include(TableIOCompilerOptions)  # warnings and source encoding: target tableio_options
include(TableIORuntime)          # Qt plugins next to the programs: tableio_use_runtime()

# --- Targets ---------------------------------------------------------------------------
add_subdirectory(src)            # tableio_core, tableio_ui and the TableIO application
add_subdirectory(tools)          # make_sample_pdf

if(TABLEIO_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)      # tableio_tests
endif()

# --- Installation and packages: ZIP on Windows, DMG on macOS ----------------------------
include(TableIOPackaging)
