cmake_minimum_required(VERSION 3.20)

project(Silent_Hill_Linux_Mods LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "These plugins are 32-bit only. Configure with -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-i686.cmake")
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Version shown in the logs. CI passes the tag; local builds say "dev".
set(MODS_VERSION "dev" CACHE STRING "Version string compiled into the plugins")

# MinHook from its default branch, unpinned on purpose. An upstream break
# shows up as a failed check job, which the bimonthly maintenance pass catches.
include(FetchContent)
FetchContent_Declare(
    minhook
    GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
    GIT_TAG master
    GIT_SHALLOW TRUE
)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(minhook)
target_compile_options(minhook PRIVATE -O2 -w)

# minimp3 (CC0), header only, also unpinned: SH3's restored audio decodes the
# player's own mp3 files with it. Only fetched, never built (no CMakeLists used).
FetchContent_Declare(
    minimp3
    GIT_REPOSITORY https://github.com/lieff/minimp3.git
    GIT_TAG master
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR none
)
FetchContent_MakeAvailable(minimp3)

# stb_image_write: PNG photos from the SH3 photo mode (header only)
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG master
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR none
)
FetchContent_MakeAvailable(stb)

# Shared code for every plugin in this repo
add_library(mods_common STATIC
    common/camera.cpp
    common/crashlog.cpp
    common/freecam.cpp
    common/hook.cpp
    common/ini.cpp
    common/keys.cpp
    common/log.cpp
    common/minimap.cpp
    common/pad.cpp
    common/pattern.cpp
    common/rawmouse.cpp
    common/sha256.cpp
    common/wine.cpp
)
target_include_directories(mods_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/common)
target_compile_definitions(mods_common PUBLIC
    WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _WIN32_WINNT=0x0601
    MODS_VERSION="${MODS_VERSION}"
)
target_compile_options(mods_common PUBLIC -O2 -Wall -Wextra -Wno-cast-function-type)
target_link_libraries(mods_common PUBLIC minhook)

# Builds a 32-bit .asi: a DLL renamed, statically linked so no MinGW runtime
# DLLs have to ship beside it, with undecorated exports.
function(add_asi_plugin name)
    add_library(${name} SHARED ${ARGN})
    target_link_libraries(${name} PRIVATE mods_common)
    set_target_properties(${name} PROPERTIES PREFIX "" SUFFIX ".asi")
    target_link_options(${name} PRIVATE
        -static -static-libgcc -static-libstdc++ -Wl,--kill-at -s
    )
endfunction()

add_subdirectory(Silent_Hill_2_EE)
add_subdirectory(Silent_Hill_3)
add_subdirectory(Silent_Hill_4)
