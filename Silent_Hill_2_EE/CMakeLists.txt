add_asi_plugin(sh2_ots
    src/dllmain.cpp
    src/addresses.cpp
    src/automap.cpp
    src/config.cpp
    src/display.cpp
    src/gameinput.cpp
    src/input.cpp
    src/ots.cpp
    src/photo.cpp
    src/rooms.cpp
    src/saves.cpp
)
target_include_directories(sh2_ots PRIVATE src)
target_include_directories(sh2_ots SYSTEM PRIVATE ${stb_SOURCE_DIR})

# Photo mode's panel font: the same atlas as SH3's (Silent_Hill_3/art/make_photo_font.py)
set(SH2_PHOTO_FONT ${CMAKE_SOURCE_DIR}/Silent_Hill_3/art/photo_font.a8)
set_source_files_properties(src/photo.cpp PROPERTIES
    COMPILE_DEFINITIONS "PHOTO_FONT_FILE=\"${SH2_PHOTO_FONT}\""
    OBJECT_DEPENDS ${SH2_PHOTO_FONT})
