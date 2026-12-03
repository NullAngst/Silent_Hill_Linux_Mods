# sh3_linux.asi: the Silent Hill 3 patch itself
add_asi_plugin(sh3_linux
    src/dllmain.cpp
    src/addresses.cpp
    src/checks.cpp
    src/config.cpp
    src/display.cpp
    src/extras.cpp
    src/fixes.cpp
    src/widescreen.cpp
    src/logic.cpp
    src/ots.cpp
    src/pad_extras.cpp
    src/photo.cpp
    src/automap.cpp
    src/quality.cpp
    src/restored_audio.cpp
    src/saves.cpp
    src/text.cpp
)
target_include_directories(sh3_linux PRIVATE src)
target_include_directories(sh3_linux SYSTEM PRIVATE ${minimp3_SOURCE_DIR} ${stb_SOURCE_DIR})

# The pad button icons (art/make_button_icons.py draws them) go into the plugin
# itself with .incbin, so there is no extra file to install
set(SH3_BUTTON_ICONS ${CMAKE_CURRENT_SOURCE_DIR}/art/button_icons.a8)
set_source_files_properties(src/pad_extras.cpp PROPERTIES
    COMPILE_DEFINITIONS "BUTTON_ICONS_FILE=\"${SH3_BUTTON_ICONS}\""
    OBJECT_DEPENDS ${SH3_BUTTON_ICONS})

# The photo mode panel's font (art/make_photo_font.py), the same way
set(SH3_PHOTO_FONT ${CMAKE_CURRENT_SOURCE_DIR}/art/photo_font.a8)
set_source_files_properties(src/photo.cpp PROPERTIES
    COMPILE_DEFINITIONS "PHOTO_FONT_FILE=\"${SH3_PHOTO_FONT}\""
    OBJECT_DEPENDS ${SH3_PHOTO_FONT})

# dinput8.dll: loads scripts\*.asi and hands DirectInput to Xidi
add_library(sh3_loader SHARED ${CMAKE_SOURCE_DIR}/common/loader/dinput8.cpp ${CMAKE_SOURCE_DIR}/common/loader/dinput8.def)
set_target_properties(sh3_loader PROPERTIES PREFIX "" OUTPUT_NAME "dinput8")
target_compile_definitions(sh3_loader PRIVATE
    WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _WIN32_WINNT=0x0601 MODS_VERSION="${MODS_VERSION}" LOADER_LOG=L"sh3_loader.log")
target_compile_options(sh3_loader PRIVATE -O2 -Wall -Wextra -Wno-cast-function-type)
target_link_options(sh3_loader PRIVATE -static -static-libgcc -static-libstdc++ -s)
