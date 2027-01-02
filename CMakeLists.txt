cmake_minimum_required(VERSION 3.16)
project(naga68k C CXX)

set(CMAKE_CXX_STANDARD 17)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SDL3 REQUIRED CONFIG)

add_executable(naga68k
  src/ADBEMDEV.c src/ASCEMDEV.c src/GLOBGLUE.c src/IWMEMDEV.c src/M68KITAB.c
  src/MINEM68K.c src/MOUSEMDV.c src/OSGLUSDL.c src/PROGMAIN.c src/ROMEMDEV.c
  src/RTCEMDEV.c src/SCCEMDEV.c src/SCRNEMDV.c src/SCSIEMDV.c src/SONYEMDV.c
  src/VIA2EMDV.c src/VIAEMDEV.c src/VIDEMDEV.c)
target_include_directories(naga68k PRIVATE src src/cfg)
target_compile_options(naga68k PRIVATE -Wall -Wextra -Wshadow -Wduplicated-cond
  -Wduplicated-branches -Wlogical-op -Wmissing-prototypes -Wundef
  -Wstrict-prototypes)

# basilisk68k's FPU (src/fpu, unchanged), built with the flags it expects
add_library(fpu STATIC src/fpu/fpu_ieee.cpp src/fpuhost/bridge.cpp)
target_include_directories(fpu PRIVATE src/fpuhost src)
target_compile_definitions(fpu PRIVATE FPU_IEEE X86_64_ASSEMBLY)
target_compile_options(fpu PRIVATE -fwrapv -Wall -Wextra -Wshadow
  -Wduplicated-cond -Wduplicated-branches -Wlogical-op -Wundef)

# Dear ImGui (src/imgui, unmodified) and the settings window
add_library(gui STATIC src/imgui/imgui.cpp src/imgui/imgui_draw.cpp
  src/imgui/imgui_tables.cpp src/imgui/imgui_widgets.cpp
  src/imgui/backends/imgui_impl_sdl3.cpp
  src/imgui/backends/imgui_impl_sdlrenderer3.cpp
  sdl/imgui_app.cpp sdl/settings.cpp sdl/video.c sdl/printer.cpp
  sdl/filewriter.cpp sdl/gamepad.cpp sdl/gamepad_ui.cpp
  sdl/hfs.c sdl/folderdisk.c)
# SDL's controller database, found beside the executable
configure_file(sdl/gamecontrollerdb.txt gamecontrollerdb.txt COPYONLY)
target_include_directories(gui PRIVATE src/imgui src/imgui/backends)
target_compile_options(gui PRIVATE -Wall -Wextra -Wshadow -Wduplicated-cond
  -Wduplicated-branches -Wlogical-op -Wundef)
target_link_libraries(gui PRIVATE SDL3::SDL3)
target_include_directories(naga68k PRIVATE sdl)

target_link_libraries(naga68k PRIVATE fpu gui m SDL3::SDL3)
