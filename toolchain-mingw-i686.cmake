set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86)

if (DEFINED ENV{MINGW_PORTABLE_ROOT})
    set(_mingw_root "$ENV{MINGW_PORTABLE_ROOT}")
    set(CMAKE_C_COMPILER "${_mingw_root}/usr/bin/i686-w64-mingw32-gcc-posix")
    set(CMAKE_CXX_COMPILER "${_mingw_root}/usr/bin/i686-w64-mingw32-g++-posix")
    set(CMAKE_RC_COMPILER "${_mingw_root}/usr/bin/i686-w64-mingw32-windres")
else ()
    set(CMAKE_C_COMPILER i686-w64-mingw32-gcc)
    set(CMAKE_CXX_COMPILER i686-w64-mingw32-g++)
    set(CMAKE_RC_COMPILER i686-w64-mingw32-windres)
endif ()

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

