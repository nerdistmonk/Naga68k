cmake_minimum_required(VERSION 3.16)
project(naga68k C)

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
target_link_libraries(naga68k PRIVATE SDL3::SDL3)
