# Compiler settings for the project's own code, bundled in an interface target.
#
# Every target links tableio_options privately; Qt, Poppler and other
# third-party code are not affected.

add_library(tableio_options INTERFACE)

target_compile_features(tableio_options INTERFACE cxx_std_20)

target_compile_options(tableio_options INTERFACE
    # MSVC: read the sources as UTF-8 (umlauts in the German texts!) and
    # behave like a standard-conforming compiler
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /utf-8 /permissive- /Zc:__cplusplus>
    # GCC, Clang and Apple's Clang
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra>
)
