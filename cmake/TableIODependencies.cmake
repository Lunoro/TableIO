# Finds the third-party libraries: Qt 6 and Poppler.
#
# Two ways are supported:
#   - vcpkg (Windows, optionally macOS): the presets pass vcpkg's toolchain file,
#     which builds everything listed in vcpkg.json.
#   - Homebrew (macOS) or a Linux distribution: Qt and Poppler come from the
#     system; Poppler is then found through pkg-config.

# --- Qt ----------------------------------------------------------------------
set(TABLEIO_QT_MINIMUM_VERSION 6.9)

find_package(Qt6 ${TABLEIO_QT_MINIMUM_VERSION} QUIET COMPONENTS Core Gui Widgets Network)
if(NOT Qt6_FOUND)
    message(FATAL_ERROR
        "Qt ${TABLEIO_QT_MINIMUM_VERSION} oder neuer wurde nicht gefunden.\n"
        "  Windows: mit einem Preset konfigurieren, z. B. 'cmake --preset windows-mingw-debug'.\n"
        "           In CLion unter Settings > Build, Execution, Deployment > CMake das\n"
        "           Preset-Profil aktivieren und das Profil 'Debug' deaktivieren.\n"
        "  macOS:   'brew install qt poppler pkgconf ninja' und 'cmake --preset macos-release'.")
endif()

# AUTOMOC, AUTOUIC and the CMake policies of this Qt version
qt_standard_project_setup(REQUIRES ${TABLEIO_QT_MINIMUM_VERSION})

# --- Poppler (PDF import) ------------------------------------------------------
# vcpkg ships a CMake package, Homebrew and Linux distributions a pkg-config
# file. Either way the code links the same target, TableIO::Poppler.
add_library(tableio_poppler INTERFACE)
add_library(TableIO::Poppler ALIAS tableio_poppler)

find_package(unofficial-poppler CONFIG QUIET)
if(TARGET unofficial::poppler::poppler-cpp)
    target_link_libraries(tableio_poppler INTERFACE unofficial::poppler::poppler-cpp)
    get_target_property(_poppler_include_dirs unofficial::poppler::poppler-cpp INTERFACE_INCLUDE_DIRECTORIES)
    set(_poppler_source "vcpkg")
else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(POPPLER_CPP QUIET IMPORTED_TARGET poppler-cpp)
    endif()
    if(NOT POPPLER_CPP_FOUND)
        message(FATAL_ERROR
            "Poppler (mit C++-Schnittstelle) wurde nicht gefunden.\n"
            "  vcpkg: wird über vcpkg.json automatisch gebaut, bitte ein Preset verwenden.\n"
            "  macOS: 'brew install poppler pkgconf'.")
    endif()
    target_link_libraries(tableio_poppler INTERFACE PkgConfig::POPPLER_CPP)
    set(_poppler_include_dirs "${POPPLER_CPP_INCLUDE_DIRS}")
    set(_poppler_source "pkg-config, ${POPPLER_CPP_VERSION}")
endif()

# The code includes <poppler/cpp/...>. Both packages point into the poppler
# folder itself, so the folder above it is added as well.
foreach(_dir IN LISTS _poppler_include_dirs)
    if(_dir MATCHES "^(.*)/poppler(/cpp)?/?$")
        target_include_directories(tableio_poppler INTERFACE "${CMAKE_MATCH_1}")
    endif()
endforeach()

message(STATUS "TableIO: Qt ${Qt6_VERSION}, Poppler über ${_poppler_source}")
