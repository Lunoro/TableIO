# Installation and packages.
#
#   cmake --install <build folder>   puts together a TableIO that runs on any
#                                    computer, without Qt or a compiler there
#   cpack --preset <preset>          wraps it into files to hand out
#
#   Windows: TableIO-<version>-Windows-x64-Setup.exe   installer (only with Inno Setup 6.3 or newer)
#            TableIO-<version>-Windows-x64.zip         the same without installing: unpack and start
#   macOS:   TableIO-<version>-macOS-arm64.dmg         TableIO.app, made self-contained by macdeployqt

# Without an explicit prefix, install into the build folder - never into the system.
if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${PROJECT_BINARY_DIR}/install" CACHE PATH "Installationsordner" FORCE)
endif()

install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION .)

if(APPLE)
    # --- macOS: app bundle ---------------------------------------------------
    install(TARGETS TableIO BUNDLE DESTINATION .)

    # macdeployqt copies Qt, Poppler and every other library into the bundle.
    # Changing the libraries breaks their signatures, so the bundle is signed
    # again ad hoc ("-") - Apple Silicon refuses to start unsigned code.
    set(_deploy_options "-codesign=-")
    if(DEFINED VCPKG_INSTALLED_DIR)
        # vcpkg's libraries are referenced through @rpath; tell macdeployqt where they are
        list(APPEND _deploy_options "-libpath=${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib")
    endif()
    qt_generate_deploy_app_script(
        TARGET TableIO
        OUTPUT_SCRIPT _deploy_script
        NO_TRANSLATIONS
        DEPLOY_TOOL_OPTIONS ${_deploy_options})
    install(SCRIPT "${_deploy_script}")

    set(CPACK_GENERATOR DragNDrop)
    set(CPACK_DMG_VOLUME_NAME "TableIO")
    set(_platform "macOS")

elseif(WIN32)
    # --- Windows: folder with everything next to the exe ---------------------
    # vcpkg's windeployqt is not available for every compiler, so the
    # libraries are collected with CMake's own dependency scan.
    set(_library_dirs "")
    if(DEFINED VCPKG_INSTALLED_DIR)
        set(_vcpkg_root "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            list(APPEND _library_dirs "${_vcpkg_root}/debug/bin")
        else()
            list(APPEND _library_dirs "${_vcpkg_root}/bin")
        endif()
    endif()
    if(MINGW)
        cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH _mingw_bin)
        list(APPEND _library_dirs "${_mingw_bin}")
    endif()

    install(TARGETS TableIO
        RUNTIME_DEPENDENCIES
            DIRECTORIES ${_library_dirs}
            PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-"
            POST_EXCLUDE_REGEXES ".*[/\\\\][Ss]ystem32[/\\\\].*" ".*[/\\\\][Ww]indows[/\\\\].*"
        RUNTIME DESTINATION .)

    # Qt plugins, in the folders Qt looks for them next to the exe
    install(FILES "$<TARGET_FILE:Qt6::QWindowsIntegrationPlugin>" DESTINATION platforms)
    if(TARGET Qt6::QModernWindowsStylePlugin)
        install(FILES "$<TARGET_FILE:Qt6::QModernWindowsStylePlugin>" DESTINATION styles)
    endif()
    install(FILES "$<TARGET_FILE:Qt6::QSchannelBackendPlugin>" DESTINATION tls)

    # Visual C++ runtime (does nothing with MinGW, whose runtime came along above)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
    include(InstallRequiredSystemLibraries)

    set(CPACK_GENERATOR ZIP)
    set(_platform "Windows")

    # The installer is made by Inno Setup (https://jrsoftware.org/isinfo.php).
    # GitHub's Windows machines have it; without it there is just the ZIP.
    find_program(TABLEIO_INNO_SETUP ISCC
        PATHS "C:/Program Files (x86)/Inno Setup 6"
        DOC "Compiler of Inno Setup, for the Windows installer")
    if(TABLEIO_INNO_SETUP)
        list(APPEND CPACK_GENERATOR INNOSETUP)
        set(CPACK_INNOSETUP_EXECUTABLE "${TABLEIO_INNO_SETUP}")
    else()
        message(STATUS "TableIO: Inno Setup nicht gefunden, cpack erzeugt nur das ZIP")
    endif()

    # Folder and registry key without the version number: a new version then
    # replaces the old one instead of being installed next to it.
    # NEVER change the key - Windows recognises the installed TableIO by it.
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "TableIO")
    set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY "TableIO")

    # Install for the current user only, which needs no administrator password
    set(CPACK_INNOSETUP_SETUP_PrivilegesRequired "lowest")
    set(CPACK_INNOSETUP_SETUP_ArchitecturesAllowed "x64compatible")
    set(CPACK_INNOSETUP_SETUP_ArchitecturesInstallIn64BitMode "x64compatible")

    set(CPACK_INNOSETUP_LANGUAGES "german")
    set(CPACK_INNOSETUP_USE_MODERN_WIZARD ON)
    set(CPACK_INNOSETUP_IGNORE_LICENSE_PAGE ON)   # the licence is installed as a file
    # Start menu entry, optional desktop icon, "TableIO starten" on the last page
    set(CPACK_PACKAGE_EXECUTABLES TableIO TableIO)
    set(CPACK_INNOSETUP_PROGRAM_MENU_FOLDER ".")
    set(CPACK_CREATE_DESKTOP_LINKS TableIO)
    set(CPACK_INNOSETUP_RUN_EXECUTABLES TableIO)

else()
    # --- Linux ----------------------------------------------------------------
    include(GNUInstallDirs)
    install(TARGETS TableIO RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    qt_generate_deploy_app_script(TARGET TableIO OUTPUT_SCRIPT _deploy_script NO_TRANSLATIONS)
    install(SCRIPT "${_deploy_script}")

    set(CPACK_GENERATOR TGZ)
    set(_platform "Linux")
endif()

# --- CPack ---------------------------------------------------------------------
if(CMAKE_OSX_ARCHITECTURES)
    set(_architecture "${CMAKE_OSX_ARCHITECTURES}")
else()
    set(_architecture "${CMAKE_SYSTEM_PROCESSOR}")
endif()
string(TOLOWER "${_architecture}" _architecture)
string(REPLACE "amd64" "x64" _architecture "${_architecture}")
string(REPLACE "x86_64" "x64" _architecture "${_architecture}")
string(REPLACE "aarch64" "arm64" _architecture "${_architecture}")

set(CPACK_PACKAGE_NAME "TableIO")
set(CPACK_PACKAGE_VENDOR "Lenny Schürer")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${PROJECT_DESCRIPTION}")
set(CPACK_PACKAGE_FILE_NAME "TableIO-${PROJECT_VERSION}-${_platform}-${_architecture}")
set(CPACK_PACKAGE_DIRECTORY "${PROJECT_BINARY_DIR}/package")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)   # the ZIP unpacks into its own folder
set(CPACK_PROJECT_CONFIG_FILE "${CMAKE_CURRENT_LIST_DIR}/TableIOPackagingPerGenerator.cmake")
set(CPACK_VERBATIM_VARIABLES ON)
include(CPack)
