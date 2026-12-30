cmake_minimum_required(VERSION 3.16)
project(naga68k C)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(SDL3 REQUIRED CONFIG)

add_executable(naga68k
  ADBEMDEV.c ASCEMDEV.c GLOBGLUE.c IWMEMDEV.c M68KITAB.c MINEM68K.c
  MOUSEMDV.c OSGLUSDL.c PROGMAIN.c ROMEMDEV.c RTCEMDEV.c SCCEMDEV.c
  SCRNEMDV.c SCSIEMDV.c SONYEMDV.c VIA2EMDV.c VIAEMDEV.c VIDEMDEV.c)
target_include_directories(naga68k PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} cfg)
target_compile_options(naga68k PRIVATE -Wall -Wextra -Wshadow -Wduplicated-cond
  -Wduplicated-branches -Wlogical-op -Wmissing-prototypes -Wundef
  -Wstrict-prototypes)
target_link_libraries(naga68k PRIVATE SDL3::SDL3)
