# Prince of Persia Collection: Classic Reborn
# Own reimplementation of the engines of the classic Prince of Persia games,
# to play them well on modern computers. The games' data are never part of
# this project: every player uses their own copy.
#
# Visual Studio 2026:
#   cmake -G "Visual Studio 18 2026" -A x64 -S . -B build\vs2026
# then open build\vs2026\PrinceOfPersia.slnx (or .sln) and build.

cmake_minimum_required(VERSION 3.21)
project(PrinceOfPersia C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(MSVC)
    # The C++ runtime goes inside the executable (/MT): it runs on any Windows
    # without installing the Visual C++ Redistributable. Every library uses it.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    # Several compilers of one project share its .pdb: /FS makes them take turns
    add_compile_options(/FS /utf-8)
endif()

# char is signed on the PC but unsigned on ARM Linux and Android: signed
# everywhere, so data read through char give the same values
if(NOT MSVC AND NOT APPLE)
    add_compile_options(-fsigned-char)
endif()

set(THIRD_PARTY "${CMAKE_SOURCE_DIR}/ThirdParty")

# SDL3: window, keyboard, sound and controllers (static, without its tests)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
# Its version written here: otherwise SDL asks Git for it, and fails while
# this repository has no commit or is a copy without .git
set(SDL_REVISION "SDL3 (ThirdParty/SDL)" CACHE STRING "" FORCE)
add_subdirectory(${THIRD_PARTY}/SDL)

# Nuked OPL3 (LGPL 2.1 or later): the FM chip of the AdLib and Sound Blaster,
# for the music as the original's AdLib driver plays it
add_library(NukedOPL3 STATIC ${THIRD_PARTY}/NukedOPL3/opl3.c)
target_include_directories(NukedOPL3 PUBLIC ${THIRD_PARTY}/NukedOPL3)
# Nuked OPN2 1.0.9 (LGPL 2.1 or later): the FM Towns' FM chip (YM3438), for
# its music and effects as the game's TPLAY_R.COM plays them
add_library(NukedOPN2 STATIC ${THIRD_PARTY}/NukedOPN2/ym3438.c)
target_include_directories(NukedOPN2 PUBLIC ${THIRD_PARTY}/NukedOPN2)

# xBRZ 1.8 (GPL 3, by Zenju): the picture filter that redraws the pixels'
# curves and slopes smooth (its own CMakeLists.txt: optimized also in Debug)
add_subdirectory(${THIRD_PARTY}/xBRZ)

add_subdirectory(src)
