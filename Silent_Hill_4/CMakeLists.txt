# sh4_linux.asi: the Silent Hill 4 (GOG) patch
add_asi_plugin(sh4_linux
    src/dllmain.cpp
    src/automap.cpp
    src/checks.cpp
    src/config.cpp
    src/display.cpp
    src/game.cpp
    src/input.cpp
    src/ots.cpp
    src/photo.cpp
    src/registry.cpp
    src/saves.cpp
)
target_include_directories(sh4_linux PRIVATE src)
target_include_directories(sh4_linux SYSTEM PRIVATE ${stb_SOURCE_DIR})

# Photo mode's panel font: the same atlas as SH3's (Silent_Hill_3/art/make_photo_font.py)
set(SH4_PHOTO_FONT ${CMAKE_SOURCE_DIR}/Silent_Hill_3/art/photo_font.a8)
set_source_files_properties(src/photo.cpp PROPERTIES
    COMPILE_DEFINITIONS "PHOTO_FONT_FILE=\"${SH4_PHOTO_FONT}\""
    OBJECT_DEPENDS ${SH4_PHOTO_FONT})

# dinput8.dll: the same loader as SH3, writing sh4_loader.log
add_library(sh4_loader SHARED ${CMAKE_SOURCE_DIR}/common/loader/dinput8.cpp ${CMAKE_SOURCE_DIR}/common/loader/dinput8.def)
set_target_properties(sh4_loader PROPERTIES PREFIX "" OUTPUT_NAME "dinput8")
target_compile_definitions(sh4_loader PRIVATE
    WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _WIN32_WINNT=0x0601 MODS_VERSION="${MODS_VERSION}" LOADER_LOG=L"sh4_loader.log")
target_compile_options(sh4_loader PRIVATE -O2 -Wall -Wextra -Wno-cast-function-type)
target_link_options(sh4_loader PRIVATE -static -static-libgcc -static-libstdc++ -s)
