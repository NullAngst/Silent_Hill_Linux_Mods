add_asi_plugin(sh2_ots
    src/dllmain.cpp
    src/addresses.cpp
    src/camera.cpp
    src/config.cpp
    src/input.cpp
    src/ots.cpp
    src/rooms.cpp
)
target_include_directories(sh2_ots PRIVATE src)
