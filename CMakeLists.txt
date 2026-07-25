cmake_minimum_required(VERSION 3.16)
project(CopPlayerAlly LANGUAGES CXX)

if(NOT WIN32 OR CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "CopPlayerAlly must be cross-compiled as a 32-bit Windows DLL")
endif()

option(CPA_BUILD_LOAD_TEST "Build the standalone DLL loading smoke test" OFF)

add_library(CopPlayerAlly SHARED main.cpp)
set_target_properties(CopPlayerAlly PROPERTIES
    PREFIX ""
    SUFFIX ".asi"
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
)

target_compile_definitions(CopPlayerAlly PRIVATE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

if(MINGW)
    target_compile_options(CopPlayerAlly PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        # MinGW emits this warning for valid x86 thiscall function pointers.
        -Wno-attributes
        -fno-exceptions
        -fno-rtti
    )
    target_link_options(CopPlayerAlly PRIVATE
        -static
        -static-libgcc
        -static-libstdc++
        -Wl,--enable-stdcall-fixup
    )
endif()

if(CPA_BUILD_LOAD_TEST)
    add_executable(CopPlayerAllyLoadTest tests/load_test.cpp)
    if(MINGW)
        target_link_options(CopPlayerAllyLoadTest PRIVATE
            -static
            -static-libgcc
            -static-libstdc++
        )
    endif()
endif()
