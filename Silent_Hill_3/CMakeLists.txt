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
    src/quality.cpp
    src/text.cpp
)
target_include_directories(sh3_linux PRIVATE src)

# dinput8.dll: loads scripts\*.asi and hands DirectInput to Xidi
add_library(sh3_loader SHARED loader/dinput8.cpp loader/dinput8.def)
set_target_properties(sh3_loader PROPERTIES PREFIX "" OUTPUT_NAME "dinput8")
target_compile_definitions(sh3_loader PRIVATE
    WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE _WIN32_WINNT=0x0601 MODS_VERSION="${MODS_VERSION}")
target_compile_options(sh3_loader PRIVATE -O2 -Wall -Wextra -Wno-cast-function-type)
target_link_options(sh3_loader PRIVATE -static -static-libgcc -static-libstdc++ -s)
