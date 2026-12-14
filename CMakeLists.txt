cmake_minimum_required(VERSION 3.5)
project(HPL2_Toolhub)

set(VERSION "1.2.0")
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_CURRENT_BINARY_DIR})

OPTION(USERDIR_RESOURCES "Allow using local userdirectory resources" ON)

if(MSVC)
    add_definitions(
        -DWIN32
        -D_WINDOWS
        -D_CRT_SECURE_NO_WARNINGS
        -D_WINSOCK_DEPRECATED_NO_WARNINGS
        -DWINDOWS_IGNORE_PACKING_MISMATCH
    )
    add_compile_options(/MP /utf-8 /wd4996 /wd4244 /wd4305 /wd4018 /wd4267 /wd4005 /wd4800)
else()
    # Silence noisy legacy HPL2 warnings on modern GCC/Clang
    add_definitions(
        -Wno-switch
        -Wno-reorder
        -Wno-unused-variable
        -Wno-unused-function
    )

    # Prebuilt static libs (libGLEW.a, libNewton.a, libangelscript.a) are non-PIE
    set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -no-pie")
endif()

add_subdirectory(HPL2/core core2)
