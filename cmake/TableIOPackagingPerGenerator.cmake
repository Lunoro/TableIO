# Read by cpack itself, once for every kind of package it makes. Only here is it
# known which one is being made; everything else is in TableIOPackaging.cmake.

if(CPACK_GENERATOR STREQUAL "INNOSETUP")
    string(APPEND CPACK_PACKAGE_FILE_NAME "-Setup")   # tells the installer from the ZIP
    set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)         # the installer picks the folder itself
endif()
