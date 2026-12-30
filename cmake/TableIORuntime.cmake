# Makes the programs runnable straight from the build folder.
#
# Windows: vcpkg copies the libraries (Qt, Poppler …) next to every program by
# itself. Missing are Qt's plugins, which Qt loads from sub-folders next to the
# exe, and - with MinGW - the compiler's runtime DLLs. CLion finds the latter
# through its PATH, a double-click in Explorer does not.
#
# macOS and Linux: nothing to do, the libraries are found through the rpath.
#
# Usage: tableio_use_runtime(<target>) for every executable.

function(tableio_use_runtime target)
    add_dependencies(${target} tableio_runtime)
endfunction()

if(NOT WIN32)
    add_custom_target(tableio_runtime)
    return()
endif()

set(_runtime_dir "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}")
set(_copy_commands "")

macro(_tableio_copy_to_runtime source subfolder)
    list(APPEND _copy_commands
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${_runtime_dir}/${subfolder}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${source}" "${_runtime_dir}/${subfolder}")
endmacro()

# Qt plugins
#   platforms/qwindows       the platform plugin, without it no window opens
#   styles/qmodernwindows    the native Windows 11 look
#   tls/qschannelbackend     https through Windows' own encryption, for the update check
_tableio_copy_to_runtime("$<TARGET_FILE:Qt6::QWindowsIntegrationPlugin>" platforms)
if(TARGET Qt6::QModernWindowsStylePlugin)
    _tableio_copy_to_runtime("$<TARGET_FILE:Qt6::QModernWindowsStylePlugin>" styles)
endif()
_tableio_copy_to_runtime("$<TARGET_FILE:Qt6::QSchannelBackendPlugin>" tls)

# MinGW's C++ runtime, taken from the compiler's own folder
if(MINGW)
    cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH _mingw_bin)
    foreach(_dll IN ITEMS libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
        if(EXISTS "${_mingw_bin}/${_dll}")
            _tableio_copy_to_runtime("${_mingw_bin}/${_dll}" .)
        endif()
    endforeach()
endif()

add_custom_target(tableio_runtime ${_copy_commands} VERBATIM)
